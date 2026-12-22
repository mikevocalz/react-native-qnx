import assert from 'node:assert/strict';
import { mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import os from 'node:os';
import path from 'node:path';

// GHSA-rwwr-mcmf-whxp: plist below 5.0.1 has no depth limit in its binary
// parser. Expo reaches plist through @expo/config-plugins -> xcode ->
// simple-plist, which still asks for plist ^3, so pnpm-workspace.yaml
// overrides simple-plist's plist. plist 5 is ESM; simple-plist loads it with
// require(), which works through Node's require(esm). This test resolves the
// chain the way Expo does and checks both the version and the round trip.
const require = createRequire(import.meta.url);
const fromExpo = createRequire(require.resolve('expo/package.json'));
const fromPlugins = createRequire(fromExpo.resolve('@expo/config-plugins/package.json'));
const fromXcode = createRequire(fromPlugins.resolve('xcode/package.json'));
const fromSimplePlist = createRequire(fromXcode.resolve('simple-plist/package.json'));

// plist's exports map hides package.json, so walk up from its entry point.
let plistRoot = path.dirname(fromSimplePlist.resolve('plist'));
while (path.basename(plistRoot) !== 'plist' && path.dirname(plistRoot) !== plistRoot)
  plistRoot = path.dirname(plistRoot);
const plistVersion = JSON.parse(readFileSync(path.join(plistRoot, 'package.json'), 'utf8')).version;
const [major, minor, patch] = plistVersion.split('.').map(Number);
assert.ok(
  major > 5 || (major === 5 && (minor > 0 || patch >= 1)),
  `simple-plist resolves plist ${plistVersion}; GHSA-rwwr-mcmf-whxp needs 5.0.1 or later`
);

const simplePlist = fromXcode('simple-plist');
const value = {
  CFBundleName: 'QNX Demo',
  UIRequiredDeviceCapabilities: ['arm64'],
  Nested: { ratio: 1.5, flag: true, count: 3, when: new Date('2026-12-22T00:00:00Z') },
};
const xml = simplePlist.stringify(value);
assert.match(xml, /<key>CFBundleName<\/key>\s*<string>QNX Demo<\/string>/);
assert.deepEqual(simplePlist.parse(xml), value);

const directory = mkdtempSync(path.join(os.tmpdir(), 'rnqnx-plist-'));
try {
  const file = path.join(directory, 'Info.plist');
  simplePlist.writeFileSync(file, value);
  assert.deepEqual(simplePlist.readFileSync(file), value);
  writeFileSync(file, xml);
  assert.deepEqual(simplePlist.readFileSync(file), value);
} finally {
  rmSync(directory, { recursive: true, force: true });
}

console.log(`plist: simple-plist resolves plist ${plistVersion}; XML round trip intact`);
