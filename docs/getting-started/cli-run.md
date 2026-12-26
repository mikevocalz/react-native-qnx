# Run on a board: rnqnx run qnx

```bash
rnqnx devices add pi qnxuser@pi400.local                        # once
rnqnx runner install --target qnx-aarch64-pi400 --device pi     # once per runner
pnpm qnx                     # rnqnx run qnx
rnqnx run:qnx --dry-run      # the plan as JSON
```

The QNX counterpart of `npx expo run:ios`. `rnqnx run:qnx` and
`rnqnx run qnx` are the same command; `qnx` is the default platform and
`marathon` is the other.

## Development (default)

Starts Metro (Expo CLI when the app depends on `expo`, so Expo owns logs and
the `r` and `m` keys) and launches the app on the board with
`--dev-server http://<this computer>:<port>`, for Fast Refresh.

| Option                         | Default                                                  | Meaning                                              |
| ------------------------------ | -------------------------------------------------------- | ---------------------------------------------------- |
| `--device <name or user@host>` | `RNQNX_DEVICE`, then the [saved default](cli-devices.md) | the board, over SSH with your `known_hosts`          |
| `--runner <board dir>`         | the device's saved runner, then `RNQNX_RUNNER_DIR`       | a prebuilt runner from `rnqnx runner install`        |
| `--launcher <script>`          |                                                          | your own `RNQNX_ENABLE_DEV_SUPPORT=ON` build instead |
| `--port`                       | `8081`                                                   | Metro's port                                         |
| `--metro expo/rnqnx`           | `expo` with expo                                         | which server runs Metro                              |
| `--host-address`               | detected                                                 | this computer's address as the board sees it         |
| `--identity`, `--known-hosts`  |                                                          | SSH key and known hosts file                         |
| `--reset-cache`                |                                                          | clear Metro's cache                                  |

Install a runner once per board:

```bash
rnqnx runner install --target qnx-aarch64-pi400 --device qnxuser@pi400.local
```

Before launch, the runner's `rnqnx-runtime.json` is compared with the app
(React Native, Hermes bytecode and Nitro ABI) and the app's icon and module
list are copied next to it. The runner checks the module list before any
JavaScript runs. See [runner tiers](runner-tiers.md) and
[the development workflow](dev-workflow.md).

## Release (`--release`)

```bash
rnqnx run qnx --release --device qnxuser@pi400.local --launcher /data/home/qnxuser/apps/notes/run-app.sh
```

Runs [prebuild](cli-prebuild.md), then builds the app with the SDP (or, with
`--runtime <rnqnx-runtime.json>`, checks the bundle against a prebuilt runner),
copies it next to `--launcher` and launches it with `--replace`. See
[build and deploy](build-and-deploy.md).

## Exit codes

`0` deploy and SSH launch were sent (app startup is not checked), `3` a step
needs the board, the SDP or a runner first and the output names it, `1` a
failure.
