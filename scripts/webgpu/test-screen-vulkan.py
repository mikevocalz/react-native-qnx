"""Synthetic unit cases only. Device qualification requires real Screen captures."""
import runpy
import unittest
from pathlib import Path

verify = runpy.run_path(str(Path(__file__).with_name("check-screen-vulkan.py")))["verify"]
LOG = ("queue_present_return_ms samples=300 p50=16.010 p95=16.660 max=25.000 "
       "over_16_67ms=2 retries=0")


def capture(*positions):
    def pixel(x, y):
        if 8 <= y < 56 and any(left <= x < left + 48 for left in positions):
            return 31, 235, 204
        return 4, 8, 26
    return 128, 64, pixel


class ScreenChecks(unittest.TestCase):
    def test_motion(self):
        self.assertEqual(verify(LOG, capture(0), capture(80)), ((0, 80), 16.66))

    def test_reject_bad_frames(self):
        for frame in [capture(), capture(0), capture(1, 72), capture(81)]:
            with self.assertRaises(ValueError):
                verify(LOG, capture(0), frame)

    def test_reject_bad_metrics(self):
        for log in ["", LOG + "\n" + LOG, LOG.replace("300", "30"), LOG.replace("16.660", "20.000")]:
            with self.assertRaises(ValueError):
                verify(log, capture(0), capture(80))


if __name__ == "__main__":
    unittest.main()
