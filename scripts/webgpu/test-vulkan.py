"""Run with python3 scripts/webgpu/test-vulkan.py (any working directory)."""

import runpy
import unittest
from pathlib import Path

check = runpy.run_path(str(Path(__file__).with_name("check-vulkan.py")))["check"]
REPO_ROOT = Path(__file__).resolve().parents[2]
LOG = (REPO_ROOT / "docs/evidence/webgpu-qnx-2026-11-13/gpu-probe-pi400.txt").read_text()
# Synthetic positive control using the recorded probe's exact wire format.
CONTROL = LOG.replace("1.0.182", "1.4.182").replace(
    "VK instance_version=1.4.182", "VK instance_version=1.4.182\nVK requested_api=1.4.0"
)


class ProbeTests(unittest.TestCase):
    def test_recorded_pi(self):
        self.assertEqual([r["candidates"] for r in check(LOG)], [[], [], []])

    def test_control(self):
        self.assertEqual([r["candidates"] for r in check(CONTROL)], [[], [0], []])

    def test_each_version_is_checked_independently(self):
        for field in ("instance_version", "requested_api", "api"):
            for minor in range(4):
                source = CONTROL.replace(f" {field}=1.4.", f" {field}=1.{minor}.")
                with self.subTest(field=field, minor=minor):
                    self.assertFalse(any(r["candidates"] for r in check(source)))

    def test_missing_evidence(self):
        for source in ("", "VK lib=", CONTROL.replace("api=1.4.", "api=1.0."),
                       CONTROL.replace("type=1 api=", "type=4 api="),
                       CONTROL.replace("requested_api=", "missing="),
                       CONTROL.replace("VK_QNX_screen_surface", "none"),
                       CONTROL.replace("flags=0x7 ", "flags=0x1 "),
                       CONTROL.replace("dev[0] ext VK_KHR_swapchain", "dev[1] ext VK_KHR_swapchain")):
            with self.subTest(source=source[:20]):
                self.assertFalse(any(r["candidates"] for r in check(source)))


if __name__ == "__main__":
    unittest.main()
