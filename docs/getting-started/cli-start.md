# Metro with Fast Refresh: start

```bash
pnpm start          # npx expo start
rnqnx start         # the platform's own Metro server
```

`npx expo start` serves `?platform=qnx` and `?platform=marathon` bundles, with
Fast Refresh, logs and the reload and menu keys, through the reviewed
`expo-modules-autolinking` patch that every created app carries.
`rnqnx start` is the same as `rnqnx project start`: Metro with the endpoints
the development client uses (`/<entry>.bundle`, `/hot`, `/message` and React
Native's inspector proxy), for apps without `expo`.

| Key        | Does                                                            |
| ---------- | --------------------------------------------------------------- |
| `r`        | reload the app                                                  |
| `j`        | open [React Native DevTools](devtools.md) for the connected app |
| `m` or `d` | open the app's developer menu                                   |
| `?`        | list the keys                                                   |

`r`, `j` and `m` do the same in Expo CLI. `j` needs an app built with the
inspector and launched with `--inspector`; the prebuilt runners do not have it.

Anyone who can reach this server can run JavaScript in an app that has the
inspector on. The server listens on every interface so a board can reach it;
pass `--host 127.0.0.1` when the app runs on this computer.

| Option (`rnqnx start`)    | Default   |
| ------------------------- | --------- |
| `--project <dir>`         | `.`       |
| `--platform qnx/marathon` | `qnx`     |
| `--port`                  | `8081`    |
| `--host`                  | `0.0.0.0` |
| `--reset-cache`           |           |

`rnqnx run qnx` starts Metro itself, so you only need `start` when you launch
the app on the board another way. See [the development workflow](dev-workflow.md).
