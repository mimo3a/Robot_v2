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
        frames = motor_bench.run_status(link, 50)
        self.assertEqual(board.written, [])
        self.assertEqual(frames, 1)

    def test_bad_arguments_refused_before_port_opens(self):
        # The port name is not real: these must fail before any open.
        self.assertEqual(motor_bench.main(["--port", "NO_PORT", "self-test"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "101", "--right", "0", "--duration-ms", "100"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "10", "--right", "0", "--duration-ms", "0"]), 2)
        self.assertEqual(motor_bench.main(
            ["--port", "NO_PORT", "move", "--left", "10", "--right", "0",
             "--duration-ms", str(motor_bench.MAX_DURATION_MS + 1)]), 2)


SIM = os.environ.get("ROBOT_LINK_SIM", "")


@unittest.skipUnless(SIM and os.path.isfile(SIM), "set ROBOT_LINK_SIM to the link_sim program")
class AgainstFirmwareCode(unittest.TestCase):

    def setUp(self):
        self.port = motor_bench.PipePort([SIM])
        self.link = quiet_link(self.port)

    def tearDown(self):
        self.port.close()

    def test_self_test_passes(self):
        self.assertTrue(motor_bench.run_self_test(self.link))

    def test_move_then_stop(self):
        self.link.open_session()
        self.assertEqual(self.link.move(30, -30), "DRIVE")
        self.assertEqual(self.link.move(0, 0), "READY_DISABLED")
        self.assertEqual(self.link.stop(), "BRAKE")


if __name__ == "__main__":
    unittest.main()
