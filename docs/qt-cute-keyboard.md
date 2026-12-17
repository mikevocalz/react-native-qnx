# Optional standalone Qt Quick keyboard

An experimental software keyboard for standalone QNX applications and the
Linux preview uses the existing Qt input context and focused Qt Quick editor.
Keep using React Native `TextInput`. The main window gets one panel, with
English and Spanish layouts. The Fabric touch dispatcher shields controls
behind the panel. Marathon uses the shell IME and skips this integration.
The option defaults to OFF. No JS module, Metro change or network fetch is
required by the build.

## Who owns the input panel

One input context owns the panel in a given binary.

- Marathon host (`rnqnx_marathon_host`, or a consumer app built for
  Marathon): Marathon-Shell's keyboard owns the panel, and the host's
  `KeyboardObserver` owns React Native's `keyboardWillShow`, `keyboardDidShow`,
  `keyboardWillHide` and `keyboardDidHide` events
  (`native/platform/linux-host/MarathonKeyboard.hpp`). This stays the default
  with `RNQNX_ENABLE_CUTE_KEYBOARD=ON`: CMake does not attach CuteKeyboard to
  any target compiled with `RNQNX_MARATHON_HOST=1`, and configuration fails if
  no standalone target is left to attach it to. `vnext/probes/playground/main.cpp`
  also stops with `#error` when both definitions are set by hand, because
  `prepare()` would select `QT_IM_MODULE=cutekeyboard` and the Wayland text
  input that carries the shell keyboard would never load. CTest
  `rnqnx_marathon_rejects_cute_keyboard` checks that error;
  `rnqnx_marathon_rejects_qt_documents` checks the same rule for document
  handling.
- Standalone QNX or Linux preview host with the option on: CuteKeyboard owns
  the panel. The host emits no React Native keyboard events, so `Keyboard`
  listeners do not fire and `KeyboardAvoidingView` does not move. The panel
  covers the bottom of the window, and the touch dispatcher keeps touches on
  it away from React views.

## Build and deploy

Use a shared Qt 6 build with matching target GuiPrivate and QuickPrivate
headers, Quick Controls 2 and the host QML build tools. The plugin uses
private Qt APIs. Rebuild for each target Qt version and architecture.
Fetch the [reviewed MIT source](https://github.com/amarula/cutekeyboard/tree/ac20f4bf15ac4fdd4a5c883fa5707ca91c27f4b9)
outside the source tree. From the project root, point `BUILD_DIR` at an
existing configured standalone playground or consumer build.

```sh
archive="$BUILD_DIR/cutekeyboard.tar.gz"
curl -fL https://codeload.github.com/amarula/cutekeyboard/tar.gz/ac20f4bf15ac4fdd4a5c883fa5707ca91c27f4b9 -o "$archive"
cmake -S . -B "$BUILD_DIR" -DRNQNX_ENABLE_CUTE_KEYBOARD=ON \
  -DRNQNX_CUTE_KEYBOARD_ARCHIVE="$archive"
cmake --build "$BUILD_DIR" --target rnqnx_consumer_app
```

For the playground build `rnqnx_playground_qnx` or `rnqnx_playground_host`.
CMake checks SHA-256
`b19e18578bc8523a58791bd05c9936581aabd83b57f60f0e6d976332e7607887`.
The input plugin and its MIT notice are staged beside the executable in
`platforminputcontexts/`. Include that directory in your target image.
If the executable directory is outside the Qt plugin search path, add its
trusted absolute path to `QT_PLUGIN_PATH` before launch. Keep the normal
QPA plugin paths. Deploy the Qt QML import tree for QtQml, QtQuick,
QtQuick.Layouts, QtQuick.Controls, Basic, Templates and their dependencies
under a Qt import root or `QML_IMPORT_PATH`. The keyboard QML and icons are
embedded in the plugin. Preserve Qt notices and corresponding distribution
materials separately.

Leave `QT_IM_MODULE` and `QT_IM_MODULES` unset. The host selects
`cutekeyboard` before Qt startup and defaults the Controls style to Basic.
Conflicting IME selections or a missing input context stop startup. Use
`QT_DEBUG_PLUGINS=1` and `QML_IMPORT_TRACE=1` to diagnose deployment.

## Verification and limits

For Linux with `BUILD_TESTING=ON` and Qt Test installed, run

```sh
cmake --build "$BUILD_DIR" --target rnqnx_cute_keyboard_smoke
ctest --test-dir "$BUILD_DIR" -R '^rnqnx_cute_keyboard_smoke$' --output-on-failure
```

The smoke test passed with the pinned plugin and helper in an isolated
Linux Qt 6.8.2 offscreen build. It focuses a Qt Quick TextInput, shows the
panel, clicks Q, checks the resulting text, then hides the panel.
Configuration also rejected missing and mismatched archives. A conflicting
IME failed preparation. This exercise excludes React, QNX Screen and hardware.

Before enabling in a product, test real Fabric focus, blur, selection,
backspace, secure entry, numeric hints, rotation and touch isolation on
the target. Check that the QNX QPA backend loads this input context.
Secondary windows, automatic avoidance of obscured fields and React Native
keyboard events remain unverified. This panel adds no JS keyboard event bridge.
To roll back, configure with `-DRNQNX_ENABLE_CUTE_KEYBOARD=OFF`, rebuild and
remove the staged CuteKeyboard plugin and notice from the application image.
