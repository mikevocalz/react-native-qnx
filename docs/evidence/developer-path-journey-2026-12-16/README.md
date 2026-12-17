# `developer-path`: agent-run independent journey, 2026-12-16 and 17

Label: **agent-run independent journey**. A Claude Code agent worked as a new
licensed developer, starting from the published docs (README, `docs/getting-started`,
the docs site) on a fresh Ubuntu root filesystem. It is not a human developer.

**Result.** Journey 3 created, built, deployed and ran an app on the Pi 400 from
a plain `git clone` of `main` at `e2af2f3c` (target: the Pi 400 below), running
[Your first app on a Raspberry Pi 400](../../getting-started/first-app-on-pi400.md)
in order with every step at exit 0. **The `developer-path` gate is `passed`.**
Package contents and ownership were checked as the gate requires: the tarballs
are clean, and the `@rn-qnx` npm scope does not exist yet. v1 is not published
to npm. Nothing may be published until the owner creates that scope and the
ownership check is repeated.

Machine-readable record: [receipt.json](receipt.json). Logs: [journey-3/logs](journey-3/logs),
[journey-1/logs](journey-1/logs), [journey-1/logs-ubuntu2204](journey-1/logs-ubuntu2204),
[journey-2/logs](journey-2/logs). Hashes: [SHA256SUMS](SHA256SUMS).

## Journey 3: from scratch on `main`, 2026-12-17

A new container and a new `ubuntu:24.04` amd64 root filesystem with no Git,
Node, CMake, Ninja, Python, curl or SSH. Steps in runbook order, from
[journey-3/steps.tsv](journey-3/steps.tsv):

| Runbook step               | Commands as logged                                                                                               | Wall         | Exit |
| -------------------------- | ---------------------------------------------------------------------------------------------------------------- | ------------ | ---- |
| 1. Prepare the build host  | `apt-get install git ca-certificates`, `git clone` (HEAD `e2af2f3c`), `./scripts/bootstrap-host.sh`              | 43+8+488 s   | 0    |
| 2. SDP and doctor          | `source ~/qnx800/qnxsdp-env.sh`, `pnpm qnx doctor`: `Environment OK (1 warnings)`                                | 4 s          | 0    |
| 3. Qt 6.12.0 for QNX       | downloads, `JOBS=4 ./single-pass-build.sh` (host tools 2131 s, QNX core 1830 s), `audit-and-stage.sh`            | 12+4110+83 s | 0    |
| 4. Hermes for QNX          | `hermes:qnx:prepare`, `hermes:qnx:configure`, `cmake --build ... hermesvmlean jsi`                               | 17+49+284 s  | 0    |
| 5. Create the app          | `project create --project ../notes-qnx ...`, `pnpm install`                                                      | 7+14 s       | 0    |
| 6. Bundle and bytecode     | `project bundle` (1,457,966 bytes), `hermesc -O -emit-binary` (2,225,416 bytes)                                  | 23+6 s       | 0    |
| 7. Prepare and build       | `prepare-native` (built `rnqnx_identity_tool` on the public host Qt), `build-native --window-chrome` (449 edges) | 18+519 s     | 0    |
| 8. SSH access              | `ssh -i $K $B uname -a`, device node and group check                                                             | 1 s          | 0    |
| 9. Qt runtime and launcher | runtime tarball to `rnqnx-qt`, `project desktop-entry --qt-root ...`, `run-app.sh` copied                        | 22 s         | 0    |
| 10. Deploy and launch      | `project run --device $B --launcher .../run-app.sh`: all six steps `done`                                        | 7 s          | 0    |
| 11. Check, capture, stop   | one `org.example.notes` process; `--screenshot`; step 10 again; `run-app.sh --stop-running`                      | 15 s         | 0    |

Total 5,730 s. The executable's SHA-256 is `74cb3a57…0b61678c`. The log showed
`Running "main"` and `RNQNX_WINDOW_CHROME platform=qnx ... window=640x480 mode=native`.
[journey-3/notes-pi400.png](journey-3/notes-pi400.png) (SHA-256 `7a2fdbb6…ad5e12a`)
is the app's own window capture: the Notes title bar, the drawer button and the
Home, Explore and Controls tabs. After `--stop-running`, `pidin` listed no
`org.example` process.

What the run did that the runbook does not say:

- The shell was root (a chroot in a privileged container), so `sudo` was left
  out, as the runbook says to do in a root shell.
- The SDP tree was bind-mounted read-only at `~/qnx800`, and the activated
  seat's license file was copied to `~/.qnx/license`. That stands in for
  installing and activating the SDP.
- The first `ssh` used `-o StrictHostKeyChecking=accept-new` in place of
  typing `yes` at the host key prompt. The runbook now says to answer `yes`.
- Each logged step ran in a new shell, so the step 3 and step 7 variables were
  exported again from [journey-3/journey-env.sh](journey-3/journey-env.sh).
- Before step 9 the agent removed `rnqnx-qt` and `rnqnx-apps` from the board.
  Its own journey 1 had left them there.

## Setup

| Item         | Value                                                                                                                                                                                                             |
| ------------ | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Start commit | `1a40716d` (main, 2026-12-16)                                                                                                                                                                                     |
| Build host   | `ubuntu:24.04` amd64 exported into a new ext4 image and entered with `chroot` in a privileged container on the shared Colima VM (6 CPUs, 12 GiB, Rosetta after 17:27 UTC). First attempt on `ubuntu:22.04` amd64. |
| QNX SDP      | 8.0.5 tree from the owner's licensed install, bind-mounted read-only at `~/qnx800`. The activated seat's `~/.qnx/license/licenses` was copied in. No SDP file is in the repository or this folder.                |
| Board        | Raspberry Pi 400, custom BCM2711 QNX 8.0.5 image, `qnxuser@192.168.2.2`. The image, USB input and GPU node setup were already in place. Board lock taken for every board step.                                    |
| SSH          | The board already accepts the key in `~/qnx-pi400-8.0.5/pr102-ssh/`; it was used as `~/.ssh/qnx-pi400`. The runbook's `ssh-copy-id` branch was not run, because adding a key to the board was not permitted.      |

## Journey 1: exploratory

The agent followed the docs, stopped at each defect, fixed it on
`fix/developer-path-clean-host` and carried on. Steps whose names start with
`x-` used a fix that was not merged yet, or the 2026-11-22 public-source Qt for
QNX tree and runtime, because this host's own Qt build was still compiling.

It ended with the app made by `project create` running on the Pi 400 through
`project run` (descriptor, native build, deploy and detached launch), one
`org.example.notes` process, and `run-app.sh --stop-running` stopping it.
[notes-pi400.png](journey-1/notes-pi400.png) is the app's own window capture:
the title bar, the drawer button and the Home, Explore and Controls tabs.

### Defects found and fixed

| #   | What stopped the developer                                                                                                                                              | Fix                                                                                          |
| --- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| 1   | `bootstrap-host.sh` ran apt for 984 s, then `CMake 3.31.9 or newer is required`. The docs said it installs CMake. As root: `sudo: command not found`.                   | Installs Kitware CMake 3.31.9 (SHA-256 checked), works as root, adds `openssh-client` (#263) |
| 2   | On the documented Ubuntu 22.04, doctor: `ninja 1.10.1 is too old`, `python3 3.10.12 is too old`, with Fix lines pointing at the bootstrap.                              | Ubuntu 24.04 is the canonical host; bootstrap refuses older Ubuntu (#263)                    |
| 3   | Qt build guard: `requires usable pidfds: [Errno 38]` under QEMU amd64.                                                                                                  | Fixed on main first by #258 (cgroup fallback)                                                |
| 4   | `pnpm hermes:qnx:configure`: `Could not locate host hermesc`.                                                                                                           | Resolves `hermes-compiler` through react-native (#263)                                       |
| 5   | Docs said Hermes for QNX is built by `prepare` and `configure`; `configure` does not build.                                                                             | Docs give the build command (#263)                                                           |
| 6   | `project bundle` exited 124 with no message after a fixed 120 s.                                                                                                        | `RNQNX_BUNDLE_TIMEOUT_S`, default 600 s, with a message (#263)                               |
| 7   | `prepare-native`: `Could not find the Qt platform plugin "offscreen"`. No documented Linux host Qt has it.                                                              | `configure-host.sh` builds `QOffscreenIntegrationPlugin` (#263)                              |
| 8   | No doc on giving the build host SSH access to the board.                                                                                                                | Runbook step 8 (#263)                                                                        |
| 9   | `build-native`: `QNX Hermes build tree not found: .../build/hermes-qnx-`, then `find_package(Qt6)` failed.                                                              | `--qt`, `--qt-host`, `--hermes` and env vars; toolchain find root; Hermes default (#263)     |
| 10  | `run-app.sh` hard-coded this lab board's Qt runtime path.                                                                                                               | `project desktop-entry --qt-root` (#263)                                                     |
| 11  | No doc on copying the Qt runtime to a new board.                                                                                                                        | Runbook step 9 (#263)                                                                        |
| 12  | No doc went from `project create` to the board.                                                                                                                         | `docs/getting-started/first-app-on-pi400.md` (#263)                                          |
| 13  | Debug build: `_FORTIFY_SOURCE > 0 requires compiling with optimization` under `-Werror`.                                                                                | Toolchain undefines it in Debug (#263)                                                       |
| 14  | Debug build: React Native `-Werror=return-type` in debug-only code. Every board build had used Release.                                                                 | `build-native` uses the Release preset with the GCC 12 demotions (#263)                      |
| 15  | `build-native` fixed at two jobs.                                                                                                                                       | `CMAKE_BUILD_PARALLEL_LEVEL` (#263)                                                          |
| 16  | Release flags came out `-O3` (CMake's QCC module); `-Werror=alloc-size-larger-than` in `AttributedString.cpp`.                                                          | Toolchain sets the flag cache entries to `-O2` (#263)                                        |
| 17  | `project run` rebuilt without the window chrome; the app rejected `--replace` (`Unknown option 'replace'`) and never started while the run reported the launch as sent. | `project run` builds QNX with `--window-chrome` (#263)                                       |

The step-by-step notes are in [journey-1/defects.md](journey-1/defects.md).

## Journey 2: from scratch on the PR head, not completed

A second new container, candidate `e3048f79` (PR #263 head), runbook step 1.
`bootstrap-host.sh` failed twice on Ubuntu's security mirror (`404 Not Found`
for `python3.12-dev 3.12.3-1ubuntu0.19`). The third attempt was downloading
packages when the Colima VM crashed at 2026-12-16T20:45:23Z
(`VirtualMachineStateError`, "The virtual machine is no longer live"). It took
down every container on the VM. Restarting the VM needs `colima stop`, which
this agent was not permitted to run.

## Packages

Reviewed at `1a40716d`; details in [package-review.json](package-review.json).

- No secrets, SDK or evaluation-Qt payloads, ELF files or local paths in any of the 12 tarballs.
- No package directory had a LICENSE, and no manifest had `repository` or `publishConfig`. PR #264 adds them.
- `add-qnx` wrote `file:` links that pnpm could not install, and the CLI package is private. PR #259 (expo lane) vendors archives and packs the CLI.
- Ownership: all 12 `@rn-qnx/*` names and the unscoped names return E404. The registry answers `Scope not found` for `rn-qnx`. The npm user `mikevocalz` exists and owns no packages.

## Not run

- `ssh-copy-id` against the board (the board already accepted the key).
- A run by a human licensed developer.
- npm publication.

## Seen, not fixed here

- `expo-router-qnx`'s `QtTabBar` passes a native prop named `position`, which Fabric also parses as Yoga's `position`. The log shows `Could not parse yoga::PositionType: bottom`; the tab bar still rendered.
- The app executable's `DT_RPATH` holds build-host paths and an empty entry. On the board the loader falls through to `LD_LIBRARY_PATH`.
