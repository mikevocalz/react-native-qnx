<div align="center">

# react-native-qnx

**React Native on QNX, rendered through Fabric, Hermes, Yoga and Qt Quick.**

[Documentation](https://mikevocalz.github.io/react-native-qnx/)

[![SDK 59 validation](https://github.com/mikevocalz/react-native-qnx/actions/workflows/sdk59-validation.yml/badge.svg)](https://github.com/mikevocalz/react-native-qnx/actions/workflows/sdk59-validation.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![QNX SDP 8.0.5](https://img.shields.io/badge/QNX%20SDP-8.0.5-black)
![React Native 0.89.1](https://img.shields.io/badge/React%20Native-0.89.1-61dafb)
[![Release: v1.0.0](https://img.shields.io/badge/release-v1.0.0-2ea44f)](https://github.com/mikevocalz/react-native-qnx/releases/tag/v1.0.0)

![The component gallery app in a QNX window on a Raspberry Pi 400 desktop, with a sidebar of Components, Advanced, Documents, Controls and More tabs](docs/evidence/pr149-pi400-run2-2026-11-19/gallery-first-screen.png)

<sub>The gallery app on a Raspberry Pi 400, 1024x768, from the [PR 149 run 2 receipt](docs/evidence/pr149-pi400-run2-2026-11-19/README.md).</sub>

</div>

## What it is

react-native-qnx is an out-of-tree React Native platform for QNX. JavaScript runs on Hermes, Fabric
and Yoga lay out the views, and a Qt Quick mounting layer draws them through QNX Screen.

v1.0.0 was released on 2026-12-17 as tag
[`v1.0.0`](https://github.com/mikevocalz/react-native-qnx/releases/tag/v1.0.0) (commit `edb95151`, candidate CI
[run 50055752350](https://github.com/mikevocalz/react-native-qnx/actions/runs/50055752350), 28 of 28 jobs) for React Native 0.88.1 on QNX
SDP 8.0.5. It is qualified on a
Raspberry Pi 400 running a custom BCM2711 QNX 8.0.5 image. Read the
[release notes](docs/v1/release-notes.md) and the [release gates](docs/releases/v1-readiness.md):
ten passed, and the owner waived `cold-boot` because the Pi 400 cold boots were not captured.

The packages are not on npm yet; the CLI and templates run from a checkout of this repository. Expo
Go does not run on QNX, and no stock Raspberry Pi 4 or Pi 5 (QSTI) result exists.

## Runs on the Rabbit R1

On the R1, Marathon's shell loads `librnqnx-embed.so` with `dlopen()` and mounts your React Native
app in its own process, inside a Qt Quick item it owns. There is no separate window or process. The
shell lends the app its photo store, camera, hardware controls and settings through a C table
(`rnqnx_embed_host.h`).

Proven on an R1 on 2026-12-30 (Marathon build `cb2b8b6f`,
[PR #384](https://github.com/mikevocalz/react-native-qnx/pull/384)):

- The shell loaded `librnqnx-embed.so` in its own process.
- The Settings app, built with expo-router, opened and scrolled by touch.
- The Camera app opened and saved a photo.

Built and host-tested, not yet checked on the device: the live camera preview frame rate,
hardware back from the side button, Photos albums and the cellular states.

From a checkout with `pnpm install --frozen-lockfile` done, an app goes from nothing to a
bytecode bundle the shell can mount in four commands:

```bash
node packages/react-native-qnx-cli/src/bin.mjs project create --project ../hello-r1 \
  --app-id org.example.hello --name Hello --component-name HelloR1 --with-marathon
cd ../hello-r1 && pnpm install
pnpm bundle:marathon   # Metro, platform marathon -> build/marathon/app.bundle.js
"$(node -p "require('path').join(require.resolve('hermes-compiler/package.json', {paths:[require.resolve('react-native/package.json')]}), '..', 'hermesc', process.platform === 'darwin' ? 'osx-bin' : 'linux64-bin', 'hermesc')")" \
  -O -emit-binary -out build/marathon/HelloR1.hbc build/marathon/app.bundle.js
```

The compiler is the pinned `hermes-compiler` 260318099.0.9, which writes Hermes bytecode 99, the
version the library reads. Pack `HelloR1.hbc` into the store with a manifest whose `reactNative`
block names the bundle and the `HelloR1` component, then flash; Marathon-Shell documents both in
`platforms/rabbit-r1/qnx/docs/RN-APPS.md`.

The guide, [Marathon on the Rabbit R1](https://mikevocalz.github.io/react-native-qnx/docs/how-to/marathon-rabbit-r1),
covers the host services (`MediaLibrary` with albums and favourites, `PhotoEditor`, `MediaInput`,
the `MarathonCameraPreview` view, `ShellSettings`, Wi-Fi, Bluetooth, cellular status and
`CalendarStore`),
hardware back through `BackHandler`, expo-router with `expo-router/js-stack`, building the library
for QNX with `qcc`, the embed host tests and what to check when an app does not open.

[Rabbit R1 bring-up](docs/getting-started/rabbit-r1.md) keeps the stock firmware findings.

## Quick start (host preview)

This path runs on a Mac or Linux machine and needs no QNX SDP and no board. It builds the host
renderer, so the first CMake configure downloads and compiles Hermes, folly and Boost, which takes a
while. It proves your JavaScript bundles and renders. It does not prove anything about QNX.

You need Node 26 or newer, pnpm 12.26.0, CMake, Ninja and Qt 6.12.0 or newer
([toolchain notes](docs/toolchain.md)).

```bash
npm install -g pnpm@12.26.0   # or: npm install --prefix ~/pnpm12 pnpm@12.26.0, then see the note below
git clone https://github.com/mikevocalz/react-native-qnx.git
cd react-native-qnx
pnpm install --frozen-lockfile
pnpm qnx init dashboard
pnpm install --no-frozen-lockfile
pnpm qnx bundle-qnx --app dashboard --out build/dashboard.bundle.js
cmake -S . -B build/playground -G Ninja -DCMAKE_BUILD_TYPE=Debug -DRNQNX_BUILD_HERMES=ON
cmake --build build/playground --target rnqnx_playground_host
./build/playground/bin/rnqnx_playground_host --bundle build/dashboard.bundle.js
```

If you install pnpm into a prefix instead of globally, put it first on your PATH
(`export PATH=~/pnpm12/node_modules/.bin:$PATH`) and run
`node ~/pnpm12/node_modules/pnpm/install.js` once. npm blocks pnpm's install script, so
`pnpm` works from your shell but Node programs that start it with `spawnSync`, such as
`pnpm test:js`, fail with `ENOEXEC` until that script has run.

Append `-platform offscreen --screenshot build/dashboard.png` to the last command for a headless
capture. Run `pnpm qnx doctor` to see which QNX prerequisites your machine lacks.

To build your own app and run it on a Pi 400, follow
[Your first app on a Raspberry Pi 400](docs/getting-started/first-app-on-pi400.md). It goes from
a clean Ubuntu 24.04 host to a window on the board, and every command in it was run in order.
Board bring-up is in [the Pi 400 guide](docs/getting-started/raspberry-pi-400.md). For a stock Pi 4 or Pi 5 on QSTI 0.5.0 build 50, see
[the QSTI guide](docs/getting-started/raspberry-pi-today.md).

## Status

Each row comes from [`docs/component-support.json`](docs/component-support.json). Host is the result
of the host renderer and JavaScript host tests: `supported` means the behavior in the notes is
tested, `partial` lists what is missing, and `no-op` is an intentional no-op on QNX. Pi 400 `scoped`
means a linked receipt shows that scenario on the board; it is the strongest device status the
matrix uses. Every component also ran by touch, pointer or keyboard on the v1 candidate on
2026-12-16 ([receipt](docs/evidence/pi400-touch-2026-12-16/README.md)), apart from QtVideo and
QtAudio, which that build left out. No row has stock Pi 4 QSTI evidence. See
[component support](docs/component-support.md) for the behavior and limits of each row.

<!-- generated:component-summary:start -->

| Component                  | Host      | Pi 400 |
| -------------------------- | --------- | ------ |
| `View`                     | partial   | scoped |
| `Text`                     | partial   | scoped |
| `Image`                    | supported | scoped |
| `ScrollView`               | supported | scoped |
| `TextInput`                | partial   | scoped |
| `Pressable`                | supported | scoped |
| `FlatList`                 | supported | scoped |
| `VirtualizedList`          | supported | scoped |
| `SectionList`              | supported | scoped |
| `VirtualizedSectionList`   | supported | scoped |
| `Button`                   | supported | scoped |
| `TouchableOpacity`         | supported | scoped |
| `TouchableHighlight`       | supported | scoped |
| `TouchableWithoutFeedback` | supported | scoped |
| `ImageBackground`          | supported | scoped |
| `KeyboardAvoidingView`     | no-op     | scoped |
| `ActivityIndicator`        | supported | scoped |
| `RefreshControl`           | supported | scoped |
| `Modal`                    | supported | scoped |
| `SafeAreaView`             | supported | scoped |
| `Switch`                   | supported | scoped |
| `StatusBar`                | no-op     | scoped |
| `QtVideo`                  | supported | scoped |
| `QtAudio`                  | supported | scoped |

<!-- generated:component-summary:end -->

Modules outside that table, with their device evidence. Run 2 used a build with Worklets,
Reanimated, Gesture Handler, Qt SVG and RNSVG on.

- Reanimated, with Worklets: `withSpring` ran to its end state and the UI frame counter advanced.
  [Run 2 receipt](docs/evidence/pr149-pi400-run2-2026-11-19/README.md), `22039ec`.
- Gesture Handler: pan with release and double-tap ([run 2](docs/evidence/pr149-pi400-run2-2026-11-19/README.md)); a single tap and a swipeable list ([run 1](docs/evidence/pr149-pi400-run1-2026-11-19/README.md)). Both at `22039ec`.
- `react-native-svg` 15.16.0: fill rules, gradients, filters, patterns, text and touch targets.
  Same receipt, `22039ec`.
- `expo-image`: animated GIF start and stop, and the resize and API card ([2026-11-13 receipt](docs/evidence/expo-image-device-2026-11-13), `df434d5`). Animated WebP frames and the resize card with `startAnimating` are in the [run 2 receipt](docs/evidence/pr149-pi400-run2-2026-11-19/README.md), `22039ec`.
- Keyboard: Escape closed a Modal and the drawer, and a held Down key moved a focus ring. The
  key events were synthetic Screen events, not a USB keyboard. Same receipt, `22039ec`.
- Software keyboard on Marathon (Linux/Wayland): a focused `TextInput` asks Qt's input method for
  the panel, the host emits `keyboardWillShow`/`DidShow`/`WillHide`/`DidHide` with the covered
  rectangle, and `KeyboardAvoidingView` is React Native's own, so `behavior`,
  `keyboardVerticalOffset` and `enabled` apply. Host and CI tests only; it has not run on a
  Marathon device or against Marathon-Shell's keyboard
  ([details](docs/component-support.md#software-keyboard-on-marathon)). The QNX image has no
  software keyboard, so `KeyboardAvoidingView` stays a no-op there, as the table says.
- Audio: no component named QtAudio exists in the code. QtVideo plays audio files through Qt AudioOutput, and run 2 did not build it in.
  [Media receipt](docs/evidence/media-2026-11-13.md), `1a9e181`.

## Requirements

- Host for JavaScript work: macOS or Linux, Node 26 or newer, pnpm 12.26.0.
- Host renderer: Qt 6.12.1 LTS for development and CI (minimum Qt 6.12.0, the `find_package(Qt6 6.12.0 ...)` floor in `CMakeLists.txt`), CMake and Ninja. On Ubuntu, full-renderer builds with Qt 6.12.1 Multimedia also need the VA-API libraries (`libva2` and `libva-drm2`). The quick start commands were run on macOS with Qt 6.12.0, CMake 4.4.5 and Ninja 1.13.2 ([receipt](docs/evidence/quickstart-host-2026-11-19.md)).
- QNX cross-builds: an x86-64 Linux host (Ubuntu 24.04 is the canonical one) with a licensed QNX SDP
  8.0.5, because SDP 8.0 ships Linux and Windows host tools only. `pnpm qnx doctor` reports gaps.
- Target: a Raspberry Pi 400 on a custom BCM2711 QNX 8.0.5 image, or a stock Pi 4 or Pi 5 on QSTI
  0.5.0 build 50 (no results recorded for the stock images). Qt for the target is built from open
  source ([ADR-0013](docs/adr/0013-open-source-qt.md)).
- Rabbit R1: apps run inside Marathon's shell through `librnqnx-embed.so`, built for QNX
  aarch64le with `-DRNQNX_BUILD_EMBED=ON -DRNQNX_EMBED_R1_PROFILE=ON` against the image's Qt
  6.12.0 ([guide](https://mikevocalz.github.io/react-native-qnx/docs/how-to/marathon-rabbit-r1)).

## Expo and the prebuilt runner

Expo SDK 59 is pinned, and development builds replace Expo Go
([ADR-0006](docs/adr/0006-expo-dev-builds.md)). An app uses the Expo steps with `rnqnx` for
the QNX target ([ADR-0026](docs/adr/0026-expo-commands-for-out-of-tree-platforms.md)):

```bash
node packages/react-native-qnx-cli/src/bin.mjs create ../my-app
cd ../my-app && pnpm install
pnpm prebuild:qnx               # rnqnx prebuild: bundle, native-app.json, icons
# After configuring a board with a compatible runner:
pnpm qnx
```

For an existing Expo app, run `rnqnx project add-qnx --project ../my-app --app-id org.example.notes --dry-run`
from the checkout using the CLI path above. Review the plan, repeat without
`--dry-run`, then install dependencies in the app. Existing `start` scripts stay intact.
The development command requires a runner matching both React Native and Nitro.

See [the app commands](docs/getting-started/cli-commands.md),
[creating an Expo project](docs/getting-started/expo-project-create.md) and
[adding QNX to an existing app](docs/getting-started/expo-add-to-existing.md). Nothing is on npm
yet; [publishing](docs/releases/npm-publishing.md) waits for the owner.

`pnpm qnx runner fetch` downloads and checksum-verifies a prebuilt development runner from a
manifest, by default the
[`runners-0.1.0-rc.1`](https://github.com/mikevocalz/react-native-qnx/releases/tag/runners-0.1.0-rc.1)
prerelease (Pi 400, macOS arm64, Linux x86-64). Those runners are built for React Native 0.88.1 and
Nitro nightly 141. Apps created from this checkout use 0.89.1 and nightly 145, so the CLI refuses
them until a newer runner release is published
([procedure](docs/releases/publish-runner-release.md),
[ADR-0018](docs/adr/0018-runner-hosting-and-sdp-boundary.md)).

## How it works

```text
React app (JS)  ->  Metro bundle, run by Hermes
Fabric shadow tree  ->  Yoga layout
Qt Quick mounting layer  ->  Qt Quick items, drawn by Qt
Qt QPA on QNX Screen  ->  the display
Nitro Modules  ->  native APIs from JS
```

Read the [architecture decisions](docs/adr/index.md) and the
[delivery plans](docs/platform-modernization/README.md).

## Known gaps

- `cold-boot` is waived, not passed: v1 makes no claim about repeatable cold boot until 20 cycles
  are captured on the Pi 400 ([gate record](docs/releases/v1-readiness.md)).
- Every component result comes from one Pi 400. Stock Pi 4 and Pi 5 (QSTI) are unproven. The R1
  results are the three owner checks listed under [Runs on the Rabbit R1](#runs-on-the-rabbit-r1).
- `View`, `Text` and `TextInput` are `partial`: non-uniform borders collapse to the top edge,
  `transformOrigin`, skew, perspective and matrix transforms are not applied, children are not
  clipped to rounded corners, the optional Qt accessibility bridge has no QNX screen reader, inline views in
  `Text` lay out at zero size, and no IME or software keyboard exists on the QNX image.
- 1920x1080 is unproven on current builds. The Pi ran at 1024x768 because its monitor EDID is
  unreadable. An earlier 2026-11-07 Hello World capture is 1920x1080.
- Two touch contacts reached React at once on the Pi 400, injected through QNX Screen's input
  layer; no touchscreen panel was attached. Pinch and Rotation pass [host tests](docs/reanimated-gesture-handler-qnx.md#gesture-handler) and still need
  device validation. Native and Hover are unimplemented. The opt-in JS-thread suite passed on the Pi 400, including resize
  while JS was blocked. That does not qualify every gesture under JS load.
- A real USB keyboard held down is unproven.
- Video and Audio cards do not run in the current showcase build, because QtVideo was off in it.
  The Pi 400 image has no HDMI audio driver.
- The Nitro Pi 400 receipts (2026-11-07) ran Nitro `1.0.0-alpha.nightly.105.g69d365fc9b18`. The pin is nightly 145, and the Nitro device result was not rerun on it.
- Device performance was measured on one Pi 400 on 2026-12-08
  ([evidence](docs/evidence/pi400-v1-qualification-2026-12-08/README.md)): all six ADR-0025
  ceilings pass for Hello World and the 1,000-row list. Host timings still do not predict
  QNX numbers.
- `RemoteImageCard` load times of 154149 ms and 618203 ms in run 2 are unexplained.
- The December Pi 400 run logged Modal `onRequestClose` for injected Escape on nested modals.
  Tab traversal and wheel scrolling inside those modals did not respond to the injected input.
- Hosted CI covers Linux host builds and source checks. It does not cross-build for QNX or run on a
  device ([required checks](docs/releases/required-checks.md)).

## Dependencies

<!-- generated:dependencies:start -->

| Component              | Pinned / resolved version         |
| ---------------------- | --------------------------------- |
| reactNative            | `0.89.1`                          |
| react                  | `19.3.0`                          |
| expo                   | `59.0.7`                          |
| metro                  | `0.88.2`                          |
| reactNativeMetroConfig | `0.89.1`                          |
| babelPresetExpo        | `59.0.6`                          |
| nitroCore              | `1.0.0-nightly.145.g8bde43445887` |
| nitroModules           | `1.0.0-nightly.145.g8bde43445887` |
| nitrogen               | `1.0.0-nightly.145.g8bde43445887` |
| typescript             | `7.1.2`                           |
| codegenTypescript      | `6.0.2`                           |
| node                   | `>=26.0.0`                        |
| packageManager         | `pnpm@12.26.0`                    |
| expoModulesCore        | `59.0.6`                          |
| expoMetro              | `58.1.1`                          |
| expoMetroConfig        | `59.0.6`                          |
| hermesCompiler         | `260318099.0.9`                   |
| hermesSource           | `hermes-v260318099.0.9`           |

<!-- generated:dependencies:end -->

## Docs, contributing, license

[Evidence gallery](docs/v1/evidence-gallery.md), [v1 documentation](docs/v1/README.md),
[compatibility matrix](docs/getting-started/compatibility-matrix.md),
[CLI commands](docs/getting-started/qnx-cli.md), [current state](docs/handoff/CURRENT_STATE.md),
[contributing](CONTRIBUTING.md), [security policy](SECURITY.md) and the
[premium-component policy](docs/policy/premium-components.md).

Repository code is [MIT](LICENSE). Dependencies keep their own terms: see
[third-party notices](THIRD_PARTY_NOTICES.md) and [packaging](docs/packaging.md).

Built on [React Native](https://reactnative.dev), [Hermes](https://hermesengine.dev),
[Yoga](https://www.yogalayout.dev), [Qt](https://www.qt.io), [Nitro Modules](https://nitro.margelo.com),
[Expo](https://expo.dev) and [QNX](https://www.qnx.com/developers/docs/8.0/).
