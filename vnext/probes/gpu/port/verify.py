"""Verify the isolated QNX patch against google/dawn 1716e88cc9e58398fab5d4473f7f2e858667b677.

This checks five file hashes, patch application and host compiler branch selection.
It never modifies the source checkout and is not a QNX cross-build.
"""

import argparse
import hashlib
import json
import re
from pathlib import Path
import subprocess
import tempfile

PLATFORM = "src/utils/platform.h"
SYSTEM = "src/dawn/common/SystemUtils.cpp"
BACKEND = "src/dawn/native/vulkan/BackendVk.cpp"
HASHES = {
    "src/dawn/native/vulkan/BackendVk.h": "882170341f4f25bac8d6e05049aa4169a26c60e85d449ff5e282d67343b8854d",
    "src/dawn/native/vulkan/VulkanInfo.cpp": "86f6e6357ba9368c6fb67aafe9adb7d2e84c430891f29f5b324ebb6769d17769",
    PLATFORM: "28c73c24cc45e33b52aedba8deb9be6743be61237feedfdcdffe97fea664f28c",
    SYSTEM: "7574fcea83b3521c1d2ae789cae47952925bfcf77417ab3de5f7cdf874c6f2c7",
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

    vk = work / "src/dawn/native/vulkan"
    if "kRequiredVulkanVersion = VK_API_VERSION_1_4;" not in (vk / "BackendVk.h").read_text():
        raise SystemExit("Dawn must request Vulkan 1.4")
    if "DAWN_INVALID_IF(info.properties.apiVersion < kRequiredVulkanVersion" not in (vk / "VulkanInfo.cpp").read_text():
        raise SystemExit("Missing Release physical device version check")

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


def verify_consumers(skia, webgpu, compiler):
    commit = "1716e88cc9e58398fab5d4473f7f2e858667b677"
    for directory, name, version in [
        (skia, "react-native-skia", "3.14.0"),
        (webgpu, "react-native-webgpu", "0.28.0"),
    ]:
        package = json.loads((directory / "package.json").read_text())
        binaries = json.loads((directory / "binaries.json").read_text())
        if (package["name"], package["version"]) != (name, version):
            raise SystemExit(f"Expected {name}@{version} in {directory}")
        if binaries["tag"] != "binaries-158.1.0" or binaries["dawn"]["commit"] != commit:
            raise SystemExit(f"Unexpected Dawn dependency in {name}")
        include = directory / "cpp/dawn/include"
        header = (include / "dawn/dawn_version.h").read_text()
        match = re.search(r"kDawnVersion\s*=\s*[{]([^}]+)[}]", header)
        if not match or bytes.fromhex("".join(re.findall(r"0x([0-9a-fA-F]{2})", match[1]))).hex() != commit:
            raise SystemExit(f"Unexpected Dawn header version in {name}")
    probe = Path(__file__).resolve().parents[1] / "DawnProbe.cpp"
    subprocess.run([compiler, "-std=c++20", "-Wall", "-Wextra", "-Wpedantic", "-Werror",
                    "-fsyntax-only", "-isystem", str(webgpu / "cpp/dawn/include"), str(probe)],
                   check=True)
    print("PASS: consumer versions, Dawn manifests, generated header revisions and probe syntax")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("--compiler", default="c++")
    parser.add_argument("--consumers", nargs=2, type=Path, metavar=("SKIA_DIR", "WEBGPU_DIR"))
    args = parser.parse_args()
    if args.consumers:
        verify_consumers(*args.consumers, args.compiler)
    with tempfile.TemporaryDirectory() as temp:
        verify(args.source, Path(temp), args.compiler)
