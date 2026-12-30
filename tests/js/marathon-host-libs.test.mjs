import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { mkdirSync, mkdtempSync, readFileSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';

import { buildTreeLibraries } from '../../scripts/marathon-host-libs.mjs';
import { fakeElf } from './helpers/elf.mjs';
import { solidPng } from './helpers/png.mjs';

/** A host linked against Hermes (which needs JSI) and Qt, with only the
 * Hermes and JSI libraries inside the host's build tree. */
/** @param {string[]} [extraNeeded] */
function fixture(extraNeeded = ['libicuuc.so.74', 'libz.so.1']) {
  const root = mkdtempSync(path.join(tmpdir(), 'marathon-libs-'));
  const tree = root + '/cmake-build';
  mkdirSync(tree + '/bin', { recursive: true });
  mkdirSync(tree + '/hermes/lib', { recursive: true });
  mkdirSync(tree + '/lib', { recursive: true });
  const host = tree + '/bin/host';
  writeFileSync(
    host,
    fakeElf({
      needed: ['libhermesvm.so', 'libQt6Core.so.6', 'libc.so.6'],
      runpath: '$ORIGIN/../hermes/lib:$ORIGIN/../lib:/opt/Qt/6.12/gcc_64/lib',
    })
  );
  writeFileSync(
    tree + '/hermes/lib/libhermesvm.so',
    fakeElf({ needed: ['libjsi.so'], runpath: '$ORIGIN:$ORIGIN/../../lib' })
  );
  writeFileSync(tree + '/lib/libjsi.so', fakeElf());
  // The build machine's ICU, which neither the target nor a Flatpak runtime has at this version.
  mkdirSync(root + '/system', { recursive: true });
  writeFileSync(root + '/system/libicuuc.so.74.2', fakeElf({ needed: ['libicudata.so.74'] }));
  writeFileSync(root + '/system/libicudata.so.74', fakeElf());
  symlinkSync('libicuuc.so.74.2', root + '/system/libicuuc.so.74');
  writeFileSync(root + '/system/libz.so.1', fakeElf());
  writeFileSync(
    host,
    fakeElf({
      needed: ['libhermesvm.so', 'libQt6Core.so.6', 'libc.so.6', ...extraNeeded],
      runpath: '$ORIGIN/../hermes/lib:$ORIGIN/../lib:/opt/Qt/6.12/gcc_64/lib',
    })
  );
  return { root, host };
}

test('buildTreeLibraries returns build-tree libraries and ICU, not Qt, libc or zlib', () => {
  const { root, host } = fixture();
  try {
    const names = buildTreeLibraries(host, [root + '/system']).map((file) => path.basename(file));
    assert.deepEqual(names.sort(), [
      'libhermesvm.so',
      'libicudata.so.74',
      'libicuuc.so.74',
      'libjsi.so',
    ]);
  } finally {
    rmSync(root, { recursive: true, force: true });
  }
});

/** @param {string} tool */
const has = (tool) => spawnSync(tool, ['--version']).status === 0;
for (const [format, tool] of [
  ['deb', 'dpkg-deb'],
  ['rpm', 'rpmbuild'],
  ['flatpak', 'flatpak'],
]) {
  test(
    'Marathon ' + format + ' ships the host build-tree libraries in lib/',
    { skip: !has(tool) && !process.env.RNQNX_REQUIRE_PACKAGERS },
    () => {
      const { root, host } = fixture([]);
      try {
        const build = root + '/app/build/marathon';
        mkdirSync(build + '/icons', { recursive: true });
        const bundle = build + '/app.bundle.js';
        const png = build + '/icons/icon-128.png';
        /** @param {string} file */
        const digest = (file) => createHash('sha256').update(readFileSync(file)).digest('hex');
        writeFileSync(bundle, 'console.log(42)');
        writeFileSync(png, solidPng(128));
        writeFileSync(
          build + '/native-app.json',
          JSON.stringify({
            platform: 'marathon',
            schemaVersion: 1,
            appId: 'org.example.Notes',
            shortName: 'Notes',
            displayName: 'Notes',
            componentName: 'Notes',
            bundle,
            bundleSha256: digest(bundle),
            icon: { sizes: [{ size: 128, sha256: digest(png) }] },
          })
        );
        const out = root + '/notes.' + format;
        execFileSync(
          process.execPath,
          ['scripts/package-marathon-deb.mjs', root + '/app', host, '1.2.3', out],
          { env: { ...process.env, RNQNX_FLATPAK_RUNTIME: 'org.kde.Platform/6.12' }, stdio: 'pipe' }
        );
        /** @type {string[]} */
        let files;
        if (format === 'deb') {
          files = execFileSync('dpkg-deb', ['-c', out], { encoding: 'utf8' }).split('\n');
        } else if (format === 'rpm') {
          files = execFileSync('rpm', ['-qpl', out], { encoding: 'utf8' }).split('\n');
        } else {
          const repo = root + '/repo';
          execFileSync('ostree', ['--repo=' + repo, 'init', '--mode=archive-z2']);
          execFileSync('flatpak', ['build-import-bundle', repo, out]);
          const ref = execFileSync('ostree', ['--repo=' + repo, 'refs'], { encoding: 'utf8' })
            .split('\n')
            .find((line) => line.startsWith('app/org.example.Notes/'));
          assert.ok(ref);
          files = execFileSync('ostree', ['--repo=' + repo, 'ls', '-R', ref, '/files/lib'], {
            encoding: 'utf8',
          }).split('\n');
        }
        for (const name of ['libhermesvm.so', 'libjsi.so'])
          assert.ok(
            files.some((line) => line.endsWith('/lib/' + name)),
            name + ' missing from ' + format + ': ' + files.join('\n')
          );
        assert.ok(!files.some((line) => line.includes('libQt6Core')));
      } finally {
        rmSync(root, { recursive: true, force: true });
      }
    }
  );
}
