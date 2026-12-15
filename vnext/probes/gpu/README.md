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

Use a separate build directory with the same toolchain and Qt settings,
adding -DRNQNX_BUILD_DAWN_PROBE=ON and -DRNQNX_DAWN_SOURCE_DIR=/absolute/path.
Supply a trusted prepared source tree matching the consumers' binaries.json
revision, including dependencies and any required QNX platform patches.
Build target rnqnx_dawn_probe and run it under the same external watchdog.
It requests a Vulkan adapter, creates a device and checks compute limits.
It does not create a Screen surface, share Qt handles or dispatch a shader.
Even matching PCI IDs do not establish shared logical devices.

## 3. React Native consumer

Requires the QNX native ports of Skia Graphite and WebGPU, a single compatible
Dawn build, JSI installation and a working Fabric WebGPU Canvas. Those ports
are outstanding. Do not copy Android binaries or pass Qt handles as WebGPU
pointers. Use the [Skia compatibility table](https://wcandillon.github.io/react-native-skia/docs/webgpu/)
and [Three integration](https://wcandillon.github.io/react-native-webgpu/docs/integrations/three-js).
The fixture imports react-native-skia, react-native-webgpu, typegpu, three/webgpu
and fast-text-encoding. Integrate only in an isolated consumer with an exact
lockfile once native binaries exist.

Import runNativeGpuProbe from ./run.native.js. From an already mounted and
sized Canvas ref, await runNativeGpuProbe(ref.current, controller.signal).
Keep the ref mounted until settlement. Abort on navigation or Skia device
loss. The signal stops subsequent stages, not in-flight GPU work. Use a
process watchdog for stalls. Reimport on a fresh canvas after device loss.
Retain the result and capture the green cube on screen. A present request
alone cannot prove display. Repeat with a new canvas and verify cleanup.
The shader uses raw WGSL with a TypeGPU storage buffer and typed readback.
No TypeGPU shader transform is tested.

## Host checks

```sh
node --test vnext/probes/gpu/interop.test.mjs
g++ -std=c++20 -Wall -Wextra -Wpedantic -Werror vnext/probes/gpu/VerdictTest.cpp -o /tmp/verdict
/tmp/verdict
```

The JavaScript tests use doubles. The C++ assertions test verdict rules.
Neither runs a GPU. Roll back with both flags OFF and rebuild in a clean tree.
