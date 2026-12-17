# QNX GPU integration checks, 2026-12-17

Base edb95151, integrating the six commits through 8a707c18 from PR 255.

## Package versions

npm latest returned react-native-reanimated 4.8.1, react-native-worklets
0.14.2, react-native-skia 3.14.0, react-native-webgpu 0.28.0, typegpu
0.12.12 and three 0.187.0. The two native GPU packages use the same Dawn
revision, 1716e88cc9e58398fab5d4473f7f2e858667b677. Use the unscoped Skia
v3 package for this integration. The older scoped package has a different API.

## Physical Pi 400

The existing qnx_gpu_probe on QNX 8 returned these results.

| Path                               | Instance API | Instance creation | Physical devices  |
| ---------------------------------- | ------------ | ----------------- | ----------------- |
| libvulkan.so.1                     | 1.4.321      | success           | error -3, count 0 |
| /usr/lib/vulkan_broadcom.so direct | 1.3.311      | success           | success, count 0  |

The existing process-local DRM discovery helper allowed vulkaninfo to open
/dev/drm/card0 and /dev/drm/renderD128. Mesa then reported missing kernel
driver features at v3dv_device.c:1375 and failed initialization. The older
compatibility driver failed TLS cleanup on this run. Its previous 1.0.182
result cannot qualify Dawn. No changes were made to the installed image.

A matching QNX kernel graphics driver and Vulkan ICD exposing a physical
device are required. Repeat the native probe, Qt frame, Dawn compute and
Graphite snapshot checks before promoting the feature. Live Fabric Canvas
presentation and device recovery remain outstanding.

## Host checks

- Frozen pnpm installation, TypeScript, architecture, manifest and docs checks passed.
- QNX Metro and Hermes compiled snapshot.hbc (6112370 bytes) and live.hbc
  (6113027 bytes). These are JS payloads only.
- 13 JS interop tests passed. The C++ verdict test ran with ASan and UBSan.
  The Qt Quick and Quick 3D probe sources passed Clang syntax checks with
  Qt 6.12 and the QNX SDK Vulkan headers on macOS.
- The normal host CMake configure succeeded. Enabling only the GPU consumer
  failed with the expected missing-options diagnostic.
- Linux Mesa llvmpipe Vulkan returned packed 4278255360, center [0,255,0,255]
  and corner [0,0,0,0] with CPU Skia upload and Node Dawn. Docker reported
  a storage I/O error after output. This did not exercise QNX or Graphite.
- The full JS suite was blocked by a temporary-file space error in the
  qnx-device-tools fixture. The QNX native playground was not linked.

The adapters keep the existing upstream module contracts. The API design,
Nitro and C++ reviews informed the use of scoped manager ownership, explicit
queue shutdown and a borrowed GPU device. No new Nitro spec is introduced.
