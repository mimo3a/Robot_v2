"""Tests for read_load_measure.py: only the reading of the bytes, no board.

Run: python -I Robot_v2/Tools/test_read_load_measure.py
"""

import os
import struct
import sys
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import read_load_measure  # noqa: E402  (import after the path change above)


def record(verdict=1, problems=0, bad_lines=0):
    data = bytearray(read_load_measure.RECORD_SIZE)
    data[0] = verdict
    data[1] = problems
    numbers = list(range(100, 117))       # 17 different values, so a mix-up is seen
    numbers[13] = bad_lines
    struct.pack_into("<17I", data, 4, *numbers)
    struct.pack_into("<4I", data, 72, 0x20000000, 2048, 1208, 58)
    struct.pack_into("<3I", data, 72 + 128, 1, 13000, 12568)
    data[212:217] = b"V1 X\0"
    return bytes(data)


class DescribeRecord(unittest.TestCase):

    def test_good_record(self):
        lines = read_load_measure.describe_record(record())
        self.assertEqual(lines[:2], ["verdict: PASS", "problems: none"])
        self.assertIn("cycles: 100", lines)
        self.assertIn("work_max_us: 103", lines)
        self.assertIn("sample_gap_max_ms: 105", lines)
        self.assertIn("extra_replies_dropped: 116", lines)
        self.assertIn("task 1: smallest free stack 1208 of 2048 bytes (58 %)", lines)
        self.assertIn("heap: free 13000, smallest free 12568 bytes", lines)

    def test_problems_and_broken_line(self):
        lines = read_load_measure.describe_record(record(verdict=2, problems=9, bad_lines=1))
        self.assertEqual(lines[:2], ["verdict: FAIL", "problems: WORK_TOO_LONG, UART_LOSS"])
        self.assertEqual(lines[-1], "broken line: b'V1 X'")

    def test_wrong_size_is_refused(self):
        with self.assertRaises(ValueError):
            read_load_measure.describe_record(b"\0" * 10)


OBJDUMP_TEXT = """
Idx Name          Size      VMA       LMA       File off  Algn
  0 .isr_vector   00000002  08000000  08000000  00001000  2**0
                  CONTENTS, ALLOC, LOAD, READONLY, DATA
  1 .data         00000001  20000000  08000003  00002000  2**2
                  CONTENTS, ALLOC, LOAD, DATA
  2 .tdata        00000000  20000010  20000010  00002010  2**2
                  CONTENTS, ALLOC, LOAD, DATA, THREAD_LOCAL
  3 .bss          00000040  20000010  20000010  00002010  2**2
                  ALLOC
"""


class SameImage(unittest.TestCase):
    """The third byte of this small image is unused."""

    IMAGE = b"\x11\x22\x00\x33"

    def same(self, board):
        parts = read_load_measure.find_flash_parts(OBJDUMP_TEXT)
        return read_load_measure.same_image(board, self.IMAGE, parts)

    def test_only_parts_that_are_written_are_found(self):
        self.assertEqual(read_load_measure.find_flash_parts(OBJDUMP_TEXT),
                         [(0x08000000, 2), (0x08000003, 1)])

    def test_unused_byte_may_have_any_value(self):
        self.assertTrue(self.same(b"\x11\x22\xff\x33"))
        self.assertTrue(self.same(b"\x11\x22\x00\x33"))

    def test_other_program_is_refused(self):
        self.assertFalse(self.same(b"\x11\x23\xff\x33"))
        self.assertFalse(self.same(b"\x11\x22\xff\x34"))
        self.assertFalse(self.same(b"\x11\x22\xff"))

    def test_no_parts_is_refused(self):
        self.assertFalse(read_load_measure.same_image(self.IMAGE, self.IMAGE, []))


if __name__ == "__main__":
    unittest.main()
