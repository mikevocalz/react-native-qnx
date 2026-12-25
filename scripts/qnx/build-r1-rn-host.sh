#!/usr/bin/env bash
# Build the React Native QNX host for the R1 (QNX 8.0.5, aarch64le) with the
# rnqnx-runtime.json contract the Marathon launcher reads, check it against the
# Photos and Camera bundles, and publish everything with SHA-256 sums.
#
# Not yet run end to end. It strings together
# react-native-qnx's own recipes (scripts/qt-public/*, prepare/configure-
# hermes-qnx.sh, fetch-rn-deps.sh, build-app-qnx.sh, pack-qnx-runner.sh) at a
# pinned commit. Mike approved the licence copy on 2026-12-25.
#
# Usage (on the Mac, from any directory):
#   build-r1-rn-host.sh <marathon-rn-bundles dir> [publish]
#
# Output: one archive, read-only anywhere on the board (the R1 has no
# writable /data). The host finds its libraries through DT_RUNPATH relative to
# itself ($ORIGIN), so no install path is compiled in:
#   rnqnx-host                         the host (rnqnx_playground_qnx)
#   rnqnx-runtime.json                 the runtime contract the launcher reads
#   lib/                               Hermes and Qt WebSockets
#   qt/{lib,plugins,qml}               Qt 6.12.0 (bundled mode only)
#   apps/photos-rn/MarathonPhotos.hbc  the Photos bundle
#   apps/camera-rn/MarathonCamera.hbc  the Camera bundle
#
# Qt, chosen with QT_MODE:
#   QT_MODE=bundle (default)  build public-source Qt 6.12.0 for QNX and ship it
#                             in qt/; DT_RUNPATH is $ORIGIN/lib:$ORIGIN/qt/lib.
#   QT_MODE=system            link against the Qt the R1 image already has and
#                             ship no Qt. Needs:
#     QT_SYSTEM_SDK      host dir with that Qt's QNX aarch64le build tree or
#                        install (lib/cmake/Qt6, headers, libQt6WebSockets.so.6),
#                        the same version and configure as the image's Qt
#     QT_SYSTEM_HOST     host dir with the matching Linux x86_64 Qt host tools
#                        (QT_HOST_PATH)
#     QT_SYSTEM_VERSION  that Qt's version, e.g. 6.12.0 (rnqnx-runtime.json)
#     QT_SYSTEM_LIBDIR   where the image keeps those libraries, e.g.
#                        /usr/lib; it goes into DT_RUNPATH after $ORIGIN/lib
#   In system mode the Qt libraries land in the manifest's targetLibraries,
#   so `rnqnx runner install` checks the board has them. run-runner.sh still
#   points QT_PLUGIN_PATH at the archive's empty qt/; the Marathon launcher
#   runs rnqnx-host directly and does not use it.
#
# <marathon-rn-bundles dir> holds MarathonPhotos.hbc and MarathonCamera.hbc,
# the `marathon-rn-bundles` artifact of Marathon-Shell's react-native-apps.yml
# (gh run download <run> -n marathon-rn-bundles -D <dir>). With "publish" the
# outputs go to a draft prerelease on mikevocalz/react-native-qnx named
# marathon-r1-host-<short commit>.
#
# Rules it keeps: every byte of build output lands on
# /Volumes/QNX (a qcow2 served by qemu-nbd, ext4 inside the container), not
# on / or the Colima VM disk. qnx805-build is only read from (docker cp of the
# licence). The licence copy, the container, the NBD export and the qcow2 are
# removed on exit, success or not. Nothing touches /Volumes/QNX/clones or a
# device.
set -euo pipefail

RNQNX_COMMIT=01534950101df733328c3966dbf5fa3a8148b161
# Every byte of build output lands under WORK (default: an external volume).
WORK=${WORK:-/Volumes/QNX/work/mcg/laneG-qnx}
DISK=$WORK/build.qcow2
OUT=$WORK/out
NBD_PORT=10871
NBD_DEV=/dev/nbd9
CONTAINER=mcg-laneg-qnx
# The installed SDP, shared into Colima's VM because it is under $HOME.
SDP_HOST_DIR=${SDP_HOST_DIR:-$HOME/qnx-pi400-8.0.5}
QT_ARCHIVE_SHA=98ff4f44bac6ec3e1e62ee2a4316ae0e3d15badb015d753cc0268a20db52f165
QT_MODE=${QT_MODE:-bundle}
case "$QT_MODE" in
  bundle)
    QT_VERSION=6.12.0
    RUNPATH='$ORIGIN/lib:$ORIGIN/qt/lib' ;;
  system)
    : "${QT_SYSTEM_SDK:?QT_MODE=system needs QT_SYSTEM_SDK}" "${QT_SYSTEM_HOST:?QT_MODE=system needs QT_SYSTEM_HOST}"
    : "${QT_SYSTEM_VERSION:?QT_MODE=system needs QT_SYSTEM_VERSION}" "${QT_SYSTEM_LIBDIR:?QT_MODE=system needs QT_SYSTEM_LIBDIR}"
    test -d "$QT_SYSTEM_SDK/lib/cmake/Qt6" && test -d "$QT_SYSTEM_HOST"
    QT_VERSION=$QT_SYSTEM_VERSION
    RUNPATH="\$ORIGIN/lib:$QT_SYSTEM_LIBDIR" ;;
  *) echo "QT_MODE must be bundle or system" >&2; exit 2 ;;
esac

bundles=$(cd "${1:?usage: $0 <marathon-rn-bundles dir> [publish]}" && pwd)
publish=${2:-}
for b in MarathonPhotos.hbc MarathonCamera.hbc; do test -s "$bundles/$b"; done
mkdir -p "$WORK" "$OUT"
test ! -e "$DISK" || { echo "$DISK exists; remove it or finish the earlier run" >&2; exit 2; }

nbd_pid=
cleanup() {
  docker exec "$CONTAINER" sh -c "rm -rf /root/.qnx; umount /build; nbd-client -d $NBD_DEV" >/dev/null 2>&1 || true
  docker rm -f "$CONTAINER" >/dev/null 2>&1 || true
  [ -z "$nbd_pid" ] || kill "$nbd_pid" 2>/dev/null || true
  rm -f "$DISK"
}
trap cleanup EXIT

echo "== disk"
qemu-img create -q -f qcow2 "$DISK" 200G
qemu-nbd -f qcow2 --cache=writeback --bind 127.0.0.1 -p "$NBD_PORT" --persistent -x laneg-qnx "$DISK" &
nbd_pid=$!
colima ssh -- sudo modprobe nbd max_part=8

echo "== container (x86_64: the SDP host tools are x86_64 Linux only)"
docker run -d --name "$CONTAINER" --platform linux/amd64 --privileged \
  --dns 1.1.1.1 -v "$SDP_HOST_DIR:/work:ro" ubuntu:24.04 sleep infinity >/dev/null
docker exec "$CONTAINER" sh -c '
  set -eu
  export DEBIAN_FRONTEND=noninteractive
  apt-get update -qq
  apt-get install -y -qq nbd-client e2fsprogs git curl ca-certificates xz-utils \
    g++ make ninja-build python3 python3-pip python3-venv pkg-config patch rsync \
    libicu-dev libssl-dev libzstd-dev libgl-dev libegl-dev libxkbcommon-dev \
    file pax-utils unzip zstd >/dev/null'
# Colima's VM reaches the Mac at 192.168.5.2; the container shares its route.
docker exec "$CONTAINER" sh -c "nbd-client 192.168.5.2 $NBD_PORT $NBD_DEV -N laneg-qnx \
  && mkfs.ext4 -q -L laneg-qnx $NBD_DEV && mkdir -p /build && mount $NBD_DEV /build && df -h /build"

echo "== licence (read-only copy from qnx805-build, deleted on exit)"
lic=$(mktemp -d "$WORK/lic.XXXXXX")
docker cp qnx805-build:/root/.qnx/license "$lic/license"
docker exec "$CONTAINER" mkdir -p /root/.qnx
docker cp "$lic/license" "$CONTAINER:/root/.qnx/license"
rm -rf "$lic"
docker exec "$CONTAINER" bash -c 'source /work/qnx800/qnxsdp-env.sh >/dev/null
  printf "int main(){}\n" > /tmp/t.cpp && q++ -Vgcc_ntoaarch64le /tmp/t.cpp -o /tmp/t && echo "q++ licence OK"'

echo "== tools: CMake 3.31.9, Node 26, pnpm 12.26.0 (on /build)"
docker exec "$CONTAINER" bash -c '
  set -eu; cd /build; mkdir -p tools
  curl -fsSL https://github.com/Kitware/CMake/releases/download/v3.31.9/cmake-3.31.9-linux-x86_64.tar.gz | tar -xz -C tools
  curl -fsSL https://nodejs.org/dist/latest-v26.x/SHASUMS256.txt -o tools/node.sums
  node_tar=$(grep -o "node-v26[^ ]*-linux-x64.tar.xz" tools/node.sums | head -1)
  curl -fsSL "https://nodejs.org/dist/latest-v26.x/$node_tar" -o "tools/$node_tar"
  (cd tools && grep " $node_tar\$" node.sums | sha256sum -c -)
  tar -xJf "tools/$node_tar" -C tools && rm "tools/$node_tar"
  ln -sfn "$(basename "$(ls -d tools/node-v26*/)")" tools/node
  PATH=/build/tools/node/bin:$PATH npm install -g --prefix /build/tools/node pnpm@12.26.0 >/dev/null'
ENVSH='export PATH=/build/tools/cmake-3.31.9-linux-x86_64/bin:/build/tools/node/bin:$PATH
export QNX_SDP=/work/qnx800 QT_PUBLIC_ROOT=/build/qt-6.12.0-public QT_PUBLIC_BUILD=/build/qt-6.12.0-public-build
export npm_config_cache=/build/npm-cache TMPDIR=/build/tmp; mkdir -p $TMPDIR'

echo "== react-native-qnx at $RNQNX_COMMIT"
docker exec "$CONTAINER" bash -c "$ENVSH
  set -eu; cd /build
  git init -q rnq && git -C rnq remote add origin https://github.com/mikevocalz/react-native-qnx.git
  git -C rnq fetch -q --depth 1 origin $RNQNX_COMMIT && git -C rnq checkout -q $RNQNX_COMMIT
  cd rnq && pnpm config set store-dir /build/pnpm-store --location project && pnpm install --frozen-lockfile"

if [ "$QT_MODE" = system ]; then
  echo "== the R1 image's Qt $QT_VERSION (QT_MODE=system)"
  docker exec "$CONTAINER" mkdir -p /build/qt-system
  docker cp "$QT_SYSTEM_SDK/." "$CONTAINER:/build/qt-system/target"
  docker cp "$QT_SYSTEM_HOST/." "$CONTAINER:/build/qt-system/host"
  QT_CMAKE="-DQt6_DIR=/build/qt-system/target/lib/cmake/Qt6 -DQT_HOST_PATH=/build/qt-system/host"
else
QT_CMAKE=
echo "== public-source Qt 6.12.0 for QNX (README.md in scripts/qt-public)"
docker exec "$CONTAINER" bash -c "$ENVSH
  set -eu; mkdir -p \$QT_PUBLIC_ROOT/download
  curl -fsSL -o \$QT_PUBLIC_ROOT/download/qt-everywhere-src-6.12.0.tar.xz \
    https://download.qt.io/official_releases/qt/6.12/6.12.0/single/qt-everywhere-src-6.12.0.tar.xz
  echo '$QT_ARCHIVE_SHA  '\$QT_PUBLIC_ROOT/download/qt-everywhere-src-6.12.0.tar.xz | sha256sum -c -
  cd /build/rnq/scripts/qt-public
  # apply-cve-patches.sh reads the qtbase diffs it names from download/cve-patches.
  mkdir -p \$QT_PUBLIC_ROOT/download/cve-patches
  grep -o 'https://download.qt.io[^ ]*\\.diff' apply-cve-patches.sh | sort -u | while read -r u; do
    curl -fsSL -o \"\$QT_PUBLIC_ROOT/download/cve-patches/\${u##*/}\" \"\$u\"; done
  REQUIRE_CLEAN=1 ./single-pass-build.sh
  ./build-websockets-qnx.sh
  ./audit-and-stage.sh"
fi

echo "== Hermes for QNX, React Native deps, the host"
docker exec "$CONTAINER" bash -c "$ENVSH
  set -eu; source \$QNX_SDP/qnxsdp-env.sh >/dev/null; cd /build/rnq
  RNQNX_HERMES_SOURCE_DIR=/build/hermes-src RNQNX_HERMES_BUILD_DIR=/build/hermes-qnx \
    bash scripts/configure-hermes-qnx.sh aarch64 Release
  cmake --build /build/hermes-qnx --parallel 4
  bash scripts/qt-public/fetch-rn-deps.sh /build/rn-deps
  APP_SRC=/build/rnq APP_BUILD=/build/app-qnx HERMES_QNX_DIR=/build/hermes-qnx \
    HERMES_QNX_SRC=/build/hermes-src RN_DEPS_DIR=/build/rn-deps \
    APP_RUNPATH='$RUNPATH' \
    APP_CMAKE_EXTRA='-DRNQNX_ENABLE_DEV_SUPPORT=ON -DRNQNX_ENABLE_INPUT_LIFECYCLE=ON -DRNQNX_ENABLE_WEBSOCKETS=ON $QT_CMAKE' \
    bash scripts/qt-public/build-app-qnx.sh"

echo "== pack: rnqnx-runtime.json from rnqnx runner pack (hermesBytecodeVersion measured)"
docker exec "$CONTAINER" mkdir -p /build/apps-in/photos-rn /build/apps-in/camera-rn
docker cp "$bundles/MarathonPhotos.hbc" "$CONTAINER:/build/apps-in/photos-rn/MarathonPhotos.hbc"
docker cp "$bundles/MarathonCamera.hbc" "$CONTAINER:/build/apps-in/camera-rn/MarathonCamera.hbc"
docker exec "$CONTAINER" bash -c "$ENVSH
  set -eu; cd /build/rnq; in=/build/runner-inputs; rm -rf \$in /build/runner-out; mkdir -p \$in
  cp /build/app-qnx/bin/rnqnx_playground_qnx \$in/
  cp \"\$(find /build/hermes-qnx -name libhermesvm.so -type f | head -1)\" \$in/
  cp -R /build/apps-in \$in/apps
  if [ $QT_MODE = system ]; then
    cp -L /build/qt-system/target/lib/libQt6WebSockets.so.6 \$in/
    # No Qt in the archive: an empty runtime tree with a manifest that says so.
    mkdir -p \$in/qt/lib \$in/qt/plugins \$in/qt/qml \$in/qt/licenses
    printf '{\"qt\":\"%s\",\"source\":\"board image\",\"libraries\":[]}\\n' $QT_VERSION > \$in/qt/manifest.json
  else
    cp \$QT_PUBLIC_BUILD/qtwebsockets-qnx/lib/libQt6WebSockets.so.6 \$in/ 2>/dev/null \
      || cp \"\$(readlink -f \$QT_PUBLIC_BUILD/qtwebsockets-qnx/lib/libQt6WebSockets.so.6.12.0)\" \$in/libQt6WebSockets.so.6
    cp -RL \$QT_PUBLIC_ROOT/runtime \$in/qt
  fi
  source \$QNX_SDP/qnxsdp-env.sh >/dev/null
  for f in \$in/rnqnx_playground_qnx \$in/libhermesvm.so \$in/libQt6WebSockets.so.6 \$(find \$in/qt -name '*.so*' -type f); do
    ntoaarch64-readelf -d \"\$f\" | sed -n 's/.*Shared library: \\[\\(.*\\)\\]/\\1/p'
  done | sort -u | while read -r so; do
    [ -e \$in/\$so ] || [ -e \$in/qt/lib/\$so ] || echo \$so; done > \$in/target-libs.txt
  # pack-qnx-runner.sh with three changes, each checked: it copies apps/ next
  # to the host, tolerates an empty qt/lib (system mode) and records the Qt
  # version this build linked.
  pack=/build/pack-r1-runner.sh
  sed -e '/^set -euo pipefail\$/a shopt -s nullglob' \
      -e '/^mkdir -p \"\$stage\/lib\" \"\$stage\/licenses\" \"\$stage\/qt\"\$/a cp -R \"\$inputs\/apps\" \"\$stage\/apps\"' \
      -e 's/--qt 6\.12\.0/--qt $QT_VERSION/' scripts/pack-qnx-runner.sh > \$pack
  grep -qx 'shopt -s nullglob' \$pack && grep -q 'stage/apps' \$pack && grep -q -- '--qt $QT_VERSION' \$pack
  bash \$pack \$in /build/runner-out
  tar -tzf /build/runner-out/*.tar.gz | grep -E 'apps/(photos-rn/MarathonPhotos|camera-rn/MarathonCamera)\.hbc\$'
  ls -l /build/runner-out"
docker cp "$CONTAINER:/build/runner-out/." "$OUT/"

echo "== bytecode: the bundles must be the host's hermesBytecodeVersion"
python3 -I - "$OUT/rnqnx-runtime.json" "$bundles/MarathonPhotos.hbc" "$bundles/MarathonCamera.hbc" <<'EOF'
import json, struct, sys
host = json.load(open(sys.argv[1]))["hermesBytecodeVersion"]
bad = 0
for path in sys.argv[2:]:
    magic, version = struct.unpack("<QI", open(path, "rb").read(12))
    ok = magic == 0x1F1903C103BC1FC6 and version == host
    print(("PASS" if ok else "FAIL"), path, "bytecode", version, "host", host)
    bad += not ok
sys.exit(1 if bad else 0)
EOF
(cd "$OUT" && shasum -a 256 ./*.tar.gz rnqnx-runtime.json rnqnx-runner-manifest.json > SHA256SUMS && cat SHA256SUMS)

if [ "$publish" = publish ]; then
  tag="marathon-r1-host-$(printf %.12s "$RNQNX_COMMIT")"
  gh release create "$tag" -R mikevocalz/react-native-qnx --draft --prerelease \
    --target "$RNQNX_COMMIT" --title "R1 React Native host ($tag)" \
    --notes "QNX 8.0.5 aarch64le React Native host for the R1 marathon-screen shell, built at $RNQNX_COMMIT, Qt $QT_VERSION ($QT_MODE). DT_RUNPATH $RUNPATH: the archive runs read-only wherever it is unpacked or mounted. Photos and Camera bundles are inside, under apps/. Not run on a device." \
    "$OUT"/*.tar.gz "$OUT/rnqnx-runtime.json" "$OUT/rnqnx-runner-manifest.json" "$OUT/SHA256SUMS"
fi
echo "done: $OUT"
