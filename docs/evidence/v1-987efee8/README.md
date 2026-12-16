# QNX v1 candidate review, December 15

The candidate branch advanced from f4b88214 to [987efee8](https://github.com/mikevocalz/react-native-qnx/commit/987efee8e86489ea68823bba1e6296148d588b2a). The results below retain their original scope. This index also records owner reports and incomplete captures. A link here alone cannot qualify a gate.

## Candidate builds

- The [Qt source archive job](https://github.com/mikevocalz/react-native-qnx/actions/runs/49679537991) passed. GitHub reports archive SHA-256 `bad0b8e3dba043c7a242c3e6048e79b318a8a6c7d1a89133ad686e23deadf21e`. The [earlier runtime closure check](../distribution-one-pass-2026-11-23/runtime/verify.txt) covers a different build. Of its 38 manifest entries, 18 match and 20 are absent from Git, including build logs.
- The [candidate workflow](https://github.com/mikevocalz/react-native-qnx/actions/runs/49679538020) produced the host-path-receipt artifact with GitHub archive SHA-256 `070439be8e35d659b205967b769af110c6aedb848c00ddc4688cc3891517fa87`. The host developer path job passed. The QNX cross-build and VM jobs skipped. Both jobs require the repository variable RNQNX_SELF_HOSTED to equal true. The host result covers only the host path.

The SDK, doctor and dossier jobs failed the same dependency audit. [PR 256](https://github.com/mikevocalz/react-native-qnx/pull/256) updates both semver majors. The replacement [candidate run](https://github.com/mikevocalz/react-native-qnx/actions/runs/49680463337) tracks d46d594 separately.

## Physical Pi 400

[ADR-0023](../../adr/0023-pi400-stands-in-for-device-parity.md) selects this board. All 24 [components](../../component-support.md) have scoped results. Retain the documented interaction limits.

The owner confirmed previous cold boots on December 15. The run count, image identifier and per-cycle logs have not been recovered in this checkout. Reconcile those records before requesting more runs. The five application relaunches in the December 8 record cover lifecycle only.

The [December 8 qualification](../pi400-v1-qualification-2026-12-08/README.md) records all six performance limits passing, 11 JS-thread tests, Expo Notes, drawer idle and wake, offline assets and lifecycle. Its manifest covers 106 files including separate VM results. All 106 matched when checked from the repository root.

```sh
sha256sum --check docs/evidence/pi400-v1-qualification-2026-12-08/SHA256SUMS
```
