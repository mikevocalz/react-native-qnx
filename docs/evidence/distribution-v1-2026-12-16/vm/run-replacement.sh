#!/bin/sh
# QNX VM (QEMU virt, TCG). Unpacks the runtime at its install path, checks every
# file against the runtime's SHA256SUMS, then runs the unmodified probe twice:
# once as shipped, once with a user-rebuilt libQt6Core first on LD_LIBRARY_PATH.
# This VM image has no libzstd.so.1 or libeventfd.so.1, which libQt6Core
# needs. $d/sys holds the SDP copies (system libraries the board image
# provides, never part of the runtime) and stays last on LD_LIBRARY_PATH.
set -e
d=/data/v1dist
sys=$d/sys
rm -rf /data/qt612-public && mkdir -p /data/qt612-public
cd /data/qt612-public && gzip -dc $d/rnqnx-qt612-public-runtime-qnx-aarch64le.tar.gz | tar -xf -
ok=0; bad=0
while read -r sum name; do
  got=$(openssl dgst -sha256 -r "$name" | cut -d' ' -f1)
  if [ "$got" = "$sum" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "BAD $name"; fi
done < SHA256SUMS
echo "runtime files: $ok ok, $bad bad"
mkdir -p $d/repl && cp $d/libQt6Core.so.6.user-rebuild $d/repl/libQt6Core.so.6
echo "user library sha256: $(openssl dgst -sha256 -r $d/repl/libQt6Core.so.6 | cut -d' ' -f1)"
cd $d
echo "--- shipped (LD_LIBRARY_PATH=$sys)"
LD_LIBRARY_PATH=$sys ./replacement-probe; echo "exit=$?"
echo "--- replacement (LD_LIBRARY_PATH=$d/repl:$sys)"
LD_LIBRARY_PATH=$d/repl:$sys ./replacement-probe; echo "exit=$?"
export LD_LIBRARY_PATH=$sys
echo '--- replacement copied over the runtime file'
cp /data/qt612-public/lib/libQt6Core.so.6.12.0 $d/shipped-core
# QNX refuses to overwrite a library file in use; replace it instead.
rm /data/qt612-public/lib/libQt6Core.so.6.12.0
cp $d/repl/libQt6Core.so.6 /data/qt612-public/lib/libQt6Core.so.6.12.0
./replacement-probe; echo "exit=$?"
rm /data/qt612-public/lib/libQt6Core.so.6.12.0
cp $d/shipped-core /data/qt612-public/lib/libQt6Core.so.6.12.0
echo "--- restored ($(openssl dgst -sha256 -r /data/qt612-public/lib/libQt6Core.so.6.12.0 | cut -d' ' -f1))"
./replacement-probe; echo "exit=$?"
