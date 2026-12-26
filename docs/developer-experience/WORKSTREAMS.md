# Developer experience work

Each item is one or more pull requests. "Start in" lists files that exist today.
Skills are listed by name; [their sources](#skills) and what each must produce are
at the end. Owners and reviewers are unassigned until someone takes an item.

P0 blocks a new developer. P1 is parity after that.

## Open now

| Pull request                                                    | What it does                                                              |
| --------------------------------------------------------------- | ------------------------------------------------------------------------- |
| [#341](https://github.com/mikevocalz/react-native-qnx/pull/341) | `rnqnx run desktop`: preview on a Mac or Linux computer, no board, no SDP |
| [#342](https://github.com/mikevocalz/react-native-qnx/pull/342) | `j` opens React Native DevTools from `rnqnx start`                        |
| [#343](https://github.com/mikevocalz/react-native-qnx/pull/343) | `rnqnx devices`: saved boards, a default, a check                         |
| [#344](https://github.com/mikevocalz/react-native-qnx/pull/344) | Docs say which runners exist and which apps they load                     |
| [#345](https://github.com/mikevocalz/react-native-qnx/pull/345) | Package images load in pnpm apps during development                       |

[#333](https://github.com/mikevocalz/react-native-qnx/pull/333) (deep links),
[#335](https://github.com/mikevocalz/react-native-qnx/pull/335) (Nitro package
registration) and [#338](https://github.com/mikevocalz/react-native-qnx/pull/338)
(MMKV) were already open and belong to W7, W5 and W11.

## W1. Runners that match (P0)

- **Problem:** the CLI's pins moved past the published runners and nothing failed.
- **Bar:** Legend Spark downloads a matching runner on first launch.
- **Start in:** `packages/react-native-qnx-cli/src/runner.mjs`, `scripts/merge-runner-release.mjs`, `.github/workflows/{linux,macos}-host-runner.yml`.
- **Do:** publish rc.2 (owner). Then add a check that compares `RUNNER_RELEASE_TAG`'s manifest with the pins and fails a release when they differ. Allow a host-only release, so the desktop preview does not wait for the SDP machine.
- **Done when:** a new app runs `rnqnx run desktop` with no flags, and a pin change without runners fails the release job.
- **Skills:** `github-actions`, `deploy-checklist`, `security-review`.

## W2. npm (P0)

- **Problem:** no `@rn-qnx` package exists.
- **Bar:** `npm create @legendapp/spark`, `npx expo-desktop create-app`.
- **Start in:** `scripts/release-pack.mjs`, `.github/workflows/npm-publish.yml`, `docs/releases/npm-publishing.md`.
- **Do:** owner setup, publish with the `next` tag, then a scheduled job that creates and bundles an app from the registry on clean macOS and Linux.
- **Done when:** that job passes on the published version.
- **Skills:** `create-react-native-library`, `deploy-checklist`, `documentation`.

## W3. A clean first run (P0)

- **Problem:** the host runners contain no Expo module and no inspector, so the starter opens with a warning and `j` finds nothing.
- **Bar:** a new Expo app opens with no warning.
- **Start in:** `scripts/pack-linux-host-runner.sh` (it writes empty `builtins`), `packages/expo-constants-qnx`, `docs/getting-started/devtools.md`, `packages/react-native-qnx-cli/src/add-qnx.mjs`.
- **Do:** build `expo-constants-qnx` and `RNQNX_ENABLE_INSPECTOR` into the host runners and list them in the descriptor. Give apps made by `add-qnx` the same scripts as new ones; today its `qnx` script calls the older `project run`. Put an agent skill for the CLI in the template, as Legend Spark does.
- **Done when:** the starter's screenshot has no LogBox banner and CI stops at a breakpoint in it.
- **Skills:** `expo-module`, `debug`, `ux-copy`, `skill-creator`.

## W4. React Native 0.89 and Expo SDK 59 (P0)

- **Problem:** React Native 0.89.1 is `latest`; SDK 59 needs it and is on `next`.
- **Start in:** `packages/react-native-qnx-cli/src/consumer-contract.mjs`, `docs/expo-delivery/sdk58-support.json`, [ADR-0008](../adr/0008-version-pinning.md).
- **Do:** Expo 58.1.5 now. Port the renderer to 0.89.1, then move to SDK 59 when `latest` points to it. Re-check each patch and send it upstream. Rebuild the runners in the same release (W1).
- **Done when:** the full candidate workflow passes and no app-level patch is carried without an upstream link.
- **Skills:** `upgrading-react-native`, `expo-upgrade`, `cpp`, `testing-strategy`.

## W5. Autolinking and codegen (P0)

- **Problem:** `packages/react-native-qnx-codegen` holds a README. A package with a Fabric component needs hand-written CMake.
- **Bar:** `autolink-windows` and `codegen-windows`, including `--check`.
- **Start in:** `packages/react-native-qnx-cli/src/{nitro-modules,prepare-native,analyze}.mjs`, `packages/expo-qnx-autolinking`, [ADR-0019](../adr/0019-nitro-package-metadata.md), [ADR-0029](../adr/0029-platform-codegen-without-nitrogen.md).
- **Do:** read `codegenConfig` from installed packages, generate descriptors and registration at prebuild, and extend `prebuild` rather than add a command. Add a module template: Nitro v1 C++, with an optional Rust core.
- **Done when:** a fixture package with one component and one Nitro class builds after `pnpm add`, and an unsupported package is named before the build starts.
- **Skills:** `api-design`, `build-nitro-modules`, `cpp`, `qnx-native-api`, `create-react-native-library`.

## W6. Core components and accessibility (P0)

- **Problem:** `View` lacks per-edge borders, full transforms and rounded clipping. `Text` lays out inline views at zero size. `TextInput` has no input method on QNX. No screen reader is connected. Gesture Handler has no Native or Hover recognizer.
- **Bar:** React Native macOS for desktop props, RNTester for behavior.
- **Start in:** `vnext/src/fabric`, `vnext/src/views/qt`, `docs/component-support.json`.
- **Do:** one component per pull request, with a rendered comparison and a support-table change.
- **Done when:** the three partial rows are supported on the host and scoped on the Pi 400.
- **Skills:** `cpp`, `qnx-native-api`, `accessibility-review`, `expo-animation`, Software Mansion's `react-native-best-practices` (gestures), `qnx-platform-validation`.

## W7. Navigation and links (P0)

- **Problem:** `react-native-screens` is a JavaScript stand-in, and safe-area insets come from the title bar only.
- **Bar:** Expo Router's stack, modals and links.
- **Start in:** `packages/expo-router-qnx/src/shims`, [#333](https://github.com/mikevocalz/react-native-qnx/pull/333).
- **Do:** land deep links, then a Fabric screen stack with lifecycle events, then sheets and split view.
- **Done when:** the router example pushes, pops and opens a link, and screens off the top stop rendering.
- **Skills:** `expo-router`, `react-navigation`, `api-design`, `cpp`, `design-critique`.

## W8. Crashes you can read (P0)

- **Problem:** a crash leaves one `RNQNX_FATAL` line naming the signal and a QNX core file. No tool turns either into source lines.
- **Start in:** `vnext/src/runtime/CrashReporting.cpp`, `packages/react-native-qnx-cli/src/deploy-bundle.mjs`.
- **Do:** keep symbols and source maps per build, and add `rnqnx symbolicate <core or log>` for native and Hermes frames.
- **Done when:** a test crash prints the C++ line and the JavaScript line.
- **Skills:** `debug`, `cpp`, `ux-copy`.

## W9. Focus, remotes and keys (P1)

- **Bar:** React Native tvOS. Use its names, so TV apps move over unchanged.
- **Start in:** `vnext/src/fabric/QtTouchDispatcher.cpp`, `vnext/src/fabric/ShadowViewMutationAdapter.cpp`, `packages/react-native-qnx/Libraries/Components`.
- **Do:** `focusable`, `onFocus`, `onBlur` and key events on `View` and `Pressable`; directional search; `nextFocus*`, `hasTVPreferredFocus`, `TVFocusGuideView`, `useTVEventHandler`; then gamepads, hardware buttons and rotary input.
- **Done when:** arrow keys reach every gallery control, focus survives a list scroll, and the ring is visible in light and dark.
- **Skills:** `react-native-tv-best-practices`, `specific-features`, `platform-detection`, `api-design`, `cpp`, `accessibility-review`.

## W10. Desktop APIs (P1)

- **Bar:** Legend Spark's `/windows`, `/menus`, `/shortcuts` and `/files`; React Native macOS.
- **Start in:** `packages/qnx-nitro-runtime/specs/QnxWindows.nitro.ts`, `vnext/src/documents`, `docs/nitro/API_CONTRACTS.md`.
- **Do:** clipboard first, then a second window with its own React root, context and application menus, shortcuts, drag and drop, displays and scale, tray. Report what the window manager cannot do through `capabilities`.
- **Done when:** each API has a gallery card, a host test and a stated QNX and Marathon result.
- **Skills:** `api-design`, `build-nitro-modules`, `cpp`, `user-research`, `design-system`, `ux-copy`, `design-critique`.

## W11. Packages people expect (P1)

- **Order:** clipboard, file system, async storage and MMKV, network info, fetch, Skia, WebGPU, Vision Camera, video and audio, FlashList and Legend List checks, NYC Tron UI.
- **Start in:** `docs/expo-delivery/sdk58-support.json`, `native/vision-camera-qnx`, `cmake/RnqnxNitroPackage.cmake`.
- **Do:** ask upstream for a QNX target before forking, and move the package's row only with a test.
- **Done when:** each package installs through W5 with no platform source change.
- **Skills:** `react-native-mmkv`, `react-native-nitro-fetch`, `react-native-vision-camera`, `react-native-vision-camera-realtime`, `react-native-nitro-sqlite`, `react-native-best-practices`, `typegpu`, `expo-module`.

## W12. Marathon Developer (P1)

A launcher for development builds on a device: connect to Metro, recent projects,
logs and reload. It is Expo Go's role with one difference: it loads only apps whose
native modules it contains, and says which are missing.

- **Start in:** `packages/qnx-devtools/src/marathon.mjs`, `docs/getting-started/marathon-development-launcher.md`, `vnext/src/runtime/QnxDevSupport.cpp`.
- **Do:** research and flows first, then the app with NYC Tron UI and Zustand for the R1 (480 × 640), Pi, desktop, tablet and foldable sizes.
- **Done when:** a phone-sized and a desktop-sized device each connect, reload and switch projects, and a production image contains none of it.
- **Skills, in order:** `user-research`, `design-handoff`, `design-system`, `ux-copy`, `accessibility-review`, `design-critique`, `code-review`, `frontend-design`, with Mobbin references for each screen.

## W13. Signed apps and updates (P1)

- **Start in:** `docs/packaging.md`, `docs/security`, [ADR-0028](../adr/0028-device-access-safety.md).
- **Do:** one signed package format, a capability list generated from config plugins, a QNX security policy per app, then signed JavaScript updates tied to the runner's native versions.
- **Done when:** a changed byte, a wrong key and a mismatched native version are each refused on a device.
- **Skills:** `architecture`, `system-design`, `security-review`, `eas-update`, `deploy-checklist`.

## W14. Devices (P0)

- **Do:** record `rnqnx run qnx` on the Pi 400, then the gallery on stock Pi 4, Pi 5 and the R1, and the 20 captured cold boots that v1 waived.
- **Start in:** `scripts/pi400-cold-boot-capture.mjs`, `docs/getting-started/release-evidence.md`.
- **Done when:** each board has its own receipt. No board's result stands in for another's.
- **Skills:** `qnx-platform-validation`, `react-native-best-practices`, `dogfood`.

## W15. Docs and examples (P0)

- **Do:** one path from install to device, one page per command, and examples for a desktop, a TV and an embedded app.
- **Start in:** `docs-site/content/docs`, `docs/getting-started`.
- **Done when:** someone new follows the first page on a clean computer and reports no missing step.
- **Skills:** `documentation`, `writing-user-docs`, `ux-copy`, `accessibility-review`, `frontend-design`.

## Order

W1 and W2 first. W3, W5, W7, W8 and W15 can run beside them. W4 follows W1, so
runners and pins move together. W9 and W10 need the key and focus events from W6's
area, so agree on `ShadowViewMutationAdapter.cpp` ownership before starting both.
W11 needs W5. W12 needs W1 and W5. W13 needs W2. W14 runs at every release.

## Skills

Read a skill before the work it applies to, and write in the pull request which
decision it changed. Native API work always takes `api-design`, then
`build-nitro-modules`, then `cpp`.

| Source                                                                                             | Skills used here                                                                                                                                                                                                           |
| -------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| This repository, `.agents/skills`                                                                  | `qnx-native-api`, `qnx-platform-validation`, `qnx-expo-phase-delivery`                                                                                                                                                     |
| [Margelo](https://github.com/margelo/react-native-skills/tree/main/skills) `d774c51`               | `api-design`, `build-nitro-modules`, `cpp`, `react-native-mmkv`, `react-native-nitro-fetch`, `react-native-nitro-sqlite`, `react-native-vision-camera`, `react-native-vision-camera-realtime`                              |
| [Callstack](https://github.com/callstackincubator/agent-skills) `59e9d17`                          | `react-native-best-practices`, `react-native-tv-best-practices`, `react-navigation`, `create-react-native-library`, `upgrading-react-native`, `github-actions`, `dogfood`, `writing-user-docs`                             |
| [Software Mansion](https://github.com/software-mansion-labs/skills) `c957b4e`                      | `react-native-best-practices`, `typegpu`, `radon-mcp`                                                                                                                                                                      |
| [Expo](https://github.com/expo/skills) `759923e`                                                   | `expo-router`, `expo-module`, `expo-animation`, `expo-upgrade`, `expo-dev-client`, `eas-update`                                                                                                                            |
| [React Native tvOS](https://github.com/react-native-tvos/skills) `a1642fe`                         | `specific-features`, `platform-detection`, `third-party`                                                                                                                                                                   |
| [React Native Windows](https://github.com/microsoft/react-native-windows/tree/main/.github/skills) | `rnw-integration`                                                                                                                                                                                                          |
| [React Native macOS](https://github.com/microsoft/react-native-macos/tree/main/.agents/skills)     | `rnmacos-review-pr`                                                                                                                                                                                                        |
| [Legend Spark](https://github.com/LegendApp/legend-spark/tree/main/packages/desktop/skills)        | `spark`                                                                                                                                                                                                                    |
| [everything-claude-code](https://github.com/WorldFlowAI/everything-claude-code)                    | `security-review`, `tdd-workflow`, `verification-loop`                                                                                                                                                                     |
| [no-ai-slop](https://github.com/petergyang/no-ai-slop)                                             | `no-ai-slop`, for docs and messages                                                                                                                                                                                        |
| Claude design and engineering plugins                                                              | `user-research`, `design-handoff`, `design-system`, `ux-copy`, `accessibility-review`, `design-critique`, `code-review`, `architecture`, `system-design`, `testing-strategy`, `debug`, `documentation`, `deploy-checklist` |
| [Anthropic](https://github.com/anthropics/skills)                                                  | `frontend-design`, `skill-creator`                                                                                                                                                                                         |

The Claude plugin skills exist only in Claude sessions that have the plugins. An
agent without them does the same step by hand and says so.
