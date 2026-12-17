#!/usr/bin/env bash
# Stage platform overrides in a single React tree.
set -euo pipefail
out=""
if [ -n "${1:-}" ]; then
  mkdir -p "$1"
  out="$(cd "$1" && pwd)"
fi
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d "${TMPDIR:-/tmp}/rnqnx-gpu.XXXXXXXX")"
trap 'rm -rf "$work"' EXIT
cp "$here"/{index.js,live.js,register.js,babel.config.js,bundle.cjs} "$here"/../{GpuProbe.native.js,SnapshotProbe.native.js,interop.mjs,run.native.js} "$work/"
cd "$work"
cp "$here"/{package.json,package-lock.json} .
npm ci --ignore-scripts --legacy-peer-deps --no-fund --no-audit
root="$(cd "$here/../../../.." && pwd)"
mkdir -p node_modules/@rn-qnx
for pkg in metro-config-qnx react-native-qnx; do
  mkdir -p "node_modules/@rn-qnx/$pkg"
  tar -C "$root/packages/$pkg" --exclude=node_modules -cf - . |
    tar -C "node_modules/@rn-qnx/$pkg" -xf -
done
node bundle.cjs
case "$(uname -s)-$(uname -m)" in
  Linux-x86_64) compiler=linux64-bin ;;
  Darwin-*) compiler=osx-bin ;;
  *) echo "No Hermes compiler configured for this host" >&2; exit 1 ;;
esac
for bundle in index.js.bundle.js live.js.bundle.js; do
  "node_modules/hermes-compiler/hermesc/$compiler/hermesc" -emit-binary -out "$bundle.hbc" "$bundle"
  test -s "$bundle.hbc"
  wc -c "$bundle.hbc"
done
if [ -n "$out" ]; then
  cp index.js.bundle.js.hbc "$out/snapshot.hbc"
  cp live.js.bundle.js.hbc "$out/live.hbc"
fi
