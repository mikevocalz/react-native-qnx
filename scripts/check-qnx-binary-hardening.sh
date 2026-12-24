#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

# Check QNX ELF files against the hardening baseline with the SDP's qchecksec.
# Usage: scripts/check-qnx-binary-hardening.sh <elf> [elf...]
#
# qchecksec prints a header line and one row per file:
#
#   RELRO  STACK CANARY  PIE  NX  RPATH  RUNPATH  FORTIFY  FILE
#   Full RELRO  Canary found  PIE enabled  NX enabled  RPATH disabled  RUNPATH disabled  FORTIFY unknown  <file> []
#
# Required: Full RELRO; "Canary found" or "No canary needed"; "PIE enabled" or
# "DSO"; "NX enabled" or "DSO"; no RPATH; no RUNPATH. A row this script cannot
# parse fails, so a change in qchecksec's output cannot pass by accident.
#
# FORTIFY is printed and not judged. qchecksec reads it from a
# .QNX.command.line section, which qcc does not write, so every binary built
# here reports "FORTIFY unknown" whatever its compile flags were.

fail() {
  echo "ERROR: $*" >&2
  exit 1
}

[[ "$#" -gt 0 ]] || fail "Pass at least one QNX ELF file."
command -v qchecksec >/dev/null 2>&1 ||
  fail "qchecksec is required; source the QNX SDP environment."

row_re='^(Full RELRO|Partial RELRO|No RELRO)[[:space:]]+'
row_re+='(Canary found|No canary needed|No canary found|Canary unknown)[[:space:]]+'
row_re+='(PIE enabled|DSO|No PIE|No ELF exec)[[:space:]]+'
row_re+='(NX enabled|DSO|NX disabled|NX unknown)[[:space:]]+'
row_re+='(RPATH enabled|RPATH disabled)[[:space:]]+'
row_re+='(RUNPATH enabled|RUNPATH disabled)[[:space:]]+'
row_re+='(FORTIFY enabled|FORTIFY disabled|FORTIFY unknown)[[:space:]]'

failed=0
for binary in "$@"; do
  [[ -f "${binary}" ]] || fail "Binary does not exist: ${binary}"
  report="$(qchecksec --file="${binary}" --no-color)" || fail "qchecksec failed for ${binary}"
  printf '%s\n' "${report}"

  relro="" canary="" pie="" nx="" rpath="" runpath=""
  while IFS= read -r line; do
    if [[ "${line}" =~ ${row_re} ]]; then
      relro="${BASH_REMATCH[1]}"
      canary="${BASH_REMATCH[2]}"
      pie="${BASH_REMATCH[3]}"
      nx="${BASH_REMATCH[4]}"
      rpath="${BASH_REMATCH[5]}"
      runpath="${BASH_REMATCH[6]}"
    fi
  done <<<"${report}"
  [[ -n "${relro}" ]] || fail "${binary}: qchecksec printed no row this script can parse."

  problems=()
  [[ "${relro}" == "Full RELRO" ]] || problems+=("RELRO is '${relro}', need 'Full RELRO'")
  [[ "${canary}" == "Canary found" || "${canary}" == "No canary needed" ]] ||
    problems+=("stack canary is '${canary}'")
  [[ "${pie}" == "PIE enabled" || "${pie}" == "DSO" ]] || problems+=("PIE is '${pie}'")
  [[ "${nx}" == "NX enabled" || "${nx}" == "DSO" ]] || problems+=("NX is '${nx}'")
  [[ "${rpath}" == "RPATH disabled" ]] || problems+=("has a DT_RPATH")
  [[ "${runpath}" == "RUNPATH disabled" ]] || problems+=("has a DT_RUNPATH")

  if [[ "${#problems[@]}" -gt 0 ]]; then
    failed=1
    for problem in "${problems[@]}"; do
      echo "ERROR: ${binary}: ${problem}." >&2
    done
  fi
done

[[ "${failed}" -eq 0 ]] || fail "QNX binary hardening baseline not met."
echo "QNX binary hardening checks passed."
