# Candidate CI on main, December 17

The `ci` gate asks for the required checks to pass on one candidate commit, on
runners the owner authorized, with local checks labelled apart. This record
covers `main` at
[8e66bd61](https://github.com/mikevocalz/react-native-qnx/commit/8e66bd61be1f67f94344d1022a7d9b62d0f163b3),
the merge of PR 269. Results fall into three groups below. Each group says
only what it ran.

## Candidate run at 8e66bd61

[v1 candidate run 49993665659](https://github.com/mikevocalz/react-native-qnx/actions/runs/49993665659),
dispatched on `main` on 2026-12-17 UTC with the defaults (`run_hosted: true`,
`require_qnx_lanes: true`). All 28 jobs passed on attempt 1, including the
`v1 candidate aggregate` job, which fails when any lane fails or a QNX lane
is skipped.

### Hosted (GitHub `ubuntu-24.04`)

The 19 required workflows from [required-checks.md](../../releases/required-checks.md),
called as reusable workflows on the commit above:

`sdk58-validation`, `host-renderer`, `image-loader`, `nitro-v1-host`,
`nitro-qnx-source-check`, `expo-modules-qnx-source-check`,
`expo-qnx-autolinking`, `hermes-qnx-source-check`, `react-qnx-source-check`,
`pi-tooling-quality`, `runtime-appstate`, `qnx-create-app`,
`qnx-native-consumer-build`, `phase6-doctor`, `phase7-release-dossier`,
`phase-public-host`, `app-identity`, `phase4-lifecycle`,
`performance-budgets`.

All 25 hosted jobs from these workflows passed. None of them compiles for
QNX.

### Self-hosted, owner-authorized

Both lanes ran on runner `rnqnx-qnx805-Mikes-MacBook-Pro` (labels
`self-hosted, macOS, ARM64, rnqnx-qnx805`), registered by the owner on
2026-12-16. The runner's job-started hook logged
`accepted workflow_dispatch on refs/heads/main by mikevocalz` for each job of
this run.

| Lane                                | Job                                                                                                      | Result                                                                                                                                                                                                    |
| ----------------------------------- | -------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| QNX cross-build                     | [154103080752](https://github.com/mikevocalz/react-native-qnx/actions/runs/49993665659/job/154103080752) | pass. `scripts/validate-qnx-805-cross.sh` in the `qnx805-build` container, SDP 8.0.5, `_NTO_VERSION=800`, presets `qnx-aarch64-debug` and `qnx-aarch64-release`, AArch64 ELF check. Artifact 17087979117. |
| QNX VM (QEMU, TCG, software render) | [154103080674](https://github.com/mikevocalz/react-native-qnx/actions/runs/49993665659/job/154103080674) | pass. Five component captures at 1280x800 with distinct PNGs; 11 of 11 JS-thread tests. Artifact 17087733300.                                                                                             |

The cross-build lane builds the G0 probe, `qnx_platform` and
`rnqnx_playground`. It does not build Qt or the showcase app. The VM lane runs
binaries already installed on the guest. VM results are not Pi 400 or
release-board evidence, and TCG timings say nothing about performance.

### Local (maintainer's Mac, not CI)

Run by hand while preparing [PR 257](https://github.com/mikevocalz/react-native-qnx/pull/257)
and [PR 260](https://github.com/mikevocalz/react-native-qnx/pull/260). They do
not stand in for any check above.

- `actionlint` on the changed workflows, and `shellcheck` on
  `scripts/ci/setup-self-hosted-runner.sh` and its embedded job-started hook.
- The hook run with simulated job variables: it accepted dispatch on `main`
  and push on `release/v1-candidate`, and refused `pull_request`, dispatch on
  another branch, another triggering actor, another workflow file, and a
  `pull_request` job that exported `exit`, `deny` and `exec` as shell
  functions.
- `setup-self-hosted-runner.sh --dry-run`, and `--service --dry-run` refusing
  a root under `/Volumes`.

## Earlier runs

- [Run 49875392554](https://github.com/mikevocalz/react-native-qnx/actions/runs/49875392554)
  at [560ff560](https://github.com/mikevocalz/react-native-qnx/commit/560ff56075d4b1f6d6fad2a1b1e26f55bd683ba7):
  28 of 28 jobs passed on attempt 1. `main` moved on after it, so it does not
  qualify 8e66bd61.
- [Run 49979056572](https://github.com/mikevocalz/react-native-qnx/actions/runs/49979056572)
  at e2af2f3c: both QNX lanes passed, but five hosted jobs (`sdk58-validation`,
  three `host-renderer` legs, `performance-budgets`) were cancelled with
  "Canceling since a higher priority waiting request for
  sdk58-validation-refs/heads/main exists" when PR 266 merged two minutes
  after dispatch. Run 49905135200 lost three `host-renderer` legs the same
  way. A called workflow evaluates its `concurrency` group in the caller's
  context, so the push run and the candidate's call shared one group. PR 268
  adds `github.workflow` to the group in the eight called workflows that
  cancel in progress.
- Runs 49984800899 (cf5b26de) and 49985023232 (5299d1fb) were cancelled by
  hand after `main` moved past them.
- [Run 49855968279](https://github.com/mikevocalz/react-native-qnx/actions/runs/49855968279)
  at [3d53b3a0](https://github.com/mikevocalz/react-native-qnx/commit/3d53b3a039283e23f533d9224ec28d2f79a3eb20),
  the first candidate run with a runner: 28 of 28 jobs passed on attempt 1,
  including both QNX lanes and the aggregate. `main` moved to 560ff560 after
  it, so it does not qualify the current commit.
- [Run 49840192691](https://github.com/mikevocalz/react-native-qnx/actions/runs/49840192691)
  at 1a40716d, hosted only (`require_qnx_lanes: false`). Attempt 1 failed
  `phase4-lifecycle / observer (OFF)` when `apt-get update` received 403 from
  `packages.microsoft.com`; attempt 2 passed. PR 260 removes that source from
  every `apt-get update` step.

## Limits

- One self-hosted runner, on the owner's Mac. Jobs run as the owner's macOS
  user.
- The `main` ruleset requires four hosted checks on pull requests. The rest,
  and both QNX lanes, are run by dispatching `v1-candidate.yml`.
- A later commit needs its own candidate run before it can claim this gate.
