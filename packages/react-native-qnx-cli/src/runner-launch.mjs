import { spawn } from 'node:child_process';
import { randomUUID } from 'node:crypto';
import { copyFile, mkdir, mkdtemp, open, rm, writeFile } from 'node:fs/promises';
import { createRequire } from 'node:module';
import os from 'node:os';
import path from 'node:path';
import { writeAppRequirements } from './analyze.mjs';
import { validateIconSource } from './app-identity.mjs';
import { loadExpoConfig } from './expo-config.mjs';
import { validateAppIdentity } from './prepare-native.mjs';
import { launchCheck } from './runner-tools.mjs';

// Launch an app on a prebuilt development runner that `runner install` put on
// a board. The runner has no app compiled in, so everything that makes it this
// app comes from the app's Expo config (resolved through @expo/config, config
// plugins included): the app id, name and component on the command line, the
// window chrome as flags, and the icon and rnqnx-app.json copied into the
// runner's app/ directory. Nothing on the board is edited by hand.

const { resolveQnxWindow } = createRequire(import.meta.url)(
  '../../expo-qnx-config-plugins/index.js'
);

export const RUNNER_LAUNCHER = 'run-runner.sh';
export const RUNNER_APP_DIR = 'app';

/** Single-quote one word for a POSIX shell. @param {string} word */
export function shellQuote(word) {
  return /^[A-Za-z0-9_./:=@%+-]+$/.test(word) ? word : `'${word.replaceAll("'", `'\\''`)}'`;
}

/** @param {string} dir */
export function checkRunnerDirectory(dir) {
  if (!/^\/[A-Za-z0-9._/-]+$/.test(dir) || dir.split('/').some((part) => part === '..'))
    throw new Error(
      '--runner must be an absolute directory on the board (letters, digits, . _ - /).'
    );
  return dir.replace(/\/+$/, '');
}

/**
 * The runner arguments that carry this app's identity and window settings,
 * resolved from its Expo config.
 * @param {string} root realpath of the project
 * @param {string} runnerDir the installed runner's directory on the board
 */
export async function runnerAppArguments(root, runnerDir) {
  const expo = await loadExpoConfig(root);
  const rnqnx = expo.exp.extra?.rnqnx ?? {};
  const identity = validateAppIdentity({
    appId: rnqnx.appId,
    componentName: rnqnx.componentName,
    displayName: expo.exp.name,
  });
  const window = resolveQnxWindow(rnqnx.window);
  const icon = await validateIconSource(root, expo.exp);
  const remoteIcon = `${runnerDir}/${RUNNER_APP_DIR}/icon.png`;
  const args = [
    '--app-id',
    identity.appId,
    '--app-name',
    identity.displayName,
    '--component-name',
    identity.componentName,
    '--window-controls',
    window.controls,
    '--title-bar-style',
    window.titleBarStyle,
  ];
  if (window.initialSize)
    args.push('--window-size', `${window.initialSize.width}x${window.initialSize.height}`);
  if (window.unavailableControls) args.push('--unavailable-controls', window.unavailableControls);
  args.push('--window-icon', remoteIcon);
  args.push('--app-requirements', `${runnerDir}/${RUNNER_APP_DIR}/rnqnx-app.json`);
  return { identity, window, icon: icon.file, iconDefaulted: icon.defaulted, args };
}

/**
 * @param {{device: string, identity?: string, knownHosts?: string}} options
 * @returns {string[]}
 */
export function sshBase(options) {
  if (!/^[A-Za-z0-9_][A-Za-z0-9._-]*@[A-Za-z0-9_[][A-Za-z0-9.:_[\]-]*$/.test(options.device))
    throw new Error('--device must be user@host.');
  const args = ['-o', 'BatchMode=yes', '-o', 'ConnectTimeout=10'];
  if (options.identity) args.push('-i', options.identity);
  if (options.knownHosts) args.push('-o', `UserKnownHostsFile=${options.knownHosts}`);
  return args;
}

/**
 * Run ssh with a remote script. stdin may be a file descriptor.
 * @param {string[]} args @param {{stdin?: number, capture?: boolean}} [io]
 * @returns {Promise<string>}
 */
export function ssh(args, io = {}) {
  return new Promise((resolve, reject) => {
    const child = spawn('ssh', args, {
      stdio: [io.stdin ?? 'ignore', io.capture ? 'pipe' : 'inherit', 'inherit'],
    });
    let out = '';
    child.stdout?.on('data', (chunk) => (out += chunk));
    child.once('error', (error) => reject(new Error(`ssh could not start: ${error.message}`)));
    child.once('close', (code, signal) =>
      code === 0 ? resolve(out) : reject(new Error(`ssh exited with ${signal ?? code}.`))
    );
  });
}

/**
 * Check the installed runner against this app, then copy the app's
 * rnqnx-app.json and icon into <runner>/app on the board.
 * @param {{root: string, runnerDir: string, device: string, identity?: string,
 *   knownHosts?: string}} options
 */
export async function prepareRunnerApp(options) {
  const runnerDir = checkRunnerDirectory(options.runnerDir);
  const base = sshBase(options);
  const temporary = await mkdtemp(path.join(os.tmpdir(), 'rnqnx-runner-app-'));
  try {
    // The descriptor of the runner that is really on the board, not a copy.
    const runtimeFile = path.join(temporary, 'rnqnx-runtime.json');
    const runtime = await ssh(
      [...base, '--', options.device, `cat ${shellQuote(`${runnerDir}/rnqnx-runtime.json`)}`],
      { capture: true }
    );
    await writeFile(runtimeFile, runtime);
    const checked = await launchCheck({ runtime: runtimeFile, project: options.root });
    const launch = await runnerAppArguments(options.root, runnerDir);
    const stage = path.join(temporary, 'payload');
    await mkdir(stage);
    await writeAppRequirements(options.root, 'qnx', path.join(stage, 'rnqnx-app.json'));
    await copyFile(launch.icon, path.join(stage, 'icon.png'));
    const archive = path.join(temporary, 'payload.tgz');
    await new Promise((resolve, reject) => {
      const tar = spawn('tar', ['-czf', archive, '-C', stage, 'rnqnx-app.json', 'icon.png'], {
        stdio: 'inherit',
        env: { ...process.env, COPYFILE_DISABLE: '1' },
      });
      tar.once('error', reject);
      tar.once('close', (code) =>
        code === 0 ? resolve(undefined) : reject(new Error(`tar exited with ${code}.`))
      );
    });
    // Unpack into a private directory, then rename each file over the old
    // one, so a cut connection never leaves half a payload.
    const app = `${runnerDir}/${RUNNER_APP_DIR}`;
    const staging = `${app}/.rnqnx-${randomUUID()}`;
    const script = [
      'set -e',
      `test -x ${shellQuote(`${runnerDir}/${RUNNER_LAUNCHER}`)}`,
      `mkdir -p ${shellQuote(app)}`,
      `mkdir -m 700 ${shellQuote(staging)}`,
      `trap 'rm -rf ${staging}' 0`,
      `tar -xzf - -C ${shellQuote(staging)}`,
      `mv -f ${shellQuote(`${staging}/rnqnx-app.json`)} ${shellQuote(`${app}/rnqnx-app.json`)}`,
      `mv -f ${shellQuote(`${staging}/icon.png`)} ${shellQuote(`${app}/icon.png`)}`,
    ].join('\n');
    const input = await open(archive, 'r');
    try {
      await ssh([...base, '--', options.device, script], { stdin: input.fd });
    } finally {
      await input.close();
    }
    return { runner: checked.runner, notChecked: checked.notChecked, ...launch };
  } finally {
    await rm(temporary, { recursive: true, force: true });
  }
}

/**
 * The remote command that starts the app on the installed runner, detached.
 * @param {string} runnerDir @param {string[]} appArgs @param {string | undefined} url
 */
export function runnerLaunchScript(runnerDir, appArgs, url) {
  const launcher = `${checkRunnerDirectory(runnerDir)}/${RUNNER_LAUNCHER}`;
  if (url !== undefined && !/^https?:\/\/[A-Za-z0-9.:[\]-]+:\d+$/.test(url))
    throw new Error(`Unexpected dev server URL ${url}.`);
  const words = [launcher, '--replace', ...(url ? ['--dev-server', url] : []), ...appArgs];
  return `nohup ${words.map(shellQuote).join(' ')} </dev/null >/dev/null 2>&1 &`;
}
