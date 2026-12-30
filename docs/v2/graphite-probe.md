# Graphite and Vulkan on QNX

The Linux project uses [Ganesh on Wayland](https://github.com/react-native-linux/react-native-linux).
This experiment uses [react-native-skia v3.10.1](https://github.com/wcandillon/react-native-skia/tree/v3.10.1)'s
Skia Graphite headers and a single Dawn device. It does not register a React Native Canvas,
replace Qt Quick, or connect Graphite Canvas to Screen. A separate Dawn WebGPU
window test checks the native Screen presentation path.

## Check a board

Run the [existing probe](webgpu-qnx.md) on each candidate image, then check the captured text.

```sh
python3 scripts/webgpu/check-vulkan.py docs/evidence/webgpu-qnx-2026-11-13/gpu-probe-pi400.txt
```

The Pi 400 receipt should exit 1. The system loader failed, the compatibility driver
only exposed Vulkan 1.0.182, and the other driver enumerated zero devices.
Rebuild qnx_gpu_probe before collecting evidence. Older logs lack the requested API field.
Exit 0 indicates a non-CPU candidate with a Vulkan 1.4 request, loader and device API 1.4+, graphics and compute on one queue,
and the QNX surface and swapchain extensions. A direct ICD result does not prove
that Dawn's system loader can find it. Presentation support, formats, limits
and actual device creation still require independent testing.

## Build and verify

Run `python3 scripts/webgpu/test-vulkan.py` for log handling and
`bash scripts/webgpu/test-graphite-host.sh` on Linux with npm and a C++20 compiler
for header compatibility. The latter verifies archive hashes and compiles host objects.

For a QNX Release build use the [Dawn build environment](webgpu-qnx.md).
Supply a QNX aarch64 release build of Skia revision `75584a96` with Graphite and
Dawn enabled, compiled against the same Dawn revision (`1716e88c`), STL and ABI.
The archives must exclude a second Dawn. Set RNQNX_SKIA_ROOT to the Skia source
root and RNQNX_SKIA_LIBRARIES to absolute archive paths separated by semicolons.
The npm packages provide no QNX binaries. Cross-compiling Skia is still outstanding. The build
checks every archive member before linking to reject host objects, thin archives,
and a second Dawn C implementation. This check cannot establish QNX ABI
compatibility or GPU execution.

Use a dedicated checkout of the pinned Dawn revision made by `scripts/webgpu/fetch-dawn.sh`, which applies `patches/webgpu/dawn/*.patch`. Then apply the Vulkan patch once.
`build-dawn.sh` and `build-dawn-clang.sh` stop when any of those patches is missing.
The Vulkan patch selects the same `libvulkan.so.1` loader as qnx_gpu_probe, raises Dawn's loader requirement and instance request to 1.4 and rejects
older physical devices during enumeration, including in Release builds.
Reverse with `git -C "$DAWN_SRC" apply -R "$PWD/scripts/webgpu/dawn-vulkan14.patch"`
after retiring this build tree.

The Vulkan patch serves only this flow. `vnext/probes/gpu/port/dawn-qnx.patch` is the standalone port for the vnext probe and carries the same 1.4 hunks in `BackendVk.h` and `VulkanInfo.cpp`; apply one or the other to a checkout, never both (the second fails on those hunks).

```sh
git -C "$DAWN_SRC" apply "$PWD/scripts/webgpu/dawn-vulkan14.patch"
RNQNX_DAWN_VULKAN=ON scripts/webgpu/build-dawn.sh "$DAWN_SRC" "$DAWN_VK_BUILD"
RNQNX_SKIA_GRAPHITE=ON scripts/webgpu/build-testapp.sh "$DAWN_SRC" "$DAWN_VK_BUILD" "$TEST_BUILD"
```

On the target, run `rnqnx_webgpu_test --backend=vulkan --headless` under an external
watchdog. Require the Vulkan adapter log, the `graphite-dawn-vulkan-readback` stage,
a passing result with verified values, and no uncaptured errors. The test checks
a red center and blue background after drawing a circle on a shared Dawn texture.
A generic WebGPU pass alone cannot qualify Graphite. No physical run is recorded.

Use fresh build directories without the two flags to return to the existing GLES build.

For the Screen test, fetch Dawn with the numbered patch series, apply the
Vulkan 1.4 patch, and rebuild Dawn and the app together. Their headers must come
from the same patched build. On a compatible QNX image use an external watchdog
and run `rnqnx_webgpu_test --backend=vulkan` without `--headless`. Require
`vulkan-screen-swapchain-present` to pass and verify the Screen capture separately
from the swapchain texture dump. The test keeps both borrowed Screen handles
alive through Dawn teardown. With Graphite enabled, the next stage draws directly
into the acquired Screen swapchain texture on the same Dawn queue, checks a red
circle and blue background, and requires a successful present. Use
`--hold-seconds=5` for the on-screen capture. Require
`graphite-dawn-vulkan-screen-present` and keep the capture separate from the
readback BMP. This is a native Graphite surface test, not a mounted Fabric
Canvas. No physical Vulkan 1.4 result is recorded.
