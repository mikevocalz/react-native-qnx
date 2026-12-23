# Expo development runner for Apple silicon

Download the verified `macos-arm64-expo-runner-<commit>` artifact from the macOS Expo host workflow. The development binary uses ad hoc signing. Its manifest identifies the external Qt desktop version and Hermes bytecode version. Install Qt 6.12.1 for macOS (the version the runner workflow builds against; Qt 6.12.0 is the floor) with Qt WebSockets and put its bin directory on PATH. In the terminal where you launch the runner, point it to your installation.

```sh
export DYLD_FRAMEWORK_PATH="$(qtpaths --query QT_INSTALL_LIBS)"
export QT_PLUGIN_PATH="$(qtpaths --query QT_INSTALL_PLUGINS)"
export QML_IMPORT_PATH="$(qtpaths --query QT_INSTALL_QML)"
```

From the extracted workflow artifact, run:

```sh
shasum -a 256 -c evidence/SHA256SUMS
mkdir runner
tar -xzf "$(node -p 'require("./rnqnx-runner-manifest.json").runners[0].url')" -C runner
```

Start Expo in your QNX app with `pnpm exec expo start --offline --port 8081`. Supply the app's registered component and identifier when launching it on the Mac:

```sh
runner/rnqnx-host --app-id org.example.notes --app-name Notes --component-name main --dev-server http://127.0.0.1:8081
```

The workflow records the native layout callback, screenshot, runtime library paths and download checksum from an independently extracted runner. QNX release-board verification is tracked separately.

The extracted runner also accepts a local JavaScript bundle and app assets. Follow [Run a bundled app with Metro stopped](linux-host-runner.md#run-a-bundled-app-with-metro-stopped) with the Apple silicon runner and the Qt environment above.
