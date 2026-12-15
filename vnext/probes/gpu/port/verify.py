"""Verify the isolated QNX patch against google/dawn 04c40a4f71298d4adce7c9a7f604847a77dea4ba.

This checks three file hashes, patch application and host compiler branch selection.
It never modifies the source checkout and is not a QNX cross-build.
"""

import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile

PLATFORM = "src/utils/platform.h"
SYSTEM = "src/dawn/common/SystemUtils.cpp"
BACKEND = "src/dawn/native/vulkan/BackendVk.cpp"
HASHES = {
    PLATFORM: "28c73c24cc45e33b52aedba8deb9be6743be61237feedfdcdffe97fea664f28c",
    SYSTEM: "89be77670af09130d5e077593040f35a1f2f218a74fb1dc98646b3e279de9e11",
    BACKEND: "ef55e9f33641f431d6f4ffed792d296e4a25759edbda485caa6fd29498bff31e",
}


def verify(source, work, compiler):
    for name, expected in HASHES.items():
        data = (source / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != expected:
            raise SystemExit(f"Unexpected upstream content in {name}. Review before applying.")
        dest = work / name
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(data)
    patch = Path(__file__).resolve().with_name("dawn-qnx.patch")
    subprocess.run(["git", "apply", str(patch)], cwd=work, check=True)

    # Compile the actual loader conditional, independent of Vulkan SDK headers.
    backend = (work / BACKEND).read_text()
    start = backend.index("#if DAWN_PLATFORM_IS(LINUX)\n#if DAWN_PLATFORM_IS(ANDROID)")
    loader = backend[start:backend.index("struct SkippedMessage", start)]
    unit = '#include "src/utils/platform.h"\n' + loader + """
static_assert(DAWN_PLATFORM_IS(POSIX));
static_assert(DAWN_PLATFORM_IS(QNX) == EXPECT_QNX);
static_assert(DAWN_PLATFORM_IS(LINUX) != EXPECT_QNX);
static_assert(__builtin_strcmp(kVulkanLibName, EXPECT_LOADER) == 0);
"""
    command = [compiler, "-x", "c++", "-std=c++20", "-Wundef", "-Werror", "-fsyntax-only"]
    qnx = ["-D__QNXNTO__", "-DEXPECT_QNX=1", '-DEXPECT_LOADER="libvulkan.so.99"']
    linux = ["-D__linux__", "-DEXPECT_QNX=0", '-DEXPECT_LOADER="libvulkan.so.1"']
    for args in [linux, qnx + ['-DDAWN_QNX_VULKAN_LOADER="libvulkan.so.99"']]:
        subprocess.run(command + args + ["-"], cwd=work, input=unit, text=True, check=True)
    result = subprocess.run(command + qnx + ["-"], cwd=work, input=unit,
                            text=True, capture_output=True)
    if not result.returncode or "Set DAWN_QNX_VULKAN_LOADER" not in result.stderr:
        raise SystemExit("Missing target SONAME was not diagnosed")

    # Check the selected POSIX helpers with host headers, not target libc.
    helpers = (work / SYSTEM).read_text()
    start = helpers.index("#if DAWN_PLATFORM_IS(WINDOWS)")
    end = helpers.index("// ScopedEnvironmentVar", start)
    unit = """#include "src/utils/platform.h"
#include <string>
#include <optional>
""" + helpers[start:end] + "\n}\n"
    subprocess.run(command + qnx + ["-"], cwd=work, input=unit, text=True, check=True)
    print("PASS: hashes, patch, Linux/QNX selection, missing SONAME, POSIX helpers (host)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--compiler", default="c++")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as temp:
        verify(args.source, Path(temp), args.compiler)
