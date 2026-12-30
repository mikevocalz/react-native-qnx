import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';

import { crc32, deflateSync } from 'node:zlib';

// Flatpak validates the actual image dimensions during export.
function testIcon() {
  /** @param {string} type @param {Buffer} payload */
  function chunk(type, payload) {
    const bytes = Buffer.concat([Buffer.from(type), payload]);
    const length = Buffer.alloc(4);
    const checksum = Buffer.alloc(4);
    length.writeUInt32BE(payload.length);
    checksum.writeUInt32BE(crc32(bytes));
    return Buffer.concat([length, bytes, checksum]);
  }
  const header = Buffer.alloc(13);
  header.writeUInt32BE(128, 0);
  header.writeUInt32BE(128, 4);
  header[8] = 8;
  header[9] = 2;
  return Buffer.concat([
    Buffer.from('89504e470d0a1a0a', 'hex'),
    chunk('IHDR', header),
    chunk('IDAT', deflateSync(Buffer.alloc((128 * 3 + 1) * 128))),
    chunk('IEND', Buffer.alloc(0)),
  ]);
}

for (const [format, tool] of [
  ['rpm', 'rpmbuild'],
  ['flatpak', 'flatpak'],
]) {
  const installed = spawnSync(tool, ['--version']).status === 0;
  test(
    'Marathon ' + format + ' packages a prepared Linux application',
    {
      skip: !installed && !process.env.RNQNX_REQUIRE_PACKAGERS,
    },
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
        writeFileSync(png, testIcon());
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
        const out = root + '/notes.' + format;
        const env = { ...process.env, RNQNX_FLATPAK_RUNTIME: 'org.kde.Platform/6.10' };
        const run = () =>
          execFileSync(
            process.execPath,
            ['scripts/package-marathon-deb.mjs', root, '/usr/bin/echo', '1.2.3', out],
            { env, stdio: 'pipe' }
          );
        run();
        assert.ok(existsSync(out));
        if (format === 'rpm') {
          const list = execFileSync('rpm', ['-qpl', out], { encoding: 'utf8' });
          assert.ok(list.includes('/usr/lib/rnqnx/org.example.Notes/app.bundle.js'));
          assert.ok(list.includes('/usr/share/applications/org.example.Notes.desktop'));
          // %defattr(-,root,root,-) in the spec keeps the builder's uid out of the package.
          const owners = execFileSync(
            'rpm',
            ['-qp', '--queryformat', '[%{FILEUSERNAME}:%{FILEGROUPNAME}\\n]', out],
            { encoding: 'utf8' }
          )
            .split('\n')
            .filter(Boolean);
          assert.ok(owners.length > 0);
          assert.ok(owners.every((owner) => owner === 'root:root'));
        } else {
          const repo = root + '/repo';
          execFileSync('ostree', ['--repo=' + repo, 'init', '--mode=archive-z2']);
          execFileSync('flatpak', ['build-import-bundle', repo, out]);
          const ref = execFileSync('ostree', ['--repo=' + repo, 'refs'], { encoding: 'utf8' })
            .split('\n')
            .find((line) => line.startsWith('app/org.example.Notes/'));
          assert.ok(ref);
          /** @param {string} file */
          const cat = (file) =>
            execFileSync('ostree', ['--repo=' + repo, 'cat', ref, file], { encoding: 'utf8' });
          assert.match(cat('/metadata'), /command=\/app\/launch/);
          assert.match(
            cat('/export/share/applications/org.example.Notes.desktop'),
            /Icon=org.example.Notes/
          );
          assert.equal(cat('/files/app.bundle.js'), 'console.log(42)');
        }
      } finally {
        rmSync(root, { recursive: true, force: true });
      }
    }
  );
}
