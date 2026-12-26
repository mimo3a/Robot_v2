"""Bench tool for the Robot V2 motor board (T034).

It talks to the STM32 over USART2 with the bench link protocol:
specs/001-safe-motor-control/contracts/motor-link.md

Commands:
  status     Only listen and show the telemetry (T039). Never sends anything,
             so it never takes over or replaces a session: it can watch while
             another program drives. It shows each complete snapshot (STATE,
             ENC L, ENC R with the same snapshot ID) with units and quality,
             and says "status unavailable" after 200 ms without one.
  open       HELLO -> OFFER -> OPEN -> OPENED. Prints the session.
  move       Opens a session, sends MOVE 10 times per second for the given
             time, then sends STOP. The wheels stay braked after that.
             Refuses more than 20 % or 2000 ms (the G1 limits for the first
             motor runs) unless --above-g1-limits is given.
  stop       Opens a session and sends STOP (BRAKE), then listens.
  self-test  Protocol checks. Needs --no-motor-power: run it only with the
             motor power removed. It sends no MOVE with a speed above 0.
  link-check Link measurements for T035. Needs --no-motor-power. Times 50
             MOVE 0 0 round trips, sends a burst of 8 frames, checks the 500 ms
             lease with MOVE 10 0 (left wheel; EN and PWM pins switch on, so
             the motor power must be off) and, with --with-reset, a board
             reset. Ends with STOP.

  load-check Heavy UART traffic for 30 s (T043). Needs --no-motor-power: it
             sends MOVE 10 -10 and MOVE -10 10 in turn, so EN and PWM pins
             switch on. Between them it sends many HELLO frames of a second
             peer. It checks that every command gets its ACK in time and
             that the telemetry keeps coming. Ends with STOP, then one
             more HELLO shows if any HELLO was lost.
  load-move  The same heavy UART traffic while ONE wheel really drives (T046).
             Same limits as move. Then STOP, and a check that the wheel stands
             still and that the other wheel's counter did not move.
  lease-move One MOVE for one wheel, then silence (T046). The board itself must
             switch the motor off after 500 ms. No STOP is sent when it did.

Examples (COM7 is an example; use your adapter's port):
  python Robot_v2/Tools/motor_bench.py --port COM7 status
  python Robot_v2/Tools/motor_bench.py --port COM7 move --left 10 --right 0 --duration-ms 1000
  python Robot_v2/Tools/motor_bench.py --port COM7 stop --observe-ms 2000
  python Robot_v2/Tools/motor_bench.py --port COM7 self-test --no-motor-power
  python Robot_v2/Tools/motor_bench.py --port COM7 link-check --no-motor-power --with-reset
  python Robot_v2/Tools/motor_bench.py --port COM7 load-check --no-motor-power

Instead of --port, --sim PATH runs the link simulator (Tests/link_sim.c,
real firmware code on the PC). Then no board is needed.

Safety rules of this tool:
  - Only the newest command is sent. MOVE frames are never queued: the tool
    waits for the ACK of one MOVE (at most 100 ms) before it sends the next.
  - Every MOVE and STOP gets a new, higher sequence number. A number is never
    sent twice, even when its ACK did not come.
  - After 3 MOVE frames in a row without ACK, the tool stops and sends STOP.
  - move always ends with STOP, also after Ctrl+C or an error.
  - An ACK means "the board took the command". It does not prove that the
    wheels turn or stand still.

Needs pyserial for a real port: python -m pip install -r Robot_v2/Tools/requirements.txt
"""

import argparse
import queue
import secrets
import subprocess
import sys
import threading
import time
import zlib

# Numbers from the contract.
MAX_WIRE_BYTES = 256          # longest frame including CR and LF
BAUD_RATE = 115200
MOVE_PERIOD_S = 0.100         # MOVE 10 times per second
ACK_TIMEOUT_S = 0.100         # wait this long for the ACK of one MOVE
REPLY_TIMEOUT_S = 0.300       # wait this long for OFFER, OPENED or a STOP ACK
MAX_MISSED_ACKS = 3           # give up after this many MOVE frames in a row without ACK
MAX_DURATION_MS = 10000       # longest move this tool allows in one run
# Limits for the first motor runs (G1, contracts/hardware.md). A typing mistake
# such as 100 instead of 10 must not start a motor at full power.
G1_MAX_PERCENT = 20
G1_MAX_DURATION_MS = 2000
MAX_OBSERVE_MS = 600000       # longest listening time
MAX_PRINT_EVERY = 100         # status --print-every: show at most every 100th set

# Telemetry numbers (contract "Telemetry", data-model.md).
STATUS_UNAVAILABLE_S = 0.200  # no complete snapshot for this long: status unavailable
ENCODER_STALE_MS = 100        # an encoder sample older than this is stale
NO_VALUE = 4294967295         # age fields: "no value" (no sample, no MOVE yet)
SNAPSHOT_ID_RANGE = 4294967296  # snapshot IDs are uint32 and wrap to 0

# Encoder scale: counts per turn of the gearbox output shaft.
# Each wheel was measured on its own by hand (T010, repeated in T040).
# Both values are approximate. Do not use the value of one wheel for the other.
COUNTS_PER_REV = {"L": 1322, "R": 1320}


class BenchError(Exception):
    """Something went wrong that the user must know about."""


# ---------------------------------------------------------------------------
# Frame format
# ---------------------------------------------------------------------------

def crc_hex(body):
    """CRC-32 (the same as zlib and the firmware) as 8 uppercase hex digits."""
    crc = zlib.crc32(body.encode("ascii")) & 0xFFFFFFFF
    return format(crc, "08X")


def make_frame(body):
    """Body text -> bytes on the wire: body, '*', CRC, LF."""
    try:
        line = body + "*" + crc_hex(body) + "\n"
        data = line.encode("ascii")
    except UnicodeEncodeError:
        raise BenchError("frame text must be plain ASCII")
    if len(data) > MAX_WIRE_BYTES:
        raise BenchError("frame is longer than 256 bytes")
    return data


def parse_frame(line):
    """Bytes of one line (with its LF) -> list of fields, or None if invalid.

    Checks: LF at the end, optional CR before it, '*' and 8 uppercase hex
    digits, correct CRC, plain ASCII, exactly one space between fields.
    """
    if len(line) > MAX_WIRE_BYTES:
        return None
    if not line.endswith(b"\n"):
        return None
    line = line[:-1]
    if line.endswith(b"\r"):
        line = line[:-1]

    star = line.rfind(b"*")
    if star < 0:
        return None
    body_bytes = line[:star]
    crc_bytes = line[star + 1:]

    try:
        body = body_bytes.decode("ascii")
        crc_text = crc_bytes.decode("ascii")
    except UnicodeDecodeError:
        return None

    if len(crc_text) != 8:
        return None
    for char in crc_text:
        if char not in "0123456789ABCDEF":
            return None
    if crc_text != crc_hex(body):
        return None

    fields = body.split(" ")
    for field in fields:
        if field == "":
            return None   # two spaces, or a space at the start or the end
    return fields


class LineReader:
    """Collects received bytes into whole lines (ending with LF).

    A line longer than 256 bytes is thrown away up to its LF, so the memory
    use stays small even when the wire carries garbage.
    """

    def __init__(self):
        self.buffer = b""
        self.skipping = False

    def feed(self, data):
        lines = []
        for value in data:
            byte = bytes([value])
            if self.skipping:
                if byte == b"\n":
                    self.skipping = False
                continue
            self.buffer += byte
            if byte == b"\n":
                lines.append(self.buffer)
                self.buffer = b""
            elif len(self.buffer) >= MAX_WIRE_BYTES:
                self.buffer = b""
                self.skipping = True
        return lines


# ---------------------------------------------------------------------------
# Ports: a real serial port, or the simulator through a pipe
# ---------------------------------------------------------------------------

def open_serial_port(name):
    """Open a real COM port with the link settings (115200 8N1)."""
    try:
        import serial  # pyserial; imported here so the tests do not need it
    except ImportError:
        raise BenchError("pyserial is missing: python -m pip install -r Robot_v2/Tools/requirements.txt")
    try:
        return serial.Serial(name, BAUD_RATE, bytesize=8, parity="N", stopbits=1, timeout=0.01)
    except serial.SerialException as error:
        raise BenchError(f"cannot open {name}: {error}")


class PipePort:
    """The link simulator as a port: we write to its input, read its output.

    A helper thread reads the output, so read() never blocks for long.
    """

    def __init__(self, command):
        try:
            self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        except OSError as error:
            raise BenchError(f"cannot start the simulator: {error}")
        self.chunks = queue.Queue()
        self.thread = threading.Thread(target=self._read_output, daemon=True)
        self.thread.start()

    def _read_output(self):
        while True:
            data = self.process.stdout.read1(256)
            if not data:
                return
            self.chunks.put(data)

    def write(self, data):
        self.process.stdin.write(data)
        self.process.stdin.flush()

    def read(self, size):
        # size is ignored: a chunk from the simulator is always small.
        try:
            return self.chunks.get(timeout=0.01)
        except queue.Empty:
            return b""

    def close(self):
        try:
            self.process.stdin.close()
        except OSError:
            pass
        self.process.wait(timeout=5)


# ---------------------------------------------------------------------------
# The link: sessions, MOVE and STOP
# ---------------------------------------------------------------------------

def is_upper_hex_id(text):
    if len(text) != 32:
        return False
    for char in text:
        if char not in "0123456789ABCDEF":
            return False
    return True


class BenchLink:
    """One peer of the bench link. Keeps the session and the next sequence number."""

    def __init__(self, port, clock=time.monotonic, sleep=time.sleep, log=print):
        self.port = port
        self.clock = clock
        self.sleep = sleep
        self.log = log
        self.reader = LineReader()
        self.waiting_frames = []      # valid frames received but not yet used
        self.sent_lines = 0           # everything sent, to compare with the board
        self.sent_bytes = 0
        self.bad_frames = 0           # lines with a wrong format or CRC
        self.other_frames = 0         # valid frames nobody waited for
        self.telemetry_frames = 0     # STATE/ENC lines skipped while waiting
        # Optional TelemetryMonitor. When set, STATE/ENC lines that arrive
        # while we wait for a reply are given to it instead of being lost.
        self.telemetry_monitor = None
        # Set to True to only count OFFER frames, not print them. load-check
        # asks for many of them on purpose.
        self.count_offers = False
        self.offer_count = 0
        self.offer_bytes = 0

        # A new random peer ID for every run of the tool.
        self.peer_id = secrets.token_hex(16).upper()
        self.boot_id = None
        self.session = None
        self.open_ticket = None       # ticket number of our last OFFER
        self.next_sequence = 1

    # -- sending and receiving ------------------------------------------------

    def send(self, body):
        frame = make_frame(body)
        self.port.write(frame)
        self.sent_lines += 1
        self.sent_bytes += len(frame)

    def send_raw(self, data):
        """Send bytes as they are (self-test uses it for a broken frame)."""
        self.port.write(data)

    def _receive(self):
        """Read what is there now and keep the valid frames."""
        data = self.port.read(MAX_WIRE_BYTES)
        if not data:
            self.sleep(0.001)
            return
        for line in self.reader.feed(data):
            fields = parse_frame(line)
            if fields is None:
                self.bad_frames += 1
            else:
                self.waiting_frames.append(fields)

    def wait_for(self, matches, timeout_s):
        """Wait until a frame for which matches(fields) is True arrives.

        Returns its fields, or None after timeout_s. Frames that do not match
        are printed and dropped (for example a late ACK of an older MOVE).
        Telemetry (STATE, ENC; every 100 ms since T038) is only counted, not
        printed, so it does not flood the screen.
        """
        deadline = self.clock() + timeout_s
        while True:
            while self.waiting_frames:
                fields = self.waiting_frames.pop(0)
                if matches(fields):
                    return fields
                if is_telemetry_frame(fields):
                    self.telemetry_frames += 1
                    if self.telemetry_monitor is not None:
                        self.telemetry_monitor.add(fields, self.clock())
                    continue
                if self.count_offers and fields[1] == "OFFER":
                    self.offer_count += 1
                    self.offer_bytes += len(make_frame(" ".join(fields)))
                    continue
                self.other_frames += 1
                self.log("  (other frame: " + " ".join(fields) + ")")
            if self.clock() >= deadline:
                return None
            self._receive()

    # -- protocol steps -------------------------------------------------------

    def open_session(self):
        """HELLO -> OFFER -> OPEN -> OPENED. Raises BenchError if it fails."""
        self.send(f"V1 HELLO {self.peer_id}")

        def is_offer(fields):
            return (len(fields) == 5 and fields[0] == "V1" and fields[1] == "OFFER"
                    and fields[3] == self.peer_id)

        offer = self.wait_for(is_offer, REPLY_TIMEOUT_S)
        if offer is None:
            raise BenchError("no OFFER from the board. Check: normal firmware flashed "
                             "(the G0 Probe and Fault Inject test images keep the link "
                             "closed on purpose; use the 'Robot_v2 Debug' launch), board "
                             "powered and running, TX/RX not swapped, common ground, "
                             "right port, RNG (random number generator) working")
        boot_id = offer[2]
        open_ticket = offer[4]
        if not is_upper_hex_id(boot_id) or not open_ticket.isdigit():
            raise BenchError("OFFER has a wrong boot ID or open ticket: " + " ".join(offer))

        self.send(f"V1 OPEN {boot_id} {self.peer_id} {open_ticket}")

        def is_opened(fields):
            return (len(fields) == 5 and fields[0] == "V1" and fields[1] == "OPENED"
                    and fields[2] == boot_id and fields[3] == self.peer_id)

        opened = self.wait_for(is_opened, REPLY_TIMEOUT_S)
        if opened is None or not opened[4].isdigit():
            raise BenchError("no OPENED from the board (open ticket too old or refused)")

        self.boot_id = boot_id
        self.session = int(opened[4])
        self.open_ticket = int(open_ticket)
        self.next_sequence = 1

    def _take_sequence(self):
        """A new number for MOVE/STOP. It is used up even if no ACK comes."""
        number = self.next_sequence
        self.next_sequence += 1
        return number

    def _wait_for_ack(self, sequence, timeout_s):
        """The state from the ACK for this sequence number, or None."""
        def is_ack(fields):
            return (len(fields) == 6 and fields[0] == "V1" and fields[1] == "ACK"
                    and fields[2] == self.boot_id and fields[3] == str(self.session)
                    and fields[4] == str(sequence))

        ack = self.wait_for(is_ack, timeout_s)
        if ack is None:
            return None
        return ack[5]

    def move(self, left, right):
        """Send one MOVE and wait for its ACK. Returns the state, or None."""
        if self.session is None:
            raise BenchError("no open session")
        sequence = self._take_sequence()
        self.send(f"V1 MOVE {self.boot_id} {self.session} {sequence} {left} {right}")
        return self._wait_for_ack(sequence, ACK_TIMEOUT_S)

    def stop(self):
        """Send one STOP and wait for its ACK. Returns the state, or None."""
        if self.session is None:
            raise BenchError("no open session")
        sequence = self._take_sequence()
        self.send(f"V1 STOP {self.boot_id} {self.session} {sequence}")
        return self._wait_for_ack(sequence, REPLY_TIMEOUT_S)


# ---------------------------------------------------------------------------
# Telemetry (T039): STATE, ENC L, ENC R every 100 ms
# ---------------------------------------------------------------------------
#
# The board sends one "snapshot" every 100 ms as three lines with the same
# snapshot ID:
#   V1 STATE <boot_id> <snap> <session> <state> <reason> <left_pct> <right_pct>
#            <left_mode> <right_mode> <last_seq> <command_age_ms>
#   V1 ENC <boot_id> <snap> L <raw> <delta> <position> <age_ms>
#          <capture_valid> <continuity_valid> <reason>
#   V1 ENC <boot_id> <snap> R ... (the same for the right wheel)
#
# Rules this tool keeps (contract "Telemetry"):
#   - Lines with different snapshot IDs (or boot IDs) are never joined into
#     one set. An incomplete set is thrown away and counted.
#   - After 200 ms without a complete set the status is "unavailable". The tool
#     then does not guess: no "stopped", no "healthy".
#   - A missing, invalid or stale encoder value is shown as "movement unknown",
#     never as 0. A 0 would look like "the wheel stands still".

STATE_FIELD_COUNT = 13
ENC_FIELD_COUNT = 12


def is_telemetry_frame(fields):
    """True for STATE and ENC lines (valid frame, any content)."""
    if len(fields) < 2:
        return False
    return fields[1] == "STATE" or fields[1] == "ENC"


def parse_unsigned(text):
    """Decimal digits only -> int, or None. No sign, no spaces."""
    if text == "":
        return None
    for char in text:
        if char not in "0123456789":
            return None
    return int(text)


def parse_signed(text):
    """Optional '-' and decimal digits -> int, or None."""
    if text.startswith("-"):
        number = parse_unsigned(text[1:])
        if number is None:
            return None
        return -number
    return parse_unsigned(text)


def parse_flag(text):
    """'0' -> False, '1' -> True, anything else -> None."""
    if text == "0":
        return False
    if text == "1":
        return True
    return None


def parse_state_line(fields):
    """Fields of a STATE line -> dict, or None if a field is wrong."""
    if len(fields) != STATE_FIELD_COUNT:
        return None
    if fields[0] != "V1" or fields[1] != "STATE":
        return None
    if not is_upper_hex_id(fields[2]):
        return None

    snap = parse_unsigned(fields[3])
    session = parse_unsigned(fields[4])
    left_percent = parse_signed(fields[7])
    right_percent = parse_signed(fields[8])
    last_sequence = parse_unsigned(fields[11])
    command_age = parse_unsigned(fields[12])
    numbers = [snap, session, left_percent, right_percent, last_sequence, command_age]
    if None in numbers:
        return None

    return {
        "boot_id": fields[2],
        "snap": snap,
        "session": session,
        "state": fields[5],
        "reason": fields[6],
        "left_percent": left_percent,
        "right_percent": right_percent,
        "left_mode": fields[9],
        "right_mode": fields[10],
        "last_sequence": last_sequence,
        "command_age_ms": command_age,
    }


def parse_encoder_line(fields):
    """Fields of an ENC line -> dict, or None if a field is wrong."""
    if len(fields) != ENC_FIELD_COUNT:
        return None
    if fields[0] != "V1" or fields[1] != "ENC":
        return None
    if not is_upper_hex_id(fields[2]):
        return None
    side = fields[4]
    if side != "L" and side != "R":
        return None

    snap = parse_unsigned(fields[3])
    raw = parse_unsigned(fields[5])
    delta = parse_signed(fields[6])
    position = parse_signed(fields[7])
    age = parse_unsigned(fields[8])
    capture_valid = parse_flag(fields[9])
    continuity_valid = parse_flag(fields[10])
    values = [snap, raw, delta, position, age, capture_valid, continuity_valid]
    if None in values:
        return None

    return {
        "boot_id": fields[2],
        "snap": snap,
        "side": side,
        "raw": raw,
        "delta": delta,
        "position": position,
        "age_ms": age,
        "capture_valid": capture_valid,
        "continuity_valid": continuity_valid,
        "reason": fields[11],
    }


def parse_telemetry_line(fields):
    """STATE/ENC fields -> (part name, dict), or None if the line is wrong.
    The part name is "STATE", "L" or "R": the three parts of one set."""
    if fields[1] == "STATE":
        state = parse_state_line(fields)
        if state is None:
            return None
        return ("STATE", state)
    encoder = parse_encoder_line(fields)
    if encoder is None:
        return None
    return (encoder["side"], encoder)


class TelemetryMonitor:
    """Joins telemetry lines into complete sets and watches the 200 ms rule.

    It only reads lines. It never sends anything.
    """

    def __init__(self, now):
        self.collecting_key = None    # (boot ID, snapshot ID) of the set being collected
        self.collecting = {}          # part name -> dict, for that one set
        self.last_set_time = now      # local time of the last complete set (or of the start)
        self.last_key = None          # (boot ID, snapshot ID) of the last complete set
        self.unavailable = False      # True while there is no complete set for > 200 ms

        self.complete_sets = 0
        self.incomplete_sets = 0      # sets thrown away because a line was missing
        self.bad_lines = 0            # STATE/ENC lines with wrong fields
        self.missing_ids = 0          # snapshot IDs between two sets that never came complete
        self.boot_changes = 0         # the board restarted (new boot ID)
        self.unavailable_count = 0    # how often the status became unavailable
        self.longest_gap_s = 0.0      # longest time without a complete set
        self.raw_changes = [RawChange("L"), RawChange("R")]  # raw counter sums per wheel
        self.last_state = None        # name of the state in the last complete set
        self.last_reason = None       # and its reason

    def add(self, fields, now):
        """Take one STATE/ENC line. Returns the complete set when this line
        finished one, otherwise None."""
        parsed = parse_telemetry_line(fields)
        if parsed is None:
            self.bad_lines += 1
            return None
        part, values = parsed
        key = (values["boot_id"], values["snap"])

        # A line of another snapshot: the set we were collecting will never be
        # complete. Throw it away; never mix lines of two snapshots.
        if self.collecting_key is not None and key != self.collecting_key:
            self.incomplete_sets += 1
            self.collecting_key = None
            self.collecting = {}

        if self.collecting_key is None:
            self.collecting_key = key

        # The same part twice in one set: keep the first, count the second as bad.
        if part in self.collecting:
            self.bad_lines += 1
            return None
        self.collecting[part] = values

        if len(self.collecting) < 3:
            return None

        telemetry_set = {
            "boot_id": key[0],
            "snap": key[1],
            "state": self.collecting["STATE"],
            "L": self.collecting["L"],
            "R": self.collecting["R"],
        }
        self.collecting_key = None
        self.collecting = {}
        self._set_complete(key, now)
        self.raw_changes[0].add(telemetry_set["L"])
        self.raw_changes[1].add(telemetry_set["R"])
        self.last_state = telemetry_set["state"]["state"]
        self.last_reason = telemetry_set["state"]["reason"]
        return telemetry_set

    def _set_complete(self, key, now):
        """Bookkeeping for one complete set: gaps, missing IDs, restarts."""
        self.complete_sets += 1
        gap_s = now - self.last_set_time
        if gap_s > self.longest_gap_s:
            self.longest_gap_s = gap_s

        if self.last_key is not None:
            last_boot, last_snap = self.last_key
            boot, snap = key
            if boot != last_boot:
                self.boot_changes += 1
            else:
                # IDs go up by 1 and wrap from 4294967295 to 0.
                missing = (snap - last_snap - 1) % SNAPSHOT_ID_RANGE
                self.missing_ids += missing

        self.last_key = key
        self.last_set_time = now
        self.unavailable = False

    def check_time(self, now):
        """Call often. Returns True at the moment the status becomes
        unavailable (once per outage)."""
        silent_s = now - self.last_set_time
        if silent_s > self.longest_gap_s:
            self.longest_gap_s = silent_s
        if self.unavailable:
            return False
        if silent_s <= STATUS_UNAVAILABLE_S:
            return False
        self.unavailable = True
        self.unavailable_count += 1
        return True


# Width of each encoder timer counter: left TIM2 is 32-bit, right TIM4 is 16-bit.
# The raw value wraps around at 2**width.
RAW_COUNTER_BITS = {"L": 32, "R": 16}


class RawChange:
    """Adds up how far one wheel's raw counter moved while we listened (T040:
    turn a wheel by hand one turn and read the result).

    It uses raw register values only. Raw values can be read even when the
    firmware does not trust the position yet (continuity invalid). Two sets
    are compared only when both have a valid capture. When a set without a
    valid capture comes in between, the sum is marked as interrupted.
    """

    def __init__(self, side):
        self.side = side
        self.previous_raw = None   # raw value of the last set with a valid capture
        self.total = 0             # signed counts since the first valid set
        self.largest_step = 0      # most counts between two sets, without sign
        self.valid_sets = 0
        self.interrupted = False

    def add(self, encoder):
        if not encoder["capture_valid"] or encoder["age_ms"] == NO_VALUE:
            if self.previous_raw is not None:
                self.interrupted = True
            return
        self.valid_sets += 1
        raw = encoder["raw"]
        if self.previous_raw is not None:
            step = signed_raw_step(self.previous_raw, raw, RAW_COUNTER_BITS[self.side])
            self.total += step
            self.largest_step = max(self.largest_step, abs(step))
        self.previous_raw = raw

    def text(self):
        if self.side == "L":
            name = "left "
        else:
            name = "right"
        if self.valid_sets < 2:
            return f"{name}: unknown (fewer than 2 sets with a valid capture)"
        text = f"{name}: {self.total:+d} counts"
        scale = COUNTS_PER_REV[self.side]
        turns = self.total / scale
        text += f" (~{turns:+.2f} rev at ~{scale} counts/rev)"
        if self.interrupted:
            text += "  INTERRUPTED: some sets had no valid capture, the sum may be wrong"
        return text


def signed_raw_step(previous, current, bits):
    """Signed step between two raw counter values of a counter with this many
    bits. Between two sets (100 ms) the wheel moves far less than half the
    counter range, so the shorter way round is the right one."""
    modulus = 1 << bits
    step = (current - previous) % modulus
    if step >= modulus // 2:
        step = step - modulus
    return step


def wheel_quality(encoder):
    """One word for how far an encoder value can be trusted.
    Only "OK" values may be read as movement."""
    if encoder["age_ms"] == NO_VALUE:
        return "NO_SAMPLE"
    if not encoder["capture_valid"]:
        return "CAPTURE_INVALID"
    if encoder["age_ms"] > ENCODER_STALE_MS:
        return "STALE"
    if not encoder["continuity_valid"]:
        return "CONTINUITY_INVALID"
    return "OK"


def revolutions_text(encoder):
    """Position in output shaft turns. Each wheel uses its own measured scale."""
    turns = encoder["position"] / COUNTS_PER_REV[encoder["side"]]
    return f"~{turns:.2f} rev"


def describe_wheel(encoder):
    """One text line for one wheel's encoder."""
    if encoder["side"] == "L":
        name = "left "
    else:
        name = "right"
    quality = wheel_quality(encoder)

    if encoder["age_ms"] == NO_VALUE:
        age_text = "no sample yet"
    else:
        age_text = f"age {encoder['age_ms']} ms"

    text = f"{name} {quality} ({encoder['reason']})  raw {encoder['raw']}  {age_text}"
    if quality == "OK":
        text += f"  delta {encoder['delta']}  position {encoder['position']} counts"
        text += f"  {revolutions_text(encoder)}"
    else:
        # Never print the delta of a value we cannot trust: it would read as
        # "the wheel did not move".
        text += "  movement unknown"
    return text


def describe_state(state):
    """One text line for the STATE part of a set."""
    if state["session"] == 0:
        session_text = "none"
    else:
        session_text = str(state["session"])
    if state["command_age_ms"] == NO_VALUE:
        age_text = "none"
    else:
        age_text = f"{state['command_age_ms']} ms"
    return (f"session {session_text}  {state['state']}  reason {state['reason']}  "
            f"out L {state['left_percent']} % {state['left_mode']}, "
            f"R {state['right_percent']} % {state['right_mode']}  "
            f"last seq {state['last_sequence']}  command age {age_text}")


def describe_set(telemetry_set):
    """Three text lines for one complete set."""
    return [
        f"snap {telemetry_set['snap']}  " + describe_state(telemetry_set["state"]),
        "    " + describe_wheel(telemetry_set["L"]),
        "    " + describe_wheel(telemetry_set["R"]),
    ]


TELEMETRY_LEGEND = [
    "Encoder scale: left ~1322, right ~1320 counts per output turn",
    "  (each wheel measured on its own by hand, approximate).",
    "Encoder quality: only OK values show movement. NO_SAMPLE, CAPTURE_INVALID,",
    "  STALE (older than 100 ms) and CONTINUITY_INVALID show 'movement unknown', not 0.",
    "STATE and modes are the requested electrical output. BRAKE does not prove",
    "  that the wheels stand still.",
]

UNAVAILABLE_TEXT = ("STATUS UNAVAILABLE: no complete set for more than 200 ms. "
                    "Do not assume that the wheels stand still or that the board is healthy.")


def watch_telemetry(link, duration_s, print_every):
    """Only receive for duration_s and show telemetry. Sends nothing.
    Prints every print_every-th complete set. Returns the TelemetryMonitor."""
    monitor = TelemetryMonitor(link.clock())
    end = link.clock() + duration_s
    while link.clock() < end:
        link._receive()
        now = link.clock()
        while link.waiting_frames:
            fields = link.waiting_frames.pop(0)
            if not is_telemetry_frame(fields):
                link.other_frames += 1
                link.log("  (other frame: " + " ".join(fields) + ")")
                continue
            was_unavailable = monitor.unavailable
            telemetry_set = monitor.add(fields, now)
            if telemetry_set is None:
                continue
            if was_unavailable:
                link.log("Status available again.")
            if monitor.complete_sets % print_every == 0:
                for text in describe_set(telemetry_set):
                    link.log("  " + text)
        if monitor.check_time(link.clock()):
            link.log(UNAVAILABLE_TEXT)
    return monitor


def log_telemetry_summary(link, monitor):
    longest_ms = monitor.longest_gap_s * 1000.0
    link.log(f"Complete sets: {monitor.complete_sets}, thrown away (incomplete): "
             f"{monitor.incomplete_sets}, bad telemetry lines: {monitor.bad_lines}, "
             f"broken lines: {link.bad_frames}.")
    link.log(f"Missing snapshot IDs: {monitor.missing_ids}, board restarts seen: "
             f"{monitor.boot_changes}, status unavailable: {monitor.unavailable_count} times, "
             f"longest time without a complete set: {longest_ms:.0f} ms.")
    link.log("Raw counter change while listening (register values, not a trusted position):")
    for raw_change in monitor.raw_changes:
        link.log("  " + raw_change.text())


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

BRAKE_NOTE =("Both wheels are braking (BRAKE). They stay braked after this program ends. "
              "Only a new MOVE, a fault or a restart releases it. "
              "An ACK does not prove that the wheels stand still.")


def run_status(link, listen_ms, print_every=1):
    """Listen only (passive): nothing is sent, so no session is opened or
    replaced. Returns 0 when complete sets came and the status never became
    unavailable, otherwise 1."""
    link.log(f"Listening for {listen_ms} ms. Nothing is sent.")
    for text in TELEMETRY_LEGEND:
        link.log(text)
    monitor = watch_telemetry(link, listen_ms / 1000.0, print_every)
    log_telemetry_summary(link, monitor)

    if monitor.complete_sets == 0:
        link.log("No complete set. Check: normal firmware flashed, board running, "
                 "TX/RX not swapped, common ground, right port.")
        return 1
    if monitor.unavailable_count > 0:
        return 1
    return 0


def run_open(link):
    link.open_session()
    link.log(f"Session {link.session} open. Boot ID {link.boot_id}.")
    return 0


def send_final_stop(link):
    """STOP at the end of a move. Returns True if it was acknowledged."""
    state = link.stop()
    if state is None:
        link.log("WARNING: STOP got no ACK. Check the board; remove motor power if unsure.")
        return False
    link.log(f"STOP acknowledged, state {state}.")
    link.log(BRAKE_NOTE)
    return True


def run_move(link, left, right, duration_ms):
    """MOVE 10 times per second for duration_ms, then STOP. Returns an exit code."""
    link.open_session()
    link.log(f"Session {link.session} open. Driving left {left} %, right {right} % "
             f"for {duration_ms} ms.")

    missed_in_a_row = 0
    gave_up = False
    stop_ok = False
    end = link.clock() + duration_ms / 1000.0
    next_send = link.clock()
    try:
        while link.clock() < end:
            state = link.move(left, right)
            if state is None:
                missed_in_a_row += 1
                link.log(f"  MOVE {link.next_sequence - 1}: no ACK")
                if missed_in_a_row >= MAX_MISSED_ACKS:
                    link.log(f"{MAX_MISSED_ACKS} MOVE frames in a row without ACK: giving up.")
                    gave_up = True
                    break
            else:
                missed_in_a_row = 0
                link.log(f"  MOVE {link.next_sequence - 1}: ACK {state}")

            # Next MOVE 100 ms after this one. If we are late, do not catch up
            # with extra frames: just continue from now.
            next_send += MOVE_PERIOD_S
            wait_s = next_send - link.clock()
            if wait_s > 0:
                link.sleep(wait_s)
            else:
                next_send = link.clock()
    finally:
        # Always end with STOP, also after Ctrl+C or an error.
        stop_ok = send_final_stop(link)

    if gave_up or not stop_ok:
        return 1
    return 0


def run_stop(link, observe_ms):
    link.open_session()
    ok = send_final_stop(link)
    if observe_ms > 0:
        link.log(f"Listening for {observe_ms} ms.")
        monitor = watch_telemetry(link, observe_ms / 1000.0, 1)
        log_telemetry_summary(link, monitor)
    if ok:
        return 0
    return 1


def run_self_test(link):
    """Protocol checks without any speed above 0. Returns True when all pass."""
    results = []

    def check(name, passed):
        results.append(passed)
        mark = "PASS" if passed else "FAIL"
        link.log(f"  {mark}  {name}")

    # 1. Opening a session works.
    try:
        link.open_session()
        check("HELLO -> OFFER -> OPEN -> OPENED", True)
    except BenchError as error:
        check(f"HELLO -> OFFER -> OPEN -> OPENED ({error})", False)
        return False

    # 2. A frame with a wrong CRC gets no reply.
    sequence = link._take_sequence()
    body = f"V1 MOVE {link.boot_id} {link.session} {sequence} 0 0"
    link.send_raw((body + "*00000000\n").encode("ascii"))
    check("frame with wrong CRC gets no ACK", link._wait_for_ack(sequence, REPLY_TIMEOUT_S) is None)

    # 3. MOVE 0 0 is taken: both wheels off (not braking).
    check("MOVE 0 0 -> ACK READY_DISABLED", link.move(0, 0) == "READY_DISABLED")

    # 4. The same sequence number again is refused.
    repeated = link.next_sequence - 1
    link.send(f"V1 MOVE {link.boot_id} {link.session} {repeated} 0 0")
    check("repeated sequence number gets no ACK", link._wait_for_ack(repeated, REPLY_TIMEOUT_S) is None)

    # 5. A boot ID from another start is refused.
    sequence = link._take_sequence()
    other_boot = "F" * 32
    if other_boot == link.boot_id:
        other_boot = "E" * 32
    link.send(f"V1 MOVE {other_boot} {link.session} {sequence} 0 0")
    check("wrong boot ID gets no ACK", link._wait_for_ack(sequence, REPLY_TIMEOUT_S) is None)

    # 6. STOP brakes.
    check("STOP -> ACK BRAKE", link.stop() == "BRAKE")

    # 7. A MOVE numbered below that STOP (sent "before" it) is refused.
    below = link.next_sequence - 2
    link.send(f"V1 MOVE {link.boot_id} {link.session} {below} 0 0")
    check("MOVE older than STOP gets no ACK", link._wait_for_ack(below, REPLY_TIMEOUT_S) is None)

    # 8. A new OPEN gives a new session; the old one is closed.
    old_session = link.session
    try:
        link.open_session()
        check("new OPEN gives a higher session number", link.session > old_session)
    except BenchError:
        check("new OPEN gives a higher session number", False)

    all_passed = all(results)
    link.log(f"Self-test: {results.count(True)} of {len(results)} passed.")
    link.log("The board is left braking (BRAKE).")
    return all_passed


# ---------------------------------------------------------------------------
# link-check (T035): link measurements on the real board
# ---------------------------------------------------------------------------

ROUND_TRIP_COUNT = 50         # how many MOVE 0 0 frames are timed
ROUND_TRIP_LIMIT_MS = 100.0   # FR-004: a valid command takes effect within 100 ms
BURST_COUNT = 8               # MOVE frames sent at once, without waiting for ACKs
CHECK_SPEED = 10              # percent, left wheel only; the motor power must be off
LEASE_KEPT_WAIT_S = 0.400     # shorter than the 500 ms lease: the session must live on
LEASE_ENDED_WAIT_S = 0.700    # longer than 500 ms + one 10 ms cycle + UART time


def collect_acks(link, timeout_s):
    """All ACKs of the current session that arrive until none comes for timeout_s.
    Returns a list of (sequence, state)."""
    acks = []

    def is_session_ack(fields):
        return (len(fields) == 6 and fields[0] == "V1" and fields[1] == "ACK"
                and fields[2] == link.boot_id and fields[3] == str(link.session))

    while True:
        ack = link.wait_for(is_session_ack, timeout_s)
        if ack is None:
            return acks
        acks.append((int(ack[4]), ack[5]))


def check_round_trip(link, check):
    """Time MOVE 0 0 -> ACK many times. The time includes the USB adapter."""
    times_ms = []
    missing = 0
    for _ in range(ROUND_TRIP_COUNT):
        started = link.clock()
        state = link.move(0, 0)
        if state is None:
            missing += 1
            continue
        times_ms.append((link.clock() - started) * 1000.0)
        link.sleep(0.020)  # a short pause, so every MOVE is a separate cycle

    if not times_ms:
        check("MOVE 0 0 -> ACK round trip (no ACK at all)", False)
        return
    times_ms.sort()
    fastest = times_ms[0]
    middle = times_ms[len(times_ms) // 2]
    slowest = times_ms[-1]
    link.log(f"  round trip over {len(times_ms)} ACKs: min {fastest:.1f} ms, "
             f"median {middle:.1f} ms, max {slowest:.1f} ms, missing {missing}")
    passed = missing == 0 and slowest <= ROUND_TRIP_LIMIT_MS
    check(f"all {ROUND_TRIP_COUNT} MOVE 0 0 got ACK within {ROUND_TRIP_LIMIT_MS:.0f} ms", passed)


def check_burst(link, check):
    """Send several MOVE 0 0 at once. The board may refuse some (its inbox has
    4 places per 10 ms cycle), but it must stay healthy: every ACK belongs to
    a number we sent, numbers only go up, and the link works afterwards."""
    sent = []
    for _ in range(BURST_COUNT):
        sequence = link._take_sequence()
        link.send(f"V1 MOVE {link.boot_id} {link.session} {sequence} 0 0")
        sent.append(sequence)

    acks = collect_acks(link, REPLY_TIMEOUT_S)
    numbers = [sequence for sequence, _ in acks]
    link.log(f"  burst: sent {BURST_COUNT}, ACK for {len(acks)}: {numbers}")

    only_sent_numbers = all(number in sent for number in numbers)
    rising = numbers == sorted(set(numbers))
    right_state = all(state == "READY_DISABLED" for _, state in acks)
    check("burst: ACKs only for sent numbers, rising, state READY_DISABLED",
          len(acks) > 0 and only_sent_numbers and rising and right_state)
    check("link works after the burst (MOVE 0 0 -> READY_DISABLED)",
          link.move(0, 0) == "READY_DISABLED")


def check_lease(link, check):
    """The 500 ms lease. Needs a speed above 0, so the motor power must be off."""
    check(f"MOVE {CHECK_SPEED} 0 -> ACK DRIVE", link.move(CHECK_SPEED, 0) == "DRIVE")

    link.sleep(LEASE_KEPT_WAIT_S)
    check(f"after {LEASE_KEPT_WAIT_S * 1000:.0f} ms the session still takes MOVE (DRIVE)",
          link.move(CHECK_SPEED, 0) == "DRIVE")

    # Now send nothing. The board must end DRIVE and close the session itself.
    link.sleep(LEASE_ENDED_WAIT_S)
    state = link.move(CHECK_SPEED, 0)
    check(f"after {LEASE_ENDED_WAIT_S * 1000:.0f} ms of silence the old session "
          f"takes no MOVE (lease ended, no automatic restart)", state is None)

    # A new session is needed to drive again; the first MOVE 0 0 shows the
    # board did not keep driving on its own.
    link.open_session()
    check("new session: MOVE 0 0 -> READY_DISABLED", link.move(0, 0) == "READY_DISABLED")


def check_reset(link, check, ask):
    """After a reset the board has a new boot ID and forgets the old session."""
    old_boot = link.boot_id
    ask("Press the black RESET button on the board, then press Enter here: ")
    link.sleep(0.5)  # give the board time to start

    sequence = link._take_sequence()
    link.send(f"V1 MOVE {old_boot} {link.session} {sequence} 0 0")
    check("after reset the old session takes no MOVE",
          link._wait_for_ack(sequence, REPLY_TIMEOUT_S) is None)

    try:
        link.open_session()
        check("after reset a new boot ID", link.boot_id != old_boot)
    except BenchError:
        check("after reset a new boot ID (no OFFER)", False)


def run_link_check(link, with_reset, ask=input):
    """T035 checks. Returns True when all pass. Always ends with STOP."""
    results = []

    def check(name, passed):
        results.append(passed)
        mark = "PASS" if passed else "FAIL"
        link.log(f"  {mark}  {name}")

    link.open_session()
    link.log(f"Session {link.session} open. Boot ID {link.boot_id}.")
    try:
        check_round_trip(link, check)
        check_burst(link, check)
        check_lease(link, check)
        if with_reset:
            check_reset(link, check, ask)
    finally:
        if link.session is not None:
            send_final_stop(link)

    link.log(f"Link check: {results.count(True)} of {len(results)} passed.")
    return all(results)


# ---------------------------------------------------------------------------
# load-check (T043): heavy UART traffic on the real board
# ---------------------------------------------------------------------------

LOAD_STEPS = 300              # one step every 100 ms: 30 seconds
LOAD_STOP_EVERY = 10          # every 10th step sends STOP instead of MOVE
# HELLO is the shortest frame, so it gives the most frames per second.
# One command and 15 HELLO frames fill about 75 % of the line in 100 ms.
LOAD_HELLO_PER_STEP = 15
OFFER_PAUSE_S = 1.2           # longer than one 1 s window: then an OFFER is allowed again
OFFER_BYTES_PER_WINDOW = 1000  # contract: OFFER and OPENED get 1000 bytes per 1 s window


def send_load_command(link, step):
    """Send one MOVE or STOP. Returns (sequence number, expected state)."""
    sequence = link._take_sequence()
    if step % LOAD_STOP_EVERY == LOAD_STOP_EVERY - 1:
        link.send(f"V1 STOP {link.boot_id} {link.session} {sequence}")
        return sequence, "BRAKE"

    # Turn both wheels round every time: this is the longest work for the board.
    speed = CHECK_SPEED
    if step % 2 == 1:
        speed = -CHECK_SPEED
    link.send(f"V1 MOVE {link.boot_id} {link.session} {sequence} {speed} {-speed}")
    return sequence, "DRIVE"


def run_load_steps(link, steps):
    """Send the traffic. Returns the ACK times in ms; None where the ACK was
    missing, late or had a wrong state."""
    visitor_id = secrets.token_hex(16).upper()  # the second peer; it never opens a session
    ack_times_ms = []
    for step in range(steps):
        started = link.clock()
        sequence, expected_state = send_load_command(link, step)
        for _ in range(LOAD_HELLO_PER_STEP):
            link.send(f"V1 HELLO {visitor_id}")

        state = link._wait_for_ack(sequence, ACK_TIMEOUT_S)
        ack_time_ms = (link.clock() - started) * 1000.0
        if state != expected_state:
            link.log(f"  step {step}: expected {expected_state}, got {state}")
            ack_time_ms = None
        ack_times_ms.append(ack_time_ms)

        # Read everything else until the next step starts.
        rest_s = started + MOVE_PERIOD_S - link.clock()
        if rest_s > 0.0:
            link.wait_for(lambda fields: False, rest_s)
        link.telemetry_monitor.check_time(link.clock())
    return ack_times_ms


def count_taken_hellos(link):
    """How many HELLO frames the board took since our session was opened.

    The board gives every HELLO a new ticket number, one higher than before.
    It does so even when it may not send the OFFER. So the numbers show how
    many HELLO frames really arrived. Returns None when no OFFER comes.
    """
    # Keep reading in this pause, so the telemetry times stay right.
    link.wait_for(lambda fields: False, OFFER_PAUSE_S)
    peer_id = secrets.token_hex(16).upper()
    link.send(f"V1 HELLO {peer_id}")

    def is_our_offer(fields):
        return len(fields) == 5 and fields[1] == "OFFER" and fields[3] == peer_id

    offer = link.wait_for(is_our_offer, REPLY_TIMEOUT_S)
    if offer is None:
        return None
    # The last HELLO, the one sent here, is not part of the traffic.
    return int(offer[4]) - link.open_ticket - 1


def run_load_check(link, steps=LOAD_STEPS):
    """T043 traffic. Returns True when all checks pass. Always ends with STOP."""
    results = []

    def check(name, passed):
        results.append(passed)
        mark = "PASS" if passed else "FAIL"
        link.log(f"  {mark}  {name}")

    link.open_session()
    link.log(f"Session {link.session} open. Heavy traffic for {steps * MOVE_PERIOD_S:.0f} s...")
    monitor = TelemetryMonitor(link.clock())
    link.telemetry_monitor = monitor
    link.count_offers = True
    started = link.clock()
    try:
        ack_times_ms = run_load_steps(link, steps)
        duration_s = link.clock() - started
    finally:
        send_final_stop(link)
    taken_hellos = count_taken_hellos(link)

    good_times = [time_ms for time_ms in ack_times_ms if time_ms is not None]
    if good_times:
        link.log(f"  slowest ACK: {max(good_times):.1f} ms")
    link.log(f"  telemetry: {monitor.complete_sets} complete sets, longest gap "
             f"{monitor.longest_gap_s * 1000.0:.0f} ms, missing {monitor.missing_ids}, "
             f"incomplete {monitor.incomplete_sets}")
    link.log(f"  OFFER replies: {link.offer_count}, {link.offer_bytes} bytes "
             f"in {duration_s:.1f} s")

    check(f"all {steps} commands got the right ACK within {ACK_TIMEOUT_S * 1000:.0f} ms",
          len(good_times) == steps)
    check("telemetry never missing for more than 200 ms, no set lost",
          monitor.complete_sets > 0 and monitor.unavailable_count == 0
          and monitor.longest_gap_s <= STATUS_UNAVAILABLE_S
          and monitor.missing_ids == 0 and monitor.incomplete_sets == 0)
    check("no broken line received", link.bad_frames == 0 and monitor.bad_lines == 0)

    # The time may touch one more window at its start and one more at its end.
    allowed_bytes = OFFER_BYTES_PER_WINDOW * (int(duration_s) + 2)
    sent_hellos = steps * LOAD_HELLO_PER_STEP
    link.log(f"  HELLO frames: sent {sent_hellos}, taken by the board {taken_hellos}")
    link.log(f"  all frames of this run: {link.sent_lines} lines, {link.sent_bytes} bytes "
             "(compare with loadMeasure.rx_lines and rx_bytes after a restart)")
    check("no HELLO lost on the way to the board", taken_hellos == sent_hellos)
    check("the board answered HELLO, but stayed inside its OFFER limit",
          0 < link.offer_bytes <= allowed_bytes)

    link.log(f"Load check: {results.count(True)} of {len(results)} passed.")
    return all(results)


# ---------------------------------------------------------------------------
# T046: one wheel really drives (rules G1, contracts/hardware.md)
# ---------------------------------------------------------------------------

STAND_STILL_WAIT_S = 0.6      # after STOP: time for the wheel to come to rest
OTHER_WHEEL_MAX_COUNTS = 1    # a resting encoder may flip by one count at an edge
# The lease is 500 ms. Telemetry comes every 100 ms and the PC adds some delay,
# so the PC sees the end of the lease a little later.
LEASE_SEEN_MIN_S = 0.450
LEASE_SEEN_MAX_S = 0.750
LEASE_GIVE_UP_S = 1.0
# data-model.md: when the lease ends, DRIVE becomes LINK_DISABLED (motors off).
LEASE_END_STATE = "LINK_DISABLED"
LEASE_END_REASON = "TIMEOUT"


def drive_with_load(link, left, right, duration_ms):
    """MOVE and 15 HELLO frames every 100 ms. Returns the ACK times in ms;
    None for a MOVE without an ACK. Gives up after 3 MOVE frames in a row
    without ACK, like move."""
    visitor_id = secrets.token_hex(16).upper()  # the second peer; it never opens a session
    ack_times_ms = []
    missed_in_a_row = 0
    end = link.clock() + duration_ms / 1000.0
    while link.clock() < end:
        started = link.clock()
        sequence = link._take_sequence()
        link.send(f"V1 MOVE {link.boot_id} {link.session} {sequence} {left} {right}")
        for _ in range(LOAD_HELLO_PER_STEP):
            link.send(f"V1 HELLO {visitor_id}")

        state = link._wait_for_ack(sequence, ACK_TIMEOUT_S)
        if state == "DRIVE":
            ack_times_ms.append((link.clock() - started) * 1000.0)
            missed_in_a_row = 0
        else:
            link.log(f"  MOVE {sequence}: expected DRIVE, got {state}")
            ack_times_ms.append(None)
            missed_in_a_row += 1
            if missed_in_a_row >= MAX_MISSED_ACKS:
                link.log(f"{MAX_MISSED_ACKS} MOVE frames in a row without ACK: giving up.")
                break

        # Read everything else until the next step starts.
        rest_s = min(started + MOVE_PERIOD_S, end) - link.clock()
        if rest_s > 0.0:
            link.wait_for(lambda fields: False, rest_s)
        link.telemetry_monitor.check_time(link.clock())
    return ack_times_ms


def run_load_move(link, left, right, duration_ms):
    """One wheel drives under heavy UART traffic, then STOP. True when all is good."""
    results = []

    def check(name, passed):
        results.append(passed)
        mark = "PASS" if passed else "FAIL"
        link.log(f"  {mark}  {name}")

    link.open_session()
    link.log(f"Session {link.session} open. Driving left {left} %, right {right} % "
             f"for {duration_ms} ms with heavy UART traffic.")
    monitor = TelemetryMonitor(link.clock())
    link.telemetry_monitor = monitor
    link.count_offers = True
    try:
        ack_times_ms = drive_with_load(link, left, right, duration_ms)
    finally:
        stop_started = link.clock()
        stop_ok = send_final_stop(link)
        stop_ms = (link.clock() - stop_started) * 1000.0

    # Give the wheel time to come to rest. After that nothing may move.
    link.wait_for(lambda fields: False, STAND_STILL_WAIT_S)
    totals_at_rest = [change.total for change in monitor.raw_changes]
    taken_hellos = count_taken_hellos(link)
    totals_at_end = [change.total for change in monitor.raw_changes]

    if left != 0:
        driven, other = monitor.raw_changes
    else:
        other, driven = monitor.raw_changes

    good_times = [time_ms for time_ms in ack_times_ms if time_ms is not None]
    if good_times:
        link.log(f"  slowest MOVE ACK: {max(good_times):.1f} ms, STOP ACK: {stop_ms:.1f} ms")
    for change in monitor.raw_changes:
        link.log("  " + change.text())
    link.log(f"  fastest part: {driven.largest_step} counts between two telemetry sets "
             "(about 100 ms)")
    sent_hellos = len(ack_times_ms) * LOAD_HELLO_PER_STEP
    link.log(f"  HELLO frames: sent {sent_hellos}, taken by the board {taken_hellos}")
    link.log(f"  telemetry: {monitor.complete_sets} complete sets, longest gap "
             f"{monitor.longest_gap_s * 1000.0:.0f} ms, missing {monitor.missing_ids}, "
             f"incomplete {monitor.incomplete_sets}")

    check(f"all {len(ack_times_ms)} MOVE got ACK DRIVE within {ACK_TIMEOUT_S * 1000:.0f} ms",
          len(good_times) == len(ack_times_ms) and len(good_times) > 0)
    check(f"STOP got its ACK within {ACK_TIMEOUT_S * 1000:.0f} ms",
          stop_ok and stop_ms <= ACK_TIMEOUT_S * 1000.0)
    check("the driven wheel moved", driven.total != 0)
    check("the wheel stands still after STOP", totals_at_rest == totals_at_end)
    check("the counter of the other wheel did not move",
          other.valid_sets > 1 and other.largest_step <= OTHER_WHEEL_MAX_COUNTS
          and abs(other.total) <= OTHER_WHEEL_MAX_COUNTS)
    check("telemetry never missing for more than 200 ms, no set lost, no restart",
          monitor.complete_sets > 0 and monitor.unavailable_count == 0
          and monitor.longest_gap_s <= STATUS_UNAVAILABLE_S
          and monitor.missing_ids == 0 and monitor.incomplete_sets == 0
          and monitor.boot_changes == 0)
    check("no broken line received", link.bad_frames == 0 and monitor.bad_lines == 0)
    check("no HELLO lost on the way to the board", taken_hellos == sent_hellos)

    link.log(f"Load move: {results.count(True)} of {len(results)} passed.")
    return all(results)


def run_lease_move(link, left, right):
    """One MOVE, then silence. The board must end DRIVE by itself after 500 ms.
    Returns True when it did so in time."""
    link.open_session()
    monitor = TelemetryMonitor(link.clock())
    link.telemetry_monitor = monitor
    link.log(f"Session {link.session} open. One MOVE left {left} %, right {right} %, "
             "then silence.")

    drive_seen = False
    ended_after_s = None
    started = link.clock()
    try:
        accepted = link.move(left, right) == "DRIVE"
        while link.clock() - started < LEASE_GIVE_UP_S:
            link.wait_for(lambda fields: False, 0.005)
            if monitor.last_state == "DRIVE":
                drive_seen = True
            elif drive_seen:
                ended_after_s = link.clock() - started
                break
    finally:
        # The board did not switch off by itself: do it now.
        if ended_after_s is None:
            send_final_stop(link)

    if not accepted or not drive_seen:
        link.log("  FAIL  the board did not report DRIVE")
        return False
    if ended_after_s is None:
        link.log(f"  FAIL  still DRIVE after {LEASE_GIVE_UP_S * 1000:.0f} ms. STOP was sent.")
        return False

    link.log(f"  DRIVE ended after {ended_after_s * 1000.0:.0f} ms, seen on the PC. "
             f"State now: {monitor.last_state}, reason {monitor.last_reason}")
    passed = (monitor.last_state == LEASE_END_STATE
              and monitor.last_reason == LEASE_END_REASON
              and LEASE_SEEN_MIN_S <= ended_after_s <= LEASE_SEEN_MAX_S)
    if passed:
        link.log("  PASS  the board switched the motor off by itself")
    else:
        link.log(f"  FAIL  expected {LEASE_END_STATE} ({LEASE_END_REASON}) after {LEASE_SEEN_MIN_S * 1000:.0f} to "
                 f"{LEASE_SEEN_MAX_S * 1000:.0f} ms")
    return passed


# ---------------------------------------------------------------------------
# Command line
# ---------------------------------------------------------------------------

def build_parser():
    parser = argparse.ArgumentParser(description="Bench tool for the Robot V2 motor board.")
    where = parser.add_mutually_exclusive_group(required=True)
    where.add_argument("--port", help="serial port of the UART adapter, for example COM7")
    where.add_argument("--sim", help="path of the link simulator program (no board needed)")

    commands = parser.add_subparsers(dest="command", required=True)

    status = commands.add_parser("status", help="listen only, send nothing")
    status.add_argument("--listen-ms", type=int, default=1000)
    status.add_argument("--print-every", type=int, default=1,
                        help=f"show only every N-th complete set, 1..{MAX_PRINT_EVERY} "
                             f"(10 sets come per second)")

    commands.add_parser("open", help="open a session and print it")

    move = commands.add_parser("move", help="drive for a fixed time, then STOP")
    move.add_argument("--left", type=int, required=True, help="-100..100 percent")
    move.add_argument("--right", type=int, required=True, help="-100..100 percent")
    move.add_argument("--duration-ms", type=int, required=True,
                      help=f"1..{MAX_DURATION_MS} ms")
    move.add_argument("--above-g1-limits", action="store_true",
                      help=f"allow more than {G1_MAX_PERCENT} percent or {G1_MAX_DURATION_MS} ms; "
                           "only after an owner decision")

    stop = commands.add_parser("stop", help="send STOP (BRAKE), then listen")
    stop.add_argument("--observe-ms", type=int, default=0)

    link_check = commands.add_parser("link-check",
                                      help="T035 link measurements, motor power removed")
    link_check.add_argument("--no-motor-power", action="store_true",
                            help="confirm that the motor power is removed")
    link_check.add_argument("--with-reset", action="store_true",
                            help="also check a board reset (asks you to press RESET)")

    load_check = commands.add_parser("load-check",
                                      help="T043 heavy UART traffic, motor power removed")
    load_check.add_argument("--no-motor-power", action="store_true",
                            help="confirm that the motor power is removed")

    load_move = commands.add_parser("load-move",
                                     help="T046: one wheel drives under heavy UART traffic")
    load_move.add_argument("--left", type=int, required=True, help="percent")
    load_move.add_argument("--right", type=int, required=True, help="percent")
    load_move.add_argument("--duration-ms", type=int, required=True)

    lease_move = commands.add_parser("lease-move",
                                      help="T046: one MOVE, then the board must switch off itself")
    lease_move.add_argument("--left", type=int, required=True, help="percent")
    lease_move.add_argument("--right", type=int, required=True, help="percent")

    self_test = commands.add_parser("self-test", help="protocol checks, motor power removed")
    self_test.add_argument("--no-motor-power", action="store_true",
                           help="confirm that the motor power is removed")
    return parser


def check_g1_limits(args):
    """Refuse a move above the G1 limits. Returns the problem as text, or None."""
    if args.above_g1_limits:
        return None
    if abs(args.left) > G1_MAX_PERCENT or abs(args.right) > G1_MAX_PERCENT:
        return (f"G1 allows at most {G1_MAX_PERCENT} percent per wheel. Nothing was sent. "
                "To go higher on purpose, add --above-g1-limits")
    if args.duration_ms > G1_MAX_DURATION_MS:
        return (f"G1 allows at most {G1_MAX_DURATION_MS} ms per run. Nothing was sent. "
                "To drive longer on purpose, add --above-g1-limits")
    return None


def check_one_wheel_run(left, right, duration_ms):
    """load-move and lease-move: the G1 limits without any way around them,
    and only one wheel. Returns the problem as text, or None."""
    if abs(left) > G1_MAX_PERCENT or abs(right) > G1_MAX_PERCENT:
        return f"G1 allows at most {G1_MAX_PERCENT} percent. Nothing was sent."
    if duration_ms < 1 or duration_ms > G1_MAX_DURATION_MS:
        return f"--duration-ms must be 1..{G1_MAX_DURATION_MS}. Nothing was sent."
    if (left != 0) == (right != 0):
        return "exactly one wheel must have a value, the other one must be 0. Nothing was sent."
    return None


def check_arguments(args):
    """Returns an error text, or None when the arguments are fine.
    Runs before the port is opened, so wrong input never reaches the board."""
    if args.command == "move":
        if args.left < -100 or args.left > 100:
            return "--left must be -100..100"
        if args.right < -100 or args.right > 100:
            return "--right must be -100..100"
        if args.duration_ms < 1 or args.duration_ms > MAX_DURATION_MS:
            return f"--duration-ms must be 1..{MAX_DURATION_MS}"
        return check_g1_limits(args)
    if args.command == "load-move":
        return check_one_wheel_run(args.left, args.right, args.duration_ms)
    if args.command == "lease-move":
        return check_one_wheel_run(args.left, args.right, 500)
    if args.command == "status":
        if args.listen_ms < 0 or args.listen_ms > MAX_OBSERVE_MS:
            return f"--listen-ms must be 0..{MAX_OBSERVE_MS}"
        if args.print_every < 1 or args.print_every > MAX_PRINT_EVERY:
            return f"--print-every must be 1..{MAX_PRINT_EVERY}"
    if args.command == "stop":
        if args.observe_ms < 0 or args.observe_ms > MAX_OBSERVE_MS:
            return f"--observe-ms must be 0..{MAX_OBSERVE_MS}"
    if args.command == "link-check" and not args.no_motor_power:
        return "link-check needs --no-motor-power: remove the motor power first"
    if args.command == "load-check" and not args.no_motor_power:
        return "load-check needs --no-motor-power: remove the motor power first"
    if args.command == "self-test" and not args.no_motor_power:
        return "self-test needs --no-motor-power: remove the motor power first"
    return None


def run_command(link, args):
    if args.command == "status":
        return run_status(link, args.listen_ms, args.print_every)
    if args.command == "open":
        return run_open(link)
    if args.command == "move":
        return run_move(link, args.left, args.right, args.duration_ms)
    if args.command == "stop":
        return run_stop(link, args.observe_ms)
    if args.command == "link-check":
        if run_link_check(link, args.with_reset):
            return 0
        return 1
    if args.command == "load-check":
        if run_load_check(link):
            return 0
        return 1
    if args.command == "load-move":
        if run_load_move(link, args.left, args.right, args.duration_ms):
            return 0
        return 1
    if args.command == "lease-move":
        if run_lease_move(link, args.left, args.right):
            return 0
        return 1
    if run_self_test(link):
        return 0
    return 1


def main(argv=None):
    parser = build_parser()
    try:
        args = parser.parse_args(argv)
    except SystemExit as exit_request:
        return int(exit_request.code or 0)

    problem = check_arguments(args)
    if problem is not None:
        print("Error: " + problem, file=sys.stderr)
        return 2

    port = None
    try:
        if args.sim:
            port = PipePort([args.sim])
        else:
            port = open_serial_port(args.port)
        return run_command(BenchLink(port), args)
    except BenchError as error:
        print("Error: " + str(error), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("Stopped by Ctrl+C.", file=sys.stderr)
        return 130
    finally:
        if port is not None:
            port.close()


if __name__ == "__main__":
    sys.exit(main())
