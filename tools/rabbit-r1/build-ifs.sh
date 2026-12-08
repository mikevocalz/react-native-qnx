#!/usr/bin/env bash
# Assemble locally with an installed SDP and a separately built R1 board startup.
set -euo pipefail
export LC_ALL=C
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
mkifs_args=(-nn)
if [[ -n "${R1_IMAGE_ADDRESS:-}${R1_STARTUP_CONTRACT:-}" ]]; then
  number='(0[xX][0-9a-fA-F]+|[0-9]+)'
  [[ "${R1_IMAGE_ADDRESS:-}" =~ ^${number}$ &&
     "${R1_STARTUP_CONTRACT:-}" =~ ^${number},${number},${number}$ ]] || {
    echo 'Supply both numeric R1_IMAGE_ADDRESS and R1_STARTUP_CONTRACT=start,size,uart.' >&2
    exit 1
  }
  # Numeric-only substitution cannot introduce buildfile commands.
  sed "s/startup-rabbit-r1 -v/startup-rabbit-r1 -v -B $R1_STARTUP_CONTRACT/" "$recipe" > configured.build
  recipe="$work/configured.build"
  mkifs_args+=(-l "[image=$R1_IMAGE_ADDRESS]")
else
  echo 'Assembly-only image: no qualified R1 load/RAM/UART contract supplied.' >&2
fi
MKIFS_PATH="$work" mkifs "${mkifs_args[@]}" "$recipe" candidate.ifs
dumpifs -v candidate.ifs > contents
# Verify the post-kernel marker in the compiled script, not only its filename.
mkdir extracted
# Extract IFS payload entries explicitly. Full extraction also visits the
# bootstrap and crashed dumpifs on an otherwise listable candidate in this SDK.
extract_args=()
while IFS= read -r name; do extract_args+=(-f "$name"); done < <(
  awk '$4 ~ /^(proc\/boot\/|usr\/lib\/)/ {print $4}' contents
)
(( ${#extract_args[@]} > 0 )) || { echo 'No IFS payload entries.' >&2; exit 1; }
dumpifs -x -d extracted "${extract_args[@]}" candidate.ifs >/dev/null
# SDP 8 dumpifs reconstructs the compiled .script as proc/boot.script.
script=extracted/proc/boot.script
[[ -f "$script" ]] || script=extracted/proc/boot/.script
grep -aFq 'R1-QNX: IFS script entered' "$script" || { echo 'Missing IFS script marker.' >&2; exit 1; }
for executable in procnto-smp-instr ksh pidin; do
  grep -Eq "(^|[[:space:]/])${executable}$" contents || {
    echo "Missing from IFS: $executable" >&2
    exit 1
  }
done
# Check every included ELF's direct library dependencies against the extracted
# image. This catches missing runtime libraries before publishing the output.
while IFS= read -r -d '' file; do
  readelf -h "$file" >/dev/null 2>&1 || continue
  # Stripped IFS ELFs keep PT_DYNAMIC but omit its section header. GNU readelf
  # reports that known condition while still decoding the dynamic table.
  if ! readelf -d "$file" > dynamic.txt 2> dynamic.err; then
    grep -q 'Dynamic section.*contains' dynamic.txt || { cat dynamic.err >&2; exit 1; }
  fi
  if grep -Ev '^readelf: Error: no .dynamic section in the dynamic segment$' dynamic.err; then
    echo 'Unexpected ELF inspection diagnostic.' >&2; exit 1
  fi
  while IFS= read -r library; do
    [[ -f "extracted/proc/boot/$library" || -f "extracted/usr/lib/$library" ]] || {
      printf 'Missing IFS dependency: %s (needed by %s)\n' "$library" "$file" >&2
      exit 1
    }
  done < <(sed -n 's/.*(NEEDED).*\[\([^]]*\)\].*/\1/p' dynamic.txt)
done < <(find extracted -type f -print0)
# Use a hard link for atomic publication without overwriting another build.
ln candidate.ifs "$output"
cat contents
