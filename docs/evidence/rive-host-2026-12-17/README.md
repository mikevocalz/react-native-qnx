# Rive host verification, 2026-12-17

Both images are macOS ARM64 offscreen captures with Qt 6.12 software rendering. Neither came from the physical Rabbit R1.

- [Fabric playground](rive-fabric.png) ran the QNX Metro bundle compiled with Hermes. It emitted `RNQNX_RIVE_READY State Machine 1` and captured a 640 × 480 window.
- [Standalone Qt test](rive-item.png) used the 480 × 640 R1 profile. All 30 simulation steps differed from the initial frame, and two window captures differed. This is a correctness test, not a timing measurement.

The standalone native test also passed with AddressSanitizer and UndefinedBehaviorSanitizer. The QNX cross-build and physical GPU, panel and touch tests remain pending. See the [build instructions](../../../native/qt/rive/README.md).
