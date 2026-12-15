#!/usr/bin/env bash
# Real licensed-SDP integration checks. Does not load an image or contact a board.
set -euo pipefail
: "${QNX_TARGET:?Source the QNX SDP environment}"
startup=$(realpath "${1:?Pass the compiled startup-rabbit-r1}")
root=$(cd "$(dirname "$0")/.." && pwd)
work=$(mktemp -d /tmp/r1-ifs-test.XXXXXXXX)
cleanup() {
  status=$?
  if (( status != 0 )); then
    for log in "$work"/*.log; do [[ ! -f "$log" ]] || cat "$log" >&2; done
  fi
  rm -rf "$work"
  exit "$status"
}
trap cleanup EXIT
cp "$root/build-ifs.sh" "$root/r1-minimal.build" "$work/"
bash "$work/build-ifs.sh" "$startup" "$work/good.ifs" > "$work/good.log"
before=$(sha256sum "$work/good.ifs")
if bash "$work/build-ifs.sh" "$startup" "$work/good.ifs" > "$work/repeat.log" 2>&1; then
  echo 'Existing output was accepted' >&2; exit 1
fi
[[ "$before" == "$(sha256sum "$work/good.ifs")" ]]
if R1_IMAGE_ADDRESS=0x1000 bash "$work/build-ifs.sh" "$startup" "$work/partial.ifs" > "$work/partial.log" 2>&1; then
  echo 'Incomplete device contract was accepted' >&2; exit 1
fi
[[ ! -e "$work/partial.ifs" ]]
if R1_IMAGE_ADDRESS=0x1000 R1_STARTUP_CONTRACT='0,4096,1;pidin' \
  bash "$work/build-ifs.sh" "$startup" "$work/injection.ifs" > "$work/injection.log" 2>&1; then
  echo 'Non-numeric device contract was accepted' >&2; exit 1
fi
[[ ! -e "$work/injection.ifs" ]]
sed '/display_msg/d' "$root/r1-minimal.build" > "$work/r1-minimal.build"
if bash "$work/build-ifs.sh" "$startup" "$work/no-marker.ifs" > "$work/marker.log" 2>&1; then
  echo 'Missing marker was accepted' >&2; exit 1
fi
[[ ! -e "$work/no-marker.ifs" ]]
grep -Fq "Missing IFS script marker" "$work/marker.log"
sed '/^pidin$/d' "$root/r1-minimal.build" > "$work/r1-minimal.build"
if bash "$work/build-ifs.sh" "$startup" "$work/no-pidin.ifs" > "$work/pidin.log" 2>&1; then
  echo 'Missing pidin was accepted' >&2; exit 1
fi
[[ ! -e "$work/no-pidin.ifs" ]]
grep -Fq "Missing from IFS: pidin" "$work/pidin.log"
sed '/^libgcc_s.so.1$/d' "$root/r1-minimal.build" > "$work/r1-minimal.build"
if bash "$work/build-ifs.sh" "$startup" "$work/no-library.ifs" > "$work/library.log" 2>&1; then
  echo 'Missing runtime dependency was accepted' >&2; exit 1
fi
[[ ! -e "$work/no-library.ifs" ]]
grep -Fq "Missing IFS dependency: libgcc_s.so.1" "$work/library.log"
echo '7 licensed-SDP IFS checks passed (assembly, overwrite, partial/injected contract, marker, pidin, dependency)'
