# R1 graphics diagnostics in an ARM64 QNX guest

These are QEMU captures of QNX 8 with the R1 display profile, Qt 6.12 offscreen and the software backend. They do not establish an R1 hardware, display latency or GPU result.

The standalone Rive test ran at 480 × 640. All 30 steps differed from the initial frame. Five negative cases in the [log](arm64.log) were intentional. Pause, resize, input, trigger, asset rejection and reload checks exited 0. The [panel capture](vm-rive.png) matched the prior Pi test outside the system Home indicator at x 192–287 and y 615–636.

The combined run used the #273 Rive playground with the #272 Reanimated 4.8.1 and Worklets 0.14.2 build and full Hermes. It used the same combined bytecode as the prior Pi check. After the initial event pump, the runner allowed 6500 ms for animation. The worklet returned 42, Reanimated completed at 120, and 2 of 2 requested frames were delivered. The [640 × 480 result shown clockwise on the 480 × 640 panel](vm-animation.png) has a 60 × 60 green marker at x 120–179 and y 120–179. This is an endpoint check. The sample is too small for frame rate or smoothness claims.

The [diagnostic screen](vm-report.png) also shows the negative graphics tests. The Vulkan loader reported 1.4.321 but instance creation returned -9. EGL initialization failed with 0x3008. Neither path produced an accelerated frame. The guest uses a dummy display driver and has no physical GPU.

## Fabric ball readback

A separate [QNX ARM64 guest run](arm64-ball.log) used the standard `rive-fixture.js` entry with the same full Hermes playground. The test executable decoded the original 640 × 480 capture and counted 14,201 blue pixels inside the artboard. [The guest display](vm-fabric-ball.png) shows the capture rotated clockwise. The 480 × 640 item capture and a non-PNG input each returned 20 as expected. This entry has no worklets. Its zero frame requests are expected.

The Pi reference and the rebuilt host fixture each had 14,212 qualifying pixels. A delayed host run had 14,209. The smaller combined fixture had 6,597 and correctly failed the standard fixture check with exit 22.

## Reproduction and failure checks

Use the [existing Rive build](../../../native/qt/rive/README.md) and the matching QNX Qt runtime. The Fabric View imports QtQuick.Shapes. Stage its qmldir, libqmlshapesplugin.so and libQt6QuickShapes.so.6 as regular loadable files at the target import and library paths. A link from the plugin directory into shared memory failed to load here. The initial missing-module run emitted a Rive ready event, a saved image and exit 0 despite failed Fabric mounts. The updated capture check rejects that log.

The commands below use the prebuilt combined fixture identified by [these hashes](SHA256SUMS.txt). The normal Rive fixture alone does not contain the green animation marker. The timing flag defaults to zero and is valid only with a screenshot.

```sh
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR=1
./rnqnx_rive_test /dev/shmem/rive.png
./combined-qnx --bundle /dev/shmem/combined.hbc --screenshot-settle-ms 6500 \
  --screenshot /dev/shmem/combined.png
```

The guest trace records the two process exit codes. Compare the marker, scene and callback values in addition to checking the exit codes. Native pointer input and wheel operation on a physical R1 still require separate verification. No target image, runtime binary or vendor library is included here.
