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
- QNX Metro and Hermes compiled snapshot.hbc (6114217 bytes) and live.hbc
  (6114386 bytes). These are JS payloads only.
- 15 JS interop tests passed. The C++ verdict test ran with ASan and UBSan.
  The Qt Quick and Quick 3D probe sources passed Clang syntax checks with
  Qt 6.12 and the QNX SDK Vulkan headers on macOS.
- The normal host CMake configure succeeded. Enabling only the GPU consumer
  failed with the expected missing-options diagnostic.
- Linux Mesa llvmpipe Vulkan returned packed 4278255360, center [0,255,0,255]
  and corner [0,0,0,0] with CPU Skia upload and Node Dawn. Both Vulkan and
  OpenGL ES produced 30 distinct 64 × 64 frames, each with a green center
  and black corner. These checks did not exercise QNX or Graphite.
- The full JS suite passed using an external temporary directory.
- The installed QNX Qt 6.12 SDK reports QT_FEATURE_vulkan = -1. A Vulkan
  build of Qt and QNX builds of matching Dawn and Graphite are required.
  The QNX GPU playground was not linked.

## R1 graphics profile, QNX 8 ARM64 guest

The [probe output](../../../docs/evidence/r1-gpu-probe-2026-12-17/arm64-guest.log) is from QEMU with the R1 Screen configuration. Its software display and virtual machine do not prove that the physical board can or cannot enumerate a GPU.

The R1 image used by the owner runs Qt offscreen with the software backend. Its Screen configuration selects software blits, standard buffers and dummy WFD. The board tree describes an RGX interrupt on the MediaTek graphics block. The installed QNX 8 AArch64 SDK has a Broadcom ICD for drm-rpi5 and no matching R1 PowerVR driver or ICD. Qt 6.12 reports `QT_FEATURE_vulkan = -1`. Its target build does not include Qt Quick 3D. The diagnostic image adds the SDK Vulkan loader without a foreign ICD. No partition update is required to build it.

| Existing probe                                    | ARM64 guest result                                                           | Exit |
| ------------------------------------------------- | ---------------------------------------------------------------------------- | ---- |
| `qnx_gpu_probe vk`                                | Loader 1.4.321, instance creation returned -9. Enumeration was never reached | 1    |
| `qnx_gpu_probe egl`                               | EGL initialization failed with 0x3008                                        | 1    |
| `qnx_gpu_probe wnd`                               | No EGL display. Stopped before choosing a config                             | 1    |
| `qnx_gpu_probe vkicd /proc/boot/not-installed.so` | Deliberately missing driver rejected                                         | 1    |
| Unknown command                                   | Invalid arguments                                                            | 2    |

Build with `bash scripts/webgpu/build-probe.sh` in the QNX 8 SDK. Run the explicit API modes when checking a result. The no-argument inventory still collects both paths even on a single-API system. A successful Vulkan query means devices were enumerated. Check device type, API and queue support separately. A successful window probe requires a blue pixel and an EGL swap. It cannot prove physical panel output.

The 15 JavaScript interop tests and the C++ verdict tests with ASan and UBSan passed again. The existing Qt Quick 3D scene check loaded the 320 × 240 cube on host Qt 6.12.0 without drawing it. Neither result qualifies the target GPU. Hardware acceptance still requires a QNX graphics driver with board power, clock, interrupt and memory integration, a matching Vulkan ICD, Vulkan-enabled target Qt, Quick 3D and compatible ARM64 QNX Dawn and Graphite libraries. Check the Qt frame, compute readback, Graphite, WebGPU, TypeGPU, Three.js, live Fabric Canvas and device recovery in order. The Linux software baseline remains separate.

## Opt-in Qt 6.12.0 cross-build

The existing public Qt build still reports `QT_FEATURE_vulkan:INTERNAL=OFF`.
An isolated QNX SDP 8.0.5 build with `RNQNX_QT_VULKAN=ON` configured
Vulkan and OpenGL ES 2 with Release optimization at `-O2`. The QNX target
header reports `QT_FEATURE_vulkan 1`. Configuring the Vulkan probe against
the original Qt build now stops at the feature check. Five host script tests
passed, including cache and staging separation, feature mismatch, invalid
selection and release isolation.

QCC 12.2.0 initially failed at the case-sensitive `QVulkanFunctions`
include. The Qt build tree exposes the generated
`QtGui/qvulkanfunctions.h`. The [CMake object log](../../../docs/evidence/r1-gpu-probe-2026-12-17/qt-probe-objects.log)
records ARM64 compilation of the existing Vulkan and Quick 3D probes and
the cube resource after correcting the include. The Qt host tool
`qvkgen` generated the Vulkan header from the matching Qt registry.
Both projects used the QNX toolchain with warnings as errors. Quick 3D
used the separately configured Qt 6.12.0 module and matching host tools
package metadata. The cube uses no imported models.

These are object files. The result covers compilation only. Linking,
loading the plugins, creating the device, inspecting a swap and reading back
the cube still require separate evidence. The target driver and ICD remain
absent from the R1 runtime.

## GPU bundles on the QNX software runtime

Both locked Hermes bundles ran in an ARM64 QEMU guest with the R1 software
display configuration and the playground's GPU bindings disabled. The
[guest log](../../../docs/evidence/r1-gpu-probe-2026-12-17/consumer-guest.log)
includes the bundle hashes and exit codes. The original snapshot and sequence
each reported a missing Skia module followed by a secondary `useGpu` error.
After the installer check, both identified `RNSkiaModule` and `WebGPUModule`
as unavailable and exited 1 without the secondary error. All 16 interop
tests passed, including the missing, malformed and present installer cases.

Rebuild with `bash vnext/probes/gpu/consumer/check.sh build/gpu-hbc`.
Pass each output to the software playground with `--bundle` in a separate
process. Require the named failure and exit 1 for this negative control.
Neither run selected an adapter or exercised Graphite, WebGPU, TypeGPU or
Three.js rendering. Test the same bundles again with the native stack enabled
on a target with a working driver.

## Physical Rabbit R1, QNX ARM64, 17 December 2026

The [panel transcript](../../../docs/evidence/r1-gpu-probe-2026-12-17/physical-panel.txt)
records the device run. The R1 booted a separate signed diagnostic image.
The operator photographed the final report and saw both the blue Rive
ball and green Reanimated marker in the capture viewer. The viewer displays
the images produced by the existing tests. It does not forward pointer
input to a live artboard.

| Check                              | Device result                                                                      |
| ---------------------------------- | ---------------------------------------------------------------------------------- |
| Worklets                           | UI result 42, 16 of 16 frames delivered, clean shutdown                            |
| Reanimated                         | Finished at 120, green marker visible, Fabric exit 0                               |
| Rive through Qt software rendering | 30 of 30 changed frames, scene ready, standalone exit 0                            |
| Vulkan                             | Loader 1.4.321, instance creation failed with VK_ERROR_INCOMPATIBLE_DRIVER, exit 1 |
| EGL                                | EGL_BAD_DISPLAY at initialization, exit 1                                          |

The Rive error messages exercise the invalid asset, artboard, scene,
input and trigger tests. The panel's “No match” label belongs to the
display handoff check. The Vulkan and EGL errors occurred independently.
No Vulkan physical device could be queried. The board result applies to
this QNX image and does not establish a hardware fault.

Keep the GPU options disabled on this target. First supply the MT6765
board services, PowerVR firmware and QNX driver, matching Vulkan ICD and
EGL implementation. Repeat the two API probes before testing Qt Quick 3D
presentation. The QNX ARM64 builds of Dawn and Graphite are also missing.
Skia v3 Graphite, React Native WebGPU, TypeGPU, Three.js, live Fabric
Canvas and device-loss recovery have no R1 hardware pass.
