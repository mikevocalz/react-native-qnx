# `developer-path`: agent-run independent journey, 2026-12-16

Label: **agent-run independent journey**. A Claude Code agent worked as a new
licensed developer, starting from the published docs (README, `docs/getting-started`,
the docs site) on a fresh Ubuntu root filesystem. It is not a human developer.

**The `developer-path` gate stays `pending`.** The clean from-scratch run did not
finish: the build VM crashed during its first step. The `@rn-qnx` npm scope is
unclaimed.

Machine-readable record: [receipt.json](receipt.json). Logs: [journey-1/logs](journey-1/logs),
[journey-1/logs-ubuntu2204](journey-1/logs-ubuntu2204), [journey-2/logs](journey-2/logs).
Hashes: [SHA256SUMS](SHA256SUMS).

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

## Journey 2: from scratch, not completed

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

- A clean run of `first-app-on-pi400.md` on merged main with zero off-doc steps.
- This host's own Qt for QNX build past the host-tools stage, and `audit-and-stage.sh`.
- `ssh-copy-id` against the board, a human licensed developer run, npm publication.

## Seen, not fixed here

- `expo-router-qnx`'s `QtTabBar` passes a native prop named `position`, which Fabric also parses as Yoga's `position`. The log shows `Could not parse yoga::PositionType: bottom`; the tab bar still rendered.
- The app executable's `DT_RPATH` holds build-host paths and an empty entry. On the board the loader falls through to `LD_LIBRARY_PATH`.
