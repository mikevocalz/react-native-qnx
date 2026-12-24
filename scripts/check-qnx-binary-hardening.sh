#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

# Check QNX ELF files against the hardening baseline with the SDP's qchecksec.
# Usage: scripts/check-qnx-binary-hardening.sh [--require-fortify] <elf> [elf...]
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
# qchecksec's FORTIFY column is not used. It reads a .QNX.command.line section
# that qcc does not write, so it says "FORTIFY unknown" for every qcc binary.
# The file's dynamic imports are read instead (nm -D). At _FORTIFY_SOURCE=2,
# QNX's stdio_chk.h and wchar_chk.h turn every call to the functions in
# unfortified_re below into a call to its __*_chk form, whatever the arguments.
# GCC folds some calls into puts, putchar, fputs, fwrite or strcpy, never back
# into the plain function, because the check flag is nonzero at level 2. So an
# import of one of those names means some object in the file called it without
# _FORTIFY_SOURCE=2 (or at -O0, where the headers turn FORTIFY off). snprintf
# and vsnprintf are left out: GCC turns __snprintf_chk with a format that has no
# conversion back into snprintf. A file that imports none of them has no call
# this test can see; that is reported, and passes.
#
# --require-fortify fails a file that imports any of them. Use it for files
# built in an optimized configuration. Without it the result is printed only.
# The nm used is $QNX_NM, else ntoaarch64-nm or ntox86_64-nm from the SDP.

fail() {
  echo "ERROR: $*" >&2
  exit 1
}

require_fortify=0
if [[ "${1:-}" == "--require-fortify" ]]; then
  require_fortify=1
  shift
fi
[[ "$#" -gt 0 ]] || fail "Pass at least one QNX ELF file."
command -v qchecksec >/dev/null 2>&1 ||
  fail "qchecksec is required; source the QNX SDP environment."

nm_tool="${QNX_NM:-}"
if [[ -z "${nm_tool}" ]]; then
  for candidate in ntoaarch64-nm ntox86_64-nm; do
    if command -v "${candidate}" >/dev/null 2>&1; then
      nm_tool="${candidate}"
      break
    fi
  done
fi
[[ -n "${nm_tool}" ]] || fail "No QNX nm found (ntoaarch64-nm or ntox86_64-nm); source the QNX SDP environment or set QNX_NM."

unfortified_re='^(printf|fprintf|vprintf|vfprintf|sprintf|vsprintf|dprintf|vdprintf|asprintf|vasprintf|gets'
unfortified_re+='|wprintf|fwprintf|vwprintf|vfwprintf|swprintf|vswprintf)$'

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

  imports="$("${nm_tool}" -D --undefined-only "${binary}" | awk '{ print $NF }' | sed 's/@.*//')" ||
    fail "${nm_tool} failed for ${binary}"
  unfortified="$(grep -E "${unfortified_re}" <<<"${imports}" | sort -u | tr '\n' ' ' || true)"
  # __stack_chk_fail and __stack_chk_guard do not end in _chk, so they are not counted.
  checked="$(grep -Ec '^__[a-z0-9_]+_chk$' <<<"${imports}" || true)"
  if [[ -n "${unfortified}" ]]; then
    echo "FORTIFY: not applied to every caller; imports ${unfortified% }"
    [[ "${require_fortify}" -eq 0 ]] ||
      problems+=("imports ${unfortified% }, so part of it was built without -D_FORTIFY_SOURCE=2 at -O1 or higher")
  elif [[ "${checked}" -gt 0 ]]; then
    echo "FORTIFY: level 2 (${checked} __*_chk imports, no unfortified ones)"
  else
    echo "FORTIFY: no call that this check can see"
  fi

  if [[ "${#problems[@]}" -gt 0 ]]; then
    failed=1
    for problem in "${problems[@]}"; do
      echo "ERROR: ${binary}: ${problem}." >&2
    done
  fi
done

[[ "${failed}" -eq 0 ]] || fail "QNX binary hardening baseline not met."
echo "QNX binary hardening checks passed."
