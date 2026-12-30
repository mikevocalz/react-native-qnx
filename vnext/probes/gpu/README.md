# Vulkan and shared GPU diagnostic

Experimental. The new GPU options default to OFF.
This directory contains three separate checks. Passing a lower layer never
qualifies the next one. The consumer has its own npm lockfile.

## Choose a device path

The [existing Pi 400 evidence](../../../docs/v2/webgpu-qnx.md) records a
Vulkan 1.0.182 driver and a missing system ICD binary. That image cannot
pass the Vulkan 1.4 checks. Its earlier OpenGL ES Dawn build passed native
render and compute tests. That build used the same Dawn revision, without Graphite.
Keep the existing scripts/webgpu path for that baseline. Do not stack its
patch set on this one. The QNX consumer below selects experimental OpenGL ES
when RNQNX_ENABLE_VULKAN is OFF. This needs a matching EGL-enabled Dawn build.
Verify Graphite compatibility on the board before relying on it.

For a Vulkan-capable image, start with steps 1 and 2. Qt requests Vulkan 1.4.
Both the loader and the selected GPU must support 1.4. This is stricter
than the pinned Dawn backend's 1.1 minimum. A loader version alone cannot
qualify the graphics driver. See the [December target check](CHECKS.md). The optional
[Qt Quick 3D diagnostic](quick3d/README.md) is a separate executable.
It is never linked to the React Native playground.

## 1. Qt Quick on the target

With QNX SDP 8 active, use a Qt 6.12 target configured for Vulkan. The
[public Qt build](../../../scripts/qt-public/README.md) defaults to Vulkan off.
After preparing its sources, patches and host tools, run the following from
the repository root in the SDK build container.

```sh
source scripts/qt-public/layout.sh
mkdir -p "$QT_PUBLIC_ROOT/logs"
RNQNX_QT_VULKAN=ON GUARD_PATH="$QT_PUBLIC_BUILD" MIN_KB=4194304 \
  scripts/qt-public/guarded-run.sh scripts/qt-public/configure-qnx.sh \
  "$QT_PUBLIC_ROOT/logs/qnx-vulkan.log"
export QNX_QT_PREFIX="$QT_PUBLIC_BUILD/qnx-vulkan-build/qtbase"
export QT_HOST_PATH="$QT_PUBLIC_BUILD/host-build/qtbase"
```

The opt-in variant uses separate build and staging directories. The release
pass refuses the opt-in setting. Keep its default build and packaging unchanged.
Building Qt does not install a Vulkan driver or change any device.

With those two prefixes set, configure the probe in a fresh directory. The
QNX toolchain restricts package lookup to its roots, so pass the target Qt
prefix to the toolchain as well as CMake.

```sh
cmake --preset qnx-aarch64-debug -B build/qnx-vulkan-probe \
  -DRNQNX_ENABLE_VULKAN=ON -DRNQNX_QT_QNX_PREFIX="$QNX_QT_PREFIX" \
  -DCMAKE_PREFIX_PATH="$QNX_QT_PREFIX" -DQT_HOST_PATH="$QT_HOST_PATH"
cmake --build build/qnx-vulkan-probe --target rnqnx_vulkan_probe
```

Use the existing deployment procedure. Record the board, image, driver, Qt
build and commit. Run vulkaninfo, then rnqnx_vulkan_probe with QSG_INFO=1
and an external 20-second watchdog. Expect a blue window and a JSON record
with platform qnx, Vulkan 1.4+ and a frame swap. Exit 2 means scene graph
failure, 3 rejected frame, 4 timeout. A crash or a missing record fails.
A frame swap is not a physical display measurement. Compare device IDs with
the next check. Linux is a separate host run. The QNX playground also requests
Vulkan when built with the flag. Check its own QSG_INFO output and capture
the Fabric window before accepting it.

## 2. Dawn device

Use a separate, clean [Dawn checkout](https://github.com/google/dawn/tree/1716e88cc9e58398fab5d4473f7f2e858667b677)
at 1716e88cc9e58398fab5d4473f7f2e858667b677 with dependencies prepared.
Run the verifier on Linux. The second command modifies that external checkout.

```sh
python3 vnext/probes/gpu/port/verify.py "$DAWN"
git -C "$DAWN" apply "$PWD/vnext/probes/gpu/port/dawn-qnx.patch"
```

The patch selects QNX POSIX helpers and resolves the Vulkan loader by its
target library name. Set VULKAN_SONAME to the name present on the QNX image.
Use a fresh build directory and the same SDK as step 1.

```sh
cmake --preset qnx-aarch64-debug -B build/qnx-dawn \
  -DRNQNX_ENABLE_VULKAN=ON -DRNQNX_BUILD_DAWN_PROBE=ON \
  -DRNQNX_VULKAN_LOADER="$VULKAN_SONAME" -DRNQNX_DAWN_SOURCE_DIR="$DAWN" \
  -DRNQNX_QT_QNX_PREFIX="$QNX_QT_PREFIX" \
  -DCMAKE_PREFIX_PATH="$QNX_QT_PREFIX" -DQT_HOST_PATH="$QT_HOST_PATH"
cmake --build build/qnx-dawn --target rnqnx_dawn_probe
```

Run rnqnx_dawn_probe with the same watchdog. Expect packedGreen 4278255360
from a compute dispatch and staging buffer readback. The host patch test
does not qualify the QNX build. This probe has no Screen swapchain.
Matching vendor and device IDs do not establish shared logical devices.
Undo the patch with git apply -R in the external checkout.

## 3. React Native consumer

The installer registers the existing WebGPUModule and RNSkiaModule contracts
before JS evaluation. It drains the Qt workers before closing the managers.
This still requires QNX builds of Skia Graphite and a single copy of Dawn. The upstream
mobile binaries cannot be linked on QNX. No package changes are required
in the main workspace to build the diagnostics.

Follow the [Skia compatibility table](https://wcandillon.github.io/react-native-skia/docs/webgpu/)
and [Three integration](https://wcandillon.github.io/react-native-webgpu/docs/integrations/three-js).
The audited combination is react-native-skia 3.14.0 and react-native-webgpu
0.28.0 (binaries-158.1.0), typegpu 0.12.12, three 0.187.0 and fast-text-encoding
1.0.6. Before applying the patch, verify both unpacked package directories
and syntax-check the Dawn probe against the included WebGPU headers.

```sh
python3 vnext/probes/gpu/port/verify.py "$DAWN" --consumers "$SKIA_DIR" "$WEBGPU_DIR"
```

Apply the [Skia patch](skia/README.md) to a fresh package copy. It also
fixes GCC parsing of gradient spans. Use RNQNX_BUILD_GPU_CONTEXTS=ON to
build just the adapters with RNQNX_WEBGPU_DIR and RNQNX_SKIA_DIR. The build
expects the repo's installed React Native headers. To include both managers
in an existing QNX playground build, add these arguments to that configure
command. Use an app-owned TrueType font and a semicolon-separated list of
absolute target libraries for the full Graphite dependency closure.
For the Pi path, use scripts/webgpu/fetch-dawn.sh in a new directory and
scripts/webgpu/build-dawn.sh in the QNX SDK environment. The archive from
that build can be linked once into the playground alongside static Graphite
libraries built without their own Dawn copy. Verify ABI compatibility and
the native Dawn symbols before deploying. A shared build must export the
native Dawn APIs required by Graphite as well as the WebGPU C API.

```sh
-DRNQNX_ENABLE_VULKAN=ON -DRNQNX_ENABLE_GPU_BINDINGS=ON \
-DRNQNX_ENABLE_WORKLETS=ON -DRNQNX_ENABLE_REANIMATED=ON \
-DRNQNX_BUILD_GPU_CONSUMER=ON \
-DRNQNX_WEBGPU_DIR="$WEBGPU_DIR" -DRNQNX_SKIA_DIR="$SKIA_DIR" \
-DRNQNX_GPU_FONT="$GPU_FONT" -DRNQNX_GPU_DAWN="$DAWN_LIBRARY" \
-DRNQNX_GRAPHITE_LIBS="$GRAPHITE_LIBS"
```

The playground depends on the rnqnx_gpu_consumer target when enabled.
It builds gpu-hbc/snapshot.hbc and gpu-hbc/live.hbc in the CMake build
directory. To build just these files on macOS or Linux x86-64, run
`bash vnext/probes/gpu/consumer/check.sh build/gpu-hbc`. The script
installs the locked dependencies with lifecycle scripts disabled, stages
the checkout's QNX resolver and platform overrides, and runs Metro and
Hermes. It needs npm registry access or a populated local cache.

The HBC files require a matching native host. Start with snapshot.hbc.
Both entries check the native installers before importing Skia and WebGPU.
If the process reports `RNQNX_GPU_UNAVAILABLE`, check the named modules,
the `RNQNX_ENABLE_GPU_BINDINGS` build option and the playground registration.
A missing installer stops the run before adapter selection.

The live entry rotates the cube across 30 frames on a single device. Each
frame goes through Skia PNG encoding and Fabric Image. The next frame waits
for the previous decode. Look for RNQNX_GPU_SEQUENCE after frame 30.
This diagnostic checks decode completion, not refresh rate or panel output.

Use consumer/index.js with the probe modules alongside it for a standalone
RNQnxPlayground entry, or mount SnapshotProbe.native.js inside a bounded
view. A WebGPU shader samples a Skia texture, TypeGPU inverts the result
and Three.js renders a cube. The snapshot route encodes an offscreen texture
as PNG and hands a data URI to Fabric Image. Check the RNQNX_GPU_SNAPSHOT
log and visually confirm the green cube. This path incurs a copy and is
intended for a diagnostic still. The separate GpuProbe.native.js requires a
Fabric WebGPU Canvas and native window integration that remain outstanding.
The WebGPU adapter currently rejects foreign surfaces, video and view
capture. It supports byte decoding and explicit host-owned leases.

Check device loss and remount. The 15-second timer abandons subsequent
stages but cannot interrupt a driver stall. Use a process watchdog.

## Linux host checks

```sh
node --test vnext/probes/gpu/interop.test.mjs
g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror vnext/probes/gpu/VerdictTest.cpp -o /tmp/verdict
/tmp/verdict
```

These check orchestration using doubles and native verdict rules.
For a separate real shader and pixel test, use Node 24 and a Vulkan ICD.
Set VK_ICD_FILENAMES if the driver is outside the default search path.

```sh
work=$(mktemp -d)
cp vnext/probes/gpu/host.mjs vnext/probes/gpu/interop.mjs "$work/"
npm install --prefix "$work" --ignore-scripts --save-exact @napi-rs/canvas@1.2.1 webgpu@0.6.2 typegpu@0.12.12 three@0.187.0
timeout 30 node "$work/host.mjs"
timeout 60 node "$work/host.mjs" --sequence
```

The host test uses CPU Skia and a texture upload, Node Dawn and offscreen
readback. It checks the two compute passes, the cube center and the corner.
SwiftShader is suitable for this test only. It cannot qualify hardware.
Roll back the platform changes by rebuilding with all GPU switches OFF.

For the OpenGL ES compatibility test, add the offscreen canvas package
to that same temporary directory. The Linux host must have an EGL loader
available as libEGL.so and an OpenGL ES 3.1 or later driver. The commands
below select surfaceless Mesa software rendering.

```sh
npm install --prefix "$work" --ignore-scripts --legacy-peer-deps --save-exact react-native-webgpu@0.28.0
EGL_PLATFORM=surfaceless LIBGL_ALWAYS_SOFTWARE=1 timeout 60 node "$work/host.mjs" --gles --sequence
```

This exercises the package's GPUOffscreenCanvas JavaScript class, with
Dawn Node supplying its native device. Expect OpenGLES and presentRequested
false. The isolated Metro check also compiles the bundles to Hermes bytecode
on Linux x86-64. That checks parsing and compilation only.
