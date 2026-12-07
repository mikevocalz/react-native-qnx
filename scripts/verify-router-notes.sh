#!/usr/bin/env bash
# Exercise actual Qt window input against the packaged runner and a production Router bundle.
set -euo pipefail
runner=$(realpath "${1:?relocated runner}")
evidence=$(realpath "${2:?evidence directory}")
repo=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d)
mkdir -p "$repo/build"
bundle_dir=$(mktemp -d "$repo/build/router-notes.XXXXXXXX")
trap 'rm -rf "$work" "$bundle_dir"' EXIT
cmake -S "$repo/tests/native/router-notes" -B "$work/driver"
cmake --build "$work/driver" --parallel 2
(cd "$repo" && pnpm qnx bundle-qnx --app expo-router-example --out "$bundle_dir/notes.js")
cp "$bundle_dir/notes.js" "$work/notes.js"
cd "$work"
export QT_PLUGIN_PATH="$work/driver/plugins${QT_PLUGIN_PATH:+:$QT_PLUGIN_PATH}"
export QT_QPA_GENERIC_PLUGINS=rnqnx-router-notes
run_notes() {
  local mode=$1 clear=$2
  RNQNX_NOTES_CLEAR=$clear RNQNX_NOTES_SCREENSHOT="$evidence/notes-$mode.png" \
    timeout 90s "$runner" --bundle "$work/notes.js" --window-size 800x600 \
    >"$evidence/notes-$mode.log" 2>&1
}
run_notes positive 0 || { cat "$evidence/notes-positive.log"; exit 1; }
grep -F 'RNQNX_NOTES review-matched' "$evidence/notes-positive.log"
status=0
run_notes cleared 1 || status=$?
if [[ $status != 3 ]] || ! grep -F 'RNQNX_NOTES review-missing-draft' "$evidence/notes-cleared.log"; then
  cat "$evidence/notes-cleared.log"
  exit 1
fi
