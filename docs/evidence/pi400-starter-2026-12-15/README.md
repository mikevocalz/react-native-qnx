# External Expo Router starter on Pi 400

December 15, 2026. Field Notes was created outside the platform checkout on
macOS with Node 26 and pnpm 12.26.0. It ran on the QNX 8 Pi 400 custom
BCM2711 image with the public Qt 6.12.0 build, at 640 × 480. Input came
from injected Screen events.

## Reproduce the source and identity checks

Run from the platform checkout with its dependencies installed. Use a new
directory and the matching Hermes compiler (260318099.0.5, HBC 99).

```sh
app="$PWD/../field-notes"
cli=packages/react-native-qnx-cli/src/bin.mjs
node "$cli" project create --project "$app" --app-id org.example.fieldnotes --name "Field Notes"
(cd "$app" && pnpm install --strict-peer-dependencies && pnpm peers check &&
  pnpm install --frozen-lockfile --strict-peer-dependencies && pnpm run bundle:qnx)
"$HERMESC" -emit-binary -O -out "$app/build/qnx/app.hbc" "$app/build/qnx/app.bundle.js"
node "$cli" project prepare-native --project "$app" --bundle build/qnx/app.hbc
cp "$app/build/qnx/native-app.json" "$app/first.json"
node "$cli" project prepare-native --project "$app" --bundle build/qnx/app.hbc
cmp "$app/first.json" "$app/build/qnx/native-app.json"
```

The first install selected Expo CLI 58.1.25 and Router Server 58.0.27.
That server required Metro runtime ^58.0.19 while the app pins 58.0.18.
Using the repository's locked CLI 58.1.23 and server 58.0.25 on those two
dependency edges fixed the clean install. Both strict installs succeeded
and pnpm reported no peer issues. Repeating preparation changed no bytes.

The first app started with an ExponentConstants warning. The fixed starter
includes expo-constants 58.0.16 and the platform's 0.1.0 native package.
The descriptor discovered `rnqnx::expo::constants::registerModule` and CMake
built and linked `expo_constants_qnx`. The warning disappeared on the Pi.

## Native build and app switching

The Linux QNX SDP 8.0.5 build reused a copy of an existing Release build
tree with updated consumer CMake files, launcher and affected native
sources. It configured `RNQNX_CONSUMER_CONFIG` from the prepared descriptor
and enabled Expo modules, native UI, window chrome and input lifecycle.
Ninja built `rnqnx_consumer_app`. The CLI deployment helper transferred
the payload to a separate user directory. The executable, HBC bundle,
lean Hermes library and ten icons matched the [host hashes](payload.sha256).
The generated guarded script ran there. No desktop entry was installed.

- On this image the default pidin name field cut `org.example.fieldnotes`
  to `example.fieldnotes`. The wide field retained the full ID.
- Before the fix the default starter skipped the manager handshake. It
  logged 640 × 480 and acknowledged restore while remaining hidden. With
  the fix it opened at 640 × 424 without an explicit initial size. The
  taskbar occupied the remaining 56 pixels.
- Select Controls, minimize from the taskbar and run the guarded launcher
  again. [The restored frame](wm-return.png) has the same SHA-256 as the
  frame before minimizing. The [log](processes.txt) shows one process,
  PID 66060322, and the restore event.
- Minimize again and open [QNX Components](wm-both.png). Select
  [Field Notes](wm-selected.png) on the taskbar. Controls remained
  selected. The manager used the executable ID and a monogram for the
  uninstalled tile. The gallery used its installed name and icon.
  Closing both apps left Screen, HID, the manager and the launcher running.

The host window suite passed 19 of 19 tests with ASan and UBSan, including
the no-size restore regression at both scale factors. This run used a
clean app directory with an existing native toolchain and build cache.
It does not qualify a clean developer machine, published runner download,
Fast Refresh, physical input, MarathonOS or a stock Pi 4 QSTI.

## Frame pacing

The Pi runs a 640 × 480 display at a reported 60 Hz with a 56-pixel
taskbar. The original resize test expected the manager to allow 777 × 533.
A diagnostic recorded a 640 × 424 window, a 640 × 380 child below the
44-pixel title bar and matching JavaScript layout and Dimensions values.
The test now negotiates the QNX work area and issues two distinct requests
within it. It checks the exact requested sizes. On larger displays and
the offscreen host the requests remain 733 × 509 and 777 × 533.

The Field Notes executable for this comparison had SHA-256
`f8e63fda8ba0e7aebc8e563996f799dcd19dcce4d4bfd15975637de71f222c1d`.
I ran the same bundle with the same plugin and separate processes using
`QT_LOGGING_RULES=qt.scenegraph.time.renderloop=true;qt.scenegraph.general=true`.
From Home, tap Controls, Home and Controls with 600 ms between presses.
After the last press wait 780 ms. Count the completed render log entries
between the two reads and take medians from that range. Each trial reached
[Controls](paced-controls.png). The timer trial also opened and dismissed
the drawer after the measured sequence.

| Launch option             | Samples | Median frame duration | Median swap | Swaps above 100 ms |
| ------------------------- | ------: | --------------------: | ----------: | -----------------: |
| Default                   |      13 |                205 ms |      205 ms |                 13 |
| `QSG_NO_VSYNC=1`          |      65 |                  1 ms |        1 ms |                  0 |
| `RNQNX_PI_FRAME_PACING=1` |      67 |                 16 ms |        1 ms |                  0 |

These are Qt measurements, including any wait on the render thread.
Neither sample count nor swap time measures presented frame rate. The
timer spaces render starts and avoids the 200 ms swap stalls seen here.
It remains opt-in. Power, tearing and sustained video playback under this
option have not been qualified.

### Empty surfaces and input during blocked JavaScript

The first paced build reported 12 passes with 12 asynchronous errors
during teardown. Lean Hermes could not evaluate the source string used to
install the empty surface's stop hook. The replacement installs the
fallback directly through JSI. A new regression checks that an existing
hook still receives the correct surface ID on both runtime paths.

The Linux build enabled `RNQNX_BUILD_JS_THREAD_QNX_TEST` and used
`RNQNX_JS_THREAD_TEST_HERMESC` for all 23 fixtures. The rebuilt executable
had SHA-256 `e1353f283c12adfba98eefd51b30662d5646692f5cea99017f275ed78191401b`.
The [filtered Pi logs](thread-results.txt) cover two complete runs with
`RNQNX_PI_FRAME_PACING=1` followed by a run with the variable unset.
All three had zero JavaScript task errors. Both paced runs passed all
13 tests, including a 220 ms pan while JavaScript was blocked for five
seconds. The default passed 12 of 13. Its pan still exceeded 500 ms.

Run from the staged test directory with the executable, lean Hermes
library, matching bytecode in `scripts` and the public Qt runtime.

```sh
qt=/data/qt612-qual
gfx=/data/pi400-graphics-compat
export LD_LIBRARY_PATH="$PWD:$qt/lib:$gfx/lib/dll:$gfx/usr/lib:$gfx/usr/lib/graphics/rpi4-drm:/usr/lib"
export QT_QPA_PLATFORM=qnx:no-fullscreen QT_QPA_PLATFORM_PLUGIN_PATH="$qt/plugins/platforms"
export QT_PLUGIN_PATH="$qt/plugins" QML_IMPORT_PATH="$qt/qml" QML2_IMPORT_PATH="$qt/qml"
export RNQNX_JS_THREAD_SCRIPTS="$PWD/scripts" QT_FORCE_STDERR_LOGGING=1
RNQNX_PI_FRAME_PACING=1 ./qt_react_host_js_thread_qnx_test
```

With the stop hook fix, the rebuilt Field Notes executable had SHA-256
`22f6e343ae16df91208f7a1f4e10332a43ba37eb07e6b228f8da511925edfae8`.
It repeated the three-tab sequence above, reached Controls in a 640 × 424
window and closed. No desktop or startup setting selects the timer.
