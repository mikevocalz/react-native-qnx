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
