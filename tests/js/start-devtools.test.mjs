// SPDX-License-Identifier: MIT
// `rnqnx start` serves React Native's inspector proxy, so the j key can open
// React Native DevTools. A stand-in device speaks the proxy's getPages
// protocol, as QnxInspector does, and a stand-in launcher records the window.
import assert from 'node:assert/strict';
import { mkdir, mkdtemp, realpath, rm, symlink, writeFile } from 'node:fs/promises';
import { createRequire } from 'node:module';
import net from 'node:net';
import os from 'node:os';
import path from 'node:path';
import test from 'node:test';
import { fileURLToPath } from 'node:url';
import {
  KEY_HELP,
  loadDevMiddleware,
  startDevServer,
} from '../../packages/react-native-qnx-cli/src/dev-server.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..', '..');
const require = createRequire(path.join(root, 'package.json'));
const metroDir = path.dirname(require.resolve('metro/package.json'));
const reactNativeDir = path.dirname(require.resolve('react-native/package.json'));
const WebSocket = createRequire(path.join(metroDir, 'package.json'))('ws');

/** @param {{reactNative: boolean}} options */
async function app(options) {
  const dir = await realpath(await mkdtemp(path.join(os.tmpdir(), 'rnqnx-devtools-')));
  await writeFile(path.join(dir, 'package.json'), JSON.stringify({ name: 'devtools-fixture' }));
  await writeFile(path.join(dir, 'index.js'), 'globalThis.loaded = true;\n');
  await writeFile(
    path.join(dir, 'metro.config.js'),
    `module.exports = { projectRoot: ${JSON.stringify(dir)}, watchFolders: [], resolver: { useWatchman: false } };\n`
  );
  await mkdir(path.join(dir, 'node_modules'));
  await symlink(metroDir, path.join(dir, 'node_modules/metro'));
  if (options.reactNative)
    await symlink(reactNativeDir, path.join(dir, 'node_modules/react-native'));
  return dir;
}

/** @returns {Promise<number>} */
function freePort() {
  return new Promise((resolve) => {
    const server = net.createServer().listen(0, '127.0.0.1', () => {
      const { port } = /** @type {net.AddressInfo} */ (server.address());
      server.close(() => resolve(port));
    });
  });
}

test('j opens DevTools for the connected app', async (t) => {
  const project = await app({ reactNative: true });
  const port = await freePort();
  /** @type {string[]} */
  const lines = [];
  /** @type {string[]} */
  const opened = [];
  const server = await startDevServer({
    project,
    port,
    host: '127.0.0.1',
    log: (line) => lines.push(line),
    toolLauncher: {
      launchDebuggerAppWindow: async (/** @type {string} */ url) => void opened.push(url),
      launchDebuggerShell: async (/** @type {string} */ url) => void opened.push(url),
      prepareDebuggerShell: async () => ({ code: 'not_implemented' }),
    },
  });
  t.after(async () => {
    await server.close();
    await rm(project, { recursive: true, force: true });
  });

  // No app yet: the message says what an app needs.
  assert.equal(await server.openDevTools(), false);
  assert.ok(lines.some((line) => line.includes('--inspector')));
  assert.deepEqual(opened, []);

  const device = new WebSocket(
    `ws://127.0.0.1:${port}/inspector/device?name=host&app=org.example.notes&device=abc&profiling=false`
  );
  t.after(() => device.terminate());
  device.on('message', (/** @type {unknown} */ data) => {
    if (JSON.parse(String(data)).event !== 'getPages') return;
    device.send(
      JSON.stringify({
        event: 'getPages',
        payload: [
          {
            id: '1',
            title: 'org.example.notes (host)',
            app: 'org.example.notes',
            capabilities: { nativePageReloads: true },
          },
        ],
      })
    );
  });
  /** @type {{appId?: string}[]} */
  let pages = [];
  for (let attempt = 0; attempt < 100 && pages.length === 0; attempt++) {
    pages = /** @type {{appId?: string}[]} */ (
      await (await fetch(`http://127.0.0.1:${port}/json/list`)).json()
    );
    if (!pages.length) await new Promise((resolve) => setTimeout(resolve, 50));
  }
  assert.equal(pages[0]?.appId, 'org.example.notes');

  assert.equal(await server.openDevTools(), true);
  assert.equal(opened.length, 1);
  assert.match(opened[0], /debugger-frontend/);

  // The endpoints the development client already used still answer.
  const status = await fetch(`http://127.0.0.1:${port}/status`);
  assert.equal(await status.text(), 'packager-status:running');
});

test('an app without the dev middleware still gets Metro', async (t) => {
  const project = await app({ reactNative: false });
  assert.equal(loadDevMiddleware(project), null);
  const port = await freePort();
  /** @type {string[]} */
  const lines = [];
  const server = await startDevServer({
    project,
    port,
    host: '127.0.0.1',
    log: (line) => lines.push(line),
  });
  t.after(async () => {
    await server.close();
    await rm(project, { recursive: true, force: true });
  });
  assert.equal((await fetch(`http://127.0.0.1:${port}/status`)).status, 200);
  assert.equal(await server.openDevTools(), false);
  assert.ok(lines.some((line) => line.includes('@react-native/dev-middleware')));
});

test('the key list names every key', () => {
  for (const key of ['r reload', 'j DevTools', 'm developer menu', '? keys'])
    assert.ok(KEY_HELP.includes(key), key);
});
