# Create an app: npm create @rn-qnx/app

```bash
npm create @rn-qnx/app my-app
# with options (npm passes them after --):
npm create @rn-qnx/app my-app -- --name "My App" --app-id com.example.myapp
cd my-app
pnpm install
```

`npm create @rn-qnx/app` runs `rnqnx create` from the matching
`@rn-qnx/react-native-qnx-cli`. Without a directory on a terminal it asks for
one. The same command from an installed CLI:

```bash
rnqnx create my-app --name "My App" --app-id com.example.myapp
```

## Options

| Option                       | Default                               | Meaning                                                                         |
| ---------------------------- | ------------------------------------- | ------------------------------------------------------------------------------- |
| `--name`                     | the directory name                    | `expo.name`: title bar, About and, unless `shortName` is set, the launcher tile |
| `--app-id`                   | `org.example.<directory>`             | reverse-DNS id, stored as `extra.rnqnx.appId`                                   |
| `--component-name`           | `main`                                | the name `registerRootComponent` registers                                      |
| `--template`                 | `qnx-router`                          | a versioned template (`rnqnx templates list`)                                   |
| `--with-marathon`            | off                                   | also target Marathon (Linux/Wayland)                                            |
| `--packages registry/vendor` | `registry`, or `vendor` in a checkout | depend on the published packages, or on archives packed into `vendor/`          |
| `--dry-run`                  |                                       | print what would be created                                                     |

## What the app holds

- `app.json` with `@rn-qnx/expo-qnx-config-plugins` in `plugins`: name, icon,
  short name and window chrome are set there and nowhere else.
- `package.json` scripts: `start` (`expo start`), `qnx` (`rnqnx run qnx`),
  `prebuild:qnx` (`rnqnx prebuild --platform qnx`) and `bundle:qnx`; with
  `--with-marathon`, the same for `marathon`.
- `@rn-qnx/react-native-qnx-cli` as a devDependency, so the scripts find
  `rnqnx` (registry mode).
- `pnpm-workspace.yaml` with the platform's reviewed overrides and patches.
- `assets/icon.png`, a 1024×1024 placeholder to replace.

Nothing is installed or built. Next: [prebuild](cli-prebuild.md).
