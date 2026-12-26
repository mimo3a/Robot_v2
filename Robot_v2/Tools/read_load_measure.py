"""Read the results of the Measure image from the board, without a debug session (T046).

Usage (from the folder Robot_v2, ST-LINK connected):
    python Tools/read_load_measure.py --motor-power-off

The motor supply must be switched OFF first. The flag confirms this.

What it does:
  1. It finds the place of the variable loadMeasure in build/Measure/Robot_v2.elf.
  2. It reads the flash of the board and compares it with build/Measure.
     With another image on the board the numbers would be nonsense, so it stops.
  3. It reads loadMeasure and prints it.

The connection mode is HOTPLUG: the program on the board is not stopped, not
restarted and not changed. The script never writes to the board.
End a VS Code debug session first: only one program can use the ST-LINK.
"""

import argparse
import glob
import os
import struct
import subprocess
import sys
import tempfile

FLASH_START = 0x08000000
RECORD_SIZE = 632             # checked by _Static_assert in robot_load_measure_stm32.c
MEMORY_OFFSET = 72
BAD_LINES_OFFSET = 212
MAX_TASKS = 8
BAD_LINES_KEPT = 4
BAD_LINE_CHARS = 80

VERDICTS = {0: "RUNNING (less than 10 s measured)", 1: "PASS", 2: "FAIL"}
PROBLEMS = {
    1: "WORK_TOO_LONG", 2: "SAMPLE_GAP", 4: "TELEMETRY_GAP", 8: "UART_LOSS",
    16: "FRAMES_LOST", 32: "STACK_LOW", 64: "HEAP_LOW", 128: "TASK_UNKNOWN",
}
# The uint32 fields after verdict and problems, in the order of robot_load_measure.h.
NUMBER_NAMES = [
    "cycles", "period_min_us", "period_max_us", "work_max_us", "work_over_limit_count",
    "sample_gap_max_ms", "telemetry_sets", "telemetry_gap_max_ms", "telemetry_waits",
    "rx_overflows", "uart_errors", "rx_bytes", "rx_lines", "bad_lines",
    "frames_refused", "replies_dropped", "extra_replies_dropped",
]


def describe_record(data):
    """The raw bytes of loadMeasure -> list of text lines."""
    if len(data) != RECORD_SIZE:
        raise ValueError(f"expected {RECORD_SIZE} bytes, got {len(data)}")

    verdict = data[0]
    problems = data[1]
    lines = [f"verdict: {VERDICTS.get(verdict, 'unknown ' + str(verdict))}"]
    names = [name for bit, name in PROBLEMS.items() if problems & bit]
    lines.append("problems: " + (", ".join(names) if names else "none"))

    numbers = struct.unpack_from(f"<{len(NUMBER_NAMES)}I", data, 4)
    for name, value in zip(NUMBER_NAMES, numbers):
        lines.append(f"{name}: {value}")

    task_count, heap_free, heap_min_free = struct.unpack_from(
        "<3I", data, MEMORY_OFFSET + MAX_TASKS * 16)
    for i in range(min(task_count, MAX_TASKS)):
        _name, stack, free, percent = struct.unpack_from("<4I", data, MEMORY_OFFSET + i * 16)
        lines.append(f"task {i + 1}: smallest free stack {free} of {stack} bytes ({percent} %)")
    lines.append(f"heap: free {heap_free}, smallest free {heap_min_free} bytes")

    bad_lines = numbers[NUMBER_NAMES.index("bad_lines")]
    for i in range(min(bad_lines, BAD_LINES_KEPT)):
        start = BAD_LINES_OFFSET + i * BAD_LINE_CHARS
        text = data[start:start + BAD_LINE_CHARS].split(b"\0")[0]
        lines.append(f"broken line: {text!r}")
    return lines


def find_flash_parts(objdump_text):
    """The parts of the program that are written to the flash: list of (address, size).

    The text comes from "objdump -h". Each part has two lines: first number, name,
    size, run address, flash address and more; then its flags. Only a part with the
    flag LOAD is written to the board.
    """
    parts = []
    lines = objdump_text.splitlines()
    for line, flags in zip(lines, lines[1:]):
        fields = line.split()
        if len(fields) < 5 or not fields[0].isdigit() or "LOAD" not in flags.split(", "):
            continue
        size = int(fields[2], 16)
        if size > 0:
            parts.append((int(fields[4], 16), size))
    return parts


def same_image(board, image, parts):
    """True when the board holds this image.

    Only the real parts are compared. A few unused bytes lie between them. Nobody
    writes those to the board, so their value there means nothing.
    """
    if len(board) != len(image) or not parts:
        return False
    for address, size in parts:
        start = address - FLASH_START
        if start < 0 or start + size > len(image):
            return False
        if board[start:start + size] != image[start:start + size]:
            return False
    return True


def newest_tool(pattern):
    """The newest installed ST tool that matches the pattern."""
    bundles = os.path.join(os.environ.get("LOCALAPPDATA", ""), "stm32cube", "bundles")
    found = glob.glob(os.path.join(bundles, pattern))
    if not found:
        sys.exit(f"Not found: {pattern}. Install the STM32Cube extension for VS Code.")
    return max(found, key=os.path.getmtime)


def find_record_address(elf):
    nm = newest_tool("gnu-tools-for-stm32/*/bin/arm-none-eabi-nm.exe")
    result = subprocess.run([nm, "-S", elf], capture_output=True, text=True, check=True)
    for line in result.stdout.splitlines():
        parts = line.split()
        if len(parts) == 4 and parts[3] == "loadMeasure":
            if int(parts[1], 16) != RECORD_SIZE:
                sys.exit("loadMeasure has another size than this script expects.")
            return int(parts[0], 16)
    sys.exit("loadMeasure is not in " + elf)


def read_flash_parts(elf):
    objdump = newest_tool("gnu-tools-for-stm32/*/bin/arm-none-eabi-objdump.exe")
    result = subprocess.run([objdump, "-h", elf], capture_output=True, text=True, check=True)
    return find_flash_parts(result.stdout)


def read_board(address, size):
    """Read bytes from the running board. Does not stop or restart it."""
    programmer = newest_tool("programmer/*/bin/STM32_Programmer_CLI.exe")
    with tempfile.TemporaryDirectory() as folder:
        path = os.path.join(folder, "read.bin")
        result = subprocess.run(
            [programmer, "-c", "port=SWD", "mode=HOTPLUG",
             "-u", hex(address), str(size), path],
            capture_output=True, text=True, errors="replace")
        if result.returncode != 0 or not os.path.isfile(path):
            print(result.stdout)
            sys.exit("Could not read the board. Is the ST-LINK connected, and is the "
                     "VS Code debug session ended?")
        with open(path, "rb") as file:
            return file.read()[:size]


def main():
    parser = argparse.ArgumentParser(description="Read loadMeasure from the board.")
    parser.add_argument("--motor-power-off", action="store_true",
                        help="confirm that the motor supply is switched off")
    args = parser.parse_args()
    if not args.motor_power_off:
        sys.exit("Switch the motor supply off first, then add --motor-power-off.")

    build = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "Measure")
    elf = os.path.join(build, "Robot_v2.elf")
    image_file = os.path.join(build, "Robot_v2.bin")
    if not os.path.isfile(elf) or not os.path.isfile(image_file):
        sys.exit("The Measure image is not built. Run ./build.ps1 -Preset Measure")
    address = find_record_address(elf)
    with open(image_file, "rb") as file:
        image = file.read()

    if not same_image(read_board(FLASH_START, len(image)), image, read_flash_parts(elf)):
        sys.exit("The board does not run the image from build/Measure. Flash it first.")
    for line in describe_record(read_board(address, RECORD_SIZE)):
        print(line)


if __name__ == "__main__":
    main()
