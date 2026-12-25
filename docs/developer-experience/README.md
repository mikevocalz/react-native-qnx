# Developer experience parity

Goal: a React Native developer targets QNX the way they target Windows, macOS,
tvOS or an Expo desktop app. No clone of this repository, no CMake, no QNX SDP
until they build a release.

This page says where that stands on 2026-12-25 (`main` at `d5caff64`), checked
against the source, npm and a run of a newly created app. [The work](WORKSTREAMS.md)
lists each change with its reference, starting files, skills and finish line.

## What a new developer meets today

| Step            | Result on 2026-12-25                                                                                                                                                |
| --------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Create an app   | Works from a checkout. `npm create @rn-qnx/app` is a 404: the npm organization does not exist                                                                       |
| Install         | Works with pnpm only, because the app carries reviewed patches to `nitro-core`, `braces` and `expo-modules-autolinking`                                             |
| Get a runner    | Fails. The published set, `runners-0.1.0-rc.1`, is React Native 0.88.1 and Nitro nightly 141; new apps are 0.88.2 and nightly 145, and the CLI refuses the mismatch |
| See the app     | Works on a Linux computer with a current CI runner and [#341](https://github.com/mikevocalz/react-native-qnx/pull/341), Fast Refresh included                       |
| First screen    | Opens with a warning: the runner has no `ExponentConstants` module                                                                                                  |
| Run on a Pi 400 | Works with a matching runner. `rnqnx run qnx` itself has no recorded board run ([ADR-0026](../adr/0026-expo-commands-for-out-of-tree-platforms.md))                 |

## Changes under review

These pull requests are separate. A checkout of one branch does not include
the other changes. Check the app's `package.json` before running a script.

- [Desktop preview](https://github.com/mikevocalz/react-native-qnx/pull/341)
  adds `pnpm desktop`. The Linux preview used a compatible CI artifact.
  [Runner setup](https://github.com/mikevocalz/react-native-qnx/pull/344)
  explains why the default rc.1 download cannot serve a new app.
- [DevTools](https://github.com/mikevocalz/react-native-qnx/pull/342) adds
  `j` to `rnqnx start`. The host still needs an inspector-enabled build and
  launch. [Asset loading](https://github.com/mikevocalz/react-native-qnx/pull/345)
  fixes the missing dismiss icon. The Expo constants warning is a separate issue.
- [Saved devices](https://github.com/mikevocalz/react-native-qnx/pull/343)
  lets developers select a board by name. A physical Pi 400 run is still due.
- [Generated app guidance](https://github.com/mikevocalz/react-native-qnx/pull/347)
  adds local CLI instructions. [Existing Expo apps](https://github.com/mikevocalz/react-native-qnx/pull/348)
  share development and prebuild commands with new apps and retain custom
  start scripts. Their bundle command uses the existing entry point.

Keep W3 open until a new app renders without a LogBox banner and CI records
a breakpoint in that app. Record board results separately from desktop runs.

## Two steps only the owner can take

Everything else can be built in pull requests. These two hold back every new user.

1. **Publish a runner release that matches `main`.** The steps are in
   [#292](https://github.com/mikevocalz/react-native-qnx/pull/292). The Linux and
   macOS runners come from CI. The Pi 400 runner needs the licensed SDP.
2. **Create the `@rn-qnx` npm organization** and the two GitHub environments, then
   run the publish workflow ([procedure](../releases/npm-publishing.md)). Six
   packages are ready to pack.

## Where QNX stands against the references

React Native versions are npm's `latest` on 2026-12-25. QNX pins 0.88.2, which is
newer than macOS (0.83.2) and Windows (0.85.4) and one minor behind tvOS
(0.89.0-0) and React Native (0.89.1).

| Capability                 | Bar to meet         | QNX today                                                                                                                                 | Work   |
| -------------------------- | ------------------- | ----------------------------------------------------------------------------------------------------------------------------------------- | ------ |
| Create an app              | Expo, expo-desktop  | Built, not on npm                                                                                                                         | W2     |
| Prebuilt runner            | Legend Spark        | Built, published set out of date                                                                                                          | W1     |
| Preview without a device   | Legend Spark        | [#341](https://github.com/mikevocalz/react-native-qnx/pull/341)                                                                           | W1, W3 |
| Pick a device              | Expo, Windows       | [#343](https://github.com/mikevocalz/react-native-qnx/pull/343)                                                                           | W14    |
| Fast Refresh               | all                 | Works on host and Pi 400                                                                                                                  | done   |
| React Native DevTools      | all                 | Host builds only, off by default; [#342](https://github.com/mikevocalz/react-native-qnx/pull/342) adds the key. Never run with a real app | W3     |
| Prebuild, config plugins   | Expo                | `rnqnx prebuild`, idempotent, tested                                                                                                      | done   |
| Native autolinking         | Windows             | Nitro packages and Expo modules that declare `qnx`. Third-party Fabric components: none                                                   | W5     |
| Core components            | all                 | 19 supported, 3 partial (`View`, `Text`, `TextInput`), 2 no-op                                                                            | W6     |
| Navigation                 | Expo Router         | Tabs and drawer. No native stack. Deep links in [#333](https://github.com/mikevocalz/react-native-qnx/pull/333)                           | W7     |
| Gestures                   | Gesture Handler     | Pan, tap, pinch and rotation. No Native or Hover                                                                                          | W6     |
| Accessibility              | Windows, macOS      | Roles and states mapped behind a flag; no screen reader connected                                                                         | W6     |
| Crash reports              | all                 | One line naming the signal or exception, and a QNX core file; no symbolication                                                            | W8     |
| Windows and system UI      | macOS, Legend Spark | One window with close guards. Opt-in file picker and drops. No second window, menus, tray, shortcuts or clipboard                         | W10    |
| Remote, keyboard and focus | tvOS                | No directional focus, no key events in JavaScript                                                                                         | W9     |
| Expo SDK modules           | expo-desktop        | Of 124 packages in the SDK list: 1 works, 8 are JavaScript only, 4 have a partial QNX port                                                | W11    |
| Signed packages, updates   | Expo, Legend Spark  | Neither exists                                                                                                                            | W13    |
| Hardware                   | all                 | One Pi 400 on a custom image. Nothing on stock Pi 4 or Pi 5                                                                               | W14    |

## Decisions

- **Same keys and words as Expo.** `r` reloads, `j` opens DevTools, `m` opens the
  developer menu, `run`, `prebuild` and `start` mean what they mean in Expo CLI. No
  key is reused for a QNX-only action; choosing a board belongs to `rnqnx devices`.
- **Expo SDK 59 waits for npm's `latest`.** It is on `next` (59.0.7), while `latest`
  is 58.1.5. It also needs React Native 0.89.1. Take both in one upgrade (W4).
- **`npm install` is a goal, pnpm-only is a stopgap.** Each patch an app carries is a
  change to upstream, tracked until the app needs none.
- **Upstream first.** QNX support goes to the package's own repository. A fork is the
  fallback and names the pull request that ends it.
- **A host result is not a QNX result.** Statuses follow
  [component support](../component-support.md).
- **The development launcher is a development app.** It ships apart from production
  apps and images and holds no permission they rely on.

## References

What to copy from each, and where to read it.

| Project              | Take from it                                                                                                                         | Read                                                                                                                                                                                                         |
| -------------------- | ------------------------------------------------------------------------------------------------------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| React Native Windows | `run`, autolink and codegen commands with `--check`, templates                                                                       | [repository](https://github.com/microsoft/react-native-windows), [CLI](https://microsoft.github.io/react-native-windows/docs/react-native-windows-cli)                                                       |
| React Native macOS   | Desktop props on core components, keyboard and pointer behavior                                                                      | [repository](https://github.com/microsoft/react-native-macos), [docs](https://microsoft.github.io/react-native-macos/docs/getting-started)                                                                   |
| React Native tvOS    | `TVFocusGuideView`, `nextFocus*`, `useTVEventHandler`, focus on lists                                                                | [repository](https://github.com/react-native-tvos/react-native-tvos), [Expo config plugin](https://github.com/react-native-tvos/config-tv), [Expo's TV guide](https://docs.expo.dev/guides/building-for-tv/) |
| expo-desktop         | Expo commands, prebuild and modules on platforms Expo does not know                                                                  | [repository](https://github.com/shirakaba/expo-desktop), [docs](https://expo-desktop-docs.vercel.app)                                                                                                        |
| Legend Spark         | Prebuilt runner loop, native check before JavaScript, windows, menus, shortcuts, files, updates, and an agent skill in every new app | [repository](https://github.com/LegendApp/legend-spark), [development](https://legend.so/spark/development/), [API](https://legend.so/spark/reference/)                                                      |
| React Native Linux   | GTK host built the same way as this one                                                                                              | [repository](https://github.com/lucid-softworks/react-native-linux)                                                                                                                                          |
| Expo                 | CLI behavior, config plugins, module API                                                                                             | [repository](https://github.com/expo/expo), [CLI](https://docs.expo.dev/more/expo-cli/)                                                                                                                      |
| Nitro Modules        | Native modules and code generation                                                                                                   | [repository](https://github.com/mrousavy/nitro), [docs](https://nitro.margelo.com)                                                                                                                           |

Legend Spark calls itself experimental and is at 0.0.11 on npm. Copy its developer
loop, not its support claims.

## Finished means

Each line is checked by a person or a CI job that starts from an empty directory.

- [ ] `npm create @rn-qnx/app` works from npm.
- [ ] `rnqnx run desktop` opens the new app with no flag and no warning.
- [ ] A matching Pi 400 runner installs from the published release.
- [ ] `rnqnx run qnx` is recorded on a Pi 400 with a saved device.
- [ ] A Nitro package, an Expo module and a third-party Fabric component each install without a CMake edit.
- [ ] A breakpoint stops a real app from `j`.
- [ ] A native stack pushes and pops, and a deep link opens a screen.
- [ ] A remote or arrow keys reach every control in the gallery.
- [ ] A second window, a menu, a shortcut and the clipboard work from JavaScript.
- [ ] A signed release installs and starts on a device with no development tools.
- [ ] The three partial components are supported and a screen reader reads the gallery.
- [ ] macOS and Linux clean-install jobs pass on the release commit.
