#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Fill RN_DEPS_DIR for build-app-qnx.sh: download React Native's C++
# third-party archives, check each SHA-256 and extract them as
# rnqnx_<name>-src, the directories FetchContent would have made.
#
#   scripts/qt-public/fetch-rn-deps.sh [--list] [--cmake-file <file>] [<dir>]
#
# <dir> defaults to $RN_DEPS_DIR. The URL and hash of every archive come from
# the FetchContent_Declare blocks in cmake/dependencies/ReactNativeThirdParty.cmake
# (or --cmake-file), with its set(RNQNX_*_VERSION ...) values substituted, so
# that file stays the only place the versions and hashes are written.
#
# --list parses the file and prints "<name> <sha256> <url>" per archive without
# downloading anything. It fails on a block without a URL or a SHA256 hash, or
# on a URL with a variable the file does not set.
#
# Any hash mismatch stops the script with exit 1 before that archive is
# extracted. An rnqnx_<name>-src directory that already exists is refused, not
# reused. Downloads go to a temporary directory inside <dir> and are removed on
# exit. Needs curl, tar and sha256sum or shasum.
set -euo pipefail

repo=$(cd "$(dirname "$0")/../.." && pwd)
cmake_file="$repo/cmake/dependencies/ReactNativeThirdParty.cmake"
list_only=0
out=
while (($#)); do
  case "$1" in
    --list) list_only=1 ;;
    --cmake-file)
      cmake_file=${2:?--cmake-file needs a path}
      shift
      ;;
    -h | --help)
      sed -n '3,21p' "$0" | sed 's/^# \{0,1\}//'
      exit 0
      ;;
    -*)
      echo "unknown option: $1" >&2
      exit 2
      ;;
    *)
      [[ -z "$out" ]] || {
        echo "only one output directory" >&2
        exit 2
      }
      out=$1
      ;;
  esac
  shift
done
test -f "$cmake_file" || {
  echo "missing $cmake_file" >&2
  exit 2
}

# One "<name> <sha256> <url>" line per FetchContent_Declare block, in file order.
parse() {
  awk '
    function subst(s,   name, val) {
      while (match(s, /\$\{[A-Za-z0-9_]+\}/)) {
        name = substr(s, RSTART + 2, RLENGTH - 3)
        if (!(name in vars)) { printf "unresolved ${%s} in %s\n", name, s > "/dev/stderr"; bad = 1; return s }
        s = substr(s, 1, RSTART - 1) vars[name] substr(s, RSTART + RLENGTH)
      }
      return s
    }
    function finish() {
      if (url == "" || hash == "") { printf "%s: missing URL or URL_HASH SHA256\n", dep > "/dev/stderr"; bad = 1 }
      else if (hash !~ /^[0-9a-f]+$/ || length(hash) != 64) { printf "%s: SHA256 is not 64 hex digits\n", dep > "/dev/stderr"; bad = 1 }
      else print dep, hash, subst(url)
      dep = ""; url = ""; hash = ""
    }
    /^[ \t]*set\(RNQNX_[A-Z0-9_]+[ \t]+"[^"]*"\)/ {
      line = $0; sub(/^[ \t]*set\(/, "", line)
      split(line, f, /[ \t]+/); v = line; sub(/^[^"]*"/, "", v); sub(/".*/, "", v)
      vars[f[1]] = v
    }
    /^[ \t]*FetchContent_Declare\(/ {
      dep = $0; sub(/^[ \t]*FetchContent_Declare\([ \t]*/, "", dep); sub(/[ \t].*/, "", dep)
      url = ""; hash = ""; next
    }
    dep != "" && /^[ \t]*URL[ \t]/ { u = $0; sub(/^[ \t]*URL[ \t]+"?/, "", u); sub(/"?[ \t]*$/, "", u); url = u }
    dep != "" && /^[ \t]*URL_HASH[ \t]+SHA256=/ { h = $0; sub(/^[ \t]*URL_HASH[ \t]+SHA256=/, "", h); sub(/[ \t].*/, "", h); hash = tolower(h) }
    dep != "" && /^[ \t]*\)/ { finish() }
    END { if (dep != "") finish(); if (bad) exit 1 }
  ' "$cmake_file"
}

entries=$(parse)
[[ -n "$entries" ]] || {
  echo "no FetchContent_Declare blocks in $cmake_file" >&2
  exit 1
}
if ((list_only)); then
  printf '%s\n' "$entries"
  exit 0
fi

out=${out:-${RN_DEPS_DIR:-}}
[[ -n "$out" ]] || {
  echo "give an output directory or set RN_DEPS_DIR" >&2
  exit 2
}
mkdir -p "$out"
out=$(cd "$out" && pwd -P)
while read -r dep _ _; do
  test ! -e "$out/$dep-src" || {
    echo "refusing to reuse $out/$dep-src; use an empty directory" >&2
    exit 2
  }
done <<<"$entries"

if command -v sha256sum >/dev/null; then
  sha256() { sha256sum "$1" | awk '{print $1}'; }
else
  sha256() { shasum -a 256 "$1" | awk '{print $1}'; }
fi

work=$(mktemp -d "$out/.fetch.XXXXXX")
trap 'rm -rf "$work"' EXIT
while read -r dep want url; do
  archive="$work/$dep.archive"
  curl --fail --location --silent --show-error --retry 3 --output "$archive" "$url"
  got=$(sha256 "$archive")
  if [[ "$got" != "$want" ]]; then
    printf '%s: SHA-256 mismatch\n  url      %s\n  expected %s\n  got      %s\n' \
      "$dep" "$url" "$want" "$got" >&2
    exit 1
  fi
  printf '%s  %s  ok\n' "$got" "$dep"
  # FetchContent extracts into a scratch directory and, when the archive holds
  # exactly one top-level directory, uses that directory as the source tree.
  # Archive timestamps are kept (DOWNLOAD_EXTRACT_TIMESTAMP TRUE).
  scratch="$work/$dep.extract"
  mkdir "$scratch"
  tar -xf "$archive" -C "$scratch"
  rm -f "$archive"
  top=()
  for e in "$scratch"/* "$scratch"/.[!.]* "$scratch"/..?*; do
    [[ -e "$e" ]] && top+=("$e")
  done
  if ((${#top[@]} == 1)) && [[ -d "${top[0]}" ]]; then
    mv "${top[0]}" "$out/$dep-src"
  else
    mv "$scratch" "$out/$dep-src"
  fi
done <<<"$entries"
echo "extracted into $out"
