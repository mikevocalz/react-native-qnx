# Expo gate, end to end, 2026-12-16

This directory records the `expo` gate's acceptance run. A clean Linux host
with no QNX SDP and no checkout of this repository created an app. Its name,
icon and window chrome were changed through Expo config only. It ran on the
Raspberry Pi 400 in the runner downloaded from the published prerelease, with
Expo CLI serving Metro and Fast Refresh applied on the board. With the SDP, the
same app was built as a standalone package and launched on the board.

| Where       | What ran there                                                                                                                 |
| ----------- | ------------------------------------------------------------------------------------------------------------------------------ |
| clean Linux | Docker `ubuntu:24.04` arm64 under Colima, Node 26.13.0, pnpm 12.26.0. No SDP, no repository checkout. `clean-linux/`           |
| clean macOS | macOS 27.0 arm64 with a throwaway `HOME`, npm prefix and cache on `/Volumes/QNX`, Homebrew Qt 6.12.0. `clean-macos/`           |
| SDP host    | Container `qnx805-build` (QNX SDP 8.0.5, `q++` 12.2.0) plus this Mac for `prepare-native`. `sdp-standalone/`, `sdp-customdev/` |
| Pi 400      | `qnxuser@192.168.2.2`, QNX 8.0.0 RaspberryPi400 image, board lock held for each session. `board/`                              |
| GitHub      | Prerelease `runners-0.1.0-rc.1`, CI host runner builds and the attestation workflow. `release/`                                |

Nothing was published to npm. The CLI reached the clean hosts as a local
archive packed from this branch with `node scripts/pack-cli.mjs`, installed
with `npm install --global <archive>`:

| CLI archive                                      | Packed at  | SHA-256                                                            | Used for                                                   |
| ------------------------------------------------ | ---------- | ------------------------------------------------------------------ | ---------------------------------------------------------- |
| `rn-qnx-react-native-qnx-cli-0.1.0.tgz`          | `fa4c0ddc` | `a725d18fd4486fd759d308b9a673073289ea19381abd6a018c7d87b2ac555c0b` | create, config change, analyze, first install (both hosts) |
| `rn-qnx-react-native-qnx-cli-0.1.0-f893a170.tgz` | `f893a170` | `83d065e0807e7ab831f2b76007b28d02ab103f1a9444a7f1f010d035ffdf1d99` | runner install and `project dev` on the board              |

The two archives differ in `runner install` reporting `targetLibrariesChecked`,
the runner CMake link and docs; no file the created app holds changed between
them.

## The published runners

Prerelease <https://github.com/mikevocalz/react-native-qnx/releases/tag/runners-0.1.0-rc.1>
(not v1.0.0). `rnqnx runner fetch` and `rnqnx runner install` read
`rnqnx-runner-manifest.json` from it by default and check each archive's size
and SHA-256 before use (`release/rnqnx-runner-manifest.json`,
`release/SHA256SUMS`).

| Runner                           | Target            | Versions                                              | SHA-256                                                            |
| -------------------------------- | ----------------- | ----------------------------------------------------- | ------------------------------------------------------------------ |
| `qnx-aarch64-pi400-f893a17038f1` | qnx-aarch64-pi400 | SDP 8.0.5, Qt 6.12.0, RN 0.88.1, Hermes 260318099.0.5 | `9a09e374df44121e46b1986b3e828e99b21ab1e4e8e84148fcc33314ec1e7eaf` |
| `macos-arm64-14e9ce050244`       | macos-arm64       | Qt 6.11.1, RN 0.88.1, Hermes 260318099.0.5, no SDP    | `cde56aa56344dfa0c9a3016c7826a6328c41ad9214d77c7a6b8e078b07cc94be` |
| `linux-x86-64-14e9ce050244`      | linux-x86_64      | Qt 6.11.1, RN 0.88.1, Hermes 260318099.0.5, no SDP    | `e0a60de2d35232ed81f035e061c601f1191cf396a527d1ae7f17a34bd50c3eaa` |

- Pi 400: `rnqnx_playground_qnx` with Metro development support, cross-built in
  `qnx805-build` against the 2026-12-08 qualification Qt 6.12.0 and Hermes
  trees, packed by `scripts/pack-qnx-runner.sh`. It carries Hermes with the
  compiler, Qt WebSockets and the public-source Qt 6.12.0 runtime with its
  license files, and no QNX SDP file: the 12 libraries listed as
  `targetLibraries` come from the board image, and `runner install` checked
  the board has them.
- macOS and Linux: packed by the CI host runner workflows on `14e9ce05`
  (Linux run 49852558648, macOS run 49852558689; the macOS verify job was
  cancelled by a later push, so the macOS archive was checked on this Mac,
  below). The Linux verify job's log and screenshot are
  `release/ci-linux-verify-runner.log` and `release/ci-linux-external-app.png`.
- Source commits: the runner ids name commits of this pull request
  (`14e9ce05`, `f893a170`); `main` was merged into the branch afterwards, so
  both stay in its history. Tag `runners-0.1.0-rc.1-source` points at
  `f893a170` as well.
- Provenance: the Runner release attestation workflow attested the archives
  with the manifest. `gh attestation verify <archive> -R mikevocalz/react-native-qnx`
  checks them (`release/attestations.txt`).

The first Pi 400 archive, `qnx-aarch64-pi400-af53a482a015`, refused
`--dev-server` on the board (`board/runner-attempt1-before-fix.log`):
`rnqnx_playground_qnx` did not link `rnqnx_dev_support`, so the development
client was compiled out. `f893a170` links it, and `pack-qnx-runner.sh` now
refuses a binary without the option. The release asset was replaced.

## Clean Linux host to the board (`clean-linux/transcript.txt`)

1. Environment: `QNX_HOST` and `QNX_TARGET` unset, no QNX compiler, no `.git`.
2. `rnqnx project create --project /work/notes --app-id org.example.notes --name Notes`,
   then `pnpm install`. The app's `app.json` holds the
   `@rn-qnx/expo-qnx-config-plugins` entry; the platform packages are local
   archives in `vendor/`.
3. Config change, `app.json` only: `expo.name` to `Field Notes`, `expo.icon` to
   a new 1024 px PNG, and the plugin's `window` to
   `{"controls": "windows", "titleBarStyle": "default", "initialSize": {"width": 1024, "height": 640}}`.
   `npx expo config --type public --json` reads them back through
   `@expo/config`. No `ios/`, `android/` or CMake file exists in the app.
4. `rnqnx analyze --project . --runtime <Pi runner descriptor>`: `Stock runner: sufficient`.
5. `rnqnx runner install --target qnx-aarch64-pi400 --device qnxuser@192.168.2.2`:
   downloaded from the prerelease, size and SHA-256 checked, board libraries
   checked, unpacked into `/data/home/qnxuser/rnqnx-runners/qnx-aarch64-pi400-f893a17038f1`.
   The board's copy of `rnqnx-host` has SHA-256
   `6f6f0b69cdd808505637c685d10d041ee41168bf2eb4e171edd4a01bbf67c4e6`
   (`board/board-state-after.txt`).
6. `rnqnx project dev --device qnxuser@192.168.2.2 --runner <that dir> --host-address 192.168.2.1`
   in a pseudo-terminal. It read the runner's `rnqnx-runtime.json` from the
   board, compared it with the app, copied `rnqnx-app.json` and the icon into
   `<runner>/app`, started Expo CLI (`expo start`) and launched the runner with
   the app id, name, component, window chrome and icon resolved from the Expo
   config (`clean-linux/expo-cli-session.txt`, `board/runner-dev.log`).

On the board (`board/20-runner-dev.png`): the window title is `Field Notes`,
the title bar shows the new icon and the Windows control layout (controls on
the right). The runner logged `RNQNX_DEV_PACKAGER connected` and
`RNQNX_DEV_BUNDLE_LOADED` from `http://192.168.2.1:8081`.

| Clause item                   | Result                                                                                                                                                                                                                                                                                                                              |
| ----------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Fast Refresh                  | Editing `app/(tabs)/index.js` on the clean host changed the subtitle on the board without a restart (`board/21-fast-refresh.png`); same `rnqnx-host` pid 382394404 before and after.                                                                                                                                                |
| Expo CLI owns Metro           | `qnx Bundled 25429ms index.js (1151 modules)` printed by Expo CLI; the runner fetched that bundle.                                                                                                                                                                                                                                  |
| Expo CLI owns logs            | The app's `console.log("FIELD_NOTES_HOME_RENDER")` and a `console.warn` appear in Expo CLI as `LOG` and `WARN`.                                                                                                                                                                                                                     |
| Expo CLI owns reload          | `r` in Expo CLI printed `Reloading apps`; the board logged `RNQNX_DEV_RELOAD Metro` and loaded the bundle again in the same process (`board/22-after-reload.png`).                                                                                                                                                                  |
| Native-module check before JS | Launched with an `rnqnx-app.json` that requires a Nitro module the runner lacks (`board/rnqnx-app-missing-module.json`), the runner printed `RNQNX_PLAYGROUND_PREFLIGHT_FAILED` and showed the error screen; `Running "main"` never appears (`board/runner-preflight-missing-module.log`, `board/23-preflight-missing-module.png`). |

The `No native ExponentConstants module found` warning comes from
`expo-constants`, which `expo-router` imports; the stock runner does not link
`@rn-qnx/expo-constants-qnx`. It is a warning, not an error, and the app runs.

## Standalone package with the SDP (`sdp-standalone/transcript.txt`)

The same app (the clean host's `/work/notes`, copied without `node_modules`)
was installed from its lockfile in `qnx805-build`, bundled with
`pnpm run bundle:qnx`, compiled by `hermesc` 260318099.0.5 and prepared with
`rnqnx project prepare-native` on this Mac, where `rnqnx_identity_tool` was
built from the packed CLI against Homebrew Qt. The container's host Qt has no
platform plugin to run the tool; the Mac ran it on the same absolute path the
container's mount namespace reproduces, so `native-app.json` names files both
sides can open.

- Second prebuild: the second `prepare-native` reported `"action": "unchanged"`,
  and `diff` of every file outside `node_modules` (path, size, mtime, inode,
  mode) before and after was empty (`tree-after-prepare-1.txt`,
  `tree-after-prepare-2.txt`).
- `native-app.json` (`sdp-standalone/native-app.json`) carries
  `displayName: Field Notes`, `controls: windows`, `initialSize: 1024x640` and
  the generated icon set.
- The consumer build linked `org.example.notes` (SHA-256
  `5583bd4f062dc71725611a6d44fb14af0b3b4f72524ca37896a1f2b95cee1807`) with the
  bytecode bundle (`ed5bbba2...a5e`) and `libhermesvmlean.so` (`e6f0e07e...c17`).
- On the board (`board/10-standalone.png`, `board/standalone-run.log`): the
  package was copied to `/data/home/qnxuser/v1close-expo/org.example.notes`
  and started with its `run-app.sh`. It logged
  `RNQNX_WINDOW_CHROME platform=qnx controls=windows style=default` and
  `--describe-app` printed `"displayName":"Field Notes"` with icon sizes 16 to 512. No Metro ran. It was stopped with `run-app.sh --stop-running`.

## Custom development build with the SDP (`sdp-customdev/transcript.txt`)

The same app, linked as its own consumer executable in the tree configured
with `RNQNX_ENABLE_DEV_SUPPORT=ON` (the generated identity and chrome headers
are in `sdp-customdev/`): `org.example.notes` SHA-256
`66016d63bc63181f6d8009c868b7d6201cf38771092b2329647ed7408a6871b2`, with
`libhermesvm.so` and Qt WebSockets beside it. On the board it was started by
`rnqnx project dev --launcher .../org.example.notes.devbuild/run-dev.sh` from
the clean host, again with Expo CLI as Metro
(`clean-linux/expo-cli-session-customdev.txt`, `board/customdev-run.log`).
An edit to `app/(tabs)/index.js` reached the board by Fast Refresh in the same
process, pid 387964964, with no `RNQNX_DEV_RELOAD` line
(`board/30-customdev-fast-refresh.png`). It was then stopped with
`run-app.sh --stop-running`.

## Clean macOS host (`clean-macos/transcript.txt`)

Throwaway `HOME`, packed CLI, `project create`, the same config change read
back through `@expo/config`, then `rnqnx runner fetch --target macos-arm64`
from the prerelease (size and SHA-256 checked) and `codesign --verify --strict`
on the binary and both dylibs. With `expo start --port 8082` serving Metro,
`rnqnx-host --app-id org.example.notes --app-name 'Field Notes' --component-name main --dev-server http://127.0.0.1:8082`
logged `RNQNX_DEV_BUNDLE_LOADED` and wrote `clean-macos/macos-runner.png`.
Expo CLI printed the app's warning (`clean-macos/expo-start.log`). The runner
was built against Qt 6.11.1 and ran here against Homebrew Qt 6.12.0.

## Clause by clause

| Clause                                                | Evidence                                                                                                                                                                |
| ----------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| One-command create                                    | `rnqnx project create` from the packed CLI on both clean hosts; `tests/js/cli-pack.test.mjs`                                                                            |
| Add to an existing Expo app                           | `tests/js/qnx-add-to-existing-expo.test.mjs` (40 checks, archives vendored into the app); a stock SDK 58 app on 0.88.2 is refused before any write with the pin command |
| `app.json` and `app.config.js/.ts` via `@expo/config` | `tests/js/expo-config-resolution.test.mjs` (56 checks); `expo config` read-back on both clean hosts                                                                     |
| Config plugin as the single source; second prebuild   | Created apps carry the plugin entry; name, icon and chrome reached the window from `app.json` only; second `prepare-native` changed nothing                             |
| Expo CLI owns Metro, logs, reload                     | Board session above; `patches/expo-modules-autolinking@58.1.0.patch` lets Expo CLI serve `platform=qnx`                                                                 |
| Prebuilt runner, versioned, hash-verified on download | Prerelease with three runners; `runner fetch` / `runner install` on the clean hosts; attestation                                                                        |
| Custom development build and standalone package       | Both built from the clean-host app with the SDP and run on the board: custom development build with Fast Refresh, standalone package with bytecode and no Metro         |
| Native-module requirement check before JavaScript     | Board preflight above                                                                                                                                                   |
| Autolinking outside this checkout                     | Unchanged from `docs/evidence/expo-gate-2026-11-21` and `expo-fresh-consumer-2026-11-22`; the created app's native modules were detected in `/work/notes` by `analyze`  |
| SDK 58 support list from tests, drift check           | Each row's `tests` column is generated from `tests/`; `host/sdk58-check-red.txt` (drift, exit 1) and `host/sdk58-check-green.txt`                                       |
| `apps/expo-router-example` on device                  | `docs/evidence/pi400-v1-qualification-2026-12-08` (Notes type, review, reset on the Pi 400)                                                                             |

## Limits

- Board input in this run came from the Expo CLI terminal and file edits; no
  pointer or keyboard input was sent to the apps.
- The dock entry of the dev session reads `rnqnx-host` and that of the
  standalone package `org.example.notes`; the window manager labels by process
  name. That is the `app-identity` gate's subject, not this one.
- The macOS runner's own CI verify job did not complete for `14e9ce05`; the
  checks on this Mac cover the published archive instead.

`SHA256SUMS` in this directory lists every file here; check it from this
directory with `shasum -a 256 -c SHA256SUMS`.
