# Add QNX to an existing Expo app

`rnqnx project add-qnx` adds the QNX target to an Expo app that already builds
for iOS, Android or web. It adds files and entries and never replaces one.

```bash
rnqnx project add-qnx --project /path/to/your-app --app-id org.example.notes
```

`rnqnx` is the packed CLI (`npm install --global
./rn-qnx-react-native-qnx-cli-<version>.tgz`) or, in this checkout,
`node packages/react-native-qnx-cli/src/bin.mjs`. The app must depend on the
React Native release the QNX packages are built for (0.88.2). A stock Expo
SDK 58 app may already be on a later patch; add-qnx then stops before writing
anything and prints the pin command, for example
`npm install --save-exact react-native@0.88.2`.

What it changes:

| File                    | Change                                                                                                                                  |
| ----------------------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| `metro.qnx.config.js`   | New. `project bundle --platform qnx` uses it; `metro.config.js` stays Expo's config for iOS, Android and web.                           |
| `vendor/`               | New. `@rn-qnx/react-native-qnx`, `@rn-qnx/metro-config-qnx` and `@rn-qnx/expo-qnx-config-plugins`, packed from the CLI with `npm pack`. |
| `package.json`          | Adds QNX scripts and `file:vendor/` links to those archives.                                                                            |
| `app.json`              | Appends `["@rn-qnx/expo-qnx-config-plugins", {"appId", "componentName"}]` to `plugins`.                                                 |
| `app.config.js` / `.ts` | Not edited. The command prints the plugin entry to add, because a dynamic config is your code.                                          |

It leaves `package.json` `main`, existing scripts, `ios/`, `android/`,
`metro.config.js` and the `expo.platforms`, `expo.ios`, `expo.android` and
`expo.web` settings alone. `componentName` defaults to `main`, the name
`expo/registerRootComponent` and `expo-router/entry` register. A rerun with
the same arguments changes nothing; a conflicting value already in
`package.json` or the plugin entry stops the command instead of being
overwritten. Use `--dry-run` to see the plan first.

The rewritten `package.json` and `app.json` keep their existing indentation
(tabs or spaces). add-qnx reads the Expo config without running config
plugins, so it works and reruns cleanly before the first install. For
`app.config.js`/`.ts`, an existing plugin entry is only matched by name until
dependencies are installed; its options are checked after install.

Then install dependencies with your package manager.

The package links are relative to the app. Scripts created from a source
checkout use its absolute CLI path. Update that path if you move the checkout.
Scripts created with a packed CLI expect `rnqnx` on PATH.

## Develop and run

From the app directory, use the same commands as a new QNX project.

- `pnpm start` runs your existing command or `expo start` if none was defined.
- `pnpm bundle:qnx` bundles the existing app entry with `metro.qnx.config.js`.
- `pnpm prebuild:qnx` generates the QNX bundle, descriptor and icons.
- `pnpm qnx` runs `rnqnx run qnx` for development with a configured device
  and a runner matching the app's React Native and Nitro versions.

If an earlier setup added `project run --project .`, keep a copy of that
script under a different name and remove the old `qnx` entry before rerunning
`add-qnx`. Review any custom commands before changing them.

## Inspect the native build separately

`rnqnx project run --project .` still walks the config, bundle, native descriptor, native build, deploy and launch. It runs
each step the host can do and stops with exit code 3 at the first one that
needs something missing, naming the command or prerequisite:

```text
config             done          Notes from app.json via @expo/config 58.0.10
bundle             done          build/qnx/app.bundle.js
native-descriptor  done          build/qnx/native-app.json for org.example.notes
native-build       needs SDP     QNX_HOST and QNX_TARGET are not set. ...
deploy             not run       waits for native-build
launch             not run       waits for native-build
```

Steps marked `not run` did not happen. When two bundles exist, `project run`
uses whichever of `app.bundle.hbc` and `app.bundle.js` is newer. After a
rebundle it refreshes the `native-app.json` it generated if only the bundle
path or hash changed; any other difference, such as a changed app ID, still
stops with "Generated native configuration differs" so you can review it.
With `--device <user@host> --launcher <remote script>`, `project run` copies
the payload (executable, staged bundle, icons, Hermes library) into the
dedicated app directory of an existing executable launcher and requests a
detached `--replace` launch. Exit code 0 confirms delivery and launch
submission over SSH, not that the app rendered or stayed running. Check the
launcher log on the board for startup errors.

`tests/js/qnx-add-to-existing-expo.test.mjs` runs this against an Expo app
fixture outside the checkout with `ios/`, `android/`, web settings and an
`expo-router/entry` main, and checks those stay byte-identical.

To create a new Expo app for QNX instead, see
[expo-project-create.md](expo-project-create.md).
