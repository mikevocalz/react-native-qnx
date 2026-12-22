# QNX work queue after v1.0.0

v1.0.0 was released on 2026-12-17. The [readiness record](docs/releases/v1-readiness.md)
holds each gate's status and evidence: ten passed, and the owner waived
`cold-boot`. The [release notes](docs/v1/release-notes.md) list the known limits.

The [December 8 qualification](docs/evidence/pi400-v1-qualification-2026-12-08/README.md)
covers the named Pi 400 build and a separate VM run. [ADR-0023](docs/adr/0023-pi400-stands-in-for-device-parity.md)
selects the Pi 400 with the stock desktop. Label its custom image accurately.
A stock Pi 4 QSTI run belongs in a separate record.

## Open after v1.0.0

| Item                             | Owner                       | Work                                                                                                                                                                                                                                                                                  |
| -------------------------------- | --------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `cold-boot`                      | Owner and QNX regression    | Capture 20 consecutive supervised power cycles to the stock desktop with `scripts/pi400-cold-boot-capture.mjs` at the release commit, commit the capture and set the gate to `passed`. The owner waived the gate for v1.0.0.                                                          |
| npm publication                  | Owner, release engineering  | The owner creates the `@rn-qnx` npm scope and names package owners; then confirm release units and package contents and publish. Nothing is on npm today, and no per-package changelog or automated release tooling exists ([CONTRIBUTING](CONTRIBUTING.md#releases)).                |
| Stock Pi 4 QSTI                  | QNX regression              | Run the component probe and gallery on a stock Pi 4 with QSTI 0.5.0 build 50 and record it in the `pi4Qsti` column.                                                                                                                                                                   |
| Current pins on the device       | QNX regression              | Rebuild the QNX runner and app for Nitro nightly 145 and the native package pins in the [compatibility matrix](docs/getting-started/compatibility-matrix.md#native-package-versions) and repeat the Pi 400 checks; v1.0.0 pinned nightly 141 and older receipts cover earlier builds. |
| Qt 6.12.1 QNX runtime            | Release engineering         | Host workflows run Qt 6.12.1; the QNX runtime and every device receipt are Qt 6.12.0. Build the public-source 6.12.1 runtime for SDP 8.0.5 with its corresponding-source manifest and requalify it.                                                                                   |
| `View`                           | Qt Quick                    | Per-edge borders, `transformOrigin`, skew, perspective and matrix transforms, clipping children to rounded corners, and screen-reader output.                                                                                                                                         |
| `Text`                           | Qt Quick                    | Inline views inside `Text` (attachments lay out at zero size).                                                                                                                                                                                                                        |
| `TextInput`                      | QNX regression and Qt Quick | An IME or software keyboard on the QNX image, and a physical USB keyboard receipt. The opt-in in-app keyboard (`RNQNX_ENABLE_CUTE_KEYBOARD`) has host tests only.                                                                                                                     |
| Opt-in input controls            | QNX regression              | Device runs for the Qt document picker and drops (`RNQNX_ENABLE_QT_DOCUMENTS`) and stylus input (`RNQNX_ENABLE_TABLET_INPUT`); both have host tests only.                                                                                                                             |
| Touch hardware                   | QNX regression              | Repeat the [touch run](docs/evidence/pi400-touch-2026-12-16/README.md) with a physical touchscreen panel through `libmtouch-hid`.                                                                                                                                                     |
| Gesture Handler                  | Qt Quick                    | Pinch, Rotation, Native and Hover recognizers.                                                                                                                                                                                                                                        |
| Minimize under the stock manager | QNX regression, owner       | Run minimize and restore under the stock `fullscreen-winmgr` and record the owner's acceptance of [ADR-0024](docs/adr/0024-minimize-on-qnx-screen.md).                                                                                                                                |
| Built-in-item benchmark          | Qt Quick                    | The G0-C 1,000-item Pi benchmark that [ADR-0002](docs/adr/0002-qt-quick-item-instantiation.md) still lists as open.                                                                                                                                                                   |
| Thread scheduling baseline       | QNX regression              | Capture a thread, policy and priority listing of the running app on the Pi 400, default mode and JS-thread mode, for [ADR-0027](docs/adr/0027-thread-roles-and-scheduling-priorities.md).                                                                                             |
| Runner security policy           | QNX regression, security    | Run the app under a generated QNX security policy as `qnxuser`, record the abilities it needs and add a denied-access test, for [ADR-0028](docs/adr/0028-device-access-safety.md).                                                                                                    |
| SPDX check in CI                 | Release engineering         | `pnpm check:spdx` runs locally only. Add it to a pull-request workflow with enough history for `origin/main...HEAD`, or pass the base SHA with `--base`.                                                                                                                              |

Before changing a gate, review the [raw evidence](docs/getting-started/release-evidence.md)
and start a [candidate dossier](docs/getting-started/release-dossier.md) from a
clean checkout. Passing the integrity checks alone cannot close a gate.

## Regression checks

Retain the reviewed `performance`, `window-chrome`, `documentation` and
`dependencies` evidence. Recheck affected behavior when the code changes.
Use the [Pi 400 performance limits](docs/adr/0025-pi400-performance-budgets-proposed.md)
and distinguish measured swaps from physical presentation. Keep [versioned
documentation](docs/v1/README.md) aligned with the release. Run
`pnpm validate:docs` for consistency and `pnpm validate:v1` for the gate review.
