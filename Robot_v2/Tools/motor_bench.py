"""Bench tool for the Robot V2 motor board (T034).

It talks to the STM32 over USART2 with the bench link protocol:
specs/001-safe-motor-control/contracts/motor-link.md

Commands:
  status     Only listen and print what the board sends. Never sends anything,
             so it never takes over a session.
  open       HELLO -> OFFER -> OPEN -> OPENED. Prints the session.
  move       Opens a session, sends MOVE 10 times per second for the given
             time, then sends STOP. The wheels stay braked after that.
  stop       Opens a session and sends STOP (BRAKE), then listens.
  self-test  Protocol checks. Needs --no-motor-power: run it only with the
             motor power removed. It sends no MOVE with a speed above 0.
  link-check Link measurements for T035. Needs --no-motor-power. Times 50
             MOVE 0 0 round trips, sends a burst of 8 frames, checks the 500 ms
             lease with MOVE 10 0 (left wheel; EN and PWM pins switch on, so
             the motor power must be off) and, with --with-reset, a board
             reset. Ends with STOP.

Examples (COM7 is an example; use your adapter's port):
  python Robot_v2/Tools/motor_bench.py --port COM7 status
  python Robot_v2/Tools/motor_bench.py --port COM7 move --left 10 --right 0 --duration-ms 1000
  python Robot_v2/Tools/motor_bench.py --port COM7 stop --observe-ms 2000
  python Robot_v2/Tools/motor_bench.py --port COM7 self-test --no-motor-power
  python Robot_v2/Tools/motor_bench.py --port COM7 link-check --no-motor-power --with-reset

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
MAX_OBSERVE_MS = 600000       # longest listening time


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
        self.bad_frames = 0           # lines with a wrong format or CRC
        self.other_frames = 0         # valid frames nobody waited for

        # A new random peer ID for every run of the tool.
        self.peer_id = secrets.token_hex(16).upper()
        self.boot_id = None
        self.session = None
        self.next_sequence = 1

    # -- sending and receiving ------------------------------------------------

    def send(self, body):
        self.port.write(make_frame(body))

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
        """
        deadline = self.clock() + timeout_s
        while True:
            while self.waiting_frames:
                fields = self.waiting_frames.pop(0)
                if matches(fields):
                    return fields
                self.other_frames += 1
                self.log("  (other frame: " + " ".join(fields) + ")")
            if self.clock() >= deadline:
                return None
            self._receive()

    def listen(self, duration_s):
        """Only receive for duration_s and print every frame. Returns how many."""
        count = 0
        end = self.clock() + duration_s
        while self.clock() < end:
            self._receive()
            while self.waiting_frames:
                fields = self.waiting_frames.pop(0)
                count += 1
                self.log("  " + " ".join(fields))
        return count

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
# Commands
# ---------------------------------------------------------------------------

BRAKE_NOTE = ("Both wheels are braking (BRAKE). They stay braked after this program ends. "
              "Only a new MOVE, a fault or a restart releases it. "
              "An ACK does not prove that the wheels stand still.")


def run_status(link, listen_ms):
    """Listen only. Returns how many valid frames came."""
    link.log(f"Listening for {listen_ms} ms. Nothing is sent.")
    count = link.listen(listen_ms / 1000.0)
    link.log(f"Valid frames: {count}, broken lines: {link.bad_frames}.")
    if count == 0:
        link.log("No frames. The firmware sends no telemetry yet (STATE/ENC come with T038).")
    return count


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
        link.listen(observe_ms / 1000.0)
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

    commands.add_parser("open", help="open a session and print it")

    move = commands.add_parser("move", help="drive for a fixed time, then STOP")
    move.add_argument("--left", type=int, required=True, help="-100..100 percent")
    move.add_argument("--right", type=int, required=True, help="-100..100 percent")
    move.add_argument("--duration-ms", type=int, required=True,
                      help=f"1..{MAX_DURATION_MS} ms")

    stop = commands.add_parser("stop", help="send STOP (BRAKE), then listen")
    stop.add_argument("--observe-ms", type=int, default=0)

    link_check = commands.add_parser("link-check",
                                      help="T035 link measurements, motor power removed")
    link_check.add_argument("--no-motor-power", action="store_true",
                            help="confirm that the motor power is removed")
    link_check.add_argument("--with-reset", action="store_true",
                            help="also check a board reset (asks you to press RESET)")

    self_test = commands.add_parser("self-test", help="protocol checks, motor power removed")
    self_test.add_argument("--no-motor-power", action="store_true",
                           help="confirm that the motor power is removed")
    return parser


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
    if args.command == "status":
        if args.listen_ms < 0 or args.listen_ms > MAX_OBSERVE_MS:
            return f"--listen-ms must be 0..{MAX_OBSERVE_MS}"
    if args.command == "stop":
        if args.observe_ms < 0 or args.observe_ms > MAX_OBSERVE_MS:
            return f"--observe-ms must be 0..{MAX_OBSERVE_MS}"
    if args.command == "link-check" and not args.no_motor_power:
        return "link-check needs --no-motor-power: remove the motor power first"
    if args.command == "self-test" and not args.no_motor_power:
        return "self-test needs --no-motor-power: remove the motor power first"
    return None


def run_command(link, args):
    if args.command == "status":
        run_status(link, args.listen_ms)
        return 0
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
