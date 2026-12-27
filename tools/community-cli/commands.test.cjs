const assert = require('node:assert/strict');
const { mkdtempSync, mkdirSync, writeFileSync, readFileSync, rmSync } = require('node:fs');
const { tmpdir } = require('node:os');
const path = require('node:path');
const test = require('node:test');
const { commands } = require('./react-native.config.js');

test('routes CLI options as literal arguments and isolates compiler settings', (t) => {
  const root = mkdtempSync(path.join(tmpdir(), 'qnx commands '));
  const before = process.env.RNQNX_ROOT;
  t.after(() => {
    if (before === undefined) delete process.env.RNQNX_ROOT;
    else process.env.RNQNX_ROOT = before;
    rmSync(root, { recursive: true, force: true });
  });
  process.env.RNQNX_ROOT = root;
  const dir = path.join(root, 'packages/react-native-qnx-cli/src');
  mkdirSync(dir, { recursive: true });
  writeFileSync(
    path.join(dir, 'bin.mjs'),
    `
    import { writeFileSync } from 'node:fs';
    writeFileSync('capture', JSON.stringify([process.argv.slice(2),
      process.env.CMAKE_CXX_COMPILER_LAUNCHER, process.env.CCACHE_DIR]));
    if (process.argv.includes('fail')) process.exitCode = 3;
  `
  );
  const read = () => JSON.parse(readFileSync(path.join(root, 'capture'), 'utf8'));
  assert.deepEqual(
    commands.map((cmd) => cmd.name),
    ['init-qnx', 'run-qnx']
  );
  commands[0].func([], { root }, { appId: 'org.example.App', componentName: 'App', dryRun: true });
  assert.deepEqual(read()[0], [
    'project',
    'add-qnx',
    '--project',
    root,
    '--app-id',
    'org.example.App',
    '--component-name',
    'App',
    '--dry-run',
  ]);
  const launcher = '/tmp/with spaces;echo';
  const prior = process.env.CMAKE_CXX_COMPILER_LAUNCHER;
  commands[1].func([], { root }, { launcher, ccache: true, dryRun: true });
  const [args, compiler, cache] = read();
  assert.deepEqual(args, [
    'project',
    'run',
    '--project',
    root,
    '--launcher',
    launcher,
    '--dry-run',
  ]);
  assert.equal(compiler, 'ccache');
  assert.ok(path.isAbsolute(cache));
  assert.equal(process.env.CMAKE_CXX_COMPILER_LAUNCHER, prior);
  assert.throws(() => commands[1].func([], { root }, { device: 'fail' }), /failed \(3\)/);
});
