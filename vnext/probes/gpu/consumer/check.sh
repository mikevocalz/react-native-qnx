#!/usr/bin/env bash
# Isolated resolver test only. Production consumers use the QNX Metro overrides.
set -eu
here="$(cd "$(dirname "$0")" && pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
cp "$here"/{index.js,babel.config.js,bundle.cjs} "$here"/../{GpuProbe.native.js,SnapshotProbe.native.js,interop.mjs,run.native.js} "$work/"
cd "$work"
printf '%s\n' '{"private":true}' >package.json
npm install --prefix "$work" --ignore-scripts --legacy-peer-deps --no-fund --no-audit --save-exact \
  react-native@0.88.1 react@19.3.0 react-native-skia@3.14.0 react-native-webgpu@0.28.0 \
  fast-text-encoding@1.0.6 typegpu@0.12.12 three@0.187.0 @babel/core@7.29.0 \
  @react-native/metro-config@0.88.1 @react-native/babel-preset@0.88.1 \
  @babel/plugin-transform-class-static-block@7.28.3 @babel/plugin-transform-export-namespace-from@7.27.1
node bundle.cjs
if [ "$(uname -s)-$(uname -m)" = Linux-x86_64 ]; then
  for bundle in index.js.bundle.js GpuProbe.native.js.bundle.js; do
    node_modules/hermes-compiler/hermesc/linux64-bin/hermesc -emit-binary -out "$bundle.hbc" "$bundle"
    test -s "$bundle.hbc"
  done
fi
