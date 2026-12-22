# Pi 400 development runner

The Pi 400 runner is a prebuilt React Native QNX host for the Raspberry Pi 400
QNX image. With it you can create an Expo app and run it on the board with Fast
Refresh, without installing the QNX SDP. It is published as a prerelease on
this repository's GitHub Releases, next to the macOS arm64 and Linux x86-64 host
runners. `rnqnx runner` downloads it and checks the archive's size and SHA-256
against `rnqnx-runner-manifest.json` before using it.

## What the archive holds

| Path                     | What it is                                                                                |
| ------------------------ | ----------------------------------------------------------------------------------------- |
| `rnqnx-host`             | The runner: `rnqnx_playground_qnx` with Metro development support, no app compiled in     |
| `run-runner.sh`          | The launcher `rnqnx project dev` calls                                                    |
| `lib/`                   | Hermes (`libhermesvm.so`, with the compiler, for Metro bundles) and Qt WebSockets         |
| `qt/`                    | The public-source Qt 6.12.0 runtime the runner was linked against, with its license files |
| `rnqnx-runtime.json`     | React Native, Hermes, Qt and SDP versions and the native modules the runner carries       |
| `licenses/`, `README.md` | Notices for React Native QNX, React Native, Nitro and the third-party sources             |

It holds no QNX SDP file. libc, libscreen, EGL and the other QNX libraries come
from the board image; the manifest entry lists them as `targetLibraries`, and
`runner install` checks the board has them before it copies anything.

The prebuilt runner uses Nitro nightly 141. For source projects on nightly 145,
rebuild the runner and app with matching pins before deployment.

Native code the runner carries: React Native 0.88.1 on Hermes, Fabric through
Qt Quick, window chrome, AppState, the input lifecycle, Nitro (nightly 141),
Reanimated 4.8.1, Worklets 0.14.1 and Gesture Handler 3.5.1. Screens 4.31.0
and Safe Area Context 5.11.1 are served by the `@rn-qnx/expo-router-qnx` shims.
An app that needs any other native module needs a custom development build
(see [runner tiers](runner-tiers.md)).

## From a new app to the board

Needs Node 26 and pnpm 12.26 on your computer, and SSH key access to the board.

```sh
# 1. Install the CLI from its archive, then create the app.
npm install --global ./rn-qnx-react-native-qnx-cli-0.1.0.tgz
rnqnx project create --project notes --app-id org.example.notes --name Notes
cd notes && pnpm install

# 2. Put the runner on the board. It downloads, checks the SHA-256, checks the
#    board's libraries and unpacks into /data/home/qnxuser/rnqnx-runners/<id>.
rnqnx runner install --target qnx-aarch64-pi400 --device qnxuser@192.168.2.2

# 3. Run the app. Expo CLI (expo start) owns Metro in this terminal.
rnqnx project dev --device qnxuser@192.168.2.2 \
  --runner /data/home/qnxuser/rnqnx-runners/<id>
```

`project dev` reads the runner's `rnqnx-runtime.json` from the board and
compares it with the app before anything starts. It copies the app's
`rnqnx-app.json` and icon into `<runner>/app`, then launches the runner with
the app's id, name, component and window settings from its Expo config. The
runner checks `rnqnx-app.json` against its own native modules before any
JavaScript runs.

Save a component file and Fast Refresh updates the board. Press `r` in the
Expo CLI terminal to reload; `console.log` output appears there too.

## Change the name, icon and window chrome

All of it lives in `app.json` (or `app.config.js` / `app.config.ts`):

```json
{
  "expo": {
    "name": "Field Notes",
    "icon": "./assets/field-notes.png",
    "plugins": [
      [
        "@rn-qnx/expo-qnx-config-plugins",
        { "window": { "controls": "windows", "titleBarStyle": "default" } }
      ]
    ]
  }
}
```

Run `rnqnx project dev` again. Nothing on the board is edited by hand; the
next launch passes the new values. The icon must be a square PNG of at least
1024x1024. `window.controls` is `macos` or `windows`, `window.titleBarStyle`
is `default`, `hidden` or `none`, and `window.initialSize` is
`{ "width": W, "height": H }`.

## Standalone package

A standalone package is built from the app with the SDP: the app's own native
build with the compiled Hermes bytecode inside and no Metro connection. See
[build a native consumer app](expo-native-build.md).
