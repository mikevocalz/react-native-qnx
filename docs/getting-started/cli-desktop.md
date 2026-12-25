# Preview on this computer: rnqnx run desktop

```bash
pnpm desktop                 # rnqnx run desktop
rnqnx run desktop --dry-run  # the plan as JSON
```

Opens the app in a window on your Mac or Linux computer, with Fast Refresh. You
need no QNX SDP and no board. It is the QNX counterpart of
[Legend Spark's](https://legend.so/spark/development/) `npm run macos` with
Spark Runner: the native host is downloaded, not compiled.

The preview uses the same Fabric adapter and Qt Quick views as the QNX runner,
so layout, text, input and navigation can be checked. It is not evidence of a
QNX run: it uses desktop Qt, your GPU and your window system. Use
[`rnqnx run qnx`](cli-run.md) for a board.

## What it does

1. Reads the app's name, id and component from its Expo config.
2. Picks the host runner for this computer and the app's installed React Native
   version from the runner manifest, downloads it, checks its size and SHA-256
   and unpacks it once into the runner cache.
3. Compares React Native and Nitro versions with the app, and stops with both
   sides named when they differ.
4. Finds a desktop Qt 6 no older than the one the runner was built with.
5. Starts Metro (`expo start` when the app depends on `expo`) and opens the
   window. Closing the window stops Metro.

| Option                | Default                 | Meaning                                              |
| --------------------- | ----------------------- | ---------------------------------------------------- |
| `--project <dir>`     | `.`                     | the app                                              |
| `--port`              | `8081`                  | Metro's port; it must be free                        |
| `--metro expo/rnqnx`  | `expo` with expo        | which server runs Metro                              |
| `--manifest <url>`    | `RNQNX_RUNNER_MANIFEST` | another runner manifest                              |
| `--runner <dir>`      |                         | a host runner you built or unpacked                  |
| `--qt-dir <prefix>`   | `RNQNX_QT_DIR`          | the Qt to load; otherwise `qtpaths6` on PATH decides |
| `--screenshot <file>` |                         | render the first frame to a PNG and exit             |
| `--reset-cache`       |                         | clear Metro's cache                                  |

## Qt

The host runner does not contain Qt. Install the version the command asks for,
with the Qt WebSockets module, from the
[Qt Online Installer](https://doc.qt.io/qt-6/get-and-install-qt.html) or with
[aqtinstall](https://aqtinstall.readthedocs.io):

```bash
aqt install-qt linux desktop 6.12.1 linux_gcc_64 -m qtwebsockets -O ~/Qt
export RNQNX_QT_DIR=~/Qt/6.12.1/gcc_64
```

## Which computers

| Computer     | Runner                                             |
| ------------ | -------------------------------------------------- |
| macOS arm64  | built and rendered in CI (`macos-host-runner.yml`) |
| Linux x86-64 | built and rendered in CI (`linux-host-runner.yml`) |
| Windows      | none; use WSL 2, which is untested here            |

## The published runners are behind

The default manifest is `runners-0.1.0-rc.1`, built for React Native 0.88.1 and
Nitro nightly 141. This checkout creates apps on 0.88.2 and nightly 145, so the
download stops with "No prebuilt ... runner". Until the owner publishes a newer
runner release ([procedure](../releases/publish-runner-release.md)), download
the `linux-x86_64-expo-runner-*` or `macos-arm64-expo-runner-*` artifact of a
current workflow run, unpack its runner archive and pass the directory with
`--runner`.
