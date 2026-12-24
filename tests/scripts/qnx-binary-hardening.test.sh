#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

# scripts/check-qnx-binary-hardening.sh against a stand-in qchecksec. The
# hardened, shared and unhardened rows are what SDP 8.0.5's qchecksec printed
# for aarch64 files built with qcc on 2026-12-24 (output not on a terminal, so
# single spaces). The others change one column of the hardened row.

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
checker="${root}/scripts/check-qnx-binary-hardening.sh"
work="$(mktemp -d)"
trap 'rm -rf "${work}"' EXIT

mkdir -p "${work}/bin"
cat >"${work}/bin/qchecksec" <<'EOF'
#!/usr/bin/env bash
file="${1#--file=}"
if [[ "${QCHECKSEC_FORMAT:-table}" == "table" ]]; then
  echo "RELRO STACK CANARY PIE NX RPATH RUNPATH FORTIFY FILE"
fi
printf '%s%s []\n' "$(cat "${file}")" "${file}"
EOF
chmod +x "${work}/bin/qchecksec"

row() { # row <name> <columns up to and including FORTIFY, with trailing spaces>
  printf '%s' "$2" >"${work}/$1"
}

row hardened 'Full RELRO Canary found PIE enabled NX enabled RPATH disabled RUNPATH disabled FORTIFY unknown '
row shared 'Full RELRO Canary found DSO DSO RPATH disabled RUNPATH disabled FORTIFY unknown '
row no-canary-needed 'Full RELRO      No canary needed   PIE enabled     NX enabled    RPATH disabled  RUNPATH disabled  FORTIFY enabled     '
# qcc -fno-stack-protector -nopie -Wl,-z,norelro -Wl,-z,lazy -Wl,-rpath,/tmp/x
row unhardened 'No RELRO Canary unknown No PIE NX enabled RPATH enabled RUNPATH disabled FORTIFY unknown '
row partial-relro 'Partial RELRO   Canary found       PIE enabled     NX enabled    RPATH disabled  RUNPATH disabled  FORTIFY unknown     '
row no-canary 'Full RELRO      No canary found    PIE enabled     NX enabled    RPATH disabled  RUNPATH disabled  FORTIFY unknown     '
row no-pie 'Full RELRO      Canary found       No PIE          NX enabled    RPATH disabled  RUNPATH disabled  FORTIFY unknown     '
row exec-stack 'Full RELRO      Canary found       PIE enabled     NX disabled   RPATH disabled  RUNPATH disabled  FORTIFY unknown     '
row runpath 'Full RELRO      Canary found       PIE enabled     NX enabled    RPATH disabled  RUNPATH enabled   FORTIFY unknown     '
row colon-format 'RELRO: Full RELRO '

check() {
  PATH="${work}/bin:${PATH}" bash "${checker}" "$@" >"${work}/out.txt" 2>&1
}

expect_pass() {
  check "${work}/$1" || {
    cat "${work}/out.txt"
    echo "FAIL: $1 should pass" >&2
    exit 1
  }
}

expect_fail() { # expect_fail <name> <text the error must contain>
  if check "${work}/$1"; then
    cat "${work}/out.txt"
    echo "FAIL: $1 should fail" >&2
    exit 1
  fi
  grep -Fq "$2" "${work}/out.txt" || {
    cat "${work}/out.txt"
    echo "FAIL: $1 failed without mentioning: $2" >&2
    exit 1
  }
}

expect_pass hardened
expect_pass shared
expect_pass no-canary-needed

expect_fail unhardened "RELRO is 'No RELRO'"
expect_fail unhardened "stack canary is 'Canary unknown'"
expect_fail unhardened "PIE is 'No PIE'"
expect_fail unhardened 'has a DT_RPATH'
expect_fail partial-relro "RELRO is 'Partial RELRO'"
expect_fail no-canary "stack canary is 'No canary found'"
expect_fail no-pie "PIE is 'No PIE'"
expect_fail exec-stack "NX is 'NX disabled'"
expect_fail runpath 'has a DT_RUNPATH'

# One bad file fails the run even when a good one follows it.
if check "${work}/no-pie" "${work}/hardened"; then
  echo "FAIL: a bad file followed by a good one should fail" >&2
  exit 1
fi

# Output in any other shape fails instead of passing unread.
QCHECKSEC_FORMAT=other expect_fail colon-format 'no row this script can parse'

# No qchecksec on PATH.
if PATH="/usr/bin:/bin" bash "${checker}" "${work}/hardened" >"${work}/out.txt" 2>&1; then
  echo "FAIL: a missing qchecksec should fail" >&2
  exit 1
fi
grep -Fq 'qchecksec is required' "${work}/out.txt"

echo "qnx-binary-hardening tests passed."
