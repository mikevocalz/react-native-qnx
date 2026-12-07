#!/usr/bin/env bash
# Called with the installed external consumer, its disposable relocated runner
# and an evidence directory after the Metro process group has stopped.
set -euo pipefail
app=$(realpath "${1:?external app}")
runner=$(realpath "${2:?extracted runner directory}")
evidence=$(realpath "${3:?evidence directory}")
repo=$(cd "$(dirname "$0")/.." && pwd)
fixture="$repo/tests/fixtures/host-assets"
fonts="$repo/tests/native/qt-rnsvg/fonts"

cp "$fixture/OfflineAssets.js" "$app/offline-assets.js"
mkdir -p "$app/fonts"
cp "$fonts/DejaVuSansMono.ttf" "$app/fonts/RunnerProofFace.ttf"
python3 "$fixture/check-render.py" --make-marker "$app/offline-marker.png"
node "$repo/packages/react-native-qnx-cli/src/bin.mjs" project bundle --project "$app" \
  --entry offline-assets.js --out build/qnx/offline-assets.js
node "$repo/scripts/stage-gallery-assets.mjs" --app "$app" --out "$runner"
node "$repo/scripts/stage-gallery-assets.mjs" --app "$app" --check "$runner"
cp "$app/build/qnx/offline-assets.js" "$runner/offline-assets.js"
cp "$fonts/LICENSE-DejaVu.txt" "$runner/assets/fonts/"
# Neither the binary's working directory nor the bundle URL points at the app's
# source tree. The font alias does not exist in the host's system fonts.
cd "$runner"
for variant in packaged fallback; do
  if [[ $variant = fallback ]]; then
    mv assets/fonts/RunnerProofFace.ttf assets/fonts/RunnerProofFace.disabled
  fi
  RNQNX_DEV_SERVER='' timeout 60s ./rnqnx-host --app-id org.example.hostrunner \
    --app-name 'Host Runner' --component-name ExternalApp --bundle "$runner/offline-assets.js" \
    --screenshot "$evidence/offline-$variant.png" >"$evidence/offline-$variant.log" 2>&1
done
mv assets/fonts/RunnerProofFace.disabled assets/fonts/RunnerProofFace.ttf
python3 "$fixture/check-render.py" "$evidence/offline-packaged.png" "$evidence/offline-fallback.png" \
  | tee "$evidence/offline-assets.txt"
