# V1 candidate preparation on December 6, 2026

The original release PRs were resolved on main at `5df591f048f1021d1f8e41a850a4fb72096ae99d`. The checks below cover the named revisions.

## Versioned documentation

A scan of the first frozen export found one broken relative link on the Image component page. The corrected candidate is `c0dfa3af00a205e183b60db483cbd2f9b92993a4`. Its [hosted documentation build](https://github.com/mikevocalz/react-native-qnx/actions/runs/47733612729) passed the static export, source-link regeneration and content checks.

| Corrected candidate      | Result                                                                                                                                  |
| ------------------------ | --------------------------------------------------------------------------------------------------------------------------------------- |
| ZIP SHA-256              | `a8c8d6552e9883f4968a2add34ed25f2b5ff7e03b5fdd1ad6615657b697bcf6c`                                                                      |
| snapshot.json SHA-256    | `b3a9b464bb9770e2793e66ed88e8a291f44c01662ec9e8649314656fa4bfff07`                                                                      |
| Independent ZIP readback | All 1,504 inventoried files matched. There were no extra files besides snapshot.json.                                                   |
| HTML inspection          | 168 pages, 30,263 in-snapshot links and resource references resolved. Every linked in-snapshot HTML fragment had a matching element ID. |
| Reviewed routes          | Quick start, native API, component support matrix, Pi 400 gallery, architecture decisions, releases.                                    |

The first snapshot is preserved for the version selector embedded in the corrected export. The second snapshot contains the repaired Image reference. The deployment builds latest and serves each frozen snapshot at its own commit-specific path.

## Qt source and npm package contents

On `5df591f0`, the full 443,394,020-byte Qt 6.12.0 public source archive matched the pinned SHA-256. The three published Qt diffs and the three project patches for the software-grab variant were included. A fresh read of the source tarball matched all 39 archive, recipe and patch file hashes recorded in its manifest. The source offer is present. The [hosted source job](https://github.com/mikevocalz/react-native-qnx/actions/runs/47733253459) repeated the assembly at `3df910e0`, unpacked and compared the entire tree and uploaded the tarball and checksum. Runtime reproduction and library replacement still require a licensed build and target VM.

The repository's npm pack dry run on `5df591f0` inspected 12 manifests in packages. All 12 packed, including the private CLI and two separate-platform packages. The existing filename screen flagged zero entries. The public npm registry returned HTTP 404 for each of the ten package names in the QNX release unit. Public registry data does not identify a private scope administrator. The CLI is marked private. No package was published.

## Pi 400 evidence already present

All 24 components in the [support matrix](../../component-support.json) have a scoped Pi 400 disposition. The maintainer confirms keyboard and pointer worked on QNX. The [board receipt](../pi400-v1-gates-2026-11-24/README.md) also records Screen-injected keyboard focus, pointer presses, and drawer drag. Physical touchscreen input remains unverified.

The timing files for 20 Hello World, 20 list and 20 observed drawer runs were re-read. Each reported QNX, OpenGL and zero dropped frames. Rerunning `node scripts/validate-budgets.mjs --derive` on those 60 files reproduced the committed derive.json byte for byte. The probe observed swaps. Physical presentation and the adopted regression limits are separate acceptance items.

The Pi 400 work still includes supervised cold boots, the stock launcher's tile and label measurements, and the candidate's downloaded-runner Fast Refresh and standalone app launch. The [launcher procedure](../../releases/app-identity-launcher-tile-procedure.md) and [performance proposal](../../adr/0025-pi400-performance-budgets-proposed.md) describe the remaining checks.
