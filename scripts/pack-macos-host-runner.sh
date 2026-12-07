#!/usr/bin/env bash
# Package the native development host. The recipient installs the same desktop Qt.
set -euo pipefail
[[ $(uname -sm) == 'Darwin arm64' ]]
build=$(realpath "${1:?native build directory}")
out=$(realpath -m "${2:?output directory}")
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT
mkdir -p "$stage/payload/lib" "$stage/payload/licenses"
bin=$stage/payload/rnqnx-host
install -m 755 "$build/bin/rnqnx_playground_host" "$bin"
"$bin" --help | grep -- '--dev-server' >/dev/null
qtlib=$(qtpaths --query QT_INSTALL_LIBS)
for name in libhermesvm.dylib libjsi.dylib; do
  paths=$(find "$build" -type f -name "$name")
  [[ -f $paths ]]
  install -m 755 "$paths" "$stage/payload/lib/$name"
done
for file in "$stage"/payload/lib/*.dylib "$bin"; do
  while IFS= read -r path; do
    install_name_tool -delete_rpath "$path" "$file"
  done < <(otool -l "$file" | awk '/cmd LC_RPATH/{getline; getline; print $2}')
  if [[ $file = "$bin" ]]; then
    install_name_tool -add_rpath @executable_path/lib -add_rpath "$qtlib" "$file"
  else
    install_name_tool -id "@rpath/$(basename "$file")" -add_rpath @loader_path "$file"
  fi
  codesign --force --sign - "$file"
  codesign --verify --strict "$file"
done
bash scripts/host-runner-notices.sh "$build" "$stage/payload"
cp docs/getting-started/macos-host-runner.md "$stage/payload/README.md"
compiler=$(node -p "require('path').dirname(require('module').createRequire(require.resolve('react-native/package.json')).resolve('hermes-compiler/package.json'))")
printf '%s\n' '{"expoModules":[],"fabricComponents":[],"nitroModules":[]}' > "$stage/builtins.json"
SOURCE_DATE_EPOCH=$(git show -s --format=%ct HEAD) node packages/react-native-qnx-cli/src/bin.mjs runner pack \
  --stage "$stage/payload" --out "$out" --id "macos-arm64-$(git rev-parse --short=12 HEAD)" \
  --target macos-arm64 --hermesc "$compiler/hermesc/osx-bin/hermesc" \
  --hermes "$(cat node_modules/react-native/sdks/.hermesv1version)" --qt "$(qtpaths --qt-version)" \
  --sdp none --builtins "$stage/builtins.json"
