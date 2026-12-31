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
# Tree fixtures are real ELF headers; their row is in <file>.row.
row_file="${file}"
[[ -f "${file}.row" ]] && row_file="${file}.row"
printf '%s%s []\n' "$(cat "${row_file}")" "${file}"
EOF
chmod +x "${work}/bin/qchecksec"

# Stand-in nm: prints <file>.imports, one undefined symbol per line, in nm -D
# --undefined-only's format. A file without one imports nothing.
cat >"${work}/bin/ntoaarch64-nm" <<'EOF'
#!/usr/bin/env bash
[[ "$1" == "-D" && "$2" == "--undefined-only" ]] || exit 2
[[ -f "$3.imports" ]] || exit 0
while IFS= read -r sym; do printf '                 U %s\n' "${sym}"; done <"$3.imports"
EOF
chmod +x "${work}/bin/ntoaarch64-nm"

# Stand-in readelf -d: prints <file>.runpath as the DT_RUNPATH line.
cat >"${work}/bin/ntoaarch64-readelf" <<'EOF'
#!/usr/bin/env bash
[[ "$1" == "-d" ]] || exit 2
[[ -f "$2.runpath" ]] || exit 0
printf ' 0x000000000000001d (RUNPATH)            Library runpath: [%s]\n' "$(cat "$2.runpath")"
EOF
chmod +x "${work}/bin/ntoaarch64-readelf"

# Stand-in ninja: -t targets all names out/tiny-plugin; -t commands
# out/tiny-plugin prints $NINJA_COMMANDS.
cat >"${work}/bin/ninja" <<'EOF'
#!/usr/bin/env bash
[[ "$1" == "-C" && "$3" == "-t" ]] || exit 2
case "$4 ${5:-}" in
  "targets all") printf 'out/other.so: CXX_SHARED_LIBRARY_LINKER\nout/tiny-plugin: CXX_MODULE_LIBRARY_LINKER\n' ;;
  "commands out/tiny-plugin") cat "${NINJA_COMMANDS}" ;;
  *) exit 2 ;;
esac
EOF
chmod +x "${work}/bin/ninja"

imports() { # imports <name> <symbol>...
  printf '%s\n' "${@:2}" >"${work}/$1.imports"
}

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

# Imports seen in qcc output on 2026-12-24: at -O2 -D_FORTIFY_SOURCE=2, printf
# and snprintf calls become __printf_chk and __snprintf_chk (a printf with no
# conversion becomes puts, and a snprintf with none stays snprintf). Without
# FORTIFY the same file imports printf.
row fortified 'Full RELRO Canary found PIE enabled NX enabled RPATH disabled RUNPATH disabled FORTIFY unknown '
imports fortified __printf_chk __snprintf_chk __stack_chk_fail __stack_chk_guard puts snprintf strcpy
row unfortified 'Full RELRO Canary found PIE enabled NX enabled RPATH disabled RUNPATH disabled FORTIFY unknown '
imports unfortified __stack_chk_fail __stack_chk_guard printf memcpy
row unfortified-wide 'Full RELRO Canary found DSO DSO RPATH disabled RUNPATH disabled FORTIFY unknown '
imports unfortified-wide __fprintf_chk swprintf@VERSION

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

# FORTIFY is reported without --require-fortify and enforced with it.
expect_pass unfortified
grep -Fq 'FORTIFY: not applied to every caller; imports printf' "${work}/out.txt"
expect_pass fortified
grep -Fq 'FORTIFY: level 2 (2 __*_chk imports, no unfortified ones)' "${work}/out.txt"
expect_pass hardened
grep -Fq 'FORTIFY: no call that this check can see' "${work}/out.txt"
check --require-fortify "${work}/fortified" "${work}/hardened" || {
  cat "${work}/out.txt"
  echo "FAIL: fortified files should pass --require-fortify" >&2
  exit 1
}
if check --require-fortify "${work}/unfortified"; then
  echo "FAIL: --require-fortify should fail on a printf import" >&2
  exit 1
fi
grep -Fq 'imports printf, so part of it was built without -D_FORTIFY_SOURCE=2' "${work}/out.txt"
if check --require-fortify "${work}/unfortified-wide"; then
  echo "FAIL: --require-fortify should fail on a versioned swprintf import" >&2
  exit 1
fi
grep -Fq 'imports swprintf,' "${work}/out.txt"

# --tree checks every ELF executable and shared library under a directory and
# nothing else. elf <path> <e_type 1-7> <row> writes a 64-byte ELF header.
elf() {
  mkdir -p "$(dirname "$1")"
  { printf '\177ELF\002\001\001'; head -c 9 /dev/zero; printf '%b' "\\00$2"; head -c 47 /dev/zero; } >"$1"
  printf '%s' "$3" >"$1.row"
}
good_row='Full RELRO Canary found PIE enabled NX enabled RPATH disabled RUNPATH disabled FORTIFY unknown '
lib_row='Full RELRO Canary found DSO DSO RPATH disabled RUNPATH disabled FORTIFY unknown '
bad_row='Partial RELRO Canary found PIE enabled NX enabled RPATH disabled RUNPATH disabled FORTIFY unknown '
tree="${work}/tree"
elf "${tree}/bin/app" 2 "${good_row}"
elf "${tree}/lib/libfoo.so.1" 3 "${lib_row}"
elf "${tree}/qml/QtQuick/libplugin.so" 3 "${lib_row}"
elf "${tree}/obj/foo.o" 1 "${bad_row}"
ln -s libfoo.so.1 "${tree}/lib/libfoo.so"
printf 'not an ELF\n' >"${tree}/lib/README"
check --tree "${tree}" || {
  cat "${work}/out.txt"
  echo "FAIL: a tree of hardened files should pass" >&2
  exit 1
}
grep -Fq 'checks passed for 3 file(s)' "${work}/out.txt" || {
  cat "${work}/out.txt"
  echo "FAIL: --tree should check the executable and both libraries, and skip the rest" >&2
  exit 1
}
if grep -Fq 'foo.o' "${work}/out.txt"; then
  echo "FAIL: --tree checked an object file" >&2
  exit 1
fi
elf "${tree}/qml/QtQuick/libbad.so" 3 "${bad_row}"
if check --tree "${tree}"; then
  echo "FAIL: one bad library in the tree should fail" >&2
  exit 1
fi
grep -Fq "libbad.so: RELRO is 'Partial RELRO'" "${work}/out.txt"
mkdir -p "${work}/empty-tree"
printf 'text\n' >"${work}/empty-tree/notes.txt"
if check --tree "${work}/empty-tree"; then
  echo "FAIL: a tree without ELF files should fail" >&2
  exit 1
fi
grep -Fq 'No ELF executable or shared library under' "${work}/out.txt"

# --allow-runpath accepts a DT_RUNPATH made only of named absolute entries.
printf '/data/qt612-public/lib' >"${work}/runpath.runpath"
check --allow-runpath /data/qt612-public/lib "${work}/runpath" || {
  cat "${work}/out.txt"
  echo "FAIL: an allowed DT_RUNPATH should pass" >&2
  exit 1
}
if check --allow-runpath /opt/other "${work}/runpath"; then
  echo "FAIL: a DT_RUNPATH entry that is not allowed should fail" >&2
  exit 1
fi
grep -Fq 'DT_RUNPATH has entries not allowed: /data/qt612-public/lib' "${work}/out.txt"
printf '/data/qt612-public/lib::' >"${work}/runpath.runpath"
if check --allow-runpath /data/qt612-public/lib "${work}/runpath"; then
  echo "FAIL: an empty DT_RUNPATH entry should fail" >&2
  exit 1
fi
grep -Fq 'not allowed: <empty>' "${work}/out.txt"
printf 'lib:/data/qt612-public/lib' >"${work}/runpath.runpath"
if check --allow-runpath /data/qt612-public/lib "${work}/runpath"; then
  echo "FAIL: a relative DT_RUNPATH entry should fail" >&2
  exit 1
fi
grep -Fq 'not allowed: lib' "${work}/out.txt"
if check --allow-runpath relative/dir "${work}/runpath"; then
  echo "FAIL: --allow-runpath should refuse a relative directory" >&2
  exit 1
fi
grep -Fq 'needs an absolute directory' "${work}/out.txt"
# The literal $ORIGIN may be allowed (librnqnx-embed); nothing built on it is.
# shellcheck disable=SC2016 # the literal $ORIGIN, as readelf prints it
printf '$ORIGIN' >"${work}/runpath.runpath"
if check "${work}/runpath"; then
  echo "FAIL: DT_RUNPATH \$ORIGIN should fail unless allowed" >&2
  exit 1
fi
# shellcheck disable=SC2016
check --allow-runpath '$ORIGIN' "${work}/runpath" || {
  cat "${work}/out.txt"
  echo "FAIL: an allowed DT_RUNPATH \$ORIGIN should pass" >&2
  exit 1
}
# shellcheck disable=SC2016
printf '$ORIGIN/../lib' >"${work}/runpath.runpath"
# shellcheck disable=SC2016
if check --allow-runpath '$ORIGIN' "${work}/runpath"; then
  echo "FAIL: a DT_RUNPATH entry under \$ORIGIN should fail" >&2
  exit 1
fi
# shellcheck disable=SC2016
grep -Fq 'not allowed: $ORIGIN/../lib' "${work}/out.txt"
# shellcheck disable=SC2016
if check --allow-runpath '$ORIGIN/lib' "${work}/runpath"; then
  echo "FAIL: --allow-runpath should refuse \$ORIGIN with a path after it" >&2
  exit 1
fi
grep -Fq 'needs an absolute directory' "${work}/out.txt"
expect_fail unhardened 'has a DT_RPATH'

# --stack-protector-build: "Canary unknown" passes only when every compile
# command that goes into the file has -fstack-protector-strong or -all.
row tiny-plugin 'Full RELRO      Canary unknown     DSO             DSO           RPATH disabled  RUNPATH disabled  FORTIFY unknown     '
mkdir -p "${work}/build"
cat >"${work}/commands.ok" <<'EOF'
/sdp/host/bin/q++ -Vgcc_ntoaarch64le -O2 -fstack-protector-strong -o a.cpp.o -c a.cpp
cd /b && /sdp/host/bin/qcc -Vgcc_ntoaarch64le -fstack-protector-all -o b.c.o -c b.c
/sdp/host/bin/q++ -Vgcc_ntoaarch64le -o libp.so a.cpp.o b.c.o
EOF
NINJA_COMMANDS="${work}/commands.ok" check --stack-protector-build "${work}/build" "${work}/tiny-plugin" || {
  cat "${work}/out.txt"
  echo "FAIL: Canary unknown should pass when every compile command has the protector" >&2
  exit 1
}
grep -Fq 'all 2 compile commands for' "${work}/out.txt"
expect_fail tiny-plugin "stack canary is 'Canary unknown'"
sed 's/-fstack-protector-all/-fstack-protector-all -fno-stack-protector/' "${work}/commands.ok" >"${work}/commands.bad"
if NINJA_COMMANDS="${work}/commands.bad" check --stack-protector-build "${work}/build" "${work}/tiny-plugin"; then
  echo "FAIL: a compile command ending in -fno-stack-protector should fail" >&2
  exit 1
fi
grep -Fq 'built without -fstack-protector-strong: b.c.o' "${work}/out.txt"
grep -v ' -c ' "${work}/commands.ok" >"${work}/commands.none"
if NINJA_COMMANDS="${work}/commands.none" check --stack-protector-build "${work}/build" "${work}/tiny-plugin"; then
  echo "FAIL: a build with no compile command should fail" >&2
  exit 1
fi
grep -Fq 'no qcc or q++ compile command goes into out/tiny-plugin' "${work}/out.txt"
cp "${work}/tiny-plugin" "${work}/unbuilt-plugin"
if NINJA_COMMANDS="${work}/commands.ok" check --stack-protector-build "${work}/build" "${work}/unbuilt-plugin"; then
  echo "FAIL: a Canary unknown file that no build names should fail" >&2
  exit 1
fi
grep -Fq 'no --stack-protector-build names unbuilt-plugin' "${work}/out.txt"

# One bad file fails the run even when a good one follows it.
if check "${work}/no-pie" "${work}/hardened"; then
  echo "FAIL: a bad file followed by a good one should fail" >&2
  exit 1
fi

# Output in any other shape fails instead of passing unread.
QCHECKSEC_FORMAT=other expect_fail colon-format 'no row this script can parse'

# No nm on PATH.
mkdir -p "${work}/qchecksec-only"
cp "${work}/bin/qchecksec" "${work}/qchecksec-only/"
if PATH="${work}/qchecksec-only:/usr/bin:/bin" bash "${checker}" "${work}/hardened" >"${work}/out.txt" 2>&1; then
  echo "FAIL: a missing nm should fail" >&2
  exit 1
fi
grep -Fq 'No QNX nm found' "${work}/out.txt"

# No qchecksec on PATH.
if PATH="/usr/bin:/bin" bash "${checker}" "${work}/hardened" >"${work}/out.txt" 2>&1; then
  echo "FAIL: a missing qchecksec should fail" >&2
  exit 1
fi
grep -Fq 'qchecksec is required' "${work}/out.txt"

echo "qnx-binary-hardening tests passed."
