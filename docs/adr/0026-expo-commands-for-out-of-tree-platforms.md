# ADR-0026: Expo-style app commands from the platform CLI

## Status

Accepted; host tests and CI only, no board run of `rnqnx run qnx` yet (2026-12-21)

## Context

[ADR-0006](0006-expo-dev-builds.md) promised continuous native generation, a
prebuild and a `run:qnx` command. Until this change the pieces existed only as
lower-level commands (`project create`, `project prepare-native`,
`project bundle`, `project dev`, `project run`), the app scripts called them by
path, and every app depended on `file:vendor/` archives packed from a checkout.

Expo CLI cannot host a new platform:

- `npx expo prebuild --platform <name>` resolves templates and config plugins
  only for `ios` and `android` (`resolvePlatformOption` in
  [`@expo/cli/src/prebuild/resolveOptions.ts`](https://github.com/expo/expo/blob/main/packages/%40expo/cli/src/prebuild/resolveOptions.ts)).
- Its run commands are a fixed set (`run:ios`, `run:android`), with no hook to
  register another.
- [`@expo/platforms`](https://github.com/expo/expo/blob/main/packages/%40expo/platforms/src/index.ts)
  hard-codes `KNOWN_PLATFORMS` and `OUT_OF_TREE_PLATFORMS` (`tvos`, `macos`).

The two projects at the bar we want handle this the same way:

- [expo-desktop](https://github.com/shirakaba/expo-desktop) ships its own CLI
  (`npx expo-desktop@latest create-app`, `expo-desktop prebuild`) and the
  template calls it from scripts (`node --run prebuild`, `node --run macos`);
  `expo start` stays Expo's.
- [Legend Spark](https://legend.so/spark/getting-started/) scaffolds with
  `npm create @legendapp/spark`, runs with `npm run macos` against a downloaded
  prebuilt runner with Fast Refresh, and uses its own `spark build` for custom
  native builds, while Expo CLI owns Metro, logs and reload.

## Decision

The platform CLI (`@rn-qnx/react-native-qnx-cli`, command `rnqnx`) provides the
QNX side of the Expo commands, and new apps call it from `package.json`:

| Expo command            | QNX command                                    | App script             |
| ----------------------- | ---------------------------------------------- | ---------------------- |
| `npx create-expo-app`   | `npm create @rn-qnx/app` / `rnqnx create`      |                        |
| `npx expo prebuild`     | `rnqnx prebuild [--platform qnx] [--clean]`    | `npm run prebuild:qnx` |
| `npx expo run:ios`      | `rnqnx run qnx` (also `rnqnx run:qnx`)         | `npm run qnx`          |
| `npx expo start`        | `npx expo start` (unchanged), or `rnqnx start` | `npm start`            |
| `npx expo export:embed` | `rnqnx prebuild` writes the production bundle  | `npm run bundle:qnx`   |

- `prebuild` writes `build/<platform>/` (bundle, `native-app.json`, icon set,
  Expo module link files) from the resolved Expo config, config plugins
  included. It is idempotent, and `--clean` removes only the files it generates.
- `run qnx` defaults to the development client on a board (Metro plus Fast
  Refresh against a prebuilt runner, like Spark Runner). `--release` runs
  prebuild, the SDP build or runner check, deploy and launch.
- `@rn-qnx/expo-qnx-config-plugins` stays the single source of native
  configuration.
- Outside a source checkout, `create` writes dependencies on the published
  `@rn-qnx` packages and the CLI; in a checkout it keeps the `vendor/` archives.
- iOS, Android and web keep using Expo CLI unchanged. Metro already serves
  `?platform=qnx` through the reviewed `expo-modules-autolinking` patch
  (`tests/js/expo-cli-qnx-platform.test.mjs`).
- Releases: the packages listed in `scripts/release-pack.mjs` share one version
  managed by [Changesets](https://github.com/changesets/changesets) and are
  published only by `.github/workflows/npm-publish.yml`, by hand, with
  [npm Trusted Publishing and provenance](https://docs.npmjs.com/trusted-publishers).

## Consequences

- `npm create @rn-qnx/app`, `npm run prebuild:qnx` and `npm run qnx` work the
  way an Expo or Spark user expects, once the packages are published.
- The command names differ from Expo's by one word (`rnqnx` for `expo`). There
  is no `npx expo run:qnx`; the docs say so.
- Apps still need pnpm, because the reviewed patches (`expo-modules-autolinking`,
  `react-native`, `nitro-core`) are applied through `pnpm-workspace.yaml`
  `patchedDependencies`, as in expo-desktop's template.
- `prebuild` needs the host identity tool (Qt 6.11.1+ and CMake) for the icon
  set and the measured tile label; it builds it on first use.
- A board run of `rnqnx run qnx` is still to be recorded. The underlying
  `project dev` path was recorded on the Pi 400 on 2026-12-16
  ([evidence](../evidence/expo-v1-2026-12-16/README.md)).

## Alternatives considered

| Option                                | Complexity | Upgrade cost                      | Fit                                             |
| ------------------------------------- | ---------- | --------------------------------- | ----------------------------------------------- |
| Patch `@expo/cli` to accept `qnx`     | High       | A new patch for every `@expo/cli` | Real `npx expo run:qnx`, but breaks on each SDK |
| Upstream a platform registry to Expo  | High       | None once merged                  | Right long-term; not in our control or timeline |
| **Own CLI plus app scripts (chosen)** | Medium     | Follows our own release           | Same pattern as expo-desktop and Legend Spark   |

- Patching `@expo/cli`: rejected. The prebuild, run and device-selection code is
  large and changes every SDK; one patch already covers the Metro platform, and
  that is the most we keep.
- An Expo platform registry: worth proposing upstream; this ADR is revisited if
  Expo accepts one.

## Related files

- `packages/react-native-qnx-cli/src/expo-commands.mjs`
- `packages/react-native-qnx-cli/src/native-descriptor.mjs`
- `packages/create-app/`
- `scripts/pack-cli.mjs`, `scripts/release-pack.mjs`, `scripts/sync-release-versions.mjs`
- `.changeset/`, `.github/workflows/npm-publish.yml`
- `tests/js/expo-commands.test.mjs`, `tests/js/release-pack.test.mjs`, `tests/js/cli-pack.test.mjs`

## Notes

Not verified here: a board run of `rnqnx run qnx` and `rnqnx run qnx --release`
(no QNX SDP or Pi was available to this change), and an install from the npm
registry (nothing is published). CI runs `prebuild:qnx` twice in a really
installed app with real Metro and the real identity tool.
