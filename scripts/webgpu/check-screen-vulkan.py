"""Verify QNX Screen captures and host queue intervals for the Vulkan 1.4 probe."""

import argparse
import math
import re
import runpy
from pathlib import Path

read_bmp = runpy.run_path(str(Path(__file__).with_name("check-screenshot.py")))["read_bmp"]


def tile(capture, region=None):
    width, height, pixel = capture
    x, y, w, h = region or (0, 0, width, height)
    if min(x, y) < 0 or w <= 48 or h < 48 or x + w > width or y + h > height:
        raise ValueError("invalid or too small Screen window")
    top = (h - 48) // 2
    left = None
    for row in range(h):
        for col in range(w):
            r, g, b = pixel(x + col, y + row)
            # Accept linear UNORM and sRGB encodings, with small capture variation.
            mint = r < 120 and g > 210 and b > 180
            navy = r < 55 and g < 70 and b < 110 and b > r + 10
            if mint and left is None:
                if row != top:
                    raise ValueError("missing first tile row")
                left = col
            expected = (left is not None and left <= col < left + 48
                        and top <= row < top + 48)
            if not (mint if expected else navy):
                raise ValueError(f"unexpected pixel at {col},{row}: {r},{g},{b}")
    if left is None or left + 48 > w:
        raise ValueError("missing or clipped tile")
    return left


def verify(log, first, second, region=None, budget=16.67):
    if not math.isfinite(budget) or budget <= 0:
        raise ValueError("invalid queue interval budget")
    if first[:2] != second[:2]:
        raise ValueError("capture dimensions changed")
    positions = tile(first, region), tile(second, region)
    if positions[0] == positions[1]:
        raise ValueError("no motion between captures")
    matches = re.findall(
        r"^queue_present_return_ms samples=300 p50=([\d.]+) p95=([\d.]+) "
        r"max=([\d.]+) over_16_67ms=(\d+) retries=(\d+)$", log, re.MULTILINE
    )
    if len(matches) != 1:
        raise ValueError("expected one 300-sample probe result")
    median, p95, peak, count, retries = map(float, matches[0])
    if not (0 < median <= p95 <= peak and math.isfinite(peak) and count <= 300 and retries <= 8):
        raise ValueError("invalid interval summary")
    if p95 > budget:
        raise ValueError(f"queue p95 {p95} ms exceeds {budget} ms")
    return positions, p95


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("first")
    parser.add_argument("second")
    parser.add_argument("--window", type=int, nargs=4, metavar=("X", "Y", "W", "H"))
    parser.add_argument("--budget-ms", type=float, default=16.67)
    args = parser.parse_args()
    try:
        xs, ms = verify(args.log.read_text(), read_bmp(args.first), read_bmp(args.second),
                        args.window, args.budget_ms)
        print(f"tile positions {xs}, queue p95 {ms} ms")
    except (ValueError, OSError, IndexError) as exc:
        parser.error(str(exc))
