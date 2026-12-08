#!/usr/bin/env bash
# Assemble locally with an installed SDP and a separately built R1 board startup.
set -euo pipefail
if [[ $# != 2 ]]; then
  echo 'Usage: bash build-ifs.sh /path/to/startup-rabbit-r1 /path/to/output.ifs' >&2
  exit 2
fi
: "${QNX_TARGET:?source the QNX SDP 8 environment first}"
startup=$(realpath "$1")
[[ -f "$startup" && -s "$startup" && ${startup##*/} == startup-rabbit-r1 ]] || {
  echo 'Expected a built startup-rabbit-r1 executable.' >&2
  exit 1
}
command -v mkifs >/dev/null
command -v dumpifs >/dev/null
recipe=$(cd "$(dirname "$0")" && pwd)/r1-minimal.build
outdir=$(cd "$(dirname "$2")" && pwd)
output="$outdir/$(basename "$2")"
[[ ! -e "$output" && ! -L "$output" ]] || { echo 'Output already exists.' >&2; exit 1; }
work=$(mktemp -d "$outdir/.r1-ifs.XXXXXXXX")
trap 'rm -rf "$work"' EXIT
# Provide exactly the named board startup ahead of the SDK search paths.
ln -s "$startup" "$work/startup-rabbit-r1"
cd "$work"
MKIFS_PATH="$work" mkifs -nn "$recipe" candidate.ifs
dumpifs candidate.ifs > contents
for executable in procnto-smp-instr ksh uname pidin; do
  grep -Eq "(^|[[:space:]/])${executable}$" contents || {
    echo "Missing from IFS: $executable" >&2
    exit 1
  }
done
# Use a hard link for atomic publication without overwriting another build.
ln candidate.ifs "$output"
cat contents
