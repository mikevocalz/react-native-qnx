#!/usr/bin/env bash
# Called in a fresh scratch directory owned by the licensed build user.
set -eo pipefail
source "${1:?Expected a QNX SDP environment file}"
set -u
export LC_ALL=C
case "${R1_BUILD_STARTUP:-0}" in 0|1) ;; *) echo 'R1_BUILD_STARTUP must be 0 or 1' >&2; exit 1;; esac
target=${QNX_TARGET:?Missing QNX_TARGET after sourcing SDP}
compiler=${QNX_HOST:?Missing QNX_HOST after sourcing SDP}/usr/bin/qcc
include=${2:-}
bsp=${3:-}
if [[ -n "$bsp" && ! -d "$bsp" ]]; then
  printf 'BSP directory unavailable: %s\n' "$bsp" >&2
  exit 1
fi

printf 'Installed BSP candidates (within the roots listed below):\n'
for scan in "$target/aarch64le/boot" "$(dirname "$1")/bsp" "$bsp"; do
  [[ -d "$scan" ]] || continue
  printf 'Scanning %s\n' "$scan"
  find "$scan" \( -name 'startup-*' -o -name 'libstartup*.a' -o -name 'libfdt*' \
    -o -name 'startup.h' -o -name 'main.c' -path '*/startup/*' -o -iname '*.zip' \) -print | sort
done

"$compiler" -V 2>&1 | tee compiler-variants.txt
grep -Fq gcc_ntoaarch64le compiler-variants.txt
# Reject an accidental host/Linux compiler before building the board helpers.
printf '#if !defined(__QNXNTO__) || !defined(__aarch64__)\n#error Expected QNX AArch64\n#endif\n' > check-target.c
"$compiler" -Vgcc_ntoaarch64le -E check-target.c >/dev/null
if [[ -z "$include" && ! -f "$target/usr/include/libfdt.h" ]]; then
  if [[ -f "$target/usr/include/libfdt/libfdt.h" ]]; then
    include="$target/usr/include/libfdt"
  elif [[ -n "$bsp" ]]; then
    find "$bsp" -type f -name libfdt.h -print0 > fdt-candidates
    mapfile -d '' -t candidates < fdt-candidates
    if (( ${#candidates[@]} == 1 )); then
      include=$(dirname "${candidates[0]}")
    elif (( ${#candidates[@]} > 1 )); then
      printf 'Multiple BSP headers found. Set R1_FDT_INCLUDE to select one.\n' >&2
      exit 1
    fi
  fi
fi
if [[ -n "$include" && ! -f "$include/libfdt.h" ]]; then
  printf 'No libfdt.h in requested directory: %s\n' "$include" >&2
  exit 1
fi

printf 'libfdt include directory: %s\n' "${include:-compiler default}"
make -k target-objects OUT=objects TARGET_CC="$compiler" FDT_INCLUDE="$include"
for object in objects/{marker,timer,memory,platform,contract}.o; do
  readelf -h "$object" > "$object.header"
  for field in 'Class:.*ELF64' 'Data:.*little endian' 'Type:.*REL ' 'Machine:.*AArch64'; do
    grep -Eq "$field" "$object.header" || { echo "Unexpected ELF header: $object ($field)" >&2; exit 1; }
  done
  printf 'Verified %s\n' "$object"
done

if [[ "${R1_BUILD_STARTUP:-0}" == 1 ]]; then
  if [[ -z "${R1_STARTUP_HEADERS:-}" ]]; then
    # Extract headers only; keep the licensed BSP tree outside the checkout.
    shopt -s nullglob
    archives=("$(dirname "$1")"/bsp/*.zip)
    (( ${#archives[@]} == 1 )) || {
      echo 'Set R1_STARTUP_HEADERS: expected exactly one installed BSP archive.' >&2; exit 1;
    }
    unzip -q "${archives[0]}" 'src/hardware/startup/lib/public/*' -d bsp-headers
    export R1_STARTUP_HEADERS="$PWD/bsp-headers/src/hardware/startup/lib/public"
    sha256sum "${archives[0]}" > objects/bsp-archive.sha256
  fi
  sha256sum "$QNX_TARGET/aarch64le/usr/lib/libstartup.a" \
    "$R1_STARTUP_HEADERS/startup.h" > objects/startup-inputs.sha256
  bash link-startup.sh
  image=objects/minimal.unqualified.ifs
  if [[ -n "${R1_IMAGE_ADDRESS:-}${R1_STARTUP_CONTRACT:-}" ]]; then image=objects/minimal.ifs; fi
  bash build-ifs.sh objects/startup-rabbit-r1 "$image" > objects/ifs-contents.txt
  cat objects/ifs-contents.txt
fi
