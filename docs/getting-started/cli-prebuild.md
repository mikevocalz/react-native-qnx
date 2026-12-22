# Generate the native project: rnqnx prebuild

```bash
pnpm prebuild:qnx            # rnqnx prebuild --platform qnx
rnqnx prebuild --clean       # regenerate from scratch
rnqnx prebuild --dry-run     # list the steps, change nothing
```

The QNX counterpart of `npx expo prebuild`. It resolves `app.json` or
`app.config.js/ts` through `@expo/config`, config plugins included, and writes
`build/<platform>/`. Treat that directory as generated, like `ios/` and
`android/` under continuous native generation, and keep it out of git.

| File                    | From                                                                        |
| ----------------------- | --------------------------------------------------------------------------- |
| `app.bundle.js`         | a production Metro bundle (`metro.qnx.config.js`, else `metro.config.js`)   |
| `native-app.json`       | app id, name, component, window chrome, bundle hash, Nitro and Expo modules |
| `icons/icon-<size>.png` | `expo.icon`, or `extra.rnqnx.icon`; a square PNG of at least 1024×1024      |
| `expo-modules/`         | CMake link files for Expo modules that declare `qnx` (qnx apps with `expo`) |

## Options

| Option                    | Meaning                                                                 |
| ------------------------- | ----------------------------------------------------------------------- |
| `--platform qnx/marathon` | the target, default `qnx`                                               |
| `--project <dir>`         | the app, default the current directory                                  |
| `--clean`                 | delete the generated files above first; other files in `build/` stay    |
| `--no-bundle`             | keep an existing `app.bundle.js` (for a bundle built elsewhere)         |
| `--arch aarch64/x86_64`   | architecture for the Expo module link files, default `aarch64`          |
| `--identity-tool <path>`  | a prebuilt icon and label tool (else `RNQNX_IDENTITY_TOOL`, else built) |
| `--dry-run`               | print the steps as JSON                                                 |

## Name and icon

The launcher tile shows `extra.rnqnx.shortName` when set, else `expo.name`.
Prebuild measures the label in the launcher font and fails with the measured
overflow when it does not fit on one line; it never truncates. Set a shorter
`shortName` through the config plugin:

```json
{
  "expo": {
    "name": "Field Service Notes",
    "icon": "./assets/icon.png",
    "plugins": [["@rn-qnx/expo-qnx-config-plugins", { "shortName": "Notes" }]]
  }
}
```

Details: [app identity](app-identity.md) and [window chrome](window-chrome.md).

## Running it twice

A second run with the same config changes no file: an identical bundle keeps
its inode and modification time, and the descriptor and icons are verified in
place. When only the bundle changed, the descriptor is updated. When the app
identity or window settings changed, prebuild stops and names
`native-app.json`; run with `--clean` to regenerate. When an Expo module
changed, the link files stop it the same way.

No SDP build, board copy or launch happens here. Next: [run](cli-run.md).
