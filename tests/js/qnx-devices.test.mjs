// SPDX-License-Identifier: MIT
// `rnqnx devices` and how `run qnx` and `runner install` use a saved board. A
// stand-in ssh runs the remote script here; no board is contacted.
import assert from 'node:assert/strict';
import { chmod, mkdir, mkdtemp, readFile, realpath, rm, stat, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import test from 'node:test';
import {
  devicesFile,
  devicesMain,
  readDevices,
  resolveDevice,
  saveDeviceRunner,
} from '../../packages/react-native-qnx-cli/src/devices.mjs';
import { expoRunMain } from '../../packages/react-native-qnx-cli/src/expo-commands.mjs';

const project = path.resolve('apps/expo-router-example');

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

/** @param {import('node:test').TestContext} t */
async function config(t) {
  const dir = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-devices-')));
  t.after(() => rm(dir, { recursive: true, force: true }));
  return {
    ...process.env,
    XDG_CONFIG_HOME: dir,
    RNQNX_DEVICE: undefined,
    RNQNX_RUNNER_DIR: undefined,
  };
}

/** @param {NodeJS.ProcessEnv} env @param {string[]} args */
const devices = (env, ...args) => captured(() => devicesMain(args, env));

test('add, use, list and remove', async (t) => {
  const env = await config(t);
  assert.match((await devices(env)).out, /No devices saved/);
  await devices(env, 'add', 'pi', 'qnxuser@pi400.local', '--identity', '/keys/pi');
  assert.equal((await readDevices(env)).default, 'pi', 'the first board is the default');
  await devices(env, 'add', 'r1', 'root@10.0.0.5');
  assert.equal((await readDevices(env)).default, 'pi');
  await devices(env, 'use', 'r1');
  const { out } = await devices(env);
  assert.match(out, /^ {2}pi {2}qnxuser@pi400\.local/m);
  assert.match(out, /^\* r1 {2}root@10\.0\.0\.5 {2}no runner/m);
  assert.equal(JSON.parse((await devices(env, '--json')).out).devices.pi.identity, '/keys/pi');
  if (process.platform !== 'win32')
    assert.equal((await stat(devicesFile(env))).mode & 0o777, 0o600);
  await assert.rejects(devicesMain(['add', 'pi', 'a@b'], env), /already saved/);
  await devices(env, 'remove', 'r1');
  assert.deepEqual(Object.keys((await readDevices(env)).devices), ['pi']);
  assert.equal((await readDevices(env)).default, null);
});

test('refuses names, addresses and files that could reach ssh as options', async (t) => {
  const env = await config(t);
  await assert.rejects(devicesMain(['add', '-o', 'a@b'], env));
  await assert.rejects(devicesMain(['add', 'Bad Name', 'a@b'], env), /device name/);
  await assert.rejects(devicesMain(['add', 'pi', '-oProxyCommand=x@h'], env));
  await assert.rejects(devicesMain(['add', 'pi', 'u@h;reboot'], env), /user@host/);
  await assert.rejects(
    devicesMain(['add', 'pi', 'u@h', '--runner', '/a/$(id)'], env),
    /absolute directory/
  );
  await mkdir(path.dirname(devicesFile(env)), { recursive: true });
  await writeFile(
    devicesFile(env),
    JSON.stringify({
      schema: 'rnqnx-devices/v1',
      default: 'pi',
      devices: { pi: { host: 'u@h;id' } },
    })
  );
  await assert.rejects(readDevices(env), /Cannot read .*devices\.json/);
});

test('the board a command uses', async (t) => {
  const env = await config(t);
  assert.equal(await resolveDevice(undefined, { env }), null);
  assert.deepEqual(await resolveDevice('me@board', { env }), { host: 'me@board', name: null });
  await assert.rejects(resolveDevice('pi', { env }), /rnqnx devices add pi <user@host>/);
  await devices(env, 'add', 'pi', 'qnxuser@pi400.local');
  await devices(env, 'add', 'r1', 'root@10.0.0.5');
  assert.equal((await resolveDevice(undefined, { env }))?.name, 'pi');
  assert.equal((await resolveDevice('r1', { env }))?.host, 'root@10.0.0.5');
  await devices(env, 'remove', 'pi');
  assert.equal((await resolveDevice(undefined, { env }))?.name, 'r1', 'the only board left');
  await devices(env, 'add', 'pi', 'qnxuser@pi400.local');
  await assert.rejects(resolveDevice(undefined, { env }), /Several devices are saved \(r1, pi\)/);
});

test('run qnx takes the board, key and runner from the saved default', async (t) => {
  const env = await config(t);
  await devices(env, 'add', 'pi', 'qnxuser@192.168.2.2', '--identity', '/keys/pi');
  await saveDeviceRunner('pi', '/data/runners/one', env);
  const run = async (/** @type {string[]} */ args, /** @type {NodeJS.ProcessEnv} */ extra = {}) => {
    const { out } = await captured(() =>
      expoRunMain(
        ['qnx', '--project', project, '--host-address', '192.168.2.1', '--dry-run', ...args],
        undefined,
        { ...env, ...extra }
      )
    );
    return JSON.parse(out);
  };
  const plan = await run([]);
  assert.equal(plan.runner, '/data/runners/one');
  assert.ok(plan.ssh.args.includes('qnxuser@192.168.2.2'));
  assert.equal(plan.ssh.args[plan.ssh.args.indexOf('-i') + 1], '/keys/pi');
  // The saved runner belongs to the saved board; the variable is for the rest.
  assert.equal((await run([], { RNQNX_RUNNER_DIR: '/other' })).runner, '/data/runners/one');
  assert.equal((await run(['--runner', '/mine'])).runner, '/mine');
  const byEnv = await run([], { RNQNX_DEVICE: 'me@192.168.2.9', RNQNX_RUNNER_DIR: '/other' });
  assert.equal(byEnv.runner, '/other');
  assert.ok(byEnv.ssh.args.includes('me@192.168.2.9') && !byEnv.ssh.args.includes('/keys/pi'));
});

test('check reads the OS and the runner', { skip: process.platform === 'win32' }, async (t) => {
  const env = await config(t);
  const dir = /** @type {string} */ (env.XDG_CONFIG_HOME);
  const bin = path.join(dir, 'bin');
  await mkdir(bin);
  await writeFile(
    path.join(bin, 'ssh'),
    '#!/bin/sh\nwhile [ "$1" != -- ]; do shift; done\nshift 2\nexec sh -c "$1"\n'
  );
  await chmod(path.join(bin, 'ssh'), 0o755);
  const savedPath = process.env.PATH;
  process.env.PATH = `${bin}:${savedPath}`;
  t.after(() => {
    process.env.PATH = savedPath;
  });
  await devices(env, 'add', 'pi', 'qnxuser@board');
  const without = await devices(env, 'check');
  assert.equal(without.code, 1);
  assert.match(without.out, /runner: none saved/);
  const runner = path.join(dir, 'runner');
  await mkdir(runner);
  await writeFile(
    path.join(runner, 'rnqnx-runtime.json'),
    JSON.stringify({ runnerId: 'pi-1', nitroAbi: '1.0.0', versions: { reactNative: '0.88.2' } })
  );
  await saveDeviceRunner('pi', runner, env);
  const ready = await devices(env, 'check', 'pi');
  assert.equal(ready.code, 0);
  assert.match(ready.out, /pi: (Linux|Darwin) /);
  assert.match(ready.out, /runner: pi-1, React Native 0\.88\.2, Nitro 1\.0\.0/);
  assert.ok(!(await readFile(devicesFile(env), 'utf8')).includes('BEGIN'));
});
