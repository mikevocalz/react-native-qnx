# QNX work queue after v1.0.0

v1.0.0 was released on 2026-12-17. The [readiness record](docs/releases/v1-readiness.md)
holds each gate's status and evidence: ten passed, and the owner waived
`cold-boot`. The [release notes](docs/v1/release-notes.md) list the known limits.

The [December 8 qualification](docs/evidence/pi400-v1-qualification-2026-12-08/README.md)
covers the named Pi 400 build and a separate VM run. [ADR-0023](docs/adr/0023-pi400-stands-in-for-device-parity.md)
selects the Pi 400 with the stock desktop. Label its custom image accurately.
A stock Pi 4 QSTI run belongs in a separate record.

## Open after v1.0.0

| Item            | Owner                       | Work                                                                                                                                                                                   |
| --------------- | --------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `cold-boot`     | QNX regression              | Capture 20 consecutive supervised power cycles to the stock desktop with `scripts/pi400-cold-boot-capture.mjs` at the release commit, commit the capture and set the gate to `passed`. |
| npm publication | Release engineering         | Create the `@rn-qnx` npm scope, confirm release units and package contents, then publish. Nothing is on npm today.                                                                     |
| Stock Pi 4 QSTI | QNX regression              | Run the component probe and gallery on a stock Pi 4 with QSTI 0.5.0 build 50 and record it in the `pi4Qsti` column.                                                                    |
| `View`          | Qt Quick                    | Per-edge borders, `transformOrigin`, skew, perspective and matrix transforms, clipping children to rounded corners, and screen-reader output.                                          |
| `Text`          | Qt Quick                    | Inline views inside `Text` (attachments lay out at zero size).                                                                                                                         |
| `TextInput`     | QNX regression and Qt Quick | An IME or software keyboard provider on the QNX image, and a physical USB keyboard receipt.                                                                                            |
| Touch hardware  | QNX regression              | Repeat the [touch run](docs/evidence/pi400-touch-2026-12-16/README.md) with a physical touchscreen panel through `libmtouch-hid`.                                                      |
| Gesture Handler | Qt Quick                    | Pinch, Rotation, Native and Hover recognizers.                                                                                                                                         |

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
