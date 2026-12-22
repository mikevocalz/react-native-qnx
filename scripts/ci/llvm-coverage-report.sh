#!/usr/bin/env bash
# Merge the clang source-based coverage profiles that a linux-host-coverage
# ctest run wrote and report first-party coverage (vnext/ and native/ only).
#
#   scripts/ci/llvm-coverage-report.sh <build-dir> <profile-dir> <out-dir>
#
# Writes <out-dir>/coverage.lcov, <out-dir>/html/ and <out-dir>/summary.txt.
# LLVM_PROFDATA and LLVM_COV select the tools; they must come from the same
# LLVM release as the clang that compiled the build.
set -euo pipefail

if [[ $# -ne 3 ]]; then
  echo "usage: $0 <build-dir> <profile-dir> <out-dir>" >&2
  exit 2
fi
root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
build="$(cd "$1" && pwd)"
profiles="$(cd "$2" && pwd)"
out="$3"
profdata_tool="${LLVM_PROFDATA:-llvm-profdata}"
cov_tool="${LLVM_COV:-llvm-cov}"
readelf_tool="${LLVM_READELF:-llvm-readelf}"

mkdir -p "$out"
out="$(cd "$out" && pwd)"

shopt -s nullglob
raw=("$profiles"/*.profraw)
shopt -u nullglob
if [[ ${#raw[@]} -eq 0 ]]; then
  echo "No .profraw files in $profiles; did ctest run with LLVM_PROFILE_FILE set?" >&2
  exit 1
fi
"$profdata_tool" merge -sparse "${raw[@]}" -o "$out/merged.profdata"

# Every executable or shared library the build produced that carries coverage
# records. Fetched dependencies are compiled without counters, so they have no
# __llvm_covfun section and drop out here.
objects=()
while IFS= read -r -d '' file; do
  # grep without -q reads to the end, so pipefail never sees readelf's SIGPIPE.
  if "$readelf_tool" --section-headers "$file" 2> /dev/null | grep '__llvm_covfun' > /dev/null; then
    objects+=("$file")
  fi
done < <(find "$build" -path "$build/_deps" -prune -o -type f \( -perm -u+x -o -name '*.so' -o -name '*.so.*' \) -print0 | LC_ALL=C sort -z)
if [[ ${#objects[@]} -eq 0 ]]; then
  echo "No instrumented binaries under $build" >&2
  exit 1
fi
printf '%s\n' "${objects[@]}" > "$out/objects.txt"

args=(-instr-profile="$out/merged.profdata" "${objects[0]}")
for object in "${objects[@]:1}"; do
  args+=(-object "$object")
done
# Generated code, fetched sources and test-only directories are not
# first-party product code. The pattern is anchored at the checkout so a
# directory above it with one of these names cannot hide everything.
escaped_root="$(printf '%s' "$root" | sed 's/[][\\.*^$+?(){}|]/\\&/g')"
args+=(-ignore-filename-regex="^${escaped_root}/(.*/)?(build|_deps|node_modules|generated|tests?|__tests__)/")
sources=("$root/vnext" "$root/native")

"$cov_tool" export -format=lcov "${args[@]}" "${sources[@]}" > "$out/coverage.lcov"
"$cov_tool" show -format=html -output-dir="$out/html" -show-line-counts-or-regions \
  -project-title='react-native-qnx host C++ (vnext/, native/)' "${args[@]}" "${sources[@]}"
"$cov_tool" report "${args[@]}" "${sources[@]}" | tee "$out/summary.txt"
echo "Profiles: ${#raw[@]}  Instrumented binaries: ${#objects[@]}" | tee -a "$out/summary.txt"
