# Rive host and QNX verification, 2026-12-17

The two host images are macOS ARM64 offscreen captures with Qt 6.12 software rendering. Neither came from the physical Rabbit R1.

- [Fabric playground](rive-fabric.png) ran the QNX Metro bundle compiled with Hermes. It emitted `RNQNX_RIVE_READY State Machine 1` and captured a 640 × 480 window.
- [Standalone Qt test](rive-item.png) used the 480 × 640 R1 profile. All 30 simulation steps differed from the initial frame, and two window captures differed. This is a correctness test, not a timing measurement.

The standalone native test also passed with AddressSanitizer and UndefinedBehaviorSanitizer. See the [build instructions](../../../native/qt/rive/README.md).

## Physical Pi 400 on QNX 8

The standalone ARM64 test used QNX SDP 8.0.5, Qt 6.12, the Marathon R1 offscreen plugin and the Qt software backend. It ran from an isolated user directory on the Pi. The [test log](pi-item.log) includes five intentional errors for invalid assets, selections, input and trigger names. It exited successfully. All 30 steps differed from the initial frame, and the window changed after a further 0.2 seconds. Pause, resize, reload, numeric and boolean inputs and triggers passed.

The test pauses the scene before servicing window events so the animation timer cannot move the ball during capture. The [QNX frame](pi-item.png) and [macOS frame](rive-item.png) are identical at 480 × 640. Their SHA-256 is `fc8fb5b138637434425b4ac0e8f7a86b760d94f61d8833a3a1b3f60890669c89`. The test executable built with `-O1 -DNDEBUG` has SHA-256 `780c2af60b80a33b9cdf94ae287f8dcd6ddcfe4aa43586f30564ecb48b2d31fd`.

The physical Rabbit R1, panel, touch and GPU have not been qualified. The current R1 build has no remote app loader. No boot slots were changed.
