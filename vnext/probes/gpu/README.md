# Vulkan and shared GPU diagnostic

Experimental. No renderer replacement. Default builds have both switches off.
This directory contains three separate checks. Passing a lower layer never
qualifies the next one. No new JavaScript packages are installed in the workspace.

## 1. Qt Quick on the target

With the QNX 8 SDK environment active and a Vulkan-enabled Qt 6.12 target prefix:

```sh
cmake --preset qnx-aarch64-debug -DRNQNX_ENABLE_VULKAN=ON -DCMAKE_PREFIX_PATH="$QNX_QT_PREFIX" -DQT_HOST_PATH="$QT_HOST_PATH"
cmake --build build/qnx-aarch64-debug --target rnqnx_vulkan_probe
```

Use the existing deployment procedure. Record the board, image, driver, Qt
build and commit. Run vulkaninfo, then rnqnx_vulkan_probe with QSG_INFO=1
and an external 20-second watchdog. Expect a blue window and a JSON record
with platform qnx, Vulkan 1.1+ and a frame swap. Exit 2 means scene graph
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
  -DCMAKE_PREFIX_PATH="$QNX_QT_PREFIX" -DQT_HOST_PATH="$QT_HOST_PATH"
cmake --build build/qnx-dawn --target rnqnx_dawn_probe
```

Run rnqnx_dawn_probe with the same watchdog. Expect packedGreen 4278255360
from a compute dispatch and staging buffer readback. The host patch test
does not qualify the QNX build. This probe has no Screen swapchain.
Matching vendor and device IDs do not establish shared logical devices.
Undo the patch with git apply -R in the external checkout.

## 3. React Native consumer

This stage still requires QNX ports of Skia Graphite, WebGPU JSI bindings
and a Fabric WebGPU Canvas. The test does not install packages in the main
workspace. Match both libraries' Dawn revisions before linking. Recheck
the patch hashes if that revision differs from the standalone probe.

Follow the [Skia compatibility table](https://wcandillon.github.io/react-native-skia/docs/webgpu/)
and [Three integration](https://wcandillon.github.io/react-native-webgpu/docs/integrations/three-js).
The audited combination is react-native-skia 3.14.0 and react-native-webgpu
0.28.0 (binaries-158.1.0), typegpu 0.12.12, three 0.187.0 and fast-text-encoding
1.0.6. Before applying the patch, verify both unpacked package directories
and syntax-check the Dawn probe against the included WebGPU headers.

```sh
python3 vnext/probes/gpu/port/verify.py "$DAWN" --consumers "$SKIA_DIR" "$WEBGPU_DIR"
```

The WebGPU package expects WebGPUModule.install() at import time. Its
QNX binding must be in place before loading the diagnostic route.
Mount the default export of GpuProbe.native.js
inside a bounded view. Skia supplies the device. A WebGPU shader samples
its green texture, TypeGPU inverts the result, and Three.js renders a cube
using the decoded color. The diagnostic rejects a replaced device, a failed
readback or a different Three.js backend.

Capture the actual screen and the RNQNX_GPU record. Check rotation, device
loss and remount. The 15-second timer abandons subsequent stages but cannot
interrupt a driver stall. Use a process watchdog. A readback and present
request alone cannot prove physical display.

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
```

The host test uses CPU Skia and a texture upload, Node Dawn and offscreen
readback. It checks the two compute passes, the cube center and the corner.
SwiftShader is suitable for this test only. It cannot qualify hardware.
Roll back the platform changes by rebuilding with both flags OFF.
