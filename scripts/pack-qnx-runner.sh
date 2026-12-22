#!/usr/bin/env bash
# Package the Pi 400 development runner (ADR-0018). Inputs come from a QNX
# build made with a licensed SDP; this script itself needs no SDP:
#
#   scripts/pack-qnx-runner.sh <inputs dir> <empty output dir>
#
# <inputs dir> holds
#   rnqnx_playground_qnx       rnqnx_playground_qnx built with
#                              RNQNX_ENABLE_DEV_SUPPORT=ON (no app compiled in)
#   libhermesvm.so             the Hermes VM with the compiler, from the same build
#   libQt6WebSockets.so.6      Qt WebSockets from the same public Qt 6.12.0 build
#   qt/                        the staged public-source Qt runtime
#                              (lib, plugins, qml, licenses, manifest.json)
#   target-libs.txt            the DT_NEEDED libraries of those files that the
#                              archive does not carry, one per line (readelf -d)
#
# The archive holds no QNX SDP file: runner pack refuses one, and the runner
# loads libc, libscreen, EGL and the rest from the board image.
set -euo pipefail
inputs=$(cd "${1:?inputs directory}" && pwd -P)
out=${2:?empty output directory}
repo=$(cd "$(dirname "$0")/.." && pwd)
cd "$repo"
stage=$(mktemp -d)
trap 'rm -rf "$stage" "$stage.builtins"' EXIT
mkdir -p "$stage/lib" "$stage/licenses" "$stage/qt"
install -m 755 "$inputs/rnqnx_playground_qnx" "$stage/rnqnx-host"
# A development runner must take --dev-server: the QNX binary cannot run here,
# so look for the option name the dev-support build compiles in (a
# QStringLiteral, stored as UTF-16).
node -e 'process.exit(require("fs").readFileSync(process.argv[1]).includes(Buffer.from("dev-server", "utf16le")) ? 0 : 1)' "$stage/rnqnx-host" || {
  echo "rnqnx_playground_qnx was not built with RNQNX_ENABLE_DEV_SUPPORT=ON" >&2
  exit 1
}
install -m 755 scripts/runner/run-runner.sh "$stage/run-runner.sh"
install -m 755 "$inputs/libhermesvm.so" "$stage/lib/libhermesvm.so"
install -m 755 "$inputs/libQt6WebSockets.so.6" "$stage/lib/libQt6WebSockets.so.6"
# Qt: regular files only, under the SONAME the loader asks for. The runtime's
# own symlinks (libQt6Core.so.6 -> libQt6Core.so.6.12.0) are resolved here.
mkdir -p "$stage/qt/lib"
for link in "$inputs"/qt/lib/libQt6*.so.6; do
  install -m 755 "$(realpath "$link")" "$stage/qt/lib/$(basename "$link")"
done
for dir in plugins qml licenses; do
  cp -RL "$inputs/qt/$dir" "$stage/qt/$dir"
done
find "$stage/qt" -name '*.debug' -delete
cp "$inputs/qt/manifest.json" "$stage/qt/qt-runtime-manifest.json"
cp LICENSE "$stage/licenses/react-native-qnx.txt"
cp THIRD_PARTY_NOTICES.md "$stage/licenses/"
cp node_modules/react-native/LICENSE "$stage/licenses/react-native.txt"
cp node_modules/nitro-core/LICENSE "$stage/licenses/nitro-core.txt"
cp docs/getting-started/pi400-runner.md "$stage/README.md"
# Native code the runner carries for apps: Reanimated, Worklets and Gesture
# Handler are compiled in; Screens and Safe Area Context are served by the
# @rn-qnx/expo-router-qnx shims (packages/expo-router-qnx/src/resolver.js).
node -e '
const [rngh, rea, sac, rns, wk] = process.argv.slice(1);
const ref = (p, v) => ({ package: p, version: v });
process.stdout.write(JSON.stringify({
  expoModules: [],
  nitroModules: [],
  fabricComponents: [
    ref("react-native-gesture-handler", rngh), ref("react-native-reanimated", rea),
    ref("react-native-safe-area-context", sac), ref("react-native-screens", rns),
    ref("react-native-worklets", wk),
  ],
}));
' 3.5.1 4.8.1 5.11.1 4.31.0 0.14.2 > "$stage.builtins"
compiler=$(node -p "require('path').dirname(require('module').createRequire(require.resolve('react-native/package.json')).resolve('hermes-compiler/package.json'))")
case "$(uname -s)" in
  Darwin) hermesc=$compiler/hermesc/osx-bin/hermesc ;;
  Linux) hermesc=$compiler/hermesc/linux64-bin/hermesc ;;
  *) echo "unsupported host" >&2; exit 2 ;;
esac
target_libs=$inputs/target-libs.txt
test -s "$target_libs"
SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git show -s --format=%ct HEAD)} node packages/react-native-qnx-cli/src/bin.mjs runner pack \
  --stage "$stage" --out "$out" --id "qnx-aarch64-pi400-$(git rev-parse --short=12 HEAD)" \
  --target qnx-aarch64-pi400 --hermesc "$hermesc" \
  --hermes "$(cat node_modules/react-native/sdks/.hermesv1version)" --qt 6.12.0 \
  --sdp 8.0.5 --builtins "$stage.builtins" --target-libs "$target_libs"
