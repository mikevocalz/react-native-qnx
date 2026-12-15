#!/usr/bin/env bash
# Run the public-entry smoke test with an existing Qt Quick host runner.
set -euo pipefail
if [[ $# != 2 || ! -x "$1" ]]; then
  echo "Usage: $0 path/to/rnqnx_playground_host new-evidence-directory" >&2
  exit 2
fi
runner="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
mkdir "$2"
out=$(cd "$2" && pwd)
cd "$(dirname "$0")/../apps/rn-playground"
../../node_modules/.bin/metro build host-component-probe.js --config metro.public.config.js \
  --platform qnx --dev false --max-workers 2 --out "$out/probe.js"
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software \
  "$runner" --bundle "$out/probe.js" --screenshot "$out/frame.png" 2>&1 | tee "$out/run.log"
test -s "$out/frame.png"
grep -q '^RNQNX_PLAYGROUND_SCREENSHOT ' "$out/run.log"
for label in TouchableHighlight TouchableWithoutFeedback Fruit Pear Cherry Herbs Basil Mint; do
  grep -Eq "^RNQNX_HOST_LAYOUT $label [1-9][0-9]*(\.[0-9]+)?x[1-9][0-9]*(\.[0-9]+)?$" "$out/run.log" ||
    { echo "Missing nonzero layout for $label" >&2; exit 1; }
done
echo "Three public components mounted. Inspect $out/frame.png for the two labels, two headers and four rows."
