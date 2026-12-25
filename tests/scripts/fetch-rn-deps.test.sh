#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

# scripts/qt-public/fetch-rn-deps.sh without the network: --list against the
# real ReactNativeThirdParty.cmake, then download, hash check and extraction
# from file:// archives described by a fixture cmake file.

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
fetch="${root}/scripts/qt-public/fetch-rn-deps.sh"
work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT
fail() {
  echo "FAIL: $*" >&2
  exit 1
}
sha() {
  if command -v sha256sum >/dev/null; then sha256sum "$1" | awk '{print $1}'; else shasum -a 256 "$1" | awk '{print $1}'; fi
}

# 1. The real file parses, and names exactly the directories build-app-qnx.sh
#    requires in RN_DEPS_DIR.
listed="$(bash "${fetch}" --list)" || fail "--list on ReactNativeThirdParty.cmake"
got="$(awk '{print $1}' <<<"${listed}" | sort | tr '\n' ' ')"
wanted="$(sed -n 's/^for d in \(.*\); do$/\1/p' "${root}/scripts/qt-public/build-app-qnx.sh" |
  tr ' ' '\n' | sed 's/^/rnqnx_/' | sort | tr '\n' ' ')"
[[ -n "${wanted}" ]] || fail "could not read the dependency list from build-app-qnx.sh"
[[ "${got}" == "${wanted}" ]] || fail "cmake declares '${got}', build-app-qnx.sh wants '${wanted}'"
while read -r name hash url; do
  [[ "${hash}" =~ ^[0-9a-f]{64}$ ]] || fail "${name}: bad hash ${hash}"
  # shellcheck disable=SC2016 # a literal ${ means an unresolved variable
  [[ "${url}" == https://* && "${url}" != *'${'* ]] || fail "${name}: bad url ${url}"
done <<<"${listed}"

# 2. Fixture archives: one with a single top-level directory (stripped, as
#    FetchContent does) and one with two top-level entries (kept as is).
mkdir -p "${work}/src/one/pkg-1.0/include" "${work}/src/two"
echo one >"${work}/src/one/pkg-1.0/include/one.h"
echo a >"${work}/src/two/a.txt"
echo b >"${work}/src/two/b.txt"
tar -czf "${work}/one-1.0.tar.gz" -C "${work}/src/one" pkg-1.0
tar -czf "${work}/two.tar.gz" -C "${work}/src/two" a.txt b.txt
cat >"${work}/deps.cmake" <<EOF
set(RNQNX_ONE_VERSION "1.0")
FetchContent_Declare(rnqnx_one
  URL "file://${work}/one-\${RNQNX_ONE_VERSION}.tar.gz"
  URL_HASH SHA256=$(sha "${work}/one-1.0.tar.gz")
  SOURCE_SUBDIR none
)
FetchContent_Declare(rnqnx_two
  URL "file://${work}/two.tar.gz"
  URL_HASH SHA256=$(sha "${work}/two.tar.gz")
)
EOF
bash "${fetch}" --cmake-file "${work}/deps.cmake" "${work}/out" >/dev/null || fail "fixture fetch"
[[ "$(cat "${work}/out/rnqnx_one-src/include/one.h")" == one ]] || fail "single top-level directory not stripped"
[[ -f "${work}/out/rnqnx_two-src/a.txt" && -f "${work}/out/rnqnx_two-src/b.txt" ]] || fail "two-entry archive layout"
[[ -z "$(find "${work}/out" -maxdepth 1 -name '.fetch.*')" ]] || fail "temporary directory left behind"

# 3. An existing source directory is refused.
if bash "${fetch}" --cmake-file "${work}/deps.cmake" "${work}/out" 2>/dev/null; then fail "reused existing directory"; fi

# 4. A hash mismatch exits 1 and extracts nothing for that archive.
sed "s/SHA256=$(sha "${work}/two.tar.gz")/SHA256=$(printf '0%.0s' {1..64})/" "${work}/deps.cmake" >"${work}/bad.cmake"
set +e
RN_DEPS_DIR="${work}/bad-out" bash "${fetch}" --cmake-file "${work}/bad.cmake" >/dev/null 2>"${work}/bad.err"
status=$?
set -e
[[ ${status} -eq 1 ]] || fail "mismatch exited ${status}, not 1"
grep -q 'rnqnx_two: SHA-256 mismatch' "${work}/bad.err" || fail "mismatch message"
[[ ! -e "${work}/bad-out/rnqnx_two-src" ]] || fail "mismatched archive was extracted"

# 5. A URL variable the file does not set fails --list.
sed 's/RNQNX_ONE_VERSION "1.0"/RNQNX_OTHER_VERSION "1.0"/' "${work}/deps.cmake" >"${work}/unset.cmake"
if bash "${fetch}" --list --cmake-file "${work}/unset.cmake" >/dev/null 2>&1; then fail "unresolved variable accepted"; fi

echo "fetch-rn-deps: all checks passed"
