#!/usr/bin/env bash
# Standalone R1-sized Qt test, or a full host Hermes/Fabric run. No device writes.
set -euo pipefail
cd "$(dirname "$0")/.."
mode=${1:-host}
case "$mode" in host|item|qnx) ;; *) echo "Usage: $0 [host|item|qnx]" >&2; exit 2 ;; esac
runtime=${RNQNX_RIVE_RUNTIME:-"$PWD/build/rive"}
plugin=${RNQNX_RIVE_QT:-"$PWD/build/plugin"}
checkout() {
  local dir=$1 repo=$2 rev=$3
  if [[ ! -e "$dir" ]]; then
    git init -q "$dir"
    git -C "$dir" fetch --depth 1 "https://github.com/$repo.git" "$rev"
    git -C "$dir" checkout -q --detach FETCH_HEAD
  fi
  if [[ "$(git -C "$dir" rev-parse HEAD)" != "$rev" ]] ||
     [[ -n "$(git -C "$dir" status --porcelain)" ]]; then
    echo "Expected a clean $repo at $rev in $dir" >&2
    exit 1
  fi
}
checkout "$runtime" rive-app/rive-runtime 3e488f072ff3047f61e22b42b398f244978157bb
checkout "$plugin" jebos/RiveQtQuickPlugin2 449c29367b53a8f238fac5f889e088ac0ff8a996
flags=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DRNQNX_RIVE_RUNTIME="$runtime" -DRNQNX_RIVE_QT="$plugin" -DBUILD_TESTING=ON)
jobs=${CMAKE_BUILD_PARALLEL_LEVEL:-4}
if [[ "$mode" == qnx ]]; then
  : "${QNX_QT:?Set the QNX target Qt prefix}" "${QT_HOST_PATH:?Set the host Qt prefix}" "${QNX_TARGET:?Source the QNX SDP environment}"
  "$QNX_QT/bin/qt-cmake" -S native/qt/rive -B build/rive-qnx "${flags[@]}" -DQT_HOST_PATH="$QT_HOST_PATH"
  grep -q 'CMAKE_SYSTEM_NAME "QNX"' build/rive-qnx/CMakeFiles/*/CMakeSystem.cmake
  cmake --build build/rive-qnx --target rnqnx_rive_test -j "$jobs"
  file build/rive-qnx/rnqnx_rive_test
  exit 0
fi
export QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software QT_SCALE_FACTOR=1
cmake -S native/qt/rive -B build/rive-host "${flags[@]}"
cmake --build build/rive-host --target rnqnx_rive_test -j "$jobs"
build/rive-host/rnqnx_rive_test "$PWD/build/rive-item.png"
if [[ "$mode" == item ]]; then exit 0; fi
node scripts/rive-codegen.mjs --check
node tests/js/rive.test.mjs
bash scripts/test-rive-capture.sh
cmake -S . -B build/fabric "${flags[@]}" -DRNQNX_BUILD_HERMES=ON \
  -DRNQNX_REQUIRE_FULL_HOST_RENDERER=ON -DRNQNX_ENABLE_RIVE=ON \
  -DRNQNX_RIVE_ASSETS="$runtime/tests/unit_tests/assets/ball_test.riv"
cmake --build build/fabric --target rnqnx_playground_host hermesc -j "$jobs"
(cd apps/rn-playground && ../../node_modules/.bin/metro build rive-fixture.js \
  --platform qnx --dev false --max-workers 2 --out ../../build/rive.bundle.js)
build/fabric/bin/hermesc -emit-binary -out build/rive.hbc build/rive.bundle.js
# A previous run's image must not satisfy this capture.
rm -f build/rive-fabric.png
build/fabric/bin/rnqnx_playground_host --bundle "$PWD/build/rive.hbc" \
  --screenshot "$PWD/build/rive-fabric.png" 2>&1 | tee build/rive-host.log
bash scripts/check-rive-capture.sh build/rive-host.log build/rive-fabric.png
build/rive-host/rnqnx_rive_test --verify-fabric build/rive-fabric.png
