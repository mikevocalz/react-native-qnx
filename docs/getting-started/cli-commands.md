# App commands: create, prebuild, run and start

React Native QNX apps use the same steps as an Expo app, with `rnqnx` in place
of `expo` for the QNX and Marathon targets. iOS, Android and web keep using
Expo CLI. Why the commands are not `npx expo run:qnx`:
[ADR-0026](../adr/0026-expo-commands-for-out-of-tree-platforms.md).

Run the CLI from a checkout as `node packages/react-native-qnx-cli/src/bin.mjs`
where the table says `rnqnx`, or use a packed CLI. Run app scripts inside the app.

| Step                     | Command                              | App script          | Page                        |
| ------------------------ | ------------------------------------ | ------------------- | --------------------------- |
| Create an app            | `npm create @rn-qnx/app my-app`      |                     | [create](cli-create.md)     |
| Generate `build/qnx/`    | `rnqnx prebuild`                     | `pnpm prebuild:qnx` | [prebuild](cli-prebuild.md) |
| Preview on this computer | `rnqnx run desktop`                  | `pnpm desktop`      | [desktop](cli-desktop.md)   |
| Run on a board           | `rnqnx run qnx` (or `rnqnx run:qnx`) | `pnpm qnx`          | [run](cli-run.md)           |
| Metro with Fast Refresh  | `npx expo start` or `rnqnx start`    | `pnpm start`        | [start](cli-start.md)       |

Every command takes `--help`, and `--dry-run` where it would change files or
reach a board.

## Requirements

- Node 26 or later and pnpm 12.26.0. The app applies reviewed patches through
  `pnpm-workspace.yaml`, so npm and Yarn installs are not supported.
- For `prebuild`: CMake 3.31.9+ and Qt 6.11.1+ (Core and Gui) on Linux or
  macOS, used once to build the icon and label tool. See
  [app identity](app-identity.md).
- For `run desktop`: macOS arm64 or Linux x86-64 and a desktop Qt with Qt
  WebSockets. No QNX SDP and no board. See [desktop preview](cli-desktop.md).
- For `run qnx`: a board reachable over SSH and a prebuilt runner on it
  (`rnqnx runner install`), or the QNX SDP for `--release` builds. See
  [runner tiers](runner-tiers.md). Boards can be
  [saved by name](cli-devices.md).

## Status

The `@rn-qnx` packages are not on npm yet. Until they are, use the CLI from a
source checkout (`node packages/react-native-qnx-cli/src/bin.mjs create ...`)
or from an archive packed with `node scripts/pack-cli.mjs --out <dir>`. Release
steps: [npm publishing](../releases/npm-publishing.md).
