#!/usr/bin/env node
// Prints the builtins block of the Pi 400 runner manifest: the native packages
// the runner carries for apps. Reanimated, Worklets and Gesture Handler are
// compiled in; Screens and Safe Area Context are served by the
// @rn-qnx/expo-router-qnx shims (packages/expo-router-qnx/src/resolver.js).
//
// Versions come from the consumer contract, the same table `rnqnx create`
// installs from, so a new project and the runner cannot disagree.
// tests/js/qnx-runner-builtin-pins.test.mjs holds the compiled-in three to the
// root package.json pins the build uses.
import { CONSUMER_CONTRACT } from '../../packages/react-native-qnx-cli/src/consumer-contract.mjs';

const fabricComponents = /** @type {const} */ ([
  'react-native-gesture-handler',
  'react-native-reanimated',
  'react-native-safe-area-context',
  'react-native-screens',
  'react-native-worklets',
]).map((name) => ({ package: name, version: CONSUMER_CONTRACT.routerPackages[name] }));

process.stdout.write(JSON.stringify({ expoModules: [], nitroModules: [], fabricComponents }));
