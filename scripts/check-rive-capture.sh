#!/usr/bin/env bash
# The Rive item can emit ready even if one of its parent views failed to mount.
set -euo pipefail
if [[ $# != 2 ]]; then echo "Usage: $0 LOG PNG" >&2; exit 2; fi
if grep -E 'RNQNX_(MOUNT_FAILURE|PLAYGROUND_RENDER_FAILED|RIVE_ERROR)' "$1" >&2; then
  echo 'Rive capture failed during mount, rendering or shutdown.' >&2
  exit 1
fi
grep -Eq '^RNQNX_RIVE_READY State Machine 1[[:space:]]*$' "$1"
grep -Fq 'RNQNX_PLAYGROUND_SCREENSHOT ' "$1"
test -s "$2"
# Check the screenshot header and end marker without an extra image package.
node --input-type=module - "$1" "$2" <<'JS'
import { readFileSync } from 'node:fs';
import assert from 'node:assert/strict';
const [, , log, path] = process.argv;
const png = readFileSync(path);
assert.equal(png.subarray(0, 8).toString('hex'), '89504e470d0a1a0a');
assert.equal(png.subarray(12, 16).toString(), 'IHDR');
assert.equal(png.subarray(-12).toString('hex'), '0000000049454e44ae426082');
const width = png.readUInt32BE(16);
const height = png.readUInt32BE(20);
assert.ok(width > 0 && height > 0);
assert.ok(readFileSync(log, 'utf8').split(/\r?\n/).some(
  line => line.startsWith('RNQNX_PLAYGROUND_SCREENSHOT ') && line.endsWith(' ' + width + 'x' + height)
), 'Screenshot dimensions do not match the runner log');
JS
