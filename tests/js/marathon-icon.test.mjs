import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdirSync, mkdtempSync, realpathSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';

import { solidPng } from './helpers/png.mjs';

/** Prepares a Marathon project whose icon-128.png has the given real pixel size. */
function prepare(/** @type {Buffer} */ png) {
  const root = realpathSync(mkdtempSync(path.join(tmpdir(), 'marathon-icon-')));
  const build = root + '/build/marathon';
  mkdirSync(build + '/icons', { recursive: true });
  const sha = (/** @type {Buffer} */ bytes) => createHash('sha256').update(bytes).digest('hex');
  const bundle = Buffer.from('console.log(42)');
  writeFileSync(build + '/app.bundle.js', bundle);
  writeFileSync(build + '/icons/icon-128.png', png);
  writeFileSync(
    build + '/native-app.json',
    JSON.stringify({
      platform: 'marathon',
      schemaVersion: 1,
      appId: 'org.example.Notes',
      shortName: 'Notes',
      displayName: 'Notes',
      componentName: 'Notes',
      bundle: build + '/app.bundle.js',
      bundleSha256: sha(bundle),
      icon: { sizes: [{ size: 128, sha256: sha(png) }] },
    })
  );
  return root;
}

for (const format of ['deb', 'rpm', 'flatpak']) {
  test('Marathon ' + format + ' rejects an icon above the 512px hicolor limit', () => {
    const root = prepare(solidPng(1024));
    try {
      const run = spawnSync(
        process.execPath,
        [
          'scripts/package-marathon-deb.mjs',
          root,
          '/usr/bin/echo',
          '1.2.3',
          root + '/out.' + format,
        ],
        {
          encoding: 'utf8',
          env: { ...process.env, RNQNX_FLATPAK_RUNTIME: 'org.kde.Platform/6.10' },
        }
      );
      assert.notEqual(run.status, 0);
      assert.match(run.stderr, /icon-128\.png is 1024x1024; the largest supported size is 512x512/);
    } finally {
      rmSync(root, { recursive: true, force: true });
    }
  });
}

test('Marathon packager rejects a PNG that is not square', () => {
  const png = solidPng(128);
  png.writeUInt32BE(64, 20);
  const root = prepare(png);
  try {
    const run = spawnSync(
      process.execPath,
      ['scripts/package-marathon-deb.mjs', root, '/usr/bin/echo', '1.2.3', root + '/out.deb'],
      { encoding: 'utf8' }
    );
    assert.notEqual(run.status, 0);
    assert.match(run.stderr, /icon-128\.png is 128x64; icons must be square/);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

const flatpak = spawnSync('flatpak', ['--version']).status === 0;
test(
  'Marathon flatpak installs a 256px icon under hicolor/256x256',
  { skip: !flatpak && !process.env.RNQNX_REQUIRE_PACKAGERS },
  () => {
    const root = prepare(solidPng(256));
    try {
      const out = root + '/out.flatpak';
      const run = spawnSync(
        process.execPath,
        ['scripts/package-marathon-deb.mjs', root, '/usr/bin/echo', '1.2.3', out],
        {
          encoding: 'utf8',
          env: { ...process.env, RNQNX_FLATPAK_RUNTIME: 'org.kde.Platform/6.10' },
        }
      );
      assert.equal(run.status, 0, run.stderr);
      const repo = root + '/repo';
      spawnSync('ostree', ['--repo=' + repo, 'init', '--mode=archive-z2']);
      spawnSync('flatpak', ['build-import-bundle', repo, out]);
      const ls = spawnSync(
        'ostree',
        ['--repo=' + repo, 'ls', '-R', 'app/org.example.Notes/x86_64/stable'],
        {
          encoding: 'utf8',
        }
      );
      assert.match(ls.stdout, /hicolor\/256x256\/apps\/org\.example\.Notes\.png/);
    } finally {
      rmSync(root, { recursive: true, force: true });
    }
  }
);
