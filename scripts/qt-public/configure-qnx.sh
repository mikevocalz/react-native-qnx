#!/usr/bin/env bash
# QNX aarch64le target from the public 6.12.0 source. Options and target list
# match the evaluation's configure-qt-qnx.sh; differences: public source path,
# host tools built from the same public source, -no-pch, separate prefixes,
# and -O2 (ADR-0017). The evaluation and the 2026-11-12 public build passed
# -optimize-size; Qt 6.12.0 defines no size flag for qcc, so that option
# stripped -O2 and compiled Qt with no -O level. The check after configure
# stops the build if the Release flags lose -O2 again.
# RPATH (README, "RPATH"): the last line of options makes the linker write the
# install-prefix path (/data/qt612-public/lib) into the build outputs as
# DT_RUNPATH, so no build-host directory reaches a shipped file and no
# post-link rewrite is needed. QNX's ld defaults to DT_RPATH and takes
# --enable-new-dtags; Qt's feature for it needs QT_FEATURE_elf, which is OFF on
# QNX, so the flag is in the toolchain file instead.
set -euo pipefail
source "$(dirname "$0")/layout.sh"
# Keep the experimental graphics build out of the release cache and stage.
vulkan=${RNQNX_QT_VULKAN:-OFF}
case "$vulkan" in
  OFF) variant=qnx ;;
  ON) variant=qnx-vulkan ;;
  *) echo 'RNQNX_QT_VULKAN must be ON or OFF' >&2; exit 2 ;;
esac
source "$QNX_SDP/qnxsdp-env.sh" >/dev/null
export LANG=C.UTF-8
host=$QT_PUBLIC_BUILD/host-build/qtbase
export LD_LIBRARY_PATH=$host/lib
src=$QT_PUBLIC_SRC
build=$QT_PUBLIC_BUILD/$variant-build
mkdir -p "$build"; cd "$build"
"$src/configure" -developer-build -release -no-pch -nomake tests -nomake examples \
  -prefix /data/qt612-public -extprefix "$QT_PUBLIC_BUILD/$variant-stage" \
  -opengl es2 -openssl-runtime -qt-host-path "$host" -submodules qtbase,qtshadertools,qtdeclarative -- \
  -DCMAKE_TOOLCHAIN_FILE="$QT_PUBLIC_SCRIPTS/qt612-public-qnx-aarch64le.cmake" \
  -DCMAKE_SYSTEM_VERSION=800 -DFEATURE_no_prefix=OFF \
  -DFEATURE_widgets=OFF -DFEATURE_printsupport=OFF -DFEATURE_sql=OFF \
  -DFEATURE_dbus=OFF -DFEATURE_icu=OFF -DFEATURE_fontconfig=OFF \
  -DFEATURE_system_freetype=OFF -DFEATURE_system_harfbuzz=OFF \
  -DFEATURE_system_zlib=OFF -DFEATURE_system_png=OFF -DFEATURE_system_jpeg=OFF \
  -DFEATURE_system_pcre2=OFF -DFEATURE_vulkan="$vulkan" -DFEATURE_qml_debug=OFF \
  -DFEATURE_qqnx_imf=OFF -DFEATURE_optimize_size=OFF -DFEATURE_optimize_full=OFF \
  -DCMAKE_BUILD_WITH_INSTALL_RPATH=ON
if ! grep -Fxq "QT_FEATURE_vulkan:INTERNAL=$vulkan" CMakeCache.txt; then
  echo "Qt did not configure the requested Vulkan setting ($vulkan)" >&2
  exit 1
fi
for lang in C CXX; do
  flags=$(sed -n "s/^CMAKE_${lang}_FLAGS_RELEASE:STRING=//p" CMakeCache.txt)
  case " $flags " in
    *" -O2 "*) echo "CMAKE_${lang}_FLAGS_RELEASE=$flags" ;;
    *) echo "CMAKE_${lang}_FLAGS_RELEASE is '$flags'; ADR-0017 requires -O2" >&2; exit 1 ;;
  esac
done
cmake --build . --parallel "${JOBS:-3}" --target \
  Core Network Gui Qml Quick QuickShapes QQnxIntegrationPlugin \
  qmlplugin modelsplugin workerscriptplugin qtquick2plugin qmlshapesplugin \
  QTlsBackendOpenSSLPlugin QJpegPlugin QGifPlugin
if [[ "$vulkan" == ON ]]; then
  # Qt Quick 3D compiles materials at runtime through this module.
  cmake --build . --parallel "${JOBS:-3}" --target ShaderTools
fi
