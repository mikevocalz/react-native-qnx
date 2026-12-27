#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Compile the Stage 5 consumer against a patched Dawn header tree. No device run.
set -euo pipefail
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
root="$(cd "$here/../.." && pwd)"
src="$(cd "${1:?usage: test-dawn-screen-api.sh <patched-dawn-source>}" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
python="${PYTHON:-python3}"
templates="$src/generator/templates"
"$python" "$src/generator/dawn_json_generator.py" --dawn-json "$src/src/dawn/dawn.json" \
  --targets headers,cpp_headers --template-dir "$templates" --output-dir "$work"
"$python" "$src/generator/dawn_version_generator.py" gen --dawn-dir "$src" \
  --version-json "$src/src/dawn/dawn_version.json" --template-dir "$templates" --output-dir "$work"
cat > "$work/surface.c" <<'C'
#include <dawn/webgpu.h>
#include <assert.h>
int main(void) {
  WGPUSurfaceSourceQNXScreenWindow source = WGPU_SURFACE_SOURCE_QNX_SCREEN_WINDOW_INIT;
  int context = 0, window = 0;
  source.context = &context;
  source.window = &window;
  WGPUSurfaceDescriptor desc = WGPU_SURFACE_DESCRIPTOR_INIT;
  desc.nextInChain = &source.chain;
  assert(desc.nextInChain->sType == WGPUSType_SurfaceSourceQNXScreenWindow);
  assert(source.context == &context && source.window == &window);
}
C
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -I"$work/include" "$work/surface.c" -o "$work/surface"
"$work/surface"
flags=(-std=c++20 -I"$work/include" -I"$src/include" -fsyntax-only)
app="$root/native/webgpu/testapp"
"${CXX:-c++}" "${flags[@]}" "$app"/{GpuContext,SurfacePresenter,ScreenWindow,main}.cpp
# Select the consumer's QNX descriptor branch without claiming a QNX SDK build.
"${CXX:-c++}" "${flags[@]}" -D__QNX__ "$app"/{GpuContext,SurfacePresenter,main}.cpp
if [[ -n "${RNQNX_SKIA_INCLUDE_DIR:-}" ]]; then
  graphite=(-I"$RNQNX_SKIA_INCLUDE_DIR" -DSK_GRAPHITE -DSK_RELEASE -DRNQNX_SKIA_GRAPHITE)
  "${CXX:-c++}" "${flags[@]}" "${graphite[@]}" "$app"/{Graphite,SurfacePresenter,main}.cpp
  "${CXX:-c++}" "${flags[@]}" "${graphite[@]}" -D__QNX__ "$app"/{Graphite,SurfacePresenter,main}.cpp
fi
echo "Generated Dawn QNX Screen C API and Stage 5 consumer syntax passed"
