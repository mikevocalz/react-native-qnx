#!/usr/bin/env bash
# Stage the pinned target libraries only. Never install into the Qt core tree.
set -euo pipefail
source "$(dirname "$0")/layout.sh"
out=${1:-$MEDIA_ROOT/runtime}
umask 077
if [[ -e "$out" || -L "$out" ]]; then
  echo "Choose a new media runtime directory: $out already exists" >&2
  exit 1
fi
stage=$(mktemp -d "$out.tmp.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
qt="$MEDIA_ROOT/qtmm-build"
ff="$MEDIA_ROOT/ff-stage$MEDIA_PREFIX/lib"
mkdir -p "$stage"/{lib,plugins/multimedia,qml/QtMultimedia}

copy_file() {
  if [[ ! -f "$1" || ! -s "$1" ]]; then
    echo "Missing or empty media file: $1" >&2
    exit 1
  fi
  cp -L "$1" "$stage/$2"
}
library() {
  local dir=$1 version=$3
  local so="lib$2.so" major=${3%%.*}
  copy_file "$dir/$so.$version" "lib/$so.$version"
  ln -s "$so.$version" "$stage/lib/$so.$major"
  ln -s "$so.$major" "$stage/lib/$so"
}
library "$QT_PUBLIC_BUILD/qnx-build/qtbase/lib" Qt6Concurrent "$QTMM_VERSION"
library "$qt/lib" Qt6Multimedia "$QTMM_VERSION"
library "$qt/lib" Qt6MultimediaQuick "$QTMM_VERSION"
library "$ff" avcodec 62.11.100
library "$ff" avformat 62.3.100
library "$ff" avutil 60.8.100
library "$ff" swresample 6.1.100
library "$ff" swscale 9.1.100
for file in plugins/multimedia/libffmpegmediaplugin.so \
    qml/QtMultimedia/{Video.qml,qmldir,plugins.qmltypes,libquickmultimediaplugin.so}; do
  copy_file "$qt/$file" "$file"
done
(
  cd "$stage"
  # Use CMake's ELF editor on private copies. Build-tree RUNPATHs on the
  # target could select unrelated libraries outside the guarded search path.
  cat > remove-paths.cmake <<'CMAKE'
file(GLOB binaries "lib/*.so.*.*" "plugins/multimedia/*.so" "qml/QtMultimedia/*.so")
foreach(binary IN LISTS binaries)
  file(RPATH_REMOVE FILE "${binary}")
endforeach()
CMAKE
  cmake -P remove-paths.cmake
  rm remove-paths.cmake
  # qcc can link shared objects with missing references. Verify the plugin
  # and its FFmpeg dependencies together before hashing or deploying them.
  for binary in lib/*.so.*.* plugins/multimedia/*.so qml/QtMultimedia/*.so; do
    ntoaarch64-nm -D "$binary" >> symbols.txt
  done
  awk '
    {
      name = $NF
      sub(/@.*/, "", name)
      if (name !~ /^(ff_|sws_|swr_|av[a-z0-9]*_)/) next
      if ($1 == "U") needed[name] = 1
      else if (NF >= 3) provided[name] = 1
    }
    END {
      for (name in needed) if (!(name in provided)) {
        print "Unresolved media symbol: " name > "/dev/stderr"
        failed = 1
      }
      exit failed
    }
  ' symbols.txt
  rm symbols.txt
  find ./lib ./plugins ./qml -type f | LC_ALL=C sort | xargs sha256sum > SHA256SUMS
  sha256sum -c SHA256SUMS
)
mv -T -n -- "$stage" "$out"
[[ ! -d "$stage" ]] || exit 1
trap - EXIT
