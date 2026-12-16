# QNX v1 work queue

Use [the readiness record](docs/releases/v1-readiness.md) for current status
and acceptance criteria. The [source data](docs/releases/v1-readiness.json)
links each gate to its reviewed evidence. Keep new captures tied to the
candidate under review.

The [December 8 qualification](docs/evidence/pi400-v1-qualification-2026-12-08/README.md)
covers the named Pi 400 build and a separate VM run. [ADR-0023](docs/adr/0023-pi400-stands-in-for-device-parity.md)
selects the Pi 400 with the stock desktop. Label its custom image accurately.
A stock Pi 4 QSTI run belongs in a separate record.

## Candidate review

Start with the [December 15 reconciliation](docs/evidence/v1-987efee8/README.md).
The Pi 400 is the accepted board. Recover the existing cold-boot logs before
scheduling any repeat. Compare the captured revision and image with the candidate.


| Gate             | Owner                | Work                                                                                                                                                                                                                                                                                   |
| ---------------- | -------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `ci`             | QA                   | Freeze the candidate and run [all required workflows](docs/releases/required-checks.md). Record hosted, licensed cross-build and VM results separately.                                                                                                                                |
| `distribution`   | Release engineering  | Verify the [Qt source bundle](docs/evidence/v1-predevice-2026-12-06/README.md), reproduce the runtime with the licensed toolchain, check [library and plugin closure](scripts/qt-public/README.md), notices and library replacement. Keep evaluation and SDK files out of the package. |
| `developer-path` | Developer experience | Confirm npm scope control, release units and package contents before publication. Have an independent developer start from a clean host and record the steps through build.                                                                                                            |
| `expo`           | Expo tooling         | Prepare the matching development runner, review compatibility and test the clean-host creation and add-to-existing flows.                                                                                                                                                              |

Start a [candidate dossier](docs/getting-started/release-dossier.md) from a clean
checkout. For a performance or cold-boot capture, run from that same revision:

```sh
node scripts/qualify-qnx-evidence.mjs artifacts/qualification/capture.json --match-checkout --require-complete
```

Review the [raw evidence](docs/getting-started/release-evidence.md) before
changing any gate. Passing the integrity checks alone cannot close a gate.

## Pi 400 evidence review

| Gate             | Owner                          | Evidence still needed                                                                                                                                                                                   |
| ---------------- | ------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `cold-boot`      | QNX regression                 | Check the existing logs for 20 consecutive supervised power cycles to the stock desktop with recovery available, manual launches and logs. Leave startup unchanged.                                                          |
| `device-parity`  | QNX regression and Qt Quick    | Check the [component matrix](docs/component-support.md) against the candidate. Preserve keyboard and pointer evidence and collect physical touch results using a touchscreen.                           |
| `app-identity`   | Qt Quick and Expo tooling      | Follow the [launcher measurement procedure](docs/releases/app-identity-launcher-tile-procedure.md) for short and maximum-length labels. Capture custom icons across launcher, window and task switcher. |
| `expo`           | Expo tooling                   | On the clean host without the SDP, edit name, icon and chrome in Expo config and verify the downloaded runner and Fast Refresh on the board. With the SDP, build and launch the standalone package.     |
| `developer-path` | Independent licensed developer | Complete the documented build, deploy and launch journey, recording the exact candidate and target.                                                                                                     |

## Regression checks

Retain the reviewed `performance`, `window-chrome`, `documentation` and
`dependencies` evidence. Recheck affected behavior when the candidate changes.
Use the [Pi 400 performance limits](docs/adr/0025-pi400-performance-budgets-proposed.md)
and distinguish measured swaps from physical presentation. Keep [versioned
documentation](docs/v1/README.md) aligned with the candidate. Run
`pnpm validate:docs` for consistency and `pnpm validate:v1` for the final gate review.
