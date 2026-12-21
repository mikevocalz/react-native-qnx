# Metro with Fast Refresh: start

```bash
pnpm start          # npx expo start
rnqnx start         # the platform's own Metro server
```

`npx expo start` serves `?platform=qnx` and `?platform=marathon` bundles, with
Fast Refresh, logs and the reload and menu keys, through the reviewed
`expo-modules-autolinking` patch that every created app carries.
`rnqnx start` is the same as `rnqnx project start`: Metro with the endpoints
the development client uses (`/<entry>.bundle`, `/hot`, `/message`), for apps
without `expo`.

| Option (`rnqnx start`)    | Default   |
| ------------------------- | --------- |
| `--project <dir>`         | `.`       |
| `--platform qnx/marathon` | `qnx`     |
| `--port`                  | `8081`    |
| `--host`                  | `0.0.0.0` |
| `--reset-cache`           |           |

`rnqnx run qnx` starts Metro itself, so you only need `start` when you launch
the app on the board another way. See [the development workflow](dev-workflow.md).
