# Rive on Qt Quick

The opt-in `RiveView` Fabric component uses the Rive C++ runtime and the QPainter backend of RiveQtQuickPlugin2. It draws into an image on the GUI thread and presents the completed image in a Qt Quick painted item. It works with the Qt software scene graph. The Vulkan, Dawn and Skia probes are independent.

## Build and verify

From the repository root with CMake, Ninja, Git, Qt 6.12 and a C++20 compiler installed, run the standalone test or the full host playground. The latter needs the repository's pnpm dependencies and host build prerequisites.

```sh
bash scripts/check-rive.sh item
pnpm install --frozen-lockfile
bash scripts/check-rive.sh host
```

The script verifies clean, pinned checkouts of [Rive](https://github.com/rive-app/rive-runtime/tree/3e488f072ff3047f61e22b42b398f244978157bb) and [RiveQtQuickPlugin2](https://github.com/jebos/RiveQtQuickPlugin2/tree/449c29367b53a8f238fac5f889e088ac0ff8a996). Missing sources go under build/rive and build/plugin. Set RNQNX_RIVE_RUNTIME and RNQNX_RIVE_QT to absolute paths to use existing copies. The script compiles the QPainter files directly. It does not install a system plugin.

To enable the component in a playground or consumer build, add these flags to its existing configure command.

```sh
-DRNQNX_ENABLE_RIVE=ON \
-DRNQNX_RIVE_RUNTIME="$PWD/build/rive" \
-DRNQNX_RIVE_QT="$PWD/build/plugin" \
-DRNQNX_RIVE_ASSETS="$PWD/build/rive/tests/unit_tests/assets/ball_test.riv"
```

Use a semicolon-separated list of trusted, absolute paths. Each file is bundled under its unique filename in `:/rnqnx-rive/`. Filenames accept letters, digits, hyphens and underscores, followed by `.riv`. The limit is 8 MiB per file. Include both MIT notices from THIRD_PARTY_NOTICES.md when distributing the renderer.

```tsx
import { RiveView } from '@rn-qnx/react-native-qnx/qt';

<RiveView
  source="ball_test.riv"
  artboard="Artboard"
  stateMachine="State Machine 1"
  style={{ width: 240, height: 240 }}
  onReady={({ scene }) => console.log(scene)}
  onError={({ message }) => console.error(message)}
/>;
```

Choose an animation or a state machine by name. Without either prop, the runtime picks the default scene and supports static artboards. Set `paused` to freeze playback. Supply named boolean or numeric state machine values through `inputs`. Omitted input keys keep their current values. For a trigger, pass `trigger={{ name: 'Trigger 1', sequence: 1 }}` and increment the sequence for each firing. Use names present in the selected asset. The trigger is deduplicated per loaded scene. A failed scene or input replacement clears the previous frame.

The item centers the artboard with aspect fit. Its timer requests updates every 33 ms while mounted and visible. The raster image is capped at 2048 pixels on its longest side. The item maps Qt primary pointer events back to artboard coordinates. Physical R1 touch and wheel behavior still need testing. Text shaping, Yoga layout, audio, embedded scripts, remote assets, full Rive data binding and GPU acceleration are outside this build. This is a QNX component and does not implement the full @rive-app/react-native API. That package at 0.5.20 requires Nitro Modules >=0.35.10 and <0.38. This integration keeps the repository's Nitro 1.x pin and uses React Native 0.88.1 Fabric codegen.

## R1 qualification

The current Marathon R1 setup uses Qt offscreen with the software backend. The standalone test uses that setup at 480 × 640. It embeds the test assets and needs no Metro connection. To cross-compile in a working QNX SDP shell, set QNX_QT and QT_HOST_PATH, then run `bash scripts/check-rive.sh qnx`. This creates build/rive-qnx/rnqnx_rive_test without changing an image. Include the executable in a separate test environment with the matching Qt runtime, offscreen plugin and writable capture directory.

```sh
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR=1 \
  ./rnqnx_rive_test /dev/shmem/rive-item.png
```

Require exit 0, a changing frame and a valid capture. The test reports the Qt backend. The offscreen capture alone does not establish panel output, input delivery or GPU use. The current R1 image has no remote app loader. No boot slots are modified by the test.

To roll back, remove RiveView from the entry, disable RNQNX_ENABLE_RIVE and rebuild. The default build does not fetch either dependency.

For a combined Reanimated and Rive capture, add `--screenshot-settle-ms 6500` to the existing playground screenshot command. The runner pumps the initial React work first. The optional interval is 0–10000 ms and defaults to zero. Include QtQuick.Shapes in the target runtime for Fabric views. The standalone item can pass without it.

On the host, run `bash scripts/check-rive-capture.sh LOG PNG` on the original playground screenshot and its log. The check rejects mount and rendering errors even if the ready event fired. For the standard 640 × 480 `rive-fixture.js` capture, run `rnqnx_rive_test --verify-fabric PNG` as well. The host script runs both checks. The pixel check decodes the PNG and counts the blue interior of the ball inside the centered artboard. Exit 20 means wrong dimensions or an unreadable header, 21 a decoding failure and 22 an unexpected pixel count.

Run this pixel check before rotating the capture. The combined animation fixture has a smaller artboard and a different pixel count. See the [ARM64 QNX guest evidence](../../../docs/evidence/r1-graphics-qnx-vm-2026-12-17/README.md).
