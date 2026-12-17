#!/usr/bin/env bash
# Runs in qnx805-build after single-pass-build.sh. Audits and stages the
# runtime, runs every check, packs the runtime and the source bundle, and
# copies each result and log into $OUT. It deletes no input.
set -euo pipefail
export QT_PUBLIC_ROOT=${QT_PUBLIC_ROOT:-/build-v1dist/r} QT_PUBLIC_BUILD=${QT_PUBLIC_BUILD:-/build-v1dist/b}
export QNX_SDP=${QNX_SDP:-/work/qnx800} QNX_SOFTWARE_GRAB=0 STAGE_LOG_DIR=$QT_PUBLIC_ROOT/logs
repo=${REPO:-/build-v1dist/repo}; here=$repo/scripts/qt-public; tools=$(cd "$(dirname "$0")" && pwd)
art=${ART:-/build-v1dist/out}; OUT=$art/evidence; rt=$QT_PUBLIC_ROOT/runtime
mkdir -p "$OUT"/{build,runtime,source,checks}
source "$here/layout.sh"
source "$QNX_SDP/qnxsdp-env.sh" >/dev/null 2>&1
cd "$here"
./audit-and-stage.sh > "$OUT/runtime/audit-and-stage.out" 2>&1
# Checksums of every regular file except the list itself.
(cd "$rt" && find . -type f ! -name SHA256SUMS | sed 's|^\./||' | LC_ALL=C sort |
  xargs -d '\n' sha256sum > SHA256SUMS)
python3 -I normalize-rpath.py "$rt" --runpath /data/qt612-public/lib --check \
  > "$OUT/runtime/normalize-check.txt" 2>&1
python3 -I verify-closure.py "$rt" --runpath-prefix /data/qt612-public/ \
  --json "$OUT/runtime/closure.json" > "$OUT/runtime/verify.txt" 2>&1 || true
{
  find "$rt" -type f | LC_ALL=C sort | while read -r f; do
    if [ "$(head -c4 "$f" | od -An -tx1 | tr -d ' ')" = 7f454c46 ]; then
      echo "== ${f#"$rt"/}"
      ntoaarch64-readelf -h "$f" | grep -E 'Class|Machine'
      ntoaarch64-readelf -d "$f" | grep -E 'NEEDED|SONAME|RPATH|RUNPATH' || true
    fi
  done
} > "$OUT/runtime/readelf-dynamic.txt"
d=$OUT/runtime/readelf-dynamic.txt
printf 'ELF files: %s\nAArch64: %s\nDT_RPATH: %s\nDT_RUNPATH: %s\nDT_RUNPATH exactly /data/qt612-public/lib: %s\n' \
  "$(grep -c '^== ' "$d")" "$(grep -c 'AArch64' "$d")" "$(grep -c '(RPATH)' "$d" || true)" \
  "$(grep -c '(RUNPATH)' "$d" || true)" \
  "$(grep -c 'Library runpath: \[/data/qt612-public/lib\]$' "$d" || true)" > "$OUT/runtime/readelf-counts.txt"
cp "$rt/manifest.json" "$rt/needed.json" "$rt/SHA256SUMS" "$OUT/runtime/"
cp "$QT_PUBLIC_ROOT"/audit-*.json "$OUT/runtime/"
rm -rf "$OUT/runtime/licenses"; cp -a "$rt/licenses" "$OUT/runtime/licenses"
tarball=$art/rnqnx-qt612-public-runtime-qnx-aarch64le.tar.gz
tar --sort=name --owner=0 --group=0 --numeric-owner --mtime=@0 --format=gnu -C "$rt" -cf - . |
  gzip -n -9 > "$tarball"
(cd "$art" && sha256sum "$(basename "$tarball")" && stat -c '%s bytes' "$(basename "$tarball")") \
  > "$OUT/runtime/tarball.txt"
rm -rf "$art/source"; mkdir -p "$art/source"
WITH_ARCHIVE=1 ./make-source-bundle.sh "$art/source" > "$OUT/source/make-source-bundle.out" 2>&1
cp "$art/source/rnqnx-qt612-source-bundle/SOURCE-MANIFEST.json" "$OUT/source/"
{ cat "$art/source/rnqnx-qt612-source-bundle.tar.gz.sha256"
  stat -c '%s bytes' "$art/source/rnqnx-qt612-source-bundle.tar.gz"; } > "$OUT/source/bundle.txt"
cp "$QT_PUBLIC_SRC/qtbase/.qnx-patches-applied" "$OUT/source/qnx-patches-applied.txt"
cp "$QT_PUBLIC_SRC/qtbase/.cve-patches-applied" "$OUT/source/cve-patches-applied.txt"
rm -f "$art/package-manifest.json"
python3 -I generate-package-manifest.py --runtime "$rt" \
  --source-manifest "$art/source/rnqnx-qt612-source-bundle/SOURCE-MANIFEST.json" \
  --patch-stamp "$QT_PUBLIC_SRC/qtbase/.qnx-patches-applied" --stages "$STAGE_LOG_DIR/stages.tsv" \
  --build-plugin "$QT_PUBLIC_BUILD/qnx-build/qtbase/plugins/platforms/libqqnx.so" \
  --output "$art/package-manifest.json" > "$OUT/runtime/package-manifest.out" 2>&1 || true
[ -f "$art/package-manifest.json" ] && cp "$art/package-manifest.json" "$OUT/runtime/package-manifest.json"
python3 -I "$tools/check-separation.py" "$rt" --public "$QT_PUBLIC_ROOT/src" "$QT_PUBLIC_ROOT/src-svg" \
  "$QT_PUBLIC_BUILD" --sdp "$QNX_SDP" /root/.qnx --eval-manifest /work/qt612-runtime/manifest.json \
  > "$OUT/checks/separation.txt" 2>&1 || true
sed -i "s|/root/.qnx|<QNX licence directory>|g" "$OUT/checks/separation.txt"
python3 -I "$tools/system-providers.py" "$OUT/runtime/closure.json" "$QNX_SDP/target/qnx" \
  > "$OUT/checks/system-providers.txt" 2>&1 || true
cp "$STAGE_LOG_DIR"/stages.tsv "$STAGE_LOG_DIR"/stage-attempts.tsv "$STAGE_LOG_DIR"/disk-samples.tsv "$OUT/build/"
for f in "$STAGE_LOG_DIR"/attempt-*/*.log; do cp "$f" "$OUT/build/$(basename "$f")"; done
cp "$STAGE_LOG_DIR"/audit-*.log "$STAGE_LOG_DIR"/stage-runtime.log "$OUT/build/"
{
  echo "container: qnx805-build, x86_64 under Rosetta on the aarch64 colima VM"
  uname -m; . /etc/os-release; echo "$PRETTY_NAME"; echo "cpus: $(nproc)"
  cmake --version | head -1; echo "ninja $(ninja --version)"; python3 --version; gcc --version | head -1
  qcc -V 2>&1 | head -2
  echo "SDP: host ~/qnx-pi400-8.0.5 mounted read-only at /work; QNX_SDP=$QNX_SDP"
  echo "recipe commit: $(git -C "$repo" rev-parse HEAD)"
  echo "QNX_SOFTWARE_GRAB=$QNX_SOFTWARE_GRAB JOBS=4 REQUIRE_CLEAN=1"
} > "$OUT/build/container-facts.txt" 2>&1
echo collected
