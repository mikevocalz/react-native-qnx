import assert from 'node:assert/strict';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { test } from 'node:test';
import { run, treeHash } from '../../scripts/fetch-nitro-package-sources.mjs';

const sha = 'ba3a666f4030d95ef705ff445b3c570ee4bb2285';

/**
 * @param {Record<string, unknown>} pin
 * @param {RegExp} message
 */
async function rejection(pin, message) {
  const dir = mkdtempSync(join(process.env.TMPDIR ?? tmpdir(), 'fetch-pins-'));
  try {
    const manifest = join(dir, 'upstream.json');
    writeFileSync(manifest, JSON.stringify({ packages: { pkg: pin } }));
    await assert.rejects(run(['--manifest', manifest, '--out', join(dir, 'out')]), message);
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
}

const base = { repository: 'owner/repo', commit: sha, path: 'storage', treeSha256: '0' };

test('kept paths and markers may not leave the pinned directory', async () => {
  await rejection({ ...base, keep: ['core', '../secrets'] }, /bad kept path/);
  await rejection({ ...base, keep: ['/etc'] }, /bad kept path/);
  await rejection({ ...base, keep: ['core'], marker: '../core/MMKV.h' }, /bad kept path/);
});

test('a pin needs a full commit sha', async () => {
  await rejection({ ...base, commit: 'main' }, /full sha/);
});

test('the tree hash covers paths and contents, independent of creation order', () => {
  const dir = mkdtempSync(join(process.env.TMPDIR ?? tmpdir(), 'tree-hash-'));
  try {
    const a = join(dir, 'a');
    const b = join(dir, 'b');
    mkdirSync(join(a, 'core'), { recursive: true });
    mkdirSync(join(b, 'core'), { recursive: true });
    writeFileSync(join(a, 'core', 'MMKV.h'), 'x');
    writeFileSync(join(a, 'LICENSE.TXT'), 'l');
    writeFileSync(join(b, 'LICENSE.TXT'), 'l');
    writeFileSync(join(b, 'core', 'MMKV.h'), 'x');
    assert.equal(treeHash(a), treeHash(b));
    writeFileSync(join(b, 'core', 'MMKV.h'), 'y');
    assert.notEqual(treeHash(a), treeHash(b));
  } finally {
    rmSync(dir, { recursive: true, force: true });
  }
});

test('the MMKV pins name full commits and keep the core and the port C++', () => {
  const manifest = JSON.parse(
    readFileSync(new URL('../../native/mmkv-qnx/upstream.json', import.meta.url), 'utf8')
  );
  const port = manifest.packages['react-native-mmkv'];
  const core = manifest.packages['mmkv-core'];
  for (const pin of [port, core]) {
    assert.match(pin.commit, /^[0-9a-f]{40}$/);
    assert.match(pin.treeSha256, /^[0-9a-f]{64}$/);
  }
  assert.ok(port.keep.includes('cpp') && port.keep.includes('qnx'));
  assert.deepEqual(core.keep, ['core', 'LICENSE.TXT']);
  assert.equal(core.upstream.commit, '23d652c17e8c2023bb50f1c92e862a2304eaa2a2');
});
