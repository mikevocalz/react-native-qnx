# Architecture Decision Records

This directory records significant architectural decisions for `react-native-qnx`. Each ADR follows the template in `adr-template.md`.

## Index

| ADR                                                           | Title                                                           | Status                                             | Date       |
| ------------------------------------------------------------- | --------------------------------------------------------------- | -------------------------------------------------- | ---------- |
| [0001](0001-qt-quick-backend.md)                              | Qt Quick as the QNX component backend                           | Accepted; scoped Pi 400 proof                      | 2026-08-13 |
| [0002](0002-qt-quick-item-instantiation.md)                   | Qt Quick built-in-item instantiation                            | Provisional; Pi benchmark open                     | 2026-08-13 |
| [0003](0003-skia-initial-renderer.md)                         | Skia as the initial graphics renderer                           | Superseded                                         | 2026-07-19 |
| [0004](0004-nitro-modules.md)                                 | Nitro Modules for native application APIs                       | Accepted                                           | 2026-07-19 |
| [0005](0005-hermes-only.md)                                   | Hermes as the initial JavaScript engine                         | Accepted                                           | 2026-07-19 |
| [0006](0006-expo-dev-builds.md)                               | Expo development builds instead of Expo Go                      | Accepted                                           | 2026-07-19 |
| [0007](0007-self-hosted-build-infra.md)                       | Self-hosted QNX build infrastructure                            | Accepted                                           | 2026-07-19 |
| [0008](0008-version-pinning.md)                               | Version-pinning strategy                                        | Accepted; current line 2026-12-21                  | 2026-07-19 |
| [0009](0009-fabric-only.md)                                   | Fabric-only renderer architecture                               | Accepted                                           | 2026-08-13 |
| [0010](0010-macos-qt-development-host.md)                     | macOS as a development host                                     | Accepted                                           | 2026-08-14 |
| [0011](0011-qt-module-licensing.md)                           | Qt module licensing gate                                        | Restricted evaluation; open-source matrix proposed | 2026-08-14 |
| [0012](0012-quick-controls-styling.md)                        | Quick Controls style for QNX                                    | Proposed                                           | 2026-08-14 |
| [0013](0013-open-source-qt.md)                                | Open-source Qt without a paid-license prerequisite              | Accepted                                           | 2026-11-07 |
| [0015](0015-marathon-linux-wayland-native-target.md)          | MarathonOS Linux/Wayland target on the shared Qt/Fabric backend | Accepted 2026-11-19; `.marathon` delivery Proposed | 2026-11-02 |
| [0016](0016-window-chrome-on-qnx-screen.md)                   | Client-drawn window chrome on QNX Screen                        | Proposed; Pi 400 receipts, gate passed             | 2026-11-12 |
| [0017](0017-qt-qnx-optimization-level.md)                     | Compile public-source Qt for QNX at -O2                         | Accepted; -O2 build ran 2026-11-12                 | 2026-11-12 |
| [0018](0018-runner-hosting-and-sdp-boundary.md)               | Runner hosting, signing and the QNX SDP boundary                | Accepted; runners-0.1.0-rc.1 prerelease            | 2026-11-12 |
| [0019](0019-nitro-package-metadata.md)                        | QNX native build metadata for Nitro packages                    | Accepted; host tests only                          | 2026-11-12 |
| [0020](0020-worklets-reanimated-gesture-handler-bootstrap.md) | Native bootstrap for Worklets, Reanimated and Gesture Handler   | Accepted; Pi 400 runs 2026-11-13 and 2026-11-19    | 2026-11-13 |
| [0021](0021-javascript-thread-off-the-qt-gui-thread.md)       | JavaScript on its own thread, off the Qt GUI thread             | Proposed; opt-in, host, VM and Pi 400 test host    | 2026-11-21 |
| [0022](0022-marathon-launcher-entry-generator.md)             | Marathon launcher entry generator, and the scope lift for it    | Accepted; host tests only, no Marathon device      | 2026-11-21 |
| [0023](0023-pi400-stands-in-for-device-parity.md)             | The Pi 400 stands in for the device-parity gate                 | Accepted (owner Mike, 2026-11-23)                  | 2026-11-23 |
| [0024](0024-minimize-on-qnx-screen.md)                        | Minimize on QNX Screen, and what AppState reports               | Proposed; Pi 400 and VM passed, stock winmgr open  | 2026-11-23 |
| [0025](0025-pi400-performance-budgets-proposed.md)            | Pi 400 performance budgets from the 2026-11-24 runs             | Accepted (owner Mike, six measured limits)         | 2026-12-06 |
| [0026](0026-expo-commands-for-out-of-tree-platforms.md)       | Expo-style app commands from the platform CLI                   | Accepted; host tests and CI only                   | 2026-12-21 |
| [0027](0027-thread-roles-and-scheduling-priorities.md)        | Thread roles and scheduling priorities                          | Proposed; records today's threads, no change       | 2026-12-21 |
| [0028](0028-device-access-safety.md)                          | Device access safety                                            | Proposed; no security policy yet                   | 2026-12-21 |
| [0029](0029-platform-codegen-without-nitrogen.md)             | Platform codegen without Nitrogen                               | Accepted as current practice; host tests only      | 2026-12-21 |

ADR-0015 was filed as a second ADR-0013 and renumbered on 2026-11-11. Links to
`0013-marathon-linux-wayland-native-target.md` now point to
[ADR-0015](0015-marathon-linux-wayland-native-target.md); ADR-0013 means the
open-source Qt decision only.

Statuses were checked against each record's Status section on 2026-12-21.
ADR-0012 (Quick Controls style) remains Proposed: the opt-in in-app keyboard
selects its `Basic` style (`vnext/src/keyboard/CuteKeyboard.cpp`), but the Pi
gallery proof and owner acceptance the record names are not recorded.
