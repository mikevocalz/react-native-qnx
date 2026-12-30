import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';

import { solidPng } from './helpers/png.mjs';

const enabled = process.platform === 'linux' && spawnSync('dpkg-deb', ['--version']).status === 0;
test(
  'Marathon deb packs a checked bundle and launcher without installing it',
  { skip: !enabled },
  () => {
    const root = mkdtempSync(path.join(tmpdir(), 'marathon-test-'));
    try {
      const build = root + '/build/marathon';
      mkdirSync(build + '/icons', { recursive: true });
      const bundle = build + '/app.bundle.js';
      const png = build + '/icons/icon-128.png';
      /** @param {string} file */
      const digest = (file) => createHash('sha256').update(readFileSync(file)).digest('hex');
      writeFileSync(bundle, 'console.log(42)');
      writeFileSync(png, solidPng(128));
      const app = {
        platform: 'marathon',
        schemaVersion: 1,
        appId: 'org.example.Notes',
        shortName: 'Notes',
        displayName: "Mike's Notes",
        componentName: 'Notes',
        bundle,
        bundleSha256: digest(bundle),
        icon: { sizes: [{ size: 128, sha256: digest(png) }] },
      };
      writeFileSync(build + '/native-app.json', JSON.stringify(app));
      const out = root + '/notes.deb';
      // echo is a real host ELF that prints the launch arguments without starting Qt.
      const run = () =>
        execFileSync(
          process.execPath,
          ['scripts/package-marathon-deb.mjs', root, '/usr/bin/echo', '1.2.3', out],
          { stdio: 'pipe' }
        );
      run();
      assert.throws(run, /EEXIST/);
      execFileSync('dpkg-deb', ['-x', out, root + '/extract']);
      const dir = '/usr/lib/rnqnx/' + app.appId;
      const staged = root + '/extract' + dir;
      assert.equal(digest(staged + '/app.bundle.js'), app.bundleSha256);
      assert.equal(digest(staged + '/icons/icon-128.png'), digest(png));
      const desktop = readFileSync(
        root + '/extract/usr/share/applications/' + app.appId + '.desktop',
        'utf8'
      );
      assert.ok(desktop.includes('Exec=sh ' + dir + '/launch\n'));
      const launch = readFileSync(staged + '/launch', 'utf8').replace(
        dir + '/host',
        staged + '/host'
      );
      const args = execFileSync('sh', ['-c', launch], { encoding: 'utf8' });
      assert.ok(args.includes("--app-name Mike's Notes --component-name Notes"));
      rmSync(out);
      writeFileSync(bundle, 'changed');
      assert.throws(run, /Stale bundle/);
    } finally {
      rmSync(root, { recursive: true, force: true });
    }
  }
);
