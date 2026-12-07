#!/usr/bin/env bash
# Package a Linux host development build. Qt remains a host prerequisite.
set -euo pipefail
build=$(realpath "${1:?native build directory}")
out=$(realpath -m "${2:?empty output directory}")
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"
[[ $(uname -sm) == 'Linux x86_64' ]]
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/lib" "$stage/licenses"
install -m 755 "$build/bin/rnqnx_playground_host" "$stage/rnqnx-host"
"$stage/rnqnx-host" --help | grep -- '--dev-server' > /dev/null
# Retain the SONAMEs used by the executable, including transitive shared JSI.
deps=$(ldd "$stage/rnqnx-host")
if grep -q 'not found' <<< "$deps"; then echo "$deps" >&2; exit 1; fi
for name in libhermesvm.so libjsi.so; do
  source_lib=$(awk -v name="$name" '$1 == name && $2 == "=>" {print $3}' <<< "$deps")
  [[ $(realpath "$source_lib") == "$build/"* ]]
  install -m 755 "$source_lib" "$stage/lib/$name"
  patchelf --set-rpath '$ORIGIN' "$stage/lib/$name"
done
patchelf --set-rpath '$ORIGIN/lib' "$stage/rnqnx-host"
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
cp docs/getting-started/linux-host-runner.md "$stage/README.md"
compiler=$(node -p "require('path').dirname(require('module').createRequire(require.resolve('react-native/package.json')).resolve('hermes-compiler/package.json'))")
printf '%s\n' '{"expoModules":[],"fabricComponents":[],"nitroModules":[]}' > "$stage.builtins"
trap 'rm -rf "$stage"; rm -f "$stage.builtins"' EXIT
SOURCE_DATE_EPOCH=$(git show -s --format=%ct HEAD) node packages/react-native-qnx-cli/src/bin.mjs runner pack \
  --stage "$stage" --out "$out" --id "linux-x86-64-$(git rev-parse --short=12 HEAD)" \
  --target linux-x86_64 --hermesc "$compiler/hermesc/linux64-bin/hermesc" \
  --hermes "$(cat node_modules/react-native/sdks/.hermesv1version)" --qt "$(qtpaths --qt-version)" \
  --sdp none --builtins "$stage.builtins"
