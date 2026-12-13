"""Read Saleae Logic 2 .sal captures and measure T016 left/right timing.

Usage (from the Git root C:\\RaspberryPI\\Robot_v2):
    python Robot_v2/Tools/sal_t016.py "LogicAnaliz/Session 11 motors.sal"

What it prints:
- the sample rate stored in the capture,
- for each PWM (pulse-width modulation) line: when a new PWM pattern starts,
- the left/right difference for each paired PWM change,
- all EN (driver enable pin) edges for both wheels,
- start-up windows: all 8 lines read High while the MCU is in reset,
- safety checks outside those windows: forward and reverse of one wheel never
  high together, and the two EN pins of one wheel always switch together,
- the level of every line at the end of the capture.

Channel wiring used for the T016 G0 captures (given by the project owner):
    D0 = PE9  left  forward PWM (TIM1 CH1)
    D1 = PE11 left  reverse PWM (TIM1 CH2)
    D2 = PB0  right PWM (TIM3 CH3)
    D3 = PB1  right PWM (TIM3 CH4)
    D4 = PD2  left  EN
    D5 = PD3  left  EN
    D6 = PD0  right EN
    D7 = PD1  right EN

About the .sal file format (worked out from the files, not from a vendor document):
A .sal file is a zip archive. Each digital channel is in "digital-N.bin".
After a 51-byte header the file is a list of blocks. Each block is:
    start sample (8 bytes), end sample (8 bytes), first level (2 bytes),
    payload length (8 bytes), payload.
The payload is a list of run lengths. Each run is one stretch of constant level;
the level flips after every run. A run is stored as "value + 1" samples:
    first byte: bits 0..5 are data, bit 6 means "more bytes follow";
    next bytes: bits 0..6 are data, bit 7 means "more bytes follow".
The decoder checks that the runs of every block add up exactly to the block length.
If that check fails the format guess is wrong and the script stops.
"""

import json
import struct
import sys
import zipfile

NAMES = [
    "D0 PE9  L-fwd", "D1 PE11 L-rev", "D2 PB0  R-PWM", "D3 PB1  R-PWM",
    "D4 PD2  L-EN", "D5 PD3  L-EN", "D6 PD0  R-EN", "D7 PD1  R-EN",
]


def decode_runs(payload):
    """Turn the packed payload bytes into a list of run lengths in samples."""
    runs = []
    i = 0
    while i < len(payload):
        byte = payload[i]
        i += 1
        value = byte & 0x3F
        if byte & 0x40:
            while True:
                byte = payload[i]
                i += 1
                value = (value << 7) | (byte & 0x7F)
                if not byte & 0x80:
                    break
        runs.append(value + 1)
    return runs


def read_channel(archive, channel):
    """Return (edges, capture_end). Each edge is (sample, new_level)."""
    data = archive.read(f"digital-{channel}.bin")
    offset = 51
    edges = []
    level = None
    capture_end = 0
    while offset + 26 <= len(data):
        start, end = struct.unpack_from("<QQ", data, offset)
        first_level = struct.unpack_from("<H", data, offset + 16)[0]
        size = struct.unpack_from("<Q", data, offset + 18)[0]
        runs = decode_runs(data[offset + 26: offset + 26 + size])
        offset += 26 + size
        if sum(runs) != end - start:
            sys.exit(f"Decoder check failed on channel {channel}: runs do not fill the block.")
        sample = start
        new_level = first_level
        for run in runs:
            if level is not None and new_level != level:
                edges.append((sample, new_level))
            level = new_level
            sample += run
            new_level ^= 1
        capture_end = end
    return edges, capture_end


def pulses(edges):
    """List of (rise_sample, fall_sample) for every complete high pulse."""
    out = []
    rise = None
    for sample, level in edges:
        if level == 1:
            rise = sample
        elif rise is not None:
            out.append((rise, sample))
            rise = None
    return out


def pattern_starts(edges, rate):
    """Rising edges that begin a new PWM pattern.

    A new pattern starts after a pause longer than 1.5 PWM periods,
    or when the pulse width changes by more than 1 microsecond.
    """
    period = rate // 10_000  # samples in one 100 us PWM period (10 kHz)
    one_us = rate // 1_000_000
    out = []
    previous = None
    for rise, fall in pulses(edges):
        width = fall - rise
        if (previous is None or rise - previous[0] > period * 3 // 2
                or abs(width - (previous[1] - previous[0])) > one_us):
            out.append((rise, width))
        previous = (rise, fall)
    return out


def high_overlap(edges_a, edges_b, skip=()):
    """Total samples where both lines are high at the same time.

    Time inside the ranges in skip (start-up windows) is not counted.
    """
    events = sorted([(s, 0, l) for s, l in edges_a] + [(s, 1, l) for s, l in edges_b])
    state = [1 - edges_a[0][1] if edges_a else 0, 1 - edges_b[0][1] if edges_b else 0]
    total = 0
    last = 0
    for sample, which, level in events:
        if state[0] and state[1]:
            total += sample - last - sum(max(0, min(b, sample) - max(a, last)) for a, b in skip)
        state[which] = level
        last = sample
    return total


def all_high_windows(edges, capture_end, min_samples):
    """Start-up windows: from all 8 lines High at once until all 8 are Low again.

    This happens when the MCU (microcontroller) is in reset or has not yet set up
    its pins: the pins float, and the analyzer reads a floating input as High.
    The window lasts until the firmware has set every pin Low. The firmware never
    drives all 8 lines High together for long, so such a window is reported on
    its own and left out of the drive-overlap check below.
    All 8 lines must stay High together for at least min_samples. A short moment
    (one PWM pulse while EN and the PE7 marker are High) is not a reset.
    The analyzer cannot tell a floating pin from a driven one.
    """
    events = sorted((s, c, l) for c in range(8) for s, l in edges[c])
    state = [0] * 8
    for c in range(8):  # Level before the first edge is the opposite of that edge.
        if edges[c]:
            state[c] = 1 - edges[c][0][1]
    windows = []
    start = None
    # The 8 lines do not rise in exactly the same sample, so a window starts at the
    # first line that rises after a moment when all lines were Low.
    first_rise = 0
    all_since = 0 if all(state) else None
    candidate = 0
    for sample, c, level in events:
        if not any(state) and level == 1:
            first_rise = sample
        was_all = all(state)
        state[c] = level
        now_all = all(state)
        if now_all and not was_all:
            all_since = sample
            # Lines that float at reset rise within a few microseconds of each other.
            # A line that was already High long before (for example the PE7 marker or
            # an EN pin) does not mark the start of the reset.
            candidate = first_rise if sample - first_rise <= min_samples // 10 else sample
        if was_all and not now_all and start is None and sample - all_since >= min_samples:
            start = candidate
        if start is not None and not any(state):
            windows.append((start, sample))
            start = None
    if start is None and all(state) and capture_end - all_since >= min_samples:
        start = candidate
    if start is not None:
        windows.append((start, capture_end))
    return windows


def without_windows(edges, windows, margin):
    """Drop edges that lie inside a start-up window or within margin samples of it."""
    return [(s, l) for s, l in edges
            if not any(a - margin <= s <= b + margin for a, b in windows)]


def main(path):
    archive = zipfile.ZipFile(path)
    meta = json.loads(archive.read("meta.json"))
    rate = meta["data"]["legacySettings"]["sampleRate"]["digital"]
    to_s = lambda samples: samples / rate
    to_us = lambda samples: samples * 1e6 / rate

    channels = [read_channel(archive, c) for c in range(8)]
    edges = [c[0] for c in channels]
    print(f"File: {path}")
    print(f"Sample rate: {rate} Hz (one sample = {1e6 / rate:.2f} us)")

    # Pulses that begin inside a start-up window are reset effects, not PWM steps.
    windows = all_high_windows(edges, channels[0][1], rate // 5000)  # 200 us
    print("\nNew PWM pattern starts outside start-up windows (time s, pulse width us):")
    starts = []
    for c in range(4):
        s = [(a, w) for a, w in pattern_starts(edges[c], rate)
             if not any(x <= a <= y for x, y in windows)]
        starts.append(s)
        print(f"  {NAMES[c]}: " + ", ".join(f"{to_s(a):.6f}s/{to_us(w):.1f}us" for a, w in s))

    print("\nPaired PWM changes (left line vs right line, same pulse width, within 1 ms):")
    for left, right in ((0, 2), (1, 3)):
        for l_start, l_width in starts[left]:
            match = [r for r, w in starts[right]
                     if abs(r - l_start) <= rate // 1000 and abs(w - l_width) <= rate // 1_000_000]
            if match:
                diff = to_us(match[0] - l_start)
                print(f"  {NAMES[left]} {to_s(l_start):.6f}s -> {NAMES[right]} {to_s(match[0]):.6f}s"
                      f"  difference {diff:+.1f} us")
            else:
                print(f"  {NAMES[left]} {to_s(l_start):.6f}s -> no paired right change (one-wheel step)")

    print("\nEN edges (time s, new level):")
    for c in (4, 6):
        print(f"  {NAMES[c]}: " + ", ".join(f"{to_s(s):.6f}/{l}" for s, l in edges[c]))

    print("\nStart-up windows: all 8 lines High, until all are Low again (see all_high_windows):")
    for a, b in windows:
        print(f"  {to_s(a):.6f}s to {to_s(b):.6f}s, length {to_us(b - a):.1f} us")
    if not windows:
        print("  none")

    # Edges inside a start-up window belong to the reset itself.
    clean = [without_windows(e, windows, 0) for e in edges]
    print("\nSafety checks (outside the start-up windows):")
    print(f"  left  forward and reverse high together: {to_us(high_overlap(edges[0], edges[1], windows)):.1f} us")
    print(f"  right PWM lines high together:          {to_us(high_overlap(edges[2], edges[3], windows)):.1f} us")
    print(f"  left  EN pins PD2/PD3 switch together:  {clean[4] == clean[5]}")
    print(f"  right EN pins PD0/PD1 switch together:  {clean[6] == clean[7]}")

    print("\nEnd of capture:")
    for c in range(8):
        last = edges[c][-1] if edges[c] else (0, 0)
        print(f"  {NAMES[c]}: level {last[1]} from {to_s(last[0]):.6f}s until capture end"
              f" {to_s(channels[c][1]):.3f}s")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
