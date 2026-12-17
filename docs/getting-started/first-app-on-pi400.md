# Your first app on a Raspberry Pi 400

This runbook takes a new app from `project create` to a window on a Raspberry
Pi 400 running QNX 8.0.5, on a host that starts with nothing but Ubuntu and
the QNX SDP. Run the steps in order. Every step below ran in this order on a
fresh Ubuntu 24.04 amd64 root filesystem on 2026-12-17, from `main` at
`e2af2f3c`, in about 95 minutes of wall time on 6 CPU cores:
[receipt](../evidence/developer-path-journey-2026-12-16/README.md).

You need:

- An x86-64 Linux build host running Ubuntu 24.04 LTS, with about 30 GB free
  for the Qt, Hermes and app builds. On an Apple silicon Mac, use an amd64
  Linux container or VM; Colima and Docker Desktop need Rosetta (or QEMU)
  emulation of amd64.
- A QNX Software Development Platform 8.0 license on your own myQNX account,
  and QNX SDP 8.0.5 installed and activated on that host.
- A Raspberry Pi 400 that boots the custom BCM2711 QNX 8.0.5 image to the QNX
  desktop, with USB input and GPU access set up as in
  [the Pi 400 bring-up](raspberry-pi-400.md) and
  [the desktop guide](pi400-desktop-app.md#what-the-desktop-runs), on a network
  the build host can reach.

## 1. Prepare the build host

Install Git, clone the repository into your home directory and run the host
bootstrap. The bootstrap installs the compilers, Ninja, Python, CMake 3.31.9
(from Kitware, checked against its SHA-256), Node 26 and pnpm 12.26.0, then
installs the workspace. Run it as a user with `sudo`; in a root shell, leave
`sudo` out.

```bash
sudo apt-get update && sudo apt-get install -y git ca-certificates
cd ~
git clone https://github.com/mikevocalz/react-native-qnx.git
cd react-native-qnx
./scripts/bootstrap-host.sh
```

It ends with `Host bootstrap complete.` It refuses Ubuntu releases before
24.04, whose Ninja and Python are older than the repository needs.

## 2. Install the QNX SDP and check the host

Install QNX SDP 8.0.5 with QNX Software Center and activate your license. The
activation writes your license under `~/.qnx/license/`. Then, in every build
shell:

```bash
source ~/qnx800/qnxsdp-env.sh   # your SDP install directory
pnpm qnx doctor
```

What you should see: `Environment OK (1 warnings).` The warning says that no
Qt host tools are on `PATH`. Step 3 builds them; you do not need Qt on `PATH`.

## 3. Build Qt 6.12.0 for QNX from public source

Download the Qt source archive and the three qtbase security patches, then run
the build and the staging script from
[`scripts/qt-public`](../../scripts/qt-public/README.md). The scripts check
every download against its SHA-256.

```bash
export QT_PUBLIC_ROOT=~/qt-6.12.0-public
export QT_PUBLIC_BUILD=~/qt-6.12.0-public/build
export QNX_SDP=~/qnx800
mkdir -p "$QT_PUBLIC_ROOT/download/cve-patches"
cd "$QT_PUBLIC_ROOT/download"
curl -fLO https://download.qt.io/official_releases/qt/6.12/6.12.0/single/qt-everywhere-src-6.12.0.tar.xz
cd cve-patches
for f in CVE-2026-116337-qtbase-6.12-0001.diff CVE-2026-116337-qtbase-6.12-0002.diff \
         CVE-2026-105924-qtbase-6.12.diff; do
  curl -fLO "https://download.qt.io/official_releases/qt/6.12/$f"
done
cd ~/react-native-qnx/scripts/qt-public
JOBS=4 ./single-pass-build.sh
./audit-and-stage.sh
```

`single-pass-build.sh` prints one `=== <stage> exit=0` line per stage:
`extract`, `cve-patches`, `qnx-patches`, `host-tools`, `qnx-core`, `qtsvg`
and `qtimageformats`. It builds two things you use later:

| Path                                 | What it is                                                                  |
| ------------------------------------ | --------------------------------------------------------------------------- |
| `$QT_PUBLIC_BUILD/host-build/qtbase` | Qt 6.12.0 for the build host: the tools, and Core and Gui for the icon tool |
| `$QT_PUBLIC_BUILD/qnx-build/qtbase`  | Qt 6.12.0 for QNX aarch64le, which your app links against                   |

`audit-and-stage.sh` writes the runtime you copy to the board to
`$QT_PUBLIC_ROOT/runtime` (`lib/`, `plugins/`, `qml/` and `licenses/`).

## 4. Build Hermes for QNX

```bash
cd ~/react-native-qnx
pnpm hermes:qnx:prepare
pnpm hermes:qnx:configure
cmake --build build/hermes-qnx-aarch64 --parallel 4 --target hermesvmlean jsi
```

The last command writes `build/hermes-qnx-aarch64/lib/libhermesvmlean.so`.

## 5. Create the app

```bash
node packages/react-native-qnx-cli/src/bin.mjs project create \
  --project ../notes-qnx --app-id org.example.notes --name "Notes"
cd ../notes-qnx
pnpm install
cd ../react-native-qnx
```

`project create` prints JSON with `"action": "created"`. The app is an
expo-router starter with a drawer around three tabs. See
[creating an Expo project](expo-project-create.md) for what it contains.

## 6. Bundle and compile to Hermes bytecode

```bash
node packages/react-native-qnx-cli/src/bin.mjs project bundle --project ../notes-qnx
HERMESC=node_modules/.pnpm/hermes-compiler@260318099.0.5/node_modules/hermes-compiler/hermesc/linux64-bin/hermesc
"$HERMESC" -O -emit-binary -out ../notes-qnx/build/qnx/app.bundle.hbc ../notes-qnx/build/qnx/app.bundle.js
```

The bundle step ends with `"action": "bundled"`. `hermesc` prints warnings
for the minified bundle and exits 0. Use this `hermesc`: the bytecode must come
from the same Hermes version as `libhermesvmlean.so`.

## 7. Prepare and build the native app

```bash
export RNQNX_QT_QNX=$QT_PUBLIC_BUILD/qnx-build/qtbase
export RNQNX_QT_HOST=$QT_PUBLIC_BUILD/host-build/qtbase
CMAKE_PREFIX_PATH=$RNQNX_QT_HOST node packages/react-native-qnx-cli/src/bin.mjs \
  project prepare-native --project ../notes-qnx --platform qnx --bundle build/qnx/app.bundle.hbc
CMAKE_BUILD_PARALLEL_LEVEL=4 pnpm qnx project build-native --project ../notes-qnx --window-chrome
```

`prepare-native` builds `rnqnx_identity_tool` against the host Qt the first
time, generates the icon set and writes `build/qnx/native-app.json`.
`build-native` reads `RNQNX_QT_QNX`, `RNQNX_QT_HOST` and the Hermes build from
step 4 (or `--qt`, `--qt-host` and `--hermes`), builds with the
`qnx-aarch64-release` preset (`-O2`) and `CMAKE_BUILD_PARALLEL_LEVEL` jobs
(default 2; each job can use 1 GB of memory), and ends with JSON that names the
executable and its SHA-256:
`../notes-qnx/build/qnx/native/consumer/qnx/org.example.notes/org.example.notes`.

## 8. Set up SSH access to the board

The deploy step logs in as `qnxuser` with an OpenSSH key; it never asks for a
password. Put the board's address and your key in two variables, which the
rest of this page uses:

```bash
B=qnxuser@<board-address>
K=~/.ssh/qnx-pi400        # a private key that qnxuser on the board accepts
ssh -i $K $B uname -a
```

The first connection asks you to confirm the board's host key; answer `yes`.

If you have no key the board accepts yet, make one and install it with the
image's `qnxuser` password, then run the `ssh` line again:

```bash
ssh-keygen -t ed25519 -f ~/.ssh/qnx-pi400 -N ''
ssh-copy-id -i ~/.ssh/qnx-pi400.pub $B
```

What you should see: `QNX qnxpi 8.0.0 ... RaspberryPi400 aarch64le`. Then check
the input and GPU nodes and the user's groups:

```bash
ssh -i $K $B 'ls -l /dev/io-hid/io-hid /dev/drm/card0 /dev/drm/renderD128; id'
```

All three nodes must exist with group `screen` (36) access, and `id` must list
`36(screen)`. If not, fix the board first
([GPU node access](raspberry-pi-400.md#gpu-node-access)).

## 9. Copy the Qt runtime and the launcher to the board

```bash
tar -C "$QT_PUBLIC_ROOT" -czf /tmp/qt612-runtime.tgz runtime
scp -i $K /tmp/qt612-runtime.tgz $B:/data/home/qnxuser/
ssh -i $K $B 'cd /data/home/qnxuser && mkdir -p rnqnx-qt && tar -xzf qt612-runtime.tgz -C rnqnx-qt && rm qt612-runtime.tgz'

node packages/react-native-qnx-cli/src/bin.mjs project desktop-entry --project ../notes-qnx \
  --app-dir /data/home/qnxuser/rnqnx-apps/notes --qt-root /data/home/qnxuser/rnqnx-qt/runtime \
  --run-as qnxuser
ssh -i $K $B 'mkdir -p /data/home/qnxuser/rnqnx-apps/notes'
scp -i $K ../notes-qnx/build/qnx/desktop/run-app.sh $B:/data/home/qnxuser/rnqnx-apps/notes/
```

`desktop-entry` writes `build/qnx/desktop/run-app.sh`, the launcher that sets
the Qt environment and keeps one copy of the app running. `--qt-root` is where
the `tar` line above put the runtime.

## 10. Deploy and launch

```bash
pnpm qnx project run --project ../notes-qnx --device $B --identity $K \
  --launcher /data/home/qnxuser/rnqnx-apps/notes/run-app.sh
```

`project run` checks each step, rebuilds the native app if anything changed
(with the window chrome, which handles the launcher's `--replace`), copies the
executable, `app.bundle.js`, the icons and `libhermesvmlean.so` into the
launcher's directory, and starts the launcher with `--replace`. It reads the
same `RNQNX_QT_QNX`, `RNQNX_QT_HOST` and `CMAKE_PREFIX_PATH` as step 7, so run
it in the same shell. It prints one line per step:

```text
config             done          Notes from app.json via @expo/config 58.0.10
bundle             done          build/qnx/app.bundle.hbc
native-descriptor  done          build/qnx/native-app.json and icon set for org.example.notes
native-build       done          build/qnx/native
deploy             done          payload copied to qnxuser@<board-address>:/data/home/qnxuser/rnqnx-apps/notes
launch             done          sent /data/home/qnxuser/rnqnx-apps/notes/run-app.sh --replace to qnxuser@<board-address>; startup not checked
```

## 11. Check that it runs

The window opens on the board's display. From the build host, check that the
app is running and read its log:

```bash
ssh -i $K $B 'pidin -F "%a %N %U" | grep org.example.notes; tail /tmp/rnqnx-org.example.notes.log'
```

What you should see: one `org.example.notes` process, and `Running "main"` and
`RNQNX_WINDOW_CHROME ... mode=native` in the log.

To capture the window, run the launcher with `--screenshot`. It replaces the
running copy, renders once, writes the PNG and exits:

```bash
ssh -i $K $B 'sh /data/home/qnxuser/rnqnx-apps/notes/run-app.sh --replace --screenshot /tmp/notes.png'
scp -i $K $B:/tmp/notes.png .
```

The log line `RNQNX_PLAYGROUND_SCREENSHOT /tmp/notes.png 640x424` confirms it.
The picture shows the Notes title bar, the drawer button and the Home,
Explore and Controls tabs.

Run step 10 again to start the app after an edit. Stop it with:

```bash
ssh -i $K $B 'sh /data/home/qnxuser/rnqnx-apps/notes/run-app.sh --stop-running'
```

It prints `RNQNX_SINGLE_INSTANCE stopped org.example.notes`.

## Next

- Edit and see changes on the board with Fast Refresh:
  [development workflow](dev-workflow.md).
- Add a desktop tile: [launcher tile](pi400-desktop-app.md#launcher-tile).
- Change the name, icon and window: [app identity](app-identity.md) and
  [window chrome](window-chrome.md).
