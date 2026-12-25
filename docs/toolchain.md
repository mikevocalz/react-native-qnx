# QNX Toolchain Evidence

## Current measured status (2026-11-06)

The licensed Linux/amd64 development container has QNX SDP 8.0.5. The physical
Pi 400 has executed the cross-built C++20 and Hermes probes. G0-A and the
under-30-second G0-D deploy/run check have measured evidence below. Qt 6.12.0
LTS source is selected for the temporarily licensed evaluation; a Qt target
build and real React Native rendering were still pending on that date.
Both have since run on the Pi 400: see
[the 2026-11-07 Hello World receipt](evidence/pi400-hello-world-2026-11-07.txt)
(Qt 6.12.0 evaluation build, Hermes, Fabric, RN 0.88.1, 640x480) and the
[2026-11-19 gallery runs](evidence/pr149-pi400-run2-2026-11-19/README.md)
(public-source Qt 6.12.0, 1024x768).

The host Qt floor is Qt 6.12.0: every `find_package(Qt6 ...)` in the CMake
graph asks for 6.12.0, and `scripts/doctor.sh` warns below it. CI installs
Qt 6.12.1, and the QNX runtime is built from public Qt 6.12.0 sources
([packaging](packaging.md)). Qt 6.11.x is no longer supported.

## SDP version check

Both QNX toolchain files (`vnext/cmake/qnx-aarch64le.toolchain.cmake` and
`cmake/toolchains/qnx-8.0.cmake`) run `cmake/RnqnxQnxSdp.cmake` once per
configure. QNX does not record the installed 8.0.x update in one file a build
can read, so the check uses three sources, each for what it proves:

| Source                                                        | Proves                                                             | Configure stops when                                                      |
| ------------------------------------------------------------- | ------------------------------------------------------------------ | ------------------------------------------------------------------------- |
| `_NTO_VERSION` in `$QNX_TARGET/usr/include/sys/nto_version.h` | The QNX OS ABI line (800 = QNX 8.0)                                | It is missing or below 800                                                |
| `qcc -V` (`12.2.0,gcc_ntoaarch64le` lines)                    | The compiler for the preset's target                               | `qcc -V` fails, the target is not listed, or its GCC is older than 12.2.0 |
| `RNQNX_QNX_SDP_VERSION` (environment or `-D`)                 | The 8.0.x update, as the operator read it from QNX Software Center | It is below 8.0.5 or not an `x.y.z` version                               |

Read the update in QNX Software Center (Installed > QNX Software Development
Platform) or with `qnxsoftwarecenter_clt -listInstalled`
([QNX Software Center command line](https://www.qnx.com/developers/docs/qsc/com.qnx.doc.qsc.user_guide/topic/commandline_qsc.html)),
then declare it in the build shell:

```bash
source <qnx-installation>/qnxsdp-env.sh
export RNQNX_QNX_SDP_VERSION=8.0.5
```

Without it, configure continues with the warning `QNX SDP update level not
declared` and prints `QNX SDP: not declared, _NTO_VERSION 800,
gcc_ntoaarch64le GCC 12.2.0`. `-DRNQNX_ALLOW_UNSUPPORTED_SDP=ON` turns every
stop above into a warning; builds made that way are unsupported. `pnpm qnx
doctor` (`scripts/doctor.sh`) reports the same three values and warns on a
mismatch. `tests/js/qnx-sdp-version.test.mjs` exercises the check through both
toolchain files with a fixture SDP; it has not been run against an installed
SDP older than 8.0.5.

## Container build host

`tools/qnx-sdk-container/Dockerfile` defines the Linux x86-64 build host:
Ubuntu 24.04 pinned by digest, the `scripts/bootstrap-host.sh` package set,
CMake 3.31.10, Node.js 26.14.0 and pnpm 12.26.0, each download checked against
a SHA-256 from its publisher, and a non-root `qnxbuild` user (uid 1001). The
QNX SDP is licensed and is not in the image. The container mounts an installed
SDP read-only at `/opt/qnx800`, and a login shell (`bash -l`) sources
`/opt/qnx800/qnxsdp-env.sh`. The activated licence (`~/.qnx`) is mounted from a
copy the licence holder controls, as [packaging](packaging.md#supplying-the-qnx-licence-to-a-clean-build-container)
describes.

On macOS with Colima, `scripts/qnx-sdk-container.sh` builds and creates it on
request. `status` and `start` keep their behaviour and never create anything:

```bash
scripts/qnx-sdk-container.sh build-image
scripts/qnx-sdk-container.sh create --sdp ~/qnx800 --work ~/rnqnx-work --qnx-home ~/qnx-licence-copy
scripts/qnx-sdk-container.sh status
```

`create` refuses when the container exists, builds the image only when it is
not present, and ends with the same checks as `status`. Paths must be absolute
and visible to the Colima VM (Colima mounts your home directory by default).
On a Linux host with Docker:

```bash
docker build --platform linux/amd64 -t rnqnx-qnx-sdk-build:local tools/qnx-sdk-container
docker run -d --name qnx805-build --platform linux/amd64 \
  --mount type=bind,source=$HOME/qnx800,target=/opt/qnx800,readonly \
  --mount type=bind,source=$PWD,target=/work \
  --mount type=bind,source=$HOME/qnx-licence-copy/.qnx,target=/home/qnxbuild/.qnx \
  rnqnx-qnx-sdk-build:local
docker exec -it qnx805-build bash -l
```

Pass `--build-arg BUILD_UID=$(id -u) --build-arg BUILD_GID=$(id -g)` when the
workspace belongs to another uid. The image has not been built in this
repository's CI: building it needs Docker, and using it needs the licensed
SDP.

## Windows cross-build host

The QNX SDP also installs on Windows 11 x64, where its host tools are
`qcc.exe` and `q++.exe`. The toolchain finds either name. From a shell where
the SDP's `qnxsdp-env.bat` has set `QNX_HOST` and `QNX_TARGET`, with Ninja and
CMake 3.31.9 or newer on `PATH`:

```bat
set RNQNX_QNX_SDP_VERSION=8.0.5
cmake --preset qnx-aarch64-windows-host
cmake --build --preset qnx-aarch64-windows-host
```

The preset is the `qnx-aarch64-debug` configuration, shown only when CMake
runs on Windows. No CI lane runs it, because every QNX configure needs the
licensed SDP. The supported build host remains x86-64 Ubuntu 24.04.

## Historical baseline (2026-08-14, superseded)

The following baseline described the workspace before the licensed SDP and Pi
were available. It is retained as history, not the current gate status.

### Versions then targeted

- QNX SDP 8.0.2 — the current release as of 2026-08-14, supplied by the project
  owner rather than read from an installation. The installed package identity is
  still a G0-A deliverable and overrides this line the moment it exists. An
  earlier revision of these documents claimed SDP 8.0.5, which was never
  verified against anything; that number is corrected throughout.
- Qt 6.11.1 is the current release, with 6.12 in beta. The macOS development
  host builds against 6.11.1 (ADR-0010); the target pins an LTS chosen at G0-B.

### Gate status at that baseline

G0-A is **blocked**, not passed. The current macOS arm64 workspace has no QNX
SDP environment, `qcc`, `q++`, sysroot, configured QSTI Pi, or target SSH user.
No C++ translation unit has been compiled with qcc and no QNX binary has run.

### Public configuration at that baseline

The current QNX Everywhere Porting Guide's CMake example specifies:

- `CMAKE_SYSTEM_NAME` = `QNX`;
- `CMAKE_SYSTEM_PROCESSOR` = `aarch64`;
- `q++` as the C++ compiler;
- `gcc_ntoaarch64le` as `CMAKE_CXX_COMPILER_TARGET`;
- the installed `QNX_TARGET` as `CMAKE_SYSROOT`.

The QNX SDP 8 Utilities Reference also lists `gcc_ntoaarch64le` and directs
developers to run `qcc -V` for the installed compiler/version/target list.
Those sources authorize the prepared
`vnext/cmake/qnx-aarch64le.toolchain.cmake`; they do not substitute for the
required installed output.

The QNX Everywhere June 19, 2026 public release notes list Raspberry Pi 4 QSTI
package `com.qnx.qnx800.quickstart.rpi4` at package version
`0.4.0.00297T202606061645L` / build 297 and say that QSTI/CTI release supports
QNX SDP 8.0.4. That is registry documentation, not the identity of a target in
this project; the installed package/build must still be captured from the Pi.

Sources:

- [QNX Everywhere Porting Guide — CMake](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.qpg/topic/port_CMake.html)
- [QNX SDP 8 Utilities Reference — q++, qcc](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/q/qcc.html)
- [QNX Everywhere — installing the Raspberry Pi QSTI](https://www.qnx.com/developers/docs/qnxeverywhere/com.qnx.doc.target_images/topic/qsti/install.html)
- [QNX Everywhere release notes](https://www.qnx.com/developers/docs/qnxeverywhere/rel_notes.html)

## Required installed evidence

Run the following only on the licensed x86-64 Linux QNX development host with
the SDP environment sourced and explicit target SSH variables set:

```bash
export QNX_TARGET_IP=<pi-host-or-address>
export QNX_TARGET_USER=<verified-qsti-user>
# Optional when the key is not already available through SSH configuration:
export QNX_SSH_KEY=<private-key-path>

./scripts/validate-g0-a.sh
```

The script captures local evidence under ignored `artifacts/g0/`, requires the
installed `qcc -V` list to contain `gcc_ntoaarch64le`, cross-builds the probe,
copies that exact binary to the Pi, verifies its deterministic output, and
enforces the specification's under-30-second deploy/run threshold.

After the run, review the evidence for account, license, host, and path data.
Commit only a sanitized transcript here containing:

1. SDP and QSTI package/build identities;
2. the complete safe `qcc -V` and `q++ -V` compiler/target lines;
3. the configure and build result for preset `qnx-pi4`;
4. `RNQNX_G0_CXX20_OK ranges=12 designated=21 jthread=34` from the Pi;
5. measured deploy-and-run seconds, target model, and QNX OS identity.

Do not replace this blocked status with anticipated output.

## Physical Pi 400 timed check — 2026-11-06

The licensed Linux/amd64 SDP 8.0.5 build of `rnqnx_g0_cxx20_probe` was
rechecked with CMake/Ninja (`qnx-aarch64-debug`, no work to do). Both `qcc -V`
and `q++ -V` reported GCC 12.2.0 targets `gcc_ntox86_64`,
`gcc_ntoaarch64le`, and their `_cxx`/`_gpp` variants.

An equivalent measured deploy/run check used Mac `scp -O`, a separate SSH
`chmod`, and a separate SSH execution against the physical Pi 400, including
three password-authenticated connections. This is not a claim that the
Linux-only `validate-g0-a.sh` was run unchanged.

```text
RNQNX_G0_CXX20_OK ranges=12 designated=21 thread=34 jthread=unsupported
DEPLOY_RUN_SECONDS=8.177
```

This is below G0-D's 30-second threshold. G0-A's thread fallback remains
explicit: this SDP's standard library does not provide `std::jthread`.
The target has the QNX Everywhere 8.0.5 package set; its kernel identifies as
QNX 8.0.0. Graphics remains a separately verified manual compatibility setup,
with recovery boot selected; this timing does not prove Qt or RN rendering.
