/**
 * `KeyboardAvoidingView` for Marathon: React Native's own implementation.
 *
 * The Marathon host emits `keyboardWillShow`, `keyboardDidShow`,
 * `keyboardWillHide` and `keyboardDidHide` from Qt's input method state
 * (native/platform/linux-host/MarathonKeyboard.hpp), with the part of the
 * surface the keyboard covers as `endCoordinates`. React Native's view reads
 * those events through `Keyboard`, so `behavior` (`height`, `position`,
 * `padding`), `keyboardVerticalOffset`, `enabled` and `contentContainerStyle`
 * work as they do on Android.
 *
 * This file exists so that the QNX override at the same path, which renders a
 * plain `View`, is not picked for Marathon. The Marathon Metro resolver gives
 * an override that imports its own path React Native's file
 * (packages/metro-config-marathon/src/index.js). The file sits at the same path
 * as React Native's `Libraries/Components/Keyboard/KeyboardAvoidingView.js`;
 * tests/js/override-paths-match-upstream fails if the path drifts.
 */
'use strict';

module.exports = require('react-native/Libraries/Components/Keyboard/KeyboardAvoidingView');
