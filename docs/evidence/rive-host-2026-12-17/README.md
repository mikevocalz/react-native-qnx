# Rive host and QNX verification, 2026-12-17

The two host images are macOS ARM64 offscreen captures with Qt 6.12 software rendering. Neither came from the physical Rabbit R1.

- [Fabric playground](rive-fabric.png) ran the QNX Metro bundle compiled with Hermes. It emitted `RNQNX_RIVE_READY State Machine 1` and captured a 640 × 480 window.
- [Standalone Qt test](rive-item.png) used the 480 × 640 R1 profile. All 30 simulation steps differed from the initial frame, and two window captures differed. This is a correctness test, not a timing measurement.

The standalone native test also passed with AddressSanitizer and UndefinedBehaviorSanitizer. See the [build instructions](../../../native/qt/rive/README.md).

## Physical Pi 400 on QNX 8

The standalone ARM64 test used QNX SDP 8.0.5, Qt 6.12, the Marathon R1 offscreen plugin and the Qt software backend. It ran from an isolated user directory on the Pi. The [test log](pi-item.log) includes five intentional errors for invalid assets, selections, input and trigger names. It exited successfully. All 30 steps differed from the initial frame, and the window changed after a further 0.2 seconds. Pause, resize, reload, numeric and boolean inputs and triggers passed.

The test pauses the scene before servicing window events so the animation timer cannot move the ball during capture. The [QNX frame](pi-item.png) and [macOS frame](rive-item.png) are identical at 480 × 640. Their SHA-256 is `fc8fb5b138637434425b4ac0e8f7a86b760d94f61d8833a3a1b3f60890669c89`. The test executable built with `-O1 -DNDEBUG` has SHA-256 `780c2af60b80a33b9cdf94ae287f8dcd6ddcfe4aa43586f30564ecb48b2d31fd`.

The physical Rabbit R1, panel, touch and GPU have not been qualified. The current R1 build has no remote app loader. No boot slots were changed.

## React Native on physical QNX

The [Fabric capture](pi-fabric.png) came from the same Pi 400, offscreen plugin and software renderer. The [playground log](pi-fabric.log) records the ready event, shutdown diagnostics and exit 0. The 640 × 480 capture matched the macOS playground PNG byte for byte. This verifies a single React Native frame. The 30-step check above ran in the standalone item test.

Build the repository's `rnqnx_playground_qnx` target with the [Rive flags](../../../native/qt/rive/README.md), the ball fixture, RNQNX_BUILD_REACT_QNX, RNQNX_BUILD_HERMES_QNX and RNQNX_BUILD_PLAYGROUND_QNX enabled. This run used React Native 0.88.1, lean Hermes v260318099.0.5 and `-O1 -DNDEBUG`. As in the [public Qt build](../../../scripts/qt-public/build-app-qnx.sh), two GCC diagnostics were kept as warnings in the isolated build. Only react_renderer_observers_resize and jsinspector_tracing used `-Wno-error=maybe-uninitialized`. Only react_cxxreact and jsinspector used `-Wno-error=array-bounds`.

With the matching Qt, offscreen plugin and lean Hermes libraries on the target search paths, run the bundle from the host check.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR=1 \
  ./rnqnx_playground_qnx --bundle "$PWD/rive.hbc" --screenshot "$PWD/fabric.png"
```

| File                 | SHA-256                                                            |
| -------------------- | ------------------------------------------------------------------ |
| rnqnx_playground_qnx | `19d674aa90501f35eee06da8c55c968c4c07d75d87ecca4a130830b81855ba84` |
| rive.hbc             | `300b0a4d8b506e96fca2d7fd0c9a47d078fb011924c6ce767ee9e8a1ed89d8b5` |
| pi-fabric.png        | `5ca7936a52d1aa3bbb10290d62fa05baddad79af56d4238d988997ed3cd18860` |
