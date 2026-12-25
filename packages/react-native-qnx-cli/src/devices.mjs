// SPDX-License-Identifier: MIT
import { randomBytes } from 'node:crypto';
import { mkdir, readFile, rename, rm, writeFile } from 'node:fs/promises';
import { homedir } from 'node:os';
import path from 'node:path';
import { createInterface } from 'node:readline/promises';
import { parseArgs } from 'node:util';
import { checkRunnerDirectory, shellQuote, ssh, sshBase } from './runner-launch.mjs';

// Saved boards. `rnqnx run qnx` needs an SSH address, a key and the runner's
// directory every time; this keeps them under a name on the developer's
// computer, so a command can say `--device pi` or nothing at all. The file
// holds addresses and paths only, never a password or a key.

export const DEVICES_SCHEMA = 'rnqnx-devices/v1';
const NAME = /^[a-z][a-z0-9-]{0,31}$/;

const help = `React Native QNX - boards saved on this computer
  rnqnx devices                              list them; * marks the default
  rnqnx devices add <name> <user@host> [--identity <ssh key>]
                [--known-hosts <file>] [--runner <board dir>] [--default]
  rnqnx devices use <name>                   make it the default
  rnqnx devices check [<name>]               connect and read its OS and runner
  rnqnx devices remove <name>
  --json prints the list for scripts

rnqnx run qnx uses --device, then RNQNX_DEVICE, then the default. --device takes
a saved name or user@host. rnqnx runner install --device <name> saves the
runner's directory with the board, so the next run needs no --runner.

Saved in $XDG_CONFIG_HOME/rnqnx/devices.json (~/.config by default). It holds no
password or key: SSH uses your key file or agent and your known_hosts.
`;

/** @typedef {{host: string, identity?: string, knownHosts?: string, runner?: string}} Device */
/** @typedef {{schema: string, default: string | null, devices: Record<string, Device>}} DeviceFile */

/** @param {NodeJS.ProcessEnv} [env] */
export function devicesFile(env = process.env) {
  return path.join(env.XDG_CONFIG_HOME || path.join(homedir(), '.config'), 'rnqnx', 'devices.json');
}

/** @param {unknown} name @returns {string} */
function deviceName(name) {
  if (typeof name !== 'string' || !NAME.test(name))
    throw new Error(
      'A device name is 1-32 lowercase letters, digits or hyphens and starts with a letter.'
    );
  return name;
}

/** The fields are used in ssh commands, so a hand-edited file is checked with
 * the same rules as the command line. @param {unknown} raw @returns {Device} */
function validateDevice(raw) {
  if (!raw || typeof raw !== 'object') throw new Error('a device must be an object');
  const input = /** @type {Record<string, unknown>} */ (raw);
  /** @type {Record<string, string>} */
  const device = {};
  for (const key of ['host', 'identity', 'knownHosts', 'runner']) {
    const value = input[key];
    if (value === undefined) continue;
    if (typeof value !== 'string' || !value) throw new Error(`${key} must be text`);
    device[key] = value;
  }
  sshBase({ device: device.host ?? '' });
  if (device.runner) device.runner = checkRunnerDirectory(device.runner);
  return /** @type {Device} */ (/** @type {unknown} */ (device));
}

/** @param {NodeJS.ProcessEnv} [env] @returns {Promise<DeviceFile>} */
export async function readDevices(env = process.env) {
  const file = devicesFile(env);
  let text;
  try {
    text = await readFile(file, 'utf8');
  } catch (error) {
    if (error instanceof Error && 'code' in error && error.code === 'ENOENT')
      return { schema: DEVICES_SCHEMA, default: null, devices: {} };
    throw error;
  }
  try {
    const parsed = JSON.parse(text);
    if (parsed?.schema !== DEVICES_SCHEMA) throw new Error(`schema is not ${DEVICES_SCHEMA}`);
    /** @type {Record<string, Device>} */
    const devices = {};
    for (const [name, device] of Object.entries(parsed.devices ?? {}))
      devices[deviceName(name)] = validateDevice(device);
    const chosen = typeof parsed.default === 'string' ? parsed.default : null;
    return {
      schema: DEVICES_SCHEMA,
      default: chosen !== null && Object.hasOwn(devices, chosen) ? chosen : null,
      devices,
    };
  } catch (error) {
    throw new Error(
      `Cannot read ${file} (${error instanceof Error ? error.message : error}). Fix or delete it.`,
      { cause: error }
    );
  }
}

/** @param {DeviceFile} data @param {NodeJS.ProcessEnv} env */
async function writeDevices(data, env) {
  const file = devicesFile(env);
  await mkdir(path.dirname(file), { recursive: true });
  const staged = `${file}.${randomBytes(6).toString('hex')}`;
  try {
    await writeFile(staged, JSON.stringify(data, null, 2) + '\n', { flag: 'wx', mode: 0o600 });
    await rename(staged, file);
  } finally {
    await rm(staged, { force: true });
  }
}

/** Ask on a terminal; the caller has checked there is one.
 * @param {DeviceFile} data */
async function askForDevice(data) {
  const names = Object.keys(data.devices);
  names.forEach((name, index) =>
    console.log(`  ${index + 1}  ${name}  ${data.devices[name].host}`)
  );
  const prompt = createInterface({ input: process.stdin, output: process.stdout });
  try {
    const answer = (await prompt.question('Run on which device? ')).trim();
    const name = names[Number(answer) - 1] ?? answer;
    if (!Object.hasOwn(data.devices, name)) throw new Error(`No device ${JSON.stringify(answer)}.`);
    return name;
  } finally {
    prompt.close();
  }
}

/**
 * The board a command should use: `wanted` (a saved name or user@host), else
 * the default, else the only saved board, else the one picked on a terminal.
 * Null when nothing is saved or nothing was picked.
 * @param {string | undefined} wanted
 * @param {{env?: NodeJS.ProcessEnv, interactive?: boolean}} [options]
 * @returns {Promise<(Device & {name: string | null}) | null>}
 */
export async function resolveDevice(wanted, options = {}) {
  if (wanted?.includes('@')) return { host: wanted, name: null };
  const data = await readDevices(options.env);
  const names = Object.keys(data.devices);
  let name = wanted ?? data.default ?? (names.length === 1 ? names[0] : undefined);
  if (name === undefined) {
    if (!names.length) return null;
    if (!options.interactive)
      throw new Error(
        `Several devices are saved (${names.join(', ')}). Pass --device <name>, or choose one with: rnqnx devices use <name>`
      );
    name = await askForDevice(data);
  }
  if (!Object.hasOwn(data.devices, name))
    throw new Error(
      `No device named ${JSON.stringify(name)}${names.length ? ` (saved: ${names.join(', ')})` : ''}. Pass user@host, or save it: rnqnx devices add ${NAME.test(name) ? name : '<name>'} <user@host>`
    );
  return { ...data.devices[name], name };
}

/** Remember where `runner install` put the runner.
 * @param {string} name @param {string} runner @param {NodeJS.ProcessEnv} [env] */
export async function saveDeviceRunner(name, runner, env = process.env) {
  const data = await readDevices(env);
  const device = data.devices[name];
  if (!device) return;
  data.devices[name] = validateDevice({ ...device, runner });
  await writeDevices(data, env);
}

/** What `devices check` runs on the board. @param {string | undefined} runner */
export function checkScript(runner) {
  return [
    'uname -s; uname -r; uname -m',
    runner ? `cat ${shellQuote(`${runner}/rnqnx-runtime.json`)} 2>/dev/null` : '',
    'true',
  ]
    .filter(Boolean)
    .join('; ');
}

/** @param {Device & {name: string | null}} device */
async function checkDevice(device) {
  const output = await ssh(
    [
      ...sshBase({
        device: device.host,
        identity: device.identity,
        knownHosts: device.knownHosts,
      }),
      '--',
      device.host,
      checkScript(device.runner),
    ],
    { capture: true }
  );
  const [system = '', release = '', machine = '', ...rest] = output.split(/\r?\n/);
  console.log(`${device.name ?? device.host}: ${system} ${release} ${machine}`);
  if (!device.runner) {
    console.log('runner: none saved. Install one: rnqnx runner install --help');
    return 1;
  }
  try {
    const runtime = JSON.parse(rest.join('\n'));
    console.log(
      `runner: ${runtime.runnerId}, React Native ${runtime.versions.reactNative}, Nitro ${runtime.nitroAbi}`
    );
    return 0;
  } catch {
    console.log(`runner: no rnqnx-runtime.json in ${device.runner}`);
    return 1;
  }
}

/** @param {string[]} argv @param {NodeJS.ProcessEnv} [env] */
export async function devicesMain(argv, env = process.env) {
  const { values, positionals } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      json: { type: 'boolean' },
      identity: { type: 'string' },
      'known-hosts': { type: 'string' },
      runner: { type: 'string' },
      default: { type: 'boolean' },
    },
  });
  if (values.help) {
    console.log(help);
    return 0;
  }
  const [command = 'list', ...rest] = positionals;
  /** @type {Record<string, [number, number]>} */
  const arity = { list: [0, 0], add: [2, 2], use: [1, 1], remove: [1, 1], check: [0, 1] };
  if (!Object.hasOwn(arity, command))
    throw new Error('Use devices list, add, use, check or remove; see rnqnx devices --help.');
  if (rest.length < arity[command][0] || rest.length > arity[command][1])
    throw new Error(`Wrong number of arguments for devices ${command}; see rnqnx devices --help.`);
  const data = await readDevices(env);

  if (command === 'list') {
    if (values.json) {
      console.log(JSON.stringify({ default: data.default, devices: data.devices }, null, 2));
      return 0;
    }
    const names = Object.keys(data.devices);
    if (!names.length) {
      console.log('No devices saved. Add one: rnqnx devices add pi qnxuser@pi400.local');
      return 0;
    }
    const width = Math.max(...names.map((name) => name.length));
    for (const name of names) {
      const { host, runner } = data.devices[name];
      console.log(
        `${name === data.default ? '*' : ' '} ${name.padEnd(width)}  ${host}  ${runner ?? 'no runner'}`
      );
    }
    return 0;
  }
  if (command === 'check') {
    const device = await resolveDevice(rest[0], { env });
    if (!device) throw new Error('No devices saved. Add one: rnqnx devices add <name> <user@host>');
    return checkDevice(device);
  }

  const name = deviceName(rest[0]);
  if (command === 'add') {
    if (Object.hasOwn(data.devices, name))
      throw new Error(`${name} is already saved. Remove it first: rnqnx devices remove ${name}`);
    data.devices[name] = validateDevice({
      host: rest[1],
      identity: values.identity && path.resolve(values.identity),
      knownHosts: values['known-hosts'] && path.resolve(values['known-hosts']),
      runner: values.runner,
    });
    if (values.default || Object.keys(data.devices).length === 1) data.default = name;
  } else {
    if (!Object.hasOwn(data.devices, name)) throw new Error(`No device named ${name}.`);
    if (command === 'use') data.default = name;
    else {
      delete data.devices[name];
      if (data.default === name) data.default = null;
    }
  }
  await writeDevices(data, env);
  console.log(
    command === 'remove'
      ? `Removed ${name}.`
      : `${command === 'add' ? 'Saved' : 'Using'} ${name} (${data.devices[name].host})${data.default === name ? ', the default' : ''}.`
  );
  return 0;
}
