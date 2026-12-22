# Dependency compatibility matrix

The exact direct pins come from `package.json`. Transitive versions and Hermes
source identity come from the installed frozen dependency graph. Regenerate
with `pnpm docs:sync`; check with `pnpm validate:docs`.

<!-- generated:dependencies:start -->

| Component              | Pinned / resolved version         |
| ---------------------- | --------------------------------- |
| reactNative            | `0.88.2`                          |
| react                  | `19.3.0`                          |
| expo                   | `58.1.4`                          |
| metro                  | `0.88.2`                          |
| reactNativeMetroConfig | `0.88.2`                          |
| babelPresetExpo        | `58.0.31`                         |
| nitroCore              | `1.0.0-nightly.145.g8bde43445887` |
| nitroModules           | `1.0.0-nightly.145.g8bde43445887` |
| nitrogen               | `1.0.0-nightly.145.g8bde43445887` |
| typescript             | `7.0.2`                           |
| codegenTypescript      | `6.0.2`                           |
| node                   | `>=26.0.0`                        |
| packageManager         | `pnpm@12.26.0`                    |
| expoModulesCore        | `58.2.3`                          |
| expoMetro              | `58.1.1`                          |
| expoMetroConfig        | `58.0.28`                         |
| hermesCompiler         | `260318099.0.5`                   |
| hermesSource           | `hermes-v260318099.0.5`           |

<!-- generated:dependencies:end -->

### Opt-in third-party packages

These install from the workspace lockfile but only take effect when their
default-OFF native switch is on. A row is not a support claim beyond the
evidence it links.

| Package            | Pinned version | Switch                     | Host (Linux CI)                                                           | Pi 400 device                                                                              | Element coverage                                                     |
| ------------------ | -------------- | -------------------------- | ------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------ | -------------------------------------------------------------------- |
| `react-native-svg` | `15.16.2`      | `RNQNX_ENABLE_QT_RNSVG=ON` | Fabric fixture with the QNX Metro overlay and golden-pixel renderer tests | Earlier pin, gallery Advanced tab, see [the receipt](../v2/validation.md#react-native-svg) | [Supported elements and limits](../v2/react-native-svg.md#supported) |

Expo 58.1.4 lists `15.16.0` in `bundledNativeModules.json`. The QNX Metro overlay requires `15.16.2`.

### Held: react 19.3.1

`react` stays at `19.3.0` until the owner decides. React 19.3.1 is published,
but `react-native` 0.88.2 ships its Fabric renderer prebuilt from React
`19.3.0` (`version` and `reconcilerVersion` in
`Libraries/Renderer/implementations/ReactFabric-*.js`). React requires the
`react` package and the renderer to be the same version, so bumping `react`
alone would pair a 19.3.1 package with a 19.3.0 renderer. The bump waits for a
React Native release that bundles a 19.3.1 renderer, or for an owner decision
to carry a mismatched pair.

### Metro toolchains

Expo 58.1.4 and the workspace CLI use Metro 0.88.2. React Native 0.88.2 resolves its own Metro configuration and runtime on its declared 0.87.x line.

### Held: react-native 0.89

`react-native` is `0.88.2`, the release Expo SDK 58 tests (`expo` 58.1.4
`devDependencies`). npm `latest` is `0.89.1` (checked 2026-12-22), and it
pairs with Expo SDK 59, which is still on the `next` tag (`59.0.5`), so
`scripts/validate-dependencies.mjs` rejects it with Expo 58. The move to
0.89 waits for SDK 59 to reach `latest`. 0.88.2 fixes the removed-target
touch cancellation upstream, so `patches/react-native@0.88.1.patch` is gone.

### Held: hermes-compiler

`hermes-compiler` stays at `260318099.0.5`. `react-native` 0.88.2 pins that
exact version in its `dependencies`. The `latest-v1` tag is
`260318099.0.8` (checked 2026-11-21); it belongs to the next React Native
release and the QNX Hermes transforms are audited against `.0.5` only.

### Held: typescript 7.1

`typescript` stays at `7.0.2`, the npm `latest` tag. `7.1.0-beta` is a
prerelease.

### Native package versions

The QNX runner and app must be rebuilt together for Nitro nightly 145, Reanimated 4.8.1, Worklets 0.14.2, Gesture Handler 3.5.1, Screens 4.31.0 and SVG 15.16.2. Expo Router is 58.1.1. The original Pi 400 animation and navigation receipts cover earlier builds. Device qualification for these pins is pending.

Qt 6.12.1 is available from the [public Qt release archive](https://download.qt.io/official_releases/qt/6.12/6.12.1/). The public-source QNX runner receipts used Qt 6.12.0. Producing a new device runtime requires the matching host tools and a QNX SDP 8 build.

### Held: React 19.3.1

React stays at `19.3.0`. React Native 0.88.2 bundles a 19.3.0 renderer, and
Expo 58.1.4 tests React 19.3.0, so React moves with the next React Native
release.

### Held: Babel 8

`@babel/core` is `7.29.21`, `@babel/runtime` `7.29.20`, and the two Babel plugins
`7.29.17`, the newest 7.x of each (npm `latest-7`).
`@react-native/babel-preset` 0.88.2 depends on `@babel/core` `^7.25.2`, and
Babel 8 is outside that range.

These versions do not imply upstream QNX support. The platform supplies the
QNX integration and keeps the exact Nitro v1 nightly pin. The constrained
platform-info generator is not general Nitrogen QNX support. See
[the Nitro policy](../platform-modernization/NITRO_V1_API_POLICY.md).

## Expo native modules on QNX

Expo modules run through the QNX Expo host in
`packages/expo-modules-core-qnx`. The host installs `globalThis.expo` before
the bundle runs. Metro swaps expo-modules-core's polyfill entry for
`packages/react-native-qnx/expo/polyfill.js`, which supplies the JavaScript
classes (`EventEmitter`, `NativeModule`, `SharedObject`, `SharedRef`) that iOS
and Android define natively. A module reaches an app when a direct dependency
declares `"react-native-qnx": {"expo": {...}}` in its package.json, the same
shape as a Nitro module (docs/adr/0019). `project prepare-native` records it as
`expoModules` in `native-app.json`, and `RnqnxConsumerApp.cmake` links it and
calls its initializer before `globalThis.expo` is installed.

| Package                                 | QNX status    | Implementation or reason                                                                                                                                                                                                                                                                                                      |
| --------------------------------------- | ------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `expo-modules-core` 58.2.3              | works         | QNX host: `modules`, `uuidv4`, `uuidv5`, `getViewConfig` (returns null), `expoModulesCoreVersion`; JS classes from the QNX polyfill                                                                                                                                                                                           |
| `expo-constants` 58.0.16                | works         | `@rn-qnx/expo-constants-qnx`: embedded app config, `uname` device and system fields, `executionEnvironment: bare`                                                                                                                                                                                                             |
| `expo-router` 58.1.1                    | works (JS)    | Runs unchanged through `@rn-qnx/expo-router-qnx` (Metro resolver). `Tabs` and `Drawer` render through the native QtTabBar and QtDrawer when the host has them, else from React Native views. Not supported: native-tabs, native-stack screens (react-native-screens), `expo-router/ui` web tabs, API routes, server rendering |
| `expo-linking` 58.0.17                  | works (JS)    | `ExpoLinking` is a JavaScript stub: no launch URL, no URL events. `Linking.openURL` rejects on QNX                                                                                                                                                                                                                            |
| `expo-status-bar` 58.0.6                | pinned        | expo-router depends on it. Nothing in the gallery renders it, and `StatusBar` has no effect on a QNX window                                                                                                                                                                                                                   |
| `react-native-safe-area-context` 5.11.1 | replaced      | Metro substitutes a JavaScript module with zero insets; the host's title bar sits outside the React surface                                                                                                                                                                                                                   |
| `react-native-screens` 4.31.0           | replaced      | Metro substitutes a module whose `screensEnabled()` is false; navigators use plain Views, and inactive screens stay mounted                                                                                                                                                                                                   |
| `react-native-drawer-layout` 4.2.14     | replaced      | Metro substitutes the QtDrawer adapter (no Reanimated or gesture-handler)                                                                                                                                                                                                                                                     |
| `@expo/metro-runtime` 58.0.19           | not used      | Pinned because expo-router peers on it; the QNX entry does not import it                                                                                                                                                                                                                                                      |
| `expo-image` 58.0.19                    | partial       | `@rn-qnx/expo-image-qnx`: the `ExpoImage` module and view config; the view is the `ViewManagerAdapter_ExpoImage` Fabric component on the shared image loader. Limits: [the package README](../../packages/expo-image-qnx/README.md)                                                                                           |
| `expo-application`                      | not ported    | Needs install time, build identifiers and an install ID store on QNX; no implementation yet                                                                                                                                                                                                                                   |
| `expo-updates`                          | not supported | Replaces the embedded bundle at run time; the QNX consumer build pins the bundle hash in CMake and has no update channel                                                                                                                                                                                                      |
| `expo-dev-client`                       | not supported | iOS/Android launcher UI; QNX has its own development client (RNQNX_ENABLE_DEV_SUPPORT, see dev-workflow.md)                                                                                                                                                                                                                   |
| `expo-notifications`                    | not supported | Needs APNs/FCM; QNX has no push service                                                                                                                                                                                                                                                                                       |
| `expo-camera`                           | not supported | Needs a camera pipeline into Qt Quick; the Pi 400 image has no camera stack                                                                                                                                                                                                                                                   |
| `expo-location`                         | not supported | No location service on the QNX image                                                                                                                                                                                                                                                                                          |
| `expo-sensors`                          | not supported | No sensor framework on the Pi 400 image                                                                                                                                                                                                                                                                                       |
| `expo-secure-store`                     | not supported | Needs a keychain or keystore; QNX has no equivalent service in this image                                                                                                                                                                                                                                                     |
| `expo-web-browser`                      | not supported | No system browser or WebView on QNX                                                                                                                                                                                                                                                                                           |
| `expo-glass-effect`                     | not supported | iOS 26 Liquid Glass API only                                                                                                                                                                                                                                                                                                  |
| `expo-reload`/`reloadAppAsync`          | not supported | `globalThis.expo.reloadAppAsync` throws; reload from the development client's menu                                                                                                                                                                                                                                            |

Modules not in this table have not been checked on QNX.

## Target and toolchain

| Target               | Requirement                                              | Evidence boundary                                                                                                             |
| -------------------- | -------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------- |
| Development host     | Qt ≥6.11.1, CMake ≥3.31.9, Ninja ≥1.11, Python ≥3.11     | Host tests and offscreen captures                                                                                             |
| QNX cross-build host | Licensed SDP 8.0.5 on a supported x86-64 host            | Compilation is separate from device execution                                                                                 |
| Stock Pi 4/5         | QSTI 0.5.0 build 50                                      | No result; v1.0.0 makes no QSTI claim                                                                                         |
| Pi 400 (v1 board)    | Custom BCM2711 image; public-source Qt 6.12.0; QNX 8.0.5 | [v1 gates](../releases/v1-readiness.md), [touch run](../evidence/pi400-touch-2026-12-16/README.md); not stock QSTI validation |

The Pi 400 runtime uses the restricted Qt module subset in
[ADR-0011](../adr/0011-qt-module-licensing.md). Evaluation evidence does not
resolve production distribution. Source/archive/plugin identities remain in
[the Pi 400 guide](pi400-hello-world.md).

## Check a change

```bash
pnpm install --frozen-lockfile
pnpm validate:dependencies
pnpm typecheck
pnpm test:js
pnpm validate:docs
```

Dependency upgrades require a regenerated lockfile, source-contract checks,
codegen checks and the affected native graph. Cross-build and named target runs
remain separate gates. The old Hermes patch is historical; use the current
source tag and `scripts/patch-hermes-qnx.mjs`.

The registry audit runs separately with `pnpm audit:dependencies`. The
[braces backport](../security/braces.md) is a source-verified mitigation,
not a claim that npm's registry report is empty.
