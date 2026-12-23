# Linux x86-64 Expo development runner

Use the `linux-x86_64-expo-runner-<commit>` artifact of a successful **Linux Expo host development runner** workflow. The ZIP contains the executable archive, the runner manifest and descriptor, plus the screenshot and logs from an external app loaded over Metro on a fresh Ubuntu host.

The runner requires x86-64 Ubuntu 24.04 or a compatible Linux environment, the official Qt 6.12.1 desktop distribution (the version the runner workflow builds against; Qt 6.12.0 is the floor) with Qt Quick and Qt WebSockets, and its normal system library dependencies. Activate that Qt installation so its libraries and platform plugins are discoverable. The runner includes Hermes and JSI beside the executable. Its built-in module inventory is in `rnqnx-runtime.json`; apps requiring additional native packages need a custom build.

From the unzipped artifact, verify and extract the runner in a new directory:

```bash
sha256sum --check evidence/SHA256SUMS
archive=$(node -p 'require("./rnqnx-runner-manifest.json").runners[0].url')
hash=$(node -p 'require("./rnqnx-runner-manifest.json").runners[0].sha256')
printf '%s  %s\n' "$hash" "$archive" | sha256sum --check
mkdir -p runner
tar -xzf "$archive" -C runner
```

Start `pnpm exec expo start --offline --port 8081` in the externally generated QNX Expo project. Launch the extracted binary with the app ID, display name and registered component from that project:

```bash
runner/rnqnx-host --app-id org.example.notes --app-name Notes --component-name main \
  --dev-server http://127.0.0.1:8081
```

For an offscreen run, set `QT_QPA_PLATFORM=offscreen` and `QT_QUICK_BACKEND=software` and add `--screenshot app.png`. CI checks a real Fabric layout callback and screenshot from its external sample. The artifact is scoped to the Linux host. QNX deployment, board input, and release attestation have their own qualification procedures.

## Run a bundled app with Metro stopped

From the platform checkout, use the external project's absolute path for `app` and the extracted runner directory for `runner`. The executable reads a local JavaScript bundle with `--bundle`. The staging command copies assets referenced by literal relative `require()` calls from the app's sources. Put a bundled font under `fonts/` in the app, require the file, and use the file's basename as the React Native `fontFamily`. Qt looks for it in `assets/fonts/` beside the executable.

```sh
node packages/react-native-qnx-cli/src/bin.mjs project bundle --project "$app"
cp "$app/build/qnx/app.bundle.js" "$runner/"
node scripts/stage-gallery-assets.mjs --app "$app" --out "$runner"
node scripts/stage-gallery-assets.mjs --app "$app" --check "$runner"
"$runner/rnqnx-host" --app-id org.example.notes --app-name Notes --component-name main \
  --bundle "$runner/app.bundle.js"
```

The host verification archives include `evidence/offline-packaged.png` and `evidence/offline-fallback.png`. Both contain the same bundled image. The second capture removes the custom font to verify that the packaged font changes the rendered glyphs.
