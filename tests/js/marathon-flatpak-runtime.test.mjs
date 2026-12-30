import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { mkdtempSync, mkdirSync, readFileSync, rmSync, symlinkSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { stageFlatpakRuntime } from '../../scripts/marathon-flatpak-runtime.mjs';

test(
  'Flatpak native runtime stages the exact shared pair and rejects invalid inputs',
  { skip: process.platform !== 'linux' || spawnSync('cc', ['--version']).status !== 0 },
  async () => {
    const root = mkdtempSync(path.join(tmpdir(), 'marathon-native-libs-'));
    try {
      const source = root + '/source';
      const target = root + '/app';
      mkdirSync(source);
      writeFileSync(root + '/jsi.c', 'int jsi(void) { return 42; }\n');
      writeFileSync(
        root + '/hermes.c',
        'extern int jsi(void); int hermes(void) { return jsi(); }\n'
      );
      writeFileSync(
        root + '/main.c',
        'extern int hermes(void); int main(void) { return hermes() != 42; }\n'
      );
      execFileSync('cc', [
        '-shared',
        '-fPIC',
        '-Wl,-soname,libjsi.so',
        '-o',
        source + '/libjsi.so',
        root + '/jsi.c',
      ]);
      execFileSync('cc', [
        '-shared',
        '-fPIC',
        '-Wl,-soname,libhermesvm.so',
        '-o',
        source + '/libhermesvm.so',
        root + '/hermes.c',
        '-L' + source,
        '-ljsi',
      ]);
      execFileSync('cc', [
        '-o',
        root + '/host',
        root + '/main.c',
        '-L' + source,
        '-lhermesvm',
        '-ljsi',
        '-Wl,-rpath-link,' + source,
      ]);
      writeFileSync(source + '/Hermes-LICENSE', 'Hermes test notice');
      writeFileSync(source + '/ReactNative-JSI-LICENSE', 'JSI test notice');
      const machine = readFileSync(root + '/host').readUInt16LE(18);
      await stageFlatpakRuntime(source, target, machine);
      assert.equal(
        readFileSync(target + '/share/licenses/rnqnx/Hermes-LICENSE', 'utf8'),
        'Hermes test notice'
      );
      assert.equal(
        readFileSync(target + '/share/licenses/rnqnx/ReactNative-JSI-LICENSE', 'utf8'),
        'JSI test notice'
      );
      assert.deepEqual(
        readFileSync(target + '/lib/libjsi.so'),
        readFileSync(source + '/libjsi.so')
      );
      assert.deepEqual(
        readFileSync(target + '/lib/libhermesvm.so'),
        readFileSync(source + '/libhermesvm.so')
      );
      // No host loader path: the staged pair alone resolves the transitive dependency.
      execFileSync(root + '/host', [], { env: { LD_LIBRARY_PATH: target + '/lib' } });
      await assert.rejects(
        stageFlatpakRuntime(source, root + '/wrong', machine === 62 ? 183 : 62),
        /matching Linux ELF/
      );
      rmSync(source + '/libjsi.so');
      symlinkSync(target + '/lib/libjsi.so', source + '/libjsi.so');
      await assert.rejects(stageFlatpakRuntime(source, root + '/unsafe', machine), /symlinks/);
      rmSync(source + '/libjsi.so');
      await assert.rejects(stageFlatpakRuntime(source, root + '/missing', machine), /ENOENT/);
    } finally {
      rmSync(root, { recursive: true, force: true });
    }
  }
);
