#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
source_dir=docs/evidence/rive-host-2026-12-17
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cp "$source_dir/pi-fabric.log" "$tmp/capture.log"
cp "$source_dir/pi-fabric.png" "$tmp/capture.png"
check() { bash scripts/check-rive-capture.sh "$tmp/capture.log" "$tmp/capture.png"; }
reject() { if check >/dev/null 2>&1; then echo "Accepted invalid capture: $1" >&2; exit 1; fi; }
check
for failure in RNQNX_MOUNT_FAILURE RNQNX_RIVE_ERROR RNQNX_PLAYGROUND_RENDER_FAILED; do
  cp "$source_dir/pi-fabric.log" "$tmp/capture.log"
  echo "$failure" >>"$tmp/capture.log"
  reject "$failure"
done
grep -v RNQNX_RIVE_READY "$source_dir/pi-fabric.log" >"$tmp/capture.log"
reject missing-ready
sed 's/State Machine 1/State Machine 10/' "$source_dir/pi-fabric.log" >"$tmp/capture.log"
reject wrong-scene
cp "$source_dir/pi-fabric.log" "$tmp/capture.log"
cp "$source_dir/pi-item.png" "$tmp/capture.png"
reject mismatched-size
printf 'incomplete' >"$tmp/capture.png"
reject truncated
echo 'Rive capture regression tests passed.'
