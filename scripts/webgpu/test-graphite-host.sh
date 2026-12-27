#!/usr/bin/env bash
# Compile against the actual v3 headers without linking any mobile binaries.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$work"
for spec in react-native-skia@3.10.1 react-native-webgpu-dawn@158.0.0; do
  pkg=${spec%@*}
  mkdir "$pkg"
  if [[ -n "${RNQNX_HEADER_CACHE:-}" ]]; then
    archive="$RNQNX_HEADER_CACHE/$pkg-${spec#*@}.tgz"
  else
    archive=$(npm pack --ignore-scripts --silent "$spec")
  fi
  case "$pkg" in
    react-native-skia) digest=af12e64a7af7b6359bd6f9e4a466488aa506d0a98e68f5b504de75888669e149 ;;
    react-native-webgpu-dawn) digest=353335bf7f1ff421783e446103bd244bfa0b87c04aa6c0ac198efdd481bc40f9 ;;
  esac
  echo "$digest  $archive" | sha256sum -c -
  tar -xf "$archive" -C "$pkg"
done
src="$root/native/webgpu/testapp"
flags=(-std=c++20 -Ireact-native-webgpu-dawn/package/include)
"${CXX:-c++}" "${flags[@]}" -fsyntax-only "$src"/{GpuContext,main}.cpp
"${CXX:-c++}" "${flags[@]}" -Ireact-native-skia/package/cpp/skia -DSK_GRAPHITE -DSK_RELEASE \
  -DRNQNX_SKIA_GRAPHITE -c "$src"/*.cpp
echo "Graphite host objects compiled. No target link or GPU execution."
