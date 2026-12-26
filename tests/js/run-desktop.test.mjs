// SPDX-License-Identifier: MIT
// `rnqnx run desktop` against a synthetic host runner, a stand-in qtpaths and a
// stand-in Expo CLI. Nothing here renders: the real runner is exercised by the
// host runner workflows.
import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { chmod, mkdir, mkdtemp, readFile, realpath, rm, writeFile } from 'node:fs/promises';
import { createServer } from 'node:http';
import net from 'node:net';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';
import {
  hostTarget,
  qtEnvironment,
  qtSatisfies,
  runDesktopMain,
  unpackHostRunner,
} from '../../packages/react-native-qnx-cli/src/run-desktop.mjs';
import { expoRunMain } from '../../packages/react-native-qnx-cli/src/expo-commands.mjs';
import { appScripts } from '../../packages/react-native-qnx-cli/src/create-project.mjs';

const RN = '0.88.2';
const QT = '6.12.1';

/** @returns {Promise<number>} */
function freePort() {
  return new Promise((resolve) => {
    const server = net.createServer().listen(0, '127.0.0.1', () => {
      const { port } = /** @type {net.AddressInfo} */ (server.address());
      server.close(() => resolve(port));
    });
  });
}

/** @param {string} file @param {string} text */
async function script(file, text) {
  await mkdir(path.dirname(file), { recursive: true });
  await writeFile(file, text);
  await chmod(file, 0o755);
}

/** @param {string} dir @param {string} qt */
async function fakeQt(dir, qt) {
  await script(
    path.join(dir, 'bin/qtpaths6'),
    `#!/bin/sh
case "$2" in
  QT_VERSION) echo ${qt} ;;
  QT_INSTALL_LIBS) echo /qt/lib ;;
  QT_INSTALL_PLUGINS) echo /qt/plugins ;;
  QT_INSTALL_QML) echo /qt/qml ;;
esac
`
  );
  return dir;
}

/** @param {string} dir */
async function fakeApp(dir) {
  /** @param {string} name @param {string} version */
  const dependency = async (name, version) => {
    const target = path.join(dir, 'node_modules', name);
    await mkdir(target, { recursive: true });
    await writeFile(path.join(target, 'package.json'), JSON.stringify({ name, version }));
    return target;
  };
  await mkdir(dir, { recursive: true });
  await writeFile(
    path.join(dir, 'package.json'),
    JSON.stringify({ name: 'notes', version: '1.0.0', dependencies: { expo: '58.1.4' } })
  );
  await writeFile(
    path.join(dir, 'app.json'),
    JSON.stringify({
      expo: {
        name: 'Notes',
        slug: 'notes',
        extra: { rnqnx: { appId: 'org.example.notes', componentName: 'main' } },
      },
    })
  );
  await dependency('react-native', RN);
  const expo = await dependency('expo', '58.1.4');
  // Answers /status as Metro does, and records that it was stopped.
  await script(
    path.join(expo, 'bin/cli'),
    `const port = Number(process.argv[process.argv.indexOf('--port') + 1]);
const server = require('node:http').createServer((_, res) => res.end('packager-status:running'));
server.listen(port, '127.0.0.1');
process.on('SIGTERM', () => {
  require('node:fs').writeFileSync(${JSON.stringify(path.join(dir, 'metro-stopped'))}, '');
  process.exit(0);
});
`
  );
  return dir;
}

/** @param {() => Promise<number>} run */
async function captured(run) {
  const log = console.log;
  /** @type {string[]} */
  const lines = [];
  console.log = (line) => lines.push(String(line));
  try {
    return { code: await run(), out: lines.join('\n') };
  } finally {
    console.log = log;
  }
}

test('host targets', () => {
  assert.equal(hostTarget('darwin', 'arm64'), 'macos-arm64');
  assert.equal(hostTarget('linux', 'x64'), 'linux-x86_64');
  assert.throws(() => hostTarget('win32', 'x64'), /WSL 2/);
});

test('Qt must be the same major version and not older', () => {
  assert.equal(qtSatisfies('6.12.1', '6.12.1'), true);
  assert.equal(qtSatisfies('6.12.3', '6.12.1'), true);
  assert.equal(qtSatisfies('6.12.0', '6.12.1'), false);
  assert.equal(qtSatisfies('6.13.0', '6.12.1'), true);
  assert.equal(qtSatisfies('7.0.0', '6.12.1'), false);
  assert.throws(() => qtSatisfies('unknown', '6.12.1'), /Cannot read the Qt version/);
});

test('Qt libraries are prepended for the platform loader', () => {
  const qt = { version: QT, libraries: '/qt/lib', plugins: '/qt/plugins', qml: '/qt/qml' };
  const linux = qtEnvironment(qt, { LD_LIBRARY_PATH: '/mine' }, 'linux');
  assert.equal(linux.LD_LIBRARY_PATH, `/qt/lib${path.delimiter}/mine`);
  assert.equal(linux.QT_PLUGIN_PATH, '/qt/plugins');
  assert.equal(qtEnvironment(qt, {}, 'darwin').DYLD_FRAMEWORK_PATH, '/qt/lib');
});

test('new qnx apps get a desktop script', () => {
  assert.equal(appScripts(['qnx'], 'registry').desktop, 'rnqnx run desktop');
  assert.equal(appScripts(['marathon'], 'registry').desktop, undefined);
});

test('run desktop', { skip: !['linux', 'darwin'].includes(process.platform) }, async (t) => {
  const temporary = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-desktop-')));
  const savedCache = process.env.XDG_CACHE_HOME;
  process.env.XDG_CACHE_HOME = path.join(temporary, 'cache');
  t.after(async () => {
    if (savedCache === undefined) delete process.env.XDG_CACHE_HOME;
    else process.env.XDG_CACHE_HOME = savedCache;
    await rm(temporary, { recursive: true, force: true });
  });

  const target = hostTarget();
  const stage = path.join(temporary, 'stage');
  const record = path.join(temporary, 'launched.txt');
  // Records its arguments and the Qt it was given, then "closes the window".
  await script(
    path.join(stage, 'rnqnx-host'),
    `#!/bin/sh
printf '%s\\n' "$@" "plugins=$QT_PLUGIN_PATH" > '${record}'
exit 0
`
  );
  const runtime = {
    schema: 'rnqnx-runtime/v1',
    runnerId: 'host-test',
    target,
    versions: { reactNativeQnx: '0.1.0', reactNative: RN, hermes: 'h1', qt: QT, sdp: null },
    hermesBytecodeVersion: 99,
    nitroAbi: '1.0.0',
    builtins: { nitroModules: [], expoModules: [], fabricComponents: [] },
  };
  await writeFile(path.join(stage, 'rnqnx-runtime.json'), JSON.stringify(runtime));
  const archive = path.join(temporary, 'host-test.tar.gz');
  execFileSync('tar', ['-czf', archive, '-C', stage, 'rnqnx-host', 'rnqnx-runtime.json'], {
    env: { ...process.env, COPYFILE_DISABLE: '1' },
  });
  const bytes = await readFile(archive);
  /** @param {string} reactNative */
  const manifest = (reactNative) =>
    JSON.stringify({
      schema: 'rnqnx-runner-manifest/v1',
      publishedAt: '2026-12-25T00:00:00Z',
      runners: [
        {
          id: 'host-test',
          target,
          kind: 'development',
          format: 'tar.gz',
          url: 'host-test.tar.gz',
          size: bytes.length,
          sha256: createHash('sha256').update(bytes).digest('hex'),
          versions: { ...runtime.versions, reactNative },
        },
      ],
    });
  let downloads = 0;
  const server = createServer((req, res) => {
    if (req.url === '/current.json') return res.end(manifest(RN));
    if (req.url === '/old.json') return res.end(manifest('0.88.1'));
    downloads += 1;
    return res.end(bytes);
  });
  await new Promise((resolve) => server.listen(0, '127.0.0.1', () => resolve(undefined)));
  t.after(() => server.close());
  const { port: manifestPort } = /** @type {net.AddressInfo} */ (server.address());
  const base = `http://127.0.0.1:${manifestPort}`;

  const project = await fakeApp(path.join(temporary, 'app'));
  const qt = await fakeQt(path.join(temporary, 'qt'), QT);
  const port = await freePort();
  const common = ['--project', project, '--port', String(port)];

  await t.test('--dry-run starts and downloads nothing', async () => {
    const { code, out } = await captured(() =>
      expoRunMain(['desktop', ...common, '--dry-run'], undefined, {})
    );
    const plan = JSON.parse(out);
    assert.equal(code, 0);
    assert.equal(plan.target, target);
    assert.equal(plan.metro.server, 'expo');
    assert.ok(plan.args.includes(`http://127.0.0.1:${port}`));
    assert.equal(downloads, 0);
  });

  await t.test('downloads once, launches with the app identity and stops Metro', async () => {
    const args = [...common, '--manifest', `${base}/current.json`, '--qt-dir', qt];
    assert.equal((await captured(() => runDesktopMain(args))).code, 0);
    const launched = await readFile(record, 'utf8');
    for (const word of ['org.example.notes', 'Notes', 'main', `http://127.0.0.1:${port}`])
      assert.ok(launched.split('\n').includes(word), word);
    assert.ok(launched.includes('plugins=/qt/plugins'));
    await readFile(path.join(project, 'metro-stopped'));
    assert.equal((await captured(() => runDesktopMain(args))).code, 0);
    assert.equal(downloads, 1, 'the second run uses the cache');
  });

  await t.test('names both versions when no runner matches the app', async () => {
    await assert.rejects(
      runDesktopMain([...common, '--manifest', `${base}/old.json`, '--qt-dir', qt]),
      /reactNative 0\.88\.2[\s\S]*reactNative 0\.88\.1/
    );
  });

  await t.test('refuses an older Qt before starting Metro', async () => {
    const old = await fakeQt(path.join(temporary, 'old-qt'), '6.8.0');
    await assert.rejects(
      runDesktopMain([...common, '--runner', stage, '--qt-dir', old]),
      /built with Qt 6\.12\.1; found Qt 6\.8\.0/
    );
  });

  await t.test('refuses a port another server holds', async () => {
    await assert.rejects(
      runDesktopMain([
        '--project',
        project,
        '--port',
        String(manifestPort),
        '--runner',
        stage,
        '--qt-dir',
        qt,
      ]),
      /already in use/
    );
  });

  await t.test('refuses an archive without a host executable', async () => {
    const other = path.join(temporary, 'other');
    await mkdir(other);
    await writeFile(path.join(other, 'readme.txt'), 'x');
    const bad = path.join(other, 'bad.tar.gz');
    execFileSync('tar', ['-czf', bad, '-C', other, 'readme.txt']);
    await assert.rejects(unpackHostRunner(bad), /not a host runner/);
  });
});
