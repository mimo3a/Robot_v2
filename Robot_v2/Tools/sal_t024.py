"""Measure T024 fault-injection captures: PE7 marker rise -> all EN (driver enable) Low.

Usage (from the Git root C:\\RaspberryPI\\Robot_v2):
    python Robot_v2/Tools/sal_t024.py "LogicAnaliz/Session 32 fi-freeze.sal"

Channel wiring for the fault-injection image (Tests/target/FAULT_INJECTION.md):
    D0 = PE9 left forward PWM, D1 = PE7 marker, D2 = PB0 and D3 = PB1 right PWM,
    D4 = PD2, D5 = PD3 left EN, D6 = PD0, D7 = PD1 right EN.

What it prints:
- t_marker: first rising edge of PE7. The firmware raises it right after the last
  watchdog refresh (hang scenarios) or right before the fatal call (detected fault).
- EN level at t_marker (were the drivers enabled when the fault started?).
- t_reset: start of the first start-up window after t_marker. During an MCU reset the
  pins float and this analyzer reads them as High, so a reset shows as all 8 lines High.
- first all-EN-Low: the first moment after t_marker when all four EN are Low.
  For a detected fault this is the direct disable by the firmware.
- t_en_low: the moment after which all four EN lines stay Low to the end of the capture.
  For a reset this is when the new firmware drives EN Low again, which is LATER than
  the real disable: the driver modules have 26 kOhm pull-downs on EN, so they see Low
  as soon as the MCU pins float. Using t_en_low therefore gives an upper bound.
- the result against the limits: 200 ms (FR-015, hang) and 100 ms (FR-008, detected fault).

The .sal decoder is shared with sal_t016.py.
"""

import json
import sys
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from sal_t016 import all_high_windows, read_channel  # noqa: E402

EN = (4, 5, 6, 7)


def level_at(edges, sample):
    """Level of one line at a given sample (level before the first edge is the opposite)."""
    level = 1 - edges[0][1] if edges else 0
    for s, l in edges:
        if s > sample:
            break
        level = l
    return level


def main(path):
    archive = zipfile.ZipFile(path)
    meta = json.loads(archive.read("meta.json"))
    rate = meta["data"]["legacySettings"]["sampleRate"]["digital"]
    channels = [read_channel(archive, c) for c in range(8)]
    edges = [c[0] for c in channels]
    end = channels[0][1]
    to_ms = lambda samples: samples * 1e3 / rate

    print(f"File: {path}")
    print(f"Sample rate: {rate} Hz")
    windows = all_high_windows(edges, end, rate // 5000)  # at least 200 us
    # A rise of PE7 inside a start-up window is the floating pin, not the marker.
    rises = [s for s, l in edges[1] if l == 1 and not any(a <= s <= b for a, b in windows)]
    if not rises:
        print("No PE7 marker rise outside start-up windows: the scenario did not trigger.")
        return
    t_marker = rises[0]
    en_at_marker = [level_at(edges[c], t_marker) for c in EN]
    print(f"t_marker  = {t_marker / rate:.6f} s (PE7 rises)")
    print(f"EN at marker (PD2 PD3 PD0 PD1) = {en_at_marker}")

    later = [w for w in windows if w[0] >= t_marker]
    if later:
        t_reset = later[0][0]
        print(f"t_reset   = {t_reset / rate:.6f} s (all lines High: MCU reset), "
              f"{to_ms(t_reset - t_marker):.3f} ms after marker")
    else:
        print("No reset (start-up window) after the marker.")

    # First moment after the marker when all four EN are Low (the direct disable,
    # used for the detected fault). Before a reset the lines are still driven.
    en_falls = sorted(s for c in EN for s, l in edges[c] if l == 0 and s >= t_marker)
    first_low = next((s for s in en_falls if all(level_at(edges[c], s) == 0 for c in EN)), None)
    if first_low is not None:
        print(f"first all-EN-Low after marker = {first_low / rate:.6f} s, "
              f"{(first_low - t_marker) * 1e6 / rate:.1f} us after marker")

    last_en_edge = max((s for c in EN for s, l in edges[c] if s >= t_marker), default=None)
    if last_en_edge is None:
        print("EN did not change after the marker.")
        return
    if any(level_at(edges[c], end) != 0 for c in EN):
        print("Not all EN are Low at the end of the capture: FAIL.")
        return
    latency = to_ms(last_en_edge - t_marker)
    print(f"t_en_low  = {last_en_edge / rate:.6f} s (all EN Low until capture end "
          f"{end / rate:.3f} s), {latency:.3f} ms after marker")
    print(f"Against 200 ms (FR-015): {'PASS' if latency <= 200 else 'FAIL'}; "
          f"against 100 ms (FR-008): {'PASS' if latency <= 100 else 'FAIL'}")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
