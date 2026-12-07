#!/usr/bin/env bash
# Collect the accompanying notices from a native desktop build.
set -euo pipefail
build=$1
stage=$2
# Preserve upstream license files for the sources linked into the host.
cp LICENSE "$stage/licenses/react-native-qnx.txt"
cp THIRD_PARTY_NOTICES.md "$stage/licenses/"
cp node_modules/react-native/LICENSE "$stage/licenses/react-native.txt"
cp node_modules/nitro-core/LICENSE "$stage/licenses/nitro-core.txt"
for dep in "$build"/_deps/*-src; do
  [[ -d $dep ]] || continue
  while IFS= read -r -d '' notice; do
    dest="$stage/licenses/${dep##*/}/${notice#"$dep"/}"
    mkdir -p "$(dirname "$dest")"
    cp "$notice" "$dest"
  done < <(find "$dep" -type f \( -iname LICENSE -o -iname LICENSE.txt -o -iname COPYING -o -iname NOTICE -o -iname 'third-party-notices*' \) -print0)
done
