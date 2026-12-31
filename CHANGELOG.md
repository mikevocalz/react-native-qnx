# Changelog

All notable changes will be documented here. Package-specific changelogs begin
when package manifests and independent release units are created.

## Unreleased

### Added

- Docs: "Marathon on the Rabbit R1" (docs-site how-to and a README section)
  takes an app from `project create --with-marathon` to a Hermes bytecode 99
  bundle the R1 shell mounts through `librnqnx-embed.so`, and covers the host
  services, hardware back, expo-router with `expo-router/js-stack`, the QNX
  library build, the embed host tests and troubleshooting.

- `rnqnx run desktop` previews an app in a window on a Mac or Linux computer,
  with Fast Refresh and without the QNX SDP or a board. It downloads the host
  runner published for the app's React Native version, checks it and starts
  Metro. New apps get a `desktop` script (docs/getting-started/cli-desktop.md).

- `project add-qnx` shares the new app development and prebuild scripts and
  preserves custom `start` commands in existing Expo apps.

- New `rnqnx project create` apps include `.agents/skills/rnqnx/SKILL.md`
  with installation, bundling and runner troubleshooting steps.
- `scripts/check-qnx-binary-hardening.sh --tree <dir>` checks every ELF
  executable and shared library under a directory. The public-source Qt
  scripts now run it with `--require-fortify` on every file they produce for
  the Pi: the staged Qt runtime (`audit-and-stage.sh`), the app and the Hermes
  libraries (`build-app-qnx.sh`) and `libQt6WebSockets`
  (`build-websockets-qnx.sh`). `--allow-runpath` accepts the DT_RUNPATH
  `/data/qt612-public/lib` these builds write and nothing else.
  `--stack-protector-build` accepts qchecksec's "Canary unknown" for a file
  only when every compile command that builds it, read from ninja, has
  `-fstack-protector-strong`; five small QML plugins need it.

- Opt-in Qt input controls for standalone QNX and Linux preview hosts, all off
  by default: an in-app Qt Quick keyboard (`RNQNX_ENABLE_CUTE_KEYBOARD`, from a
  hash-pinned CuteKeyboard archive), a Qt Quick file picker and local file
  drops (`RNQNX_ENABLE_QT_DOCUMENTS`, JS in
  `@rn-qnx/react-native-qnx/qt/documents` over the `QnxDocuments` Nitro v1
  class, with JavaScript on the GUI thread or its own thread; the option
  needs the owned Nitro Qt dispatcher) and stylus pressure and tilt for
  views marked `nativeID="rnqnx-tablet-surface"` (`RNQNX_ENABLE_TABLET_INPUT`).
  A host holds at most 64 drop targets, and presses pass through a drop
  target to the views under it. Linux/Wayland Qt host builds never
  include the keyboard or the document adapter, so the shell keyboard keeps the
  input panel and the Keyboard events; a build that sets both stops at compile
  time. Host and CI tests with offscreen Qt only; no device run
  (docs/qt-cute-keyboard.md, docs/qt-community-controls.md,
  docs/qt-tablet-input.md).

- Linux/Wayland Qt host: a focused `TextInput` asks Qt's input method for the
  shell's software keyboard, and focus leaving every field, as `blur()` and
  `Keyboard.dismiss()` cause, hides it. The host emits `keyboardWillShow`,
  `keyboardDidShow`, `keyboardWillHide` and `keyboardDidHide` with the part of
  the surface the keyboard covers, and that platform's `KeyboardAvoidingView` is
  React Native's own, so `behavior`, `keyboardVerticalOffset` and `enabled`
  apply. Host and CI tests only; it has not run on a device or against the
  shell's keyboard (docs/component-support.md, software keyboard section). The
  QNX image has no software keyboard, and QNX behavior is unchanged.
- Linux/Wayland Qt host: the keyboard rectangle now arrives. The launcher
  entry generator writes a key that tells the shell the app makes room for the
  keyboard itself. With the shell revision this is checked against
  (`ca15a475`), the shell then keeps the window's size and reports the part the
  keyboard covers, in the window's own pixels, so `KeyboardAvoidingView` moves
  by the keyboard's height. An entry without the key still gets a shrunk window
  and a zero-height keyboard, never both. Shell source, host and CI tests only;
  no device run (docs/component-support.md, software keyboard section).
- `TextInput` passes `keyboardType`, `secureTextEntry`, `autoCapitalize` and
  `autoCorrect` to Qt as input method hints, and `returnKeyType` as a
  single-line field's enter key type.

- Boards can be saved by name with `rnqnx devices`. The default board and its
  runner are used when `rnqnx run qnx` gets no options, and `runner install`
  saves the runner's directory (docs/getting-started/cli-devices.md).

### Changed

- `rnqnx start` serves React Native's inspector proxy: `j` opens React Native
  DevTools for a connected app, `m` opens the developer menu as in Expo CLI (as
  well as `d`) and `?` lists the keys.

- The host Qt floor is now Qt 6.12.0, up from 6.11.1. Every
  `find_package(Qt6 ...)` in the root, `cmake/`, `native/` and `tests/` CMake
  projects asks for 6.12.0, and `scripts/doctor.sh` warns below it. This
  matches the Qt 6.12.1 that CI installs and the public Qt 6.12.0 QNX runtime.
  A host with Qt 6.11.x must upgrade before it configures the Qt targets.
  The Alpine VM run of the Wayland shell host used Qt 6.11.1 and has not been repeated at 6.12.

### Fixed

- `Pressable` rows work after their list has scrolled. The scroll offset now
  reaches the ScrollView's Fabric state, so `measure()` and
  `measureInWindow()` report where a child is on screen. Before, they
  reported its position from before the scroll, and a tap on a scrolled row
  sent `onPressIn` and `onPressOut` but never `onPress`.

- A ScrollView hidden with `display: 'none'` and shown again sends `onScroll`
  and its drag and momentum events again. React Native deletes a hidden
  subtree's native views and creates them again under the same tags, and the
  new view was never connected. The same gap is closed for TextInput events
  in builds without `RNQNX_ENABLE_TEXT_INPUT_CONTRACT`.

- Images from packages load from the dev server in pnpm apps. pnpm's directory
  names contain `+`, which Metro read as a space, so LogBox's icons and other
  package images were a 404 in development.

- `scripts/qt-public/build-websockets-qnx.sh` links `libQt6WebSockets` with
  the install DT_RUNPATH `/data/qt612-public/lib`, as the QtSvg and image
  format builds already did. Before, it carried
  `$QT_PUBLIC_BUILD/qnx-build/qtbase/lib:`, a build-host path and an empty
  entry, which the loader reads as the current directory. The Pi 400 runner
  archive carries this library, so runners packed from an earlier build should
  be repacked.
- The public-source Qt 6.12.0 build for QNX AArch64 compiles
  `qtbase/src/corelib/global/qsimd.cpp` with FORTIFY. Upstream undefines
  `_FORTIFY_SOURCE` in that file for x86, which left an unchecked `printf`
  import in `libQt6Core`; `qtbase-qnx-qsimd-fortify.patch` keeps the undef off
  AArch64 only. The Qt runtime needs a rebuild to pick it up.
- QNX AArch64 Release builds made with `vnext/cmake/qnx-aarch64le.toolchain.cmake`
  (the `qnx-aarch64-release` preset) and with
  `scripts/qt-public/build-app-qnx.sh` now compile every target with
  `-D_FORTIFY_SOURCE=2`. Before, only targets that link Qt got it, through
  `Qt6::Platform`. `rnqnx_g0_cxx20_probe` and `rnqnx_playground` link no Qt,
  and imported `printf` and `fprintf` instead of `__printf_chk` and
  `__fprintf_chk` (cross-build with SDP 8.0.5, 2026-12-24; no device run).

- `Modal` `onShow` now fires once when the modal enters the window, and
  `onDismiss` fires after the commit that hides it. Before, neither callback ran
  on QNX.
- `RefreshControl` draws a spinner row at the top of its `ScrollView` while
  `refreshing` is true. Before, it drew nothing.
- New host tests cover `TouchableHighlight`, `TouchableWithoutFeedback`,
  `VirtualizedSectionList`, `SafeAreaView` inset changes, `QtVideo` control-bar
  clicks and audio-only playback. The host-renderer workflow now fails instead of
  skipping when Qt Multimedia cannot play.

## 1.0.0 - 2026-12-17

First release, tagged `v1.0.0` on `edb95151`, for React Native 0.88.1 on QNX SDP 8.0.5, qualified on a
Raspberry Pi 400 with a custom BCM2711 image. Ten of the eleven
[release gates](docs/releases/v1-readiness.md) passed; the owner waived
`cold-boot`. The packages are not on npm yet. See the
[release notes](docs/v1/release-notes.md).

### Added

- Opt-in `react-native-svg` 15.16.0 element rendering on Qt Quick
  (`RNQNX_ENABLE_QT_RNSVG`, default OFF): the package's own Fabric components
  mount as retained element items painted by one `QQuickPaintedItem` per
  `<Svg>`, with inheritance, gradients, clip, mask, `Use`, text, per-element
  `onPress` hit testing and prop updates without remounting. Unsupported
  elements are listed in `docs/v2/react-native-svg.md`. The public
  `react-native` entry now also exports `processColor`, `PanResponder`, `Easing`,
  `TurboModuleRegistry` and `codegenNativeComponent`.
- Repository contribution and handoff rules, including the architecture locks
  and gate order.
- A compatible-current React Native/React/Expo/Metro/Nitro workspace lock and
  installed-source contract validation.
- Host-side C++20 lifecycle tests for the concrete QNX Screen probe with strict
  warnings and sanitizer coverage.

### Fixed

- `expo start --offline` on a project made with `rnqnx project create` answered
  `platform=qnx` bundle requests with HTTP 500 (`No support package is known for
platform "qnx"`). `patches/expo-modules-autolinking@58.1.0.patch` registers `qnx`
  (and the second native target) with Expo's host-package lookup. The patch and an exact version pin
  ship in the workspace policy and in generated projects. `pnpm verify:expo-cli-qnx`
  repeats the clean-project check.

### Changed

- prepare-native always generates the app icon set and `--skip-identity-tool`
  is gone. A `native-app.json` prepared earlier with that option
  (`icon.sizes: []`) is now rejected: delete `build/<platform>/native-app.json`
  and run prepare-native again. `rnqnx project run` on a Windows host now fails
  at prepare-native instead of continuing without an icon set.
- prepare-native reruns the incremental `cmake --build` for the
  `rnqnx_identity_tool` it built in the checkout, so a pull that changes
  `native/app-identity` no longer keeps using a stale binary.

### Fixed

- QNX Screen probe initialization cleanup, typed-window setup, render-buffer
  acquisition, ARGB fill attributes, and error reporting.

### Known gaps

- No QNX SDP cross-build or Pi/QSTI runtime evidence exists yet.
- Qt Quick, Hermes, Fabric, Nitro, Expo, Metro, package publishing, and device
  deployment remain behind their documented gates.
