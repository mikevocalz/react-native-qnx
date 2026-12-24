#!/usr/bin/env bash
set -euo pipefail

# Enforce the QNX SDP 8.0 qchecksec baseline for every release/cross-build
# executable passed on the command line. qchecksec is supplied by the SDP.
# Usage: scripts/check-qnx-binary-hardening.sh <binary> [binary...]

fail() { echo "ERROR: $*" >&2; exit 1; }
[[ "$#" -gt 0 ]] || fail "Pass at least one QNX ELF executable."
command -v qchecksec >/dev/null 2>&1 || fail "qchecksec is required; source the QNX SDP environment."

for binary in "$@"; do
  [[ -f "$binary" ]] || fail "Binary does not exist: $binary"
  report="$(qchecksec --file="$binary" --no-color)" || fail "qchecksec failed for $binary"
  printf '%s\n' "$report"

  require() {
    local label="$1"
    local pattern="$2"
    grep -Eiq "$pattern" <<<"$report" || fail "$binary: $label does not meet the release baseline."
  }

  require "full RELRO" '^RELRO:[[:space:]]*Full RELRO'
  require "stack canary" '^STACK CANARY:[[:space:]]*(Canary found|No canary needed)'
  require "PIE" '^PIE:[[:space:]]*(PIE enabled|DSO)'
  require "NX" '^NX:[[:space:]]*(NX enabled|DSO)'
  require "no RPATH" '^RPATH:[[:space:]]*RPATH disabled'
  require "no RUNPATH" '^RUNPATH:[[:space:]]*RUNPATH disabled'
  require "FORTIFY" '^FORTIFY:[[:space:]]*FORTIFY enabled'
done

echo "QNX binary hardening checks passed."
