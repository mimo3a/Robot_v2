"""T034: tests for the bench tool motor_bench.py.

Two kinds of tests:
  - Unit tests with a small fake board written here in Python. They check
    the frame format and how the tool behaves (10 Hz MOVE, STOP at the end,
    giving up after missing ACKs, status never sends anything).
  - Tests against the link simulator (Tests/link_sim.c). It runs the REAL
    firmware code (parser, sessions, control, reply text) on the PC.
    They run only when the environment variable ROBOT_LINK_SIM holds the
    path to the simulator program; CTest sets it.

Run: python -I Robot_v2/Tools/test_motor_bench.py
"""

import os
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import motor_bench  # noqa: E402  (import after the path change above)

BOOT = "0123456789ABCDEF0123456789ABCDEF"


class FakeBoard:
    """A tiny pretend MCU: it answers HELLO, OPEN, MOVE and STOP.

    It is NOT a copy of the firmware rules. It only gives the tool the
    replies it needs, so the tool's own behaviour can be checked.
    """

    def __init__(self):
        self.written = []          # every frame the tool sent, as field lists
        self.to_tool = b""         # bytes waiting for the tool to read
        self.answer_moves = True   # False: MOVE frames get no ACK
        self.next_ticket = 7

    # The port interface the tool uses: write() and read().
    def write(self, data):
        fields = motor_bench.parse_frame(data)
        assert fields is not None, data
        self.written.append(fields)
        self._answer(fields)

    def read(self, size):
        chunk = self.to_tool[:size]
        self.to_tool = self.to_tool[size:]
        return chunk

    def _reply(self, body):
        self.to_tool += motor_bench.make_frame(body)

    def _answer(self, fields):
        name = fields[1]
        if name == "HELLO":
            self._reply(f"V1 OFFER {BOOT} {fields[2]} {self.next_ticket}")
        elif name == "OPEN":
            self._reply(f"V1 OPENED {BOOT} {fields[3]} 5")
        elif name == "MOVE" and self.answer_moves:
            self._reply(f"V1 ACK {BOOT} 5 {fields[4]} DRIVE")
        elif name == "STOP":
            self._reply(f"V1 ACK {BOOT} 5 {fields[4]} BRAKE")

    def names(self):
        return [fields[1] for fields in self.written]


def quiet_link(port):
    """A link that does not print to the screen."""
    return motor_bench.BenchLink(port, log=lambda text: None)


class FrameFormat(unittest.TestCase):

    def test_crc_matches_firmware_check_value(self):
        # The same check value as robot_link_crc32() in the firmware tests.
        self.assertEqual(motor_bench.crc_hex("123456789"), "CBF43926")

    def test_frame_round_trip(self):
        frame = motor_bench.make_frame("V1 HELLO " + BOOT)
        self.assertTrue(frame.endswith(b"\n"))
        self.assertEqual(motor_bench.parse_frame(frame), ["V1", "HELLO", BOOT])

    def test_cr_before_lf_is_allowed(self):
        frame = motor_bench.make_frame("V1 HELLO " + BOOT)
        with_cr = frame[:-1] + b"\r\n"
        self.assertEqual(motor_bench.parse_frame(with_cr), ["V1", "HELLO", BOOT])

    def test_bad_frames_are_refused(self):
        good = motor_bench.make_frame("V1 HELLO " + BOOT)
        body, crc = good.rstrip(b"\n").split(b"*")
        self.assertIsNone(motor_bench.parse_frame(body + b"*00000000\n"))          # wrong CRC
        self.assertIsNone(motor_bench.parse_frame(body + b"*" + crc.lower() + b"\n"))  # lowercase
        self.assertIsNone(motor_bench.parse_frame(body + b"\n"))                    # no CRC
        self.assertIsNone(motor_bench.parse_frame(motor_bench.make_frame("V1  HELLO x")))  # two spaces
        self.assertIsNone(motor_bench.parse_frame(b"\xff*00000000\n"))              # not ASCII

    def test_too_long_frame_cannot_be_made(self):
        with self.assertRaises(motor_bench.BenchError):
            motor_bench.make_frame("V1 " + "A" * 260)

    def test_line_reader_joins_parts_and_drops_long_lines(self):
        reader = motor_bench.LineReader()
        self.assertEqual(reader.feed(b"V1 HE"), [])
        self.assertEqual(reader.feed(b"LLO\nV1"), [b"V1 HELLO\n"])
        # A line longer than 256 bytes is thrown away up to its LF.
        self.assertEqual(reader.feed(b"X" * 300), [])
        self.assertEqual(reader.feed(b"\nV1 OK\n"), [b"V1 OK\n"])


class ToolBehaviour(unittest.TestCase):

    def test_open_session(self):
        board = FakeBoard()
        link = quiet_link(board)
        link.open_session()
        self.assertEqual(link.boot_id, BOOT)
        self.assertEqual(link.session, 5)
        self.assertEqual(board.names(), ["HELLO", "OPEN"])
        # OPEN carries the open ticket from OFFER.
        self.assertEqual(board.written[1][4], "7")

    def test_move_repeats_and_ends_with_stop(self):
        board = FakeBoard()
        link = quiet_link(board)
        code = motor_bench.run_move(link, 20, -20, 300)
        self.assertEqual(code, 0)
        names = board.names()
        self.assertEqual(names[:2], ["HELLO", "OPEN"])
        self.assertEqual(names[-1], "STOP")
        moves = [fields for fields in board.written if fields[1] == "MOVE"]
        # About 10 per second: 300 ms gives 3 or 4 MOVE frames.
        self.assertGreaterEqual(len(moves), 3)
        self.assertLessEqual(len(moves), 4)
        # Every MOVE has a new, higher number; STOP is higher still.
        numbers = [int(fields[4]) for fields in moves]
        self.assertEqual(numbers, sorted(set(numbers)))
        self.assertGreater(int(board.written[-1][4]), numbers[-1])
        self.assertEqual(moves[0][5:7], ["20", "-20"])

    def test_move_gives_up_after_missing_acks(self):
        board = FakeBoard()
        board.answer_moves = False
        link = quiet_link(board)
        code = motor_bench.run_move(link, 10, 10, 5000)
        self.assertNotEqual(code, 0)
        moves = [name for name in board.names() if name == "MOVE"]
        self.assertEqual(len(moves), motor_bench.MAX_MISSED_ACKS)
        self.assertEqual(board.names()[-1], "STOP")

    def test_status_never_sends(self):
        board = FakeBoard()
        board.to_tool = motor_bench.make_frame("V1 STATE 1 2 3")
        link = quiet_link(board)
        code = motor_bench.run_status(link, 50)
        self.assertEqual(board.written, [])
        # A STATE line with wrong fields is no telemetry set.
        self.assertEqual(code, 1)

    def test_bad_arguments_refused_before_port_opens(self):
        # The port name is not real: these must fail before any open.
        self.assertEqual(motor_bench.main(["--port", "NO_PORT", "self-test"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "101", "--right", "0", "--duration-ms", "100",
             "--above-g1-limits"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "10", "--right", "0", "--duration-ms", "0"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "10", "--right", "0",
             "--duration-ms", str(motor_bench.MAX_DURATION_MS + 1), "--above-g1-limits"]), 2)


def move_problem(left, right, duration_ms, *extra):
    """Check a move command as main() does, without opening a port."""
    args = motor_bench.build_parser().parse_args(
        ["--port", "NO_PORT", "move", f"--left={left}", f"--right={right}",
         f"--duration-ms={duration_ms}", *extra])
    return motor_bench.check_arguments(args)


class MoveStaysInsideG1Limits(unittest.TestCase):
    """The first motor runs: at most 20 % and 2000 ms (contracts/hardware.md, G1)."""

    def test_exact_limits_are_allowed(self):
        self.assertIsNone(move_problem(20, 0, 2000))
        self.assertIsNone(move_problem(0, -20, 2000))

    def test_one_percent_more_is_refused_on_each_wheel_and_direction(self):
        self.assertIn("20 percent", move_problem(21, 0, 1000))
        self.assertIn("20 percent", move_problem(-21, 0, 1000))
        self.assertIn("20 percent", move_problem(0, 21, 1000))
        self.assertIn("20 percent", move_problem(0, -21, 1000))

    def test_one_millisecond_more_is_refused(self):
        self.assertIn("2000 ms", move_problem(10, 0, 2001))

    def test_flag_allows_more_but_never_above_the_hard_limits(self):
        self.assertIsNone(move_problem(100, 0, 10000, "--above-g1-limits"))
        self.assertIn("--left", move_problem(101, 0, 1000, "--above-g1-limits"))
        self.assertIn("--duration-ms", move_problem(10, 0, 10001, "--above-g1-limits"))

    def test_main_stops_before_the_port_opens(self):
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "100", "--right", "0", "--duration-ms", "1000"]), 2)


class FakeClock:
    """Pretend time. sleep() moves it forward at once, so tests run fast."""

    def __init__(self):
        self.now = 100.0

    def clock(self):
        return self.now

    def sleep(self, seconds):
        self.now += seconds


class LeaseBoard(FakeBoard):
    """FakeBoard plus the 500 ms lease and a reset button, in pretend time.

    Broken boards for the tests:
      keeps_driving=True    never ends the lease;
      skip_number=N         gives no ACK for the N-th MOVE 0 0 (only that one);
      extra_ack=True        also sends an ACK for a number nobody sent.
    """

    def __init__(self, clock, keeps_driving=False, skip_number=0, extra_ack=False):
        super().__init__()
        self.clock = clock
        self.keeps_driving = keeps_driving
        self.skip_number = skip_number
        self.extra_ack = extra_ack
        self.zero_moves = 0
        self.boot = BOOT
        self.session = 0
        self.session_open = False
        self.driving = False
        self.last_move = 0.0

    def forget_session_only(self, _prompt=""):
        """A wrong reset: the session closes, but the boot ID stays the same."""
        self.session_open = False
        self.driving = False

    def press_reset(self, _prompt=""):
        self.boot = "FEDCBA9876543210FEDCBA9876543210"
        self.session_open = False
        self.driving = False

    def _lease_check(self):
        if self.keeps_driving or not self.driving:
            return
        if self.clock.now - self.last_move >= 0.5:
            self.driving = False
            self.session_open = False

    def _answer(self, fields):
        self._lease_check()
        name = fields[1]
        if name == "HELLO":
            self._reply(f"V1 OFFER {self.boot} {fields[2]} {self.next_ticket}")
        elif name == "OPEN" and fields[2] == self.boot:
            self.session += 1
            self.session_open = True
            self._reply(f"V1 OPENED {self.boot} {fields[3]} {self.session}")
        elif name in ("MOVE", "STOP"):
            if not self.session_open or fields[2] != self.boot:
                return
            if name == "STOP":
                state = "BRAKE"
                self.driving = False
            elif fields[5] == "0" and fields[6] == "0":
                state = "READY_DISABLED"
                self.driving = False
                self.zero_moves += 1
                if self.zero_moves == self.skip_number:
                    return
                if self.extra_ack:
                    self._reply(f"V1 ACK {self.boot} {self.session} 999999 READY_DISABLED")
            else:
                state = "DRIVE"
                self.driving = True
                self.last_move = self.clock.now
            self._reply(f"V1 ACK {self.boot} {self.session} {fields[4]} {state}")


def timed_link(port, fake_clock):
    return motor_bench.BenchLink(port, clock=fake_clock.clock, sleep=fake_clock.sleep,
                                 log=lambda text: None)


class LinkCheck(unittest.TestCase):

    def test_honest_board_passes(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock)
        link = timed_link(board, fake_clock)
        self.assertTrue(motor_bench.run_link_check(link, with_reset=False))
        self.assertEqual(board.names()[-1], "STOP")

    def test_reset_check_passes(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock)
        link = timed_link(board, fake_clock)
        self.assertTrue(motor_bench.run_link_check(link, with_reset=True, ask=board.press_reset))

    def test_board_that_keeps_driving_fails(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock, keeps_driving=True)
        link = timed_link(board, fake_clock)
        self.assertFalse(motor_bench.run_link_check(link, with_reset=False))
        self.assertEqual(board.names()[-1], "STOP")

    def test_board_without_reset_fails_reset_check(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock)
        link = timed_link(board, fake_clock)
        nothing_pressed = lambda prompt: None
        self.assertFalse(motor_bench.run_link_check(link, with_reset=True, ask=nothing_pressed))

    def test_same_boot_id_after_reset_fails(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock)
        link = timed_link(board, fake_clock)
        self.assertFalse(motor_bench.run_link_check(
            link, with_reset=True, ask=board.forget_session_only))

    def test_missing_acks_fail(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock, skip_number=5)
        link = timed_link(board, fake_clock)
        self.assertFalse(motor_bench.run_link_check(link, with_reset=False))

    def test_ack_for_unsent_number_fails(self):
        fake_clock = FakeClock()
        board = LeaseBoard(fake_clock, extra_ack=True)
        link = timed_link(board, fake_clock)
        self.assertFalse(motor_bench.run_link_check(link, with_reset=False))

    def test_needs_no_motor_power_flag(self):
        self.assertEqual(motor_bench.main(["--port", "NO_PORT", "link-check"]), 2)


# ---------------------------------------------------------------------------
# T039: passive status and telemetry display
# ---------------------------------------------------------------------------

def state_line(snap, state="READY_DISABLED", boot=BOOT, reason="NONE"):
    return f"V1 STATE {boot} {snap} 0 {state} {reason} 0 0 DISABLED DISABLED 0 4294967295"


def enc_line(snap, side, raw=0, delta=0, position=0, age=0, capture=1, continuity=1,
             reason="OK", boot=BOOT):
    return (f"V1 ENC {boot} {snap} {side} {raw} {delta} {position} {age} "
            f"{capture} {continuity} {reason}")


def good_set(snap, boot=BOOT):
    """The three lines of one complete, healthy snapshot."""
    return [state_line(snap, boot=boot), enc_line(snap, "L", boot=boot),
            enc_line(snap, "R", boot=boot)]


class TimedPort:
    """A port that hands out lines at given pretend times. Never answers.
    It also records anything written to it (status must write nothing)."""

    def __init__(self, fake_clock, timed_lines):
        self.clock = fake_clock
        self.timed_lines = list(timed_lines)   # list of (time in seconds from start, body)
        self.start = fake_clock.now
        self.written = []

    def write(self, data):
        self.written.append(data)

    def read(self, size):
        data = b""
        while self.timed_lines:
            at_s, body = self.timed_lines[0]
            if self.start + at_s > self.clock.now:
                break
            data += motor_bench.make_frame(body)
            self.timed_lines.pop(0)
        return data


def sets_every_100_ms(first_snap, count, start_s=0.05):
    """count complete sets, one every 100 ms."""
    timed = []
    for index in range(count):
        for body in good_set(first_snap + index):
            timed.append((start_s + 0.1 * index, body))
    return timed


def watch(timed_lines, duration_s):
    """Run status on the timed lines. Returns (exit code, printed lines, port)."""
    fake_clock = FakeClock()
    port = TimedPort(fake_clock, timed_lines)
    printed = []
    link = motor_bench.BenchLink(port, clock=fake_clock.clock, sleep=fake_clock.sleep,
                                 log=printed.append)
    code = motor_bench.run_status(link, int(duration_s * 1000))
    return code, printed, port


def lines_with(printed, text):
    return [line for line in printed if text in line]


class PassiveStatus(unittest.TestCase):

    def test_ten_sets_per_second_are_shown_and_nothing_is_sent(self):
        code, printed, port = watch(sets_every_100_ms(200, 10), 1.0)
        self.assertEqual(code, 0)
        self.assertEqual(port.written, [])
        self.assertEqual(len(lines_with(printed, "snap 2")), 10)
        self.assertEqual(lines_with(printed, "STATUS UNAVAILABLE"), [])

    def test_lines_of_different_snapshots_are_never_joined(self):
        monitor = motor_bench.TelemetryMonitor(0.0)
        fields = [motor_bench.parse_frame(motor_bench.make_frame(body)) for body in
                  [state_line(1), enc_line(1, "L"), enc_line(2, "R")]]
        results = [monitor.add(one, 0.01) for one in fields]
        self.assertEqual(results, [None, None, None])
        self.assertEqual(monitor.complete_sets, 0)
        self.assertEqual(monitor.incomplete_sets, 1)

    def test_same_snapshot_id_after_restart_is_not_joined(self):
        other_boot = "FEDCBA9876543210FEDCBA9876543210"
        monitor = motor_bench.TelemetryMonitor(0.0)
        bodies = [state_line(7), enc_line(7, "L"), enc_line(7, "R", boot=other_boot)]
        for body in bodies:
            self.assertIsNone(monitor.add(motor_bench.parse_frame(motor_bench.make_frame(body)), 0.0))
        self.assertEqual(monitor.complete_sets, 0)

    def test_set_with_a_missing_line_is_thrown_away(self):
        timed = sets_every_100_ms(10, 3)
        del timed[4]   # ENC L of the second set
        code, printed, _ = watch(timed, 0.3)
        self.assertEqual(len(lines_with(printed, "snap 1")), 2)
        self.assertEqual(lines_with(printed, "snap 11"), [])
        self.assertEqual(len(lines_with(printed, "thrown away (incomplete): 1")), 1)
        self.assertEqual(len(lines_with(printed, "Missing snapshot IDs: 1")), 1)

    def test_no_complete_set_for_200_ms_makes_status_unavailable(self):
        # Sets at 0.05 and 0.15 s, then a gap, then again 0.6 ... 0.9 s.
        timed = sets_every_100_ms(0, 2) + sets_every_100_ms(2, 4, start_s=0.6)
        code, printed, _ = watch(timed, 1.0)
        self.assertEqual(code, 1)
        # Only once for the one outage, and it ends with the next set.
        self.assertEqual(len(lines_with(printed, "STATUS UNAVAILABLE")), 1)
        self.assertEqual(len(lines_with(printed, "Status available again")), 1)

    def test_150_ms_without_set_is_still_available(self):
        timed = sets_every_100_ms(0, 1) + sets_every_100_ms(1, 5, start_s=0.2)
        code, printed, _ = watch(timed, 0.6)
        self.assertEqual(code, 0)
        self.assertEqual(lines_with(printed, "STATUS UNAVAILABLE"), [])

    def test_silence_from_the_start_is_unavailable(self):
        code, printed, _ = watch([], 0.5)
        self.assertEqual(code, 1)
        self.assertEqual(len(lines_with(printed, "STATUS UNAVAILABLE")), 1)

    def test_print_every_shows_fewer_sets(self):
        fake_clock = FakeClock()
        port = TimedPort(fake_clock, sets_every_100_ms(0, 10))
        printed = []
        link = motor_bench.BenchLink(port, clock=fake_clock.clock, sleep=fake_clock.sleep,
                                     log=printed.append)
        self.assertEqual(motor_bench.run_status(link, 1000, print_every=5), 0)
        self.assertEqual(len(lines_with(printed, "  snap ")), 2)

    def test_bad_print_every_refused(self):
        self.assertEqual(motor_bench.main(["--port", "NO_PORT", "status", "--print-every", "0"]), 2)


def parsed_encoder(**values):
    body = enc_line(1, **values)
    return motor_bench.parse_encoder_line(motor_bench.parse_frame(motor_bench.make_frame(body)))


class EncoderDisplay(unittest.TestCase):

    def test_good_right_wheel_shows_counts_and_measured_scale(self):
        text = motor_bench.describe_wheel(parsed_encoder(side="R", delta=-5, position=-2640))
        self.assertIn("OK", text)
        self.assertIn("delta -5", text)
        self.assertIn("position -2640 counts", text)
        self.assertIn("~-2.00 rev", text)

    def test_good_left_wheel_uses_its_own_scale(self):
        # 132200 counts are 100.00 turns with the left scale (1322).
        # With the right scale (1320) the text would be 100.15.
        text = motor_bench.describe_wheel(parsed_encoder(side="L", delta=5, position=132200))
        self.assertIn("position 132200 counts", text)
        self.assertIn("~100.00 rev", text)

    def test_invalid_capture_is_not_zero_movement(self):
        text = motor_bench.describe_wheel(parsed_encoder(
            side="L", age=4294967295, capture=0, continuity=0, reason="UNVERIFIED_HARDWARE"))
        self.assertIn("NO_SAMPLE (UNVERIFIED_HARDWARE)", text)
        self.assertIn("no sample yet", text)
        self.assertIn("movement unknown", text)
        self.assertNotIn("delta", text)

    def test_capture_invalid_with_age(self):
        text = motor_bench.describe_wheel(parsed_encoder(side="R", age=20, capture=0,
                                                         reason="CAPTURE_FAILURE"))
        self.assertIn("CAPTURE_INVALID", text)
        self.assertIn("movement unknown", text)

    def test_stale_sample_is_not_zero_movement(self):
        text = motor_bench.describe_wheel(parsed_encoder(side="R", age=101))
        self.assertIn("STALE", text)
        self.assertIn("age 101 ms", text)
        self.assertIn("movement unknown", text)

    def test_100_ms_old_sample_is_still_fresh(self):
        self.assertEqual(motor_bench.wheel_quality(parsed_encoder(side="R", age=100)), "OK")

    def test_broken_continuity_is_not_movement(self):
        # As on the board today: right capture works, rate bound not verified.
        text = motor_bench.describe_wheel(parsed_encoder(side="R", continuity=0,
                                                         reason="RATE_BOUND"))
        self.assertIn("CONTINUITY_INVALID (RATE_BOUND)", text)
        self.assertIn("movement unknown", text)

    def test_wrong_fields_are_refused(self):
        bad_bodies = [
            enc_line(1, "X"),                                  # no such wheel
            enc_line(1, "L", capture=2),                       # flag must be 0 or 1
            enc_line(1, "L").replace(" 0 0 0 ", " 0 x 0 ", 1),  # delta not a number
            state_line(1) + " 9",                              # one field too many
            state_line(1).replace(BOOT, "1234"),               # boot ID too short
        ]
        for body in bad_bodies:
            fields = motor_bench.parse_frame(motor_bench.make_frame(body))
            self.assertIsNone(motor_bench.parse_telemetry_line(fields), body)

    def test_state_text(self):
        state = motor_bench.parse_state_line(motor_bench.parse_frame(
            motor_bench.make_frame(state_line(3, state="BRAKE"))))
        text = motor_bench.describe_state(state)
        self.assertIn("session none", text)
        self.assertIn("BRAKE", text)
        self.assertIn("command age none", text)

    def test_snapshot_id_wrap_is_not_a_gap(self):
        monitor = motor_bench.TelemetryMonitor(0.0)
        for snap in (4294967295, 0):
            for body in good_set(snap):
                monitor.add(motor_bench.parse_frame(motor_bench.make_frame(body)), 0.0)
        self.assertEqual(monitor.complete_sets, 2)
        self.assertEqual(monitor.missing_ids, 0)


def raw_set(snap, left_raw, right_raw, left_capture=1):
    """One set with given raw values; continuity invalid as on the board today."""
    return [
        state_line(snap),
        enc_line(snap, "L", raw=left_raw, capture=left_capture, continuity=0, reason="RATE_BOUND"),
        enc_line(snap, "R", raw=right_raw, continuity=0, reason="RATE_BOUND"),
    ]


def monitor_after(sets):
    monitor = motor_bench.TelemetryMonitor(0.0)
    for one_set in sets:
        for body in one_set:
            monitor.add(motor_bench.parse_frame(motor_bench.make_frame(body)), 0.0)
    return monitor


class RawChangeForHandTurns(unittest.TestCase):
    """T040: turn a wheel by hand, read how far its raw counter moved."""

    def test_one_turn_forward_on_both_wheels(self):
        # Left counts up (32-bit), right counts down (16-bit) and wraps 0 -> 65535.
        sets = [raw_set(0, 1000, 500), raw_set(1, 1661, 65376), raw_set(2, 2322, 64716)]
        left, right = monitor_after(sets).raw_changes
        self.assertEqual(left.total, 1322)
        self.assertEqual(right.total, -1320)
        self.assertIn("+1322 counts (~+1.00 rev at ~1322 counts/rev)", left.text())
        self.assertIn("-1320 counts (~-1.00 rev at ~1320 counts/rev)", right.text())

    def test_left_32_bit_wrap(self):
        sets = [raw_set(0, 4294967290, 0), raw_set(1, 10, 0)]
        self.assertEqual(monitor_after(sets).raw_changes[0].total, 16)

    def test_set_without_valid_capture_marks_sum_interrupted(self):
        sets = [raw_set(0, 0, 0), raw_set(1, 0, 0, left_capture=0), raw_set(2, 50, 0)]
        left = monitor_after(sets).raw_changes[0]
        self.assertTrue(left.interrupted)
        self.assertIn("INTERRUPTED", left.text())

    def test_no_valid_capture_is_unknown_not_zero(self):
        sets = [raw_set(0, 0, 0, left_capture=0), raw_set(1, 0, 0, left_capture=0)]
        left = monitor_after(sets).raw_changes[0]
        self.assertIn("unknown", left.text())
        self.assertNotIn("0 counts", left.text())

    def test_summary_is_printed_by_status(self):
        timed = []
        for index, one_set in enumerate([raw_set(0, 0, 0), raw_set(1, 100, 65436)]):
            for body in one_set:
                timed.append((0.05 + 0.1 * index, body))
        _, printed, _ = watch(timed, 0.2)
        self.assertEqual(len(lines_with(printed, "left : +100 counts")), 1)
        self.assertEqual(len(lines_with(printed, "right: -100 counts")), 1)


SIM = os.environ.get("ROBOT_LINK_SIM", "")


class LoadBoard(LeaseBoard):
    """LeaseBoard that also sends telemetry every 100 ms of pretend time.

    Broken boards for the tests:
      silent_from_s, silent_to_s   no telemetry between these times;
      no_offers=True               HELLO of the second peer gets no answer;
      endless_offers=True          every HELLO gets an answer (no byte limit);
      lose_hello=N                 the N-th HELLO never arrives.
    """

    def __init__(self, clock, silent_from_s=0.0, silent_to_s=0.0,
                 no_offers=False, endless_offers=False, lose_hello=0, **broken):
        super().__init__(clock, **broken)
        self.start = clock.now
        self.next_set = clock.now
        self.snap = 0
        self.silent_from_s = silent_from_s
        self.silent_to_s = silent_to_s
        self.no_offers = no_offers
        self.endless_offers = endless_offers
        self.offers_this_second = {}
        self.lose_hello = lose_hello
        self.hello_count = 0

    def read(self, size):
        while self.clock.now >= self.next_set:
            seconds = self.next_set - self.start
            if not self.silent_from_s <= seconds < self.silent_to_s:
                self.snap += 1
                for body in good_set(self.snap):
                    self._reply(body)
            self.next_set += 0.1
        return super().read(size)

    def _answer(self, fields):
        if fields[1] == "HELLO":
            self.hello_count += 1
            if self.hello_count == self.lose_hello:
                return
            self.next_ticket += 1   # like the firmware: also without an OFFER
        if fields[1] == "HELLO" and self.session_open:
            second = int(self.clock.now - self.start)
            count = self.offers_this_second.get(second, 0)
            if self.no_offers or (count >= 8 and not self.endless_offers):
                return
            self.offers_this_second[second] = count + 1
        super()._answer(fields)


class LoadCheck(unittest.TestCase):

    def run_on(self, **broken):
        fake_clock = FakeClock()
        self.board = LoadBoard(fake_clock, **broken)
        return motor_bench.run_load_check(timed_link(self.board, fake_clock), steps=50)

    def last_command(self, board):
        """The last MOVE or STOP. A HELLO after it changes nothing on the wheels."""
        return [name for name in board.names() if name in ("MOVE", "STOP")][-1]

    def test_good_board_passes_and_ends_with_stop(self):
        self.assertTrue(self.run_on())
        self.assertEqual(self.last_command(self.board), "STOP")
        self.assertEqual(self.board.names().count("MOVE"), 45)
        self.assertEqual(self.board.names().count("STOP"), 6)

    def test_speed_stays_at_10_percent_and_both_wheels_turn_round(self):
        self.run_on()
        speeds = {(f[5], f[6]) for f in self.board.written if f[1] == "MOVE"}
        self.assertEqual(speeds, {("10", "-10"), ("-10", "10")})

    def test_telemetry_pause_of_more_than_200_ms_fails(self):
        self.assertFalse(self.run_on(silent_from_s=2.05, silent_to_s=2.35))
        self.assertEqual(self.last_command(self.board), "STOP")

    def test_missing_ack_fails(self):
        fake_clock = FakeClock()
        board = LoadBoard(fake_clock)
        normal_answer = board._answer

        def lose_one_ack(fields):
            if fields[1] == "MOVE" and fields[4] == "7":
                return
            normal_answer(fields)

        board._answer = lose_one_ack
        self.assertFalse(motor_bench.run_load_check(timed_link(board, fake_clock), steps=50))
        self.assertEqual(self.last_command(board), "STOP")

    def test_one_lost_hello_fails(self):
        self.assertFalse(self.run_on(lose_hello=100))

    def test_no_offer_or_too_many_offers_fail(self):
        self.assertFalse(self.run_on(no_offers=True))
        self.assertFalse(self.run_on(endless_offers=True))

    def test_needs_no_motor_power_flag(self):
        self.assertEqual(motor_bench.main(["--port", "COM_NOT_USED", "load-check"]), 2)


class MotorBoard(LoadBoard):
    """LoadBoard with a motor: a driven wheel changes its raw counter.

    Broken boards for the tests:
      rolls_on=True         the wheel keeps turning after STOP;
      noisy_other=True      the counter of the resting wheel moves too;
      off_reason=...        another reason for the end of DRIVE.
    """

    def __init__(self, clock, rolls_on=False, noisy_other=False, off_reason="TIMEOUT",
                 **broken):
        super().__init__(clock, **broken)
        self.rolls_on = rolls_on
        self.noisy_other = noisy_other
        self.off_reason = off_reason
        self.raw = {"L": 0, "R": 0}
        self.speed = {"L": 0, "R": 0}

    def _answer(self, fields):
        if fields[1] == "MOVE":
            self.speed = {"L": int(fields[5]), "R": int(fields[6])}
        super()._answer(fields)

    def read(self, size):
        self._lease_check()
        if self.clock.now >= self.next_set:
            self.next_set += 0.1
            self.snap += 1
            if self.driving or self.rolls_on:
                self.raw["L"] += self.speed["L"]
                self.raw["R"] = (self.raw["R"] - self.speed["R"]) % 65536
            if self.driving and self.noisy_other:
                self.raw["L"] += 3
            state = "LINK_DISABLED"   # what the firmware reports when the lease ended
            reason = self.off_reason
            if self.driving:
                state = "DRIVE"
                reason = "NONE"
            self._reply(state_line(self.snap, state=state, reason=reason))
            self._reply(enc_line(self.snap, "L", raw=self.raw["L"]))
            self._reply(enc_line(self.snap, "R", raw=self.raw["R"]))
        return FakeBoard.read(self, size)


class OneWheelRuns(unittest.TestCase):
    """T046: load-move and lease-move."""

    def load_move(self, **broken):
        fake_clock = FakeClock()
        self.board = MotorBoard(fake_clock, **broken)
        return motor_bench.run_load_move(timed_link(self.board, fake_clock), 0, 20, 1000)

    def lease_move(self, **broken):
        fake_clock = FakeClock()
        self.board = MotorBoard(fake_clock, **broken)
        return motor_bench.run_lease_move(timed_link(self.board, fake_clock), 0, 20)

    def test_good_load_move_passes_and_ends_with_stop(self):
        self.assertTrue(self.load_move())
        self.assertEqual(self.board.names().count("STOP"), 1)
        speeds = {(f[5], f[6]) for f in self.board.written if f[1] == "MOVE"}
        self.assertEqual(speeds, {("0", "20")})

    def test_wheel_that_rolls_on_after_stop_fails(self):
        self.assertFalse(self.load_move(rolls_on=True))

    def test_counts_on_the_resting_wheel_fail(self):
        self.assertFalse(self.load_move(noisy_other=True))

    def test_lost_hello_fails(self):
        self.assertFalse(self.load_move(lose_hello=20))

    def test_without_acks_it_gives_up_and_sends_stop(self):
        fake_clock = FakeClock()
        board = MotorBoard(fake_clock)
        normal_answer = board._answer

        def no_move_ack(fields):
            if fields[1] != "MOVE":
                normal_answer(fields)

        board._answer = no_move_ack
        self.assertFalse(motor_bench.run_load_move(timed_link(board, fake_clock), 0, 20, 2000))
        self.assertEqual(board.names().count("MOVE"), motor_bench.MAX_MISSED_ACKS)
        self.assertEqual(board.names().count("STOP"), 1)

    def test_board_that_ends_the_lease_passes_without_stop(self):
        self.assertTrue(self.lease_move())
        self.assertEqual(self.board.names().count("MOVE"), 1)
        self.assertEqual(self.board.names().count("STOP"), 0)

    def test_motor_off_for_another_reason_fails(self):
        self.assertFalse(self.lease_move(off_reason="LINK_LOSS"))

    def test_board_that_keeps_driving_fails_and_gets_stop(self):
        self.assertFalse(self.lease_move(keeps_driving=True))
        self.assertEqual(self.board.names().count("STOP"), 1)

    def test_limits_have_no_way_around(self):
        problem = motor_bench.check_one_wheel_run
        self.assertIsNone(problem(20, 0, 2000))
        self.assertIsNone(problem(0, -20, 1))
        self.assertIsNotNone(problem(21, 0, 1000))
        self.assertIsNotNone(problem(0, -21, 1000))
        self.assertIsNotNone(problem(10, 0, 2001))
        self.assertIsNotNone(problem(10, 10, 1000))
        self.assertIsNotNone(problem(0, 0, 1000))
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "load-move", "--left", "20", "--right", "20",
             "--duration-ms", "1000"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "lease-move", "--left", "0", "--right", "21"]), 2)


@unittest.skipUnless(SIM and os.path.isfile(SIM), "set ROBOT_LINK_SIM to the link_sim program")
class AgainstFirmwareCode(unittest.TestCase):

    def setUp(self):
        self.port = motor_bench.PipePort([SIM])
        self.link = quiet_link(self.port)

    def tearDown(self):
        self.port.close()

    def test_self_test_passes(self):
        self.assertTrue(motor_bench.run_self_test(self.link))

    def test_round_trip_and_burst(self):
        # The lease part cannot run here: simulator time moves only per line.
        results = []
        def check(name, passed):
            results.append((name, passed))
        self.link.open_session()
        motor_bench.check_round_trip(self.link, check)
        motor_bench.check_burst(self.link, check)
        self.assertEqual([passed for _, passed in results], [True, True, True], results)

    def test_load_check(self):
        self.link.telemetry_monitor = motor_bench.TelemetryMonitor(self.link.clock())
        self.link.count_offers = True
        self.link.open_session()
        ack_times_ms = motor_bench.run_load_steps(self.link, 20)
        self.assertNotIn(None, ack_times_ms)

        # Simulator time moves only 10 ms per line. These 110 broken lines
        # move it by more than 1 s, so the next OFFER is allowed again.
        for _ in range(110):
            self.link.send_raw(b"x\n")
        self.assertEqual(motor_bench.count_taken_hellos(self.link),
                         20 * motor_bench.LOAD_HELLO_PER_STEP)

    def test_real_telemetry_lines_make_complete_sets(self):
        # The simulator runs one 10 ms cycle per received line; telemetry
        # comes in the first cycle and then every 10th. The tool collects the
        # STATE/ENC lines that arrive while it waits for replies.
        sets = []
        monitor = motor_bench.TelemetryMonitor(0.0)
        original_add = monitor.add

        def keep(fields, now):
            telemetry_set = original_add(fields, now)
            if telemetry_set is not None:
                sets.append(telemetry_set)
            return telemetry_set

        monitor.add = keep
        self.link.telemetry_monitor = monitor
        self.link.open_session()
        for _ in range(12):
            self.assertEqual(self.link.move(30, -30), "DRIVE")

        self.assertGreaterEqual(len(sets), 2)
        self.assertEqual(monitor.bad_lines, 0)
        self.assertEqual(monitor.incomplete_sets, 0)
        last = sets[-1]
        self.assertEqual(last["state"]["state"], "DRIVE")
        self.assertEqual(last["state"]["session"], self.link.session)
        # The simulator's encoders never get a sample: never shown as 0 movement.
        for side in ("L", "R"):
            self.assertEqual(motor_bench.wheel_quality(last[side]), "NO_SAMPLE")
            self.assertIn("movement unknown", motor_bench.describe_wheel(last[side]))

    def test_end_of_lease_has_the_state_that_lease_move_expects(self):
        monitor = motor_bench.TelemetryMonitor(self.link.clock())
        self.link.telemetry_monitor = monitor
        self.link.open_session()
        self.assertEqual(self.link.move(0, 20), "DRIVE")

        # Simulator time moves only 10 ms per line. These 70 broken lines
        # move it by 700 ms, longer than the 500 ms lease and one telemetry set.
        for _ in range(70):
            self.link.send_raw(b"x\n")
        self.link.wait_for(lambda fields: False, 0.5)
        self.assertEqual(monitor.last_state, motor_bench.LEASE_END_STATE)
        self.assertEqual(monitor.last_reason, motor_bench.LEASE_END_REASON)

    def test_move_then_stop(self):
        self.link.open_session()
        self.assertEqual(self.link.move(30, -30), "DRIVE")
        self.assertEqual(self.link.move(0, 0), "READY_DISABLED")
        self.assertEqual(self.link.stop(), "BRAKE")


if __name__ == "__main__":
    unittest.main()
