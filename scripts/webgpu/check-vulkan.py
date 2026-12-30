"""Screen qnx_gpu_probe output against the QNX Vulkan 1.4 target.

This is a prerequisite check only. No adapter, surface or Skia draw is implied.
"""

import json
import re
import sys
from pathlib import Path


def check(log):
    results = []
    for block in re.split(r"(?m)^VK lib=", log)[1:]:
        block = block.split("\n##", 1)[0]
        name = block.partition("\n")[0]
        instance = re.search(r"VK vkCreateInstance result=(-?\d+)", block)
        count = re.search(r"VK physical_devices result=0 count=(\d+)", block)
        loader = re.search(r"VK instance_version=(\d+)\.(\d+)\.\d+", block)
        requested = re.search(r"(?m)^VK requested_api=(\d+)\.(\d+)\.\d+$", block)
        reason = None
        if not instance or instance[1] != "0":
            reason = "instance failed or missing"
        elif not count or int(count[1]) == 0:
            reason = "no enumerated physical device"
        elif not loader or tuple(map(int, loader.groups())) < (1, 4):
            reason = "instance API below 1.4 or unknown"
        elif not requested or tuple(map(int, requested.groups())) != (1, 4):
            reason = "no recorded Vulkan 1.4 request"
        elif not all(
            f"VK instance_ext {ext} " in block
            for ext in ("VK_KHR_surface", "VK_QNX_screen_surface")
        ):
            reason = "missing QNX surface extensions"

        candidates = []
        if reason is None:
            for index, kind, major, minor in re.findall(
                r"(?m)^VK dev\[(\d+)\] name=.* type=(\d+) api=(\d+)\.(\d+)\.\d+ ", block
            ):
                if int(kind) == 4:  # VK_PHYSICAL_DEVICE_TYPE_CPU
                    continue
                if int(index) >= int(count[1]) or (int(major), int(minor)) < (1, 4):
                    continue
                prefix = f"VK dev[{index}] "
                queues = re.findall(
                    re.escape(prefix) + r"queue\[\d+\] flags=0x([\da-fA-F]+) count=(\d+)", block
                )
                if prefix + "ext VK_KHR_swapchain " in block and any(
                    int(flags, 16) & 3 == 3 and int(size) > 0 for flags, size in queues
                ):
                    candidates.append(int(index))
            if not candidates:
                reason = "no 1.4+ device with swapchain and a graphics+compute queue"
        results.append(dict(library=name, candidates=candidates, blocker=reason))
    return results


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit("Usage: python3 scripts/webgpu/check-vulkan.py GPU-PROBE.txt")
    report = check(Path(sys.argv[1]).read_text())
    print(json.dumps(report, indent=2))
    sys.exit(0 if any(row["candidates"] for row in report) else 1)
