#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
set -euo pipefail

# Check QNX ELF files against the hardening baseline with the SDP's qchecksec.
# Usage: scripts/check-qnx-binary-hardening.sh [--require-fortify]
#          [--allow-runpath <dir>]... [--stack-protector-build <dir>]...
#          <file or --tree dir>...
#
# --tree <dir> checks every ELF executable and shared library under <dir>
# (e_type ET_EXEC or ET_DYN; object files, archives and symlinks are skipped,
# because a symlink's target is checked under its own name when it is in the
# tree). A tree with no such file fails, so a wrong path cannot pass.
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
# qchecksec says "No canary needed" only when a .QNX.command.line section shows
# -fstack-protector, and nothing in SDP 8.0.5 writes that section. A qcc file
# with no function that -fstack-protector-strong instruments (no local array,
# no local whose address is taken) imports no __stack_chk_* symbol and gets
# "Canary unknown", the same as a file built without the protector. The binary
# cannot tell the two apart, so the evidence has to come from the build. With
# --stack-protector-build <ninja build dir> (repeatable), a "Canary unknown"
# file is looked up by name among that build's targets, and every compile
# command that goes into it, its dependencies included (ninja -t commands;
# $NINJA, else ninja), must end up with -fstack-protector-strong or
# -fstack-protector-all. The file then passes; a file no build names fails.
#
# --allow-runpath <dir> accepts a DT_RUNPATH whose entries are all named this
# way (repeat it for more than one). <dir> must be absolute, or the literal
# $ORIGIN: the loader reads that as the directory of the file itself, never as
# the current directory. librnqnx-embed carries DT_RUNPATH $ORIGIN so a host
# loads it from wherever its store is mounted (cmake/RnqnxEmbed.cmake). An
# entry that only starts with $ORIGIN is still refused. The public-source Qt
# runtime and the app carry DT_RUNPATH /data/qt612-public/lib on purpose
# (scripts/qt-public/normalize-rpath.py explains why), so their checks pass
# that directory. An entry not named, a relative or empty entry (the loader
# reads an empty one as the current directory) and any DT_RPATH still fail.
# The value is read with $QNX_READELF, else ntoaarch64-readelf or
# ntox86_64-readelf.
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

# Prints the ELF executables and shared libraries under $1, sorted. The byte
# at offset 16 is the low byte of e_type (QNX targets are little-endian):
# 2 is ET_EXEC, 3 is ET_DYN.
elf_files_in() {
  local file magic
  while IFS= read -r -d '' file; do
    magic="$(od -An -tx1 -N17 "${file}" 2>/dev/null | tr -d ' \n')"
    case "${magic}" in
      7f454c46*02 | 7f454c46*03) printf '%s\n' "${file}" ;;
    esac
  done < <(find "$1" -type f -print0 | sort -z)
}

require_fortify=0
allowed_runpaths=()
stack_protector_builds=()
binaries=()
while [[ "$#" -gt 0 ]]; do
  case "$1" in
    --require-fortify)
      require_fortify=1
      shift
      ;;
    --allow-runpath)
      # shellcheck disable=SC2016 # the literal $ORIGIN
      [[ "$#" -ge 2 && ("$2" == /* || "$2" == '$ORIGIN') ]] ||
        fail "--allow-runpath needs an absolute directory or \$ORIGIN."
      allowed_runpaths+=("${2%/}")
      shift 2
      ;;
    --stack-protector-build)
      [[ "$#" -ge 2 && -d "$2" ]] || fail "--stack-protector-build needs a directory."
      stack_protector_builds+=("$2")
      shift 2
      ;;
    --tree)
      [[ "$#" -ge 2 && -d "$2" ]] || fail "--tree needs a directory."
      found="$(elf_files_in "$2")"
      [[ -n "${found}" ]] || fail "No ELF executable or shared library under $2."
      while IFS= read -r file; do binaries+=("${file}"); done <<<"${found}"
      shift 2
      ;;
    *)
      binaries+=("$1")
      shift
      ;;
  esac
done
[[ "${#binaries[@]}" -gt 0 ]] || fail "Pass at least one QNX ELF file."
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

readelf_tool="${QNX_READELF:-}"
if [[ -z "${readelf_tool}" ]]; then
  for candidate in ntoaarch64-readelf ntox86_64-readelf; do
    if command -v "${candidate}" >/dev/null 2>&1; then
      readelf_tool="${candidate}"
      break
    fi
  done
fi

# Prints the problem, or nothing, for the ninja target $2 of the build in $1:
# every compile command that goes into it must use -fstack-protector-strong
# or -fstack-protector-all (the last stack-protector option wins, as in GCC).
target_stack_protector_problem() {
  local commands result compiles bad
  commands="$("${NINJA:-ninja}" -C "$1" -t commands "$2")" || {
    echo "ninja could not list the commands for $2 in $1"
    return
  }
  result="$(awk '
    / -c / && /(^|[ \/])(qcc|q\+\+|nto[a-z0-9_]+-g(cc|\+\+)[-0-9.]*) / {
      n++
      ok = 0
      for (i = 1; i <= NF; i++) {
        if ($i ~ /^-fstack-protector-(strong|all)$/) ok = 1
        else if ($i ~ /^-f(no-)?stack-protector(-explicit)?$/) ok = 0
      }
      if (!ok) for (i = 1; i < NF; i++) if ($i == "-o") { print $(i + 1); break }
    }
    END { print "compiles=" n + 0 }' <<<"${commands}")"
  compiles="$(sed -n 's/^compiles=//p' <<<"${result}")"
  bad="$(grep -v '^compiles=' <<<"${result}" || true)"
  if [[ "${compiles}" -eq 0 ]]; then
    echo "no qcc or q++ compile command goes into $2 in $1"
  elif [[ -n "${bad}" ]]; then
    echo "built without -fstack-protector-strong: $(head -n 3 <<<"${bad}" | tr '\n' ' ')"
  else
    echo "Stack protector: all ${compiles} compile commands for $1/$2 use it." >&2
  fi
}

# Prints the problem, or nothing, for a "Canary unknown" file: it must be a
# target of one of the --stack-protector-build directories, built with it.
canary_unknown_problem() {
  local base build target
  base="$(basename "$1")"
  for build in ${stack_protector_builds[@]+"${stack_protector_builds[@]}"}; do
    target="$("${NINJA:-ninja}" -C "${build}" -t targets all |
      awk -F': ' -v b="${base}" '{ n = $1; sub(/.*\//, "", n) } n == b { print $1; exit }')"
    if [[ -n "${target}" ]]; then
      target_stack_protector_problem "${build}" "${target}"
      return
    fi
  done
  echo "stack canary is 'Canary unknown' and no --stack-protector-build names ${base}"
}

# Prints the entries of the file's DT_RUNPATH that are not allowed, one per
# line; "<empty>" stands for an empty entry.
disallowed_runpath_entries() {
  local value entry allowed ok
  value="$("${readelf_tool}" -d "$1" | sed -n 's/.*(RUNPATH).*Library runpath: \[\(.*\)\]$/\1/p')"
  IFS=':' read -r -a entries <<<"${value}"
  [[ "${value}" != *: ]] || entries+=("")
  [[ "${#entries[@]}" -gt 0 ]] || entries=("")
  for entry in "${entries[@]}"; do
    ok=0
    for allowed in ${allowed_runpaths[@]+"${allowed_runpaths[@]}"}; do
      [[ "${entry%/}" == "${allowed}" ]] && ok=1
    done
    [[ "${ok}" -eq 1 ]] || printf '%s\n' "${entry:-<empty>}"
  done
}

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
for binary in "${binaries[@]}"; do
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
  if [[ "${canary}" == "Canary unknown" && "${#stack_protector_builds[@]}" -gt 0 ]]; then
    canary_problem="$(canary_unknown_problem "${binary}")"
    [[ -z "${canary_problem}" ]] || problems+=("${canary_problem}")
  elif [[ "${canary}" != "Canary found" && "${canary}" != "No canary needed" ]]; then
    problems+=("stack canary is '${canary}'")
  fi
  [[ "${pie}" == "PIE enabled" || "${pie}" == "DSO" ]] || problems+=("PIE is '${pie}'")
  [[ "${nx}" == "NX enabled" || "${nx}" == "DSO" ]] || problems+=("NX is '${nx}'")
  [[ "${rpath}" == "RPATH disabled" ]] || problems+=("has a DT_RPATH")
  if [[ "${runpath}" != "RUNPATH disabled" ]]; then
    if [[ "${#allowed_runpaths[@]}" -eq 0 ]]; then
      problems+=("has a DT_RUNPATH")
    else
      [[ -n "${readelf_tool}" ]] ||
        fail "No QNX readelf found (ntoaarch64-readelf or ntox86_64-readelf); set QNX_READELF."
      bad_entries="$(disallowed_runpath_entries "${binary}" | tr '\n' ' ')"
      [[ -z "${bad_entries}" ]] || problems+=("DT_RUNPATH has entries not allowed: ${bad_entries% }")
    fi
  fi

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
echo "QNX binary hardening checks passed for ${#binaries[@]} file(s)."
