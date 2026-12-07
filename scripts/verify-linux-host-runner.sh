#!/usr/bin/env bash
# Run in a fresh job with Qt installed and no native build directory.
set -euo pipefail
target=${RNQNX_HOST_TARGET:-linux-x86_64}
archive_dir=$(realpath "${1:?runner artifact directory}")
evidence=$(realpath -m "${2:?evidence directory}")
repo=$(cd "$(dirname "$0")/.." && pwd)
cli="$repo/packages/react-native-qnx-cli/src/bin.mjs"
work=$(realpath "$(mktemp -d)")
server_pid='' expo_pid=''
cleanup() {
  if [[ -n $expo_pid ]]; then kill -- "-$expo_pid" 2>/dev/null || true; fi
  if [[ -n $server_pid ]]; then kill "$server_pid" 2>/dev/null || true; fi
  rm -rf "$work"
}
trap cleanup EXIT
mkdir -p "$work/runner" "$evidence"
python3 -m http.server 8765 --bind 127.0.0.1 --directory "$archive_dir" >"$evidence/download.log" 2>&1 &
server_pid=$!
for _ in {1..30}; do curl -fsS http://127.0.0.1:8765/rnqnx-runner-manifest.json -o /dev/null && break; sleep 1; done
node "$cli" runner fetch --target "$target" --manifest http://127.0.0.1:8765/rnqnx-runner-manifest.json \
  --qt "$(qtpaths --qt-version)" --hermes "$(cat "$repo/node_modules/react-native/sdks/.hermesv1version")" \
  --sdp none --cache "$work/cache" >"$evidence/fetch.json"
archive=$(node -p "require(process.argv[1]).archive" "$evidence/fetch.json")
tar -xzf "$archive" -C "$work/runner"
cmp "$work/runner/rnqnx-runtime.json" "$archive_dir/rnqnx-runtime.json"
case "$target" in
  linux-x86_64)
    ldd "$work/runner/rnqnx-host" >"$evidence/ldd.txt"
    if grep -E 'not found|libasan|libubsan' "$evidence/ldd.txt"; then exit 1; fi
    for lib in libhermesvm.so libjsi.so; do
      resolved=$(awk -v name="$lib" '$1 == name {print $3}' "$evidence/ldd.txt")
      test "$(realpath "$resolved")" = "$work/runner/lib/$lib"
    done
    ;;
  macos-arm64)
    for binary in "$work/runner/rnqnx-host" "$work/runner/lib/"*.dylib; do
      codesign --verify --strict "$binary"
      otool -L "$binary" >> "$evidence/dependencies.txt"
    done
    ;;
  *) exit 2 ;;
esac
node "$cli" project create --project "$work/app" --app-id org.example.hostrunner --name 'Host Runner' --component-name ExternalApp
cd "$work/app"
pnpm install --ignore-scripts
# Exercise a third-party app with its own AppRegistry key and content. The native
# onLayout callback distinguishes a mounted Fabric surface from a parsed bundle.
cat > index.js <<'JS'
import React from 'react';
import { AppRegistry, Text, View } from 'react-native';
function ExternalApp() {
  return React.createElement(View, { style: { flex: 1, backgroundColor: '#194366' },
    onLayout: ({nativeEvent: {layout}}) => {
      if (layout.width > 0 && layout.height > 0) console.log('EXTERNAL_HOST_RUNNER_LAYOUT');
    } }, React.createElement(Text, { style: { color: 'white' } }, 'Expo host runner'));
}
AppRegistry.registerComponent('ExternalApp', () => ExternalApp);
JS
python3 -c 'import os,sys; os.setsid(); os.execvp(sys.argv[1],sys.argv[1:])' env CI=1 EXPO_NO_TELEMETRY=1 pnpm exec expo start --offline --port 8766 > "$evidence/expo.log" 2>&1 &
expo_pid=$!
for _ in {1..120}; do
  grep -q 'Waiting on' "$evidence/expo.log" && break
  kill -0 "$expo_pid"
  sleep 1
done
grep -q 'Waiting on' "$evidence/expo.log"
# Start only from the relocated binary. Its immutable descriptor is next to it.
trace=()
if [[ $target = macos-arm64 ]]; then trace=(env DYLD_PRINT_LIBRARIES=1); fi
timeout 150s "${trace[@]}" "$work/runner/rnqnx-host" --app-id org.example.hostrunner --app-name 'Host Runner' \
  --component-name ExternalApp --dev-server http://127.0.0.1:8766 --screenshot "$evidence/external-app.png" \
  2>&1 | tee "$evidence/runner.log"
if [[ $target = macos-arm64 ]]; then
  for library in libhermesvm.dylib libjsi.dylib; do
    grep -F "$work/runner/lib/$library" "$evidence/runner.log"
  done
fi
grep -F 'RNQNX_DEV_BUNDLE_LOADED' "$evidence/runner.log"
grep -F 'EXTERNAL_HOST_RUNNER_LAYOUT' "$evidence/runner.log"
grep -F 'RNQNX_PLAYGROUND_SCREENSHOT' "$evidence/runner.log"
test -s "$evidence/external-app.png"
kill -- "-$expo_pid"
wait "$expo_pid" || true
expo_pid=''
if curl -fsS --max-time 2 http://127.0.0.1:8766/status >/dev/null 2>&1; then
  echo 'Metro still serves requests during offline qualification' >&2
  exit 1
fi
bash "$repo/scripts/verify-offline-host-assets.sh" "$work/app" "$work/runner" "$evidence"
bash "$repo/scripts/verify-router-notes.sh" "$work/runner/rnqnx-host" "$evidence"
(
  cd "$archive_dir"
  artifact_archive=$(node -p 'require("./rnqnx-runner-manifest.json").runners[0].url')
  cmp "$archive" "$artifact_archive"
  rendered=$(realpath --relative-to="$archive_dir" "$evidence")
  sha256sum "$artifact_archive" rnqnx-runner-manifest.json "$rendered/external-app.png" \
    "$rendered/offline-packaged.png" "$rendered/offline-fallback.png" \
    "$rendered/notes-positive.png" "$rendered/notes-cleared.png" > "$evidence/SHA256SUMS"
  sha256sum --check "$evidence/SHA256SUMS"
)
