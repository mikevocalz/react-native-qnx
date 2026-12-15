import { spawn } from 'node:child_process';
import { randomUUID } from 'node:crypto';
import { constants } from 'node:fs';
import { access, copyFile, lstat, mkdir, mkdtemp, open, readdir, rm } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { referencedAssets } from './static-assets.mjs';
import { launchCommand } from './dev-server.mjs';

/** @param {{device: string, launcher: string, qtVideo?: boolean, identity?: string, knownHosts?: string}} options */
export function planProjectDeployment(options) {
  // Validate the remote launcher and host once, before either SSH call.
  if (options.launcher.includes('\n') || /\s/.test(options.device))
    throw new Error('--device and --launcher must not contain line breaks or spaces.');
  const launch = launchCommand(options);
  const parts = options.launcher.slice(1).split('/');
  if (parts.length < 2 || parts.some((part) => !part || part === '.' || part === '..'))
    throw new Error('--launcher must be a file inside a dedicated app directory on the board.');
  const remoteDir = path.posix.dirname(options.launcher);
  const launcherCheck = `test -f '${options.launcher}' && test -x '${options.launcher}'`;
  const mediaCheck = options.qtVideo
    ? `export RNQNX_MEDIA_ROOT="\${RNQNX_MEDIA_ROOT:-/data/home/qnxuser/qt612-media}"; grep -q RNQNX_MEDIA_ROOT '${options.launcher}' && test -s "$RNQNX_MEDIA_ROOT/lib/libQt6Multimedia.so.6" || { echo "Install the media add-on and regenerate run-app.sh" >&2; exit 1; }`
    : '';
  const ssh = [
    '-o',
    'ServerAliveInterval=15',
    '-o',
    'ServerAliveCountMax=2',
    ...launch.slice(0, -1),
  ];
  const remoteStage = `${remoteDir}/.rnqnx-deploy-${randomUUID()}`;
  // Receive and unpack in a private directory first. A truncated upload must
  // not overwrite the app. Rename on the same filesystem so we replace a
  // running executable by entry, not by writing through its open inode.
  const deploy = [
    'set -e',
    `${launcherCheck} || exit 1`,
    mediaCheck,
    `dir='${remoteDir}'`,
    `stage='${remoteStage}'`,
    'mkdir -m 700 "$stage"',
    `trap 'rm -rf "$stage"' 0`,
    'tar -xzf - -C "$stage"',
    // Merge only staged files. Never follow a destination directory link.
    ...(options.qtVideo
      ? [
          'install_assets() (',
          '  [ ! -L "$2" ] || exit 1',
          '  mkdir -p "$2" || exit 1',
          '  for file in "$1"/*; do',
          '    dest="$2/${file##*/}"',
          '    if [ -d "$file" ]; then',
          '      install_assets "$file" "$dest" || exit 1',
          '    else',
          '      [ ! -L "$dest" ] && [ ! -d "$dest" ] && mv -f "$file" "$dest" || exit 1',
          '    fi',
          '  done',
          ')',
          'if [ -d "$stage/assets" ]; then install_assets "$stage/assets" "$dir/assets" || exit 1; fi',
        ]
      : []),
    '[ ! -L "$dir/icons" ]',
    'mkdir -p "$dir/icons"',
    'for file in "$stage/icons/"*; do mv -f "$file" "$dir/icons/"; done',
    'for file in "$stage/"*; do [ -f "$file" ] || continue; mv -f "$file" "$dir/"; done',
  ].join('\n');
  return {
    device: options.device,
    qtVideo: !!options.qtVideo,
    remoteDir,
    deploy: [...ssh, deploy],
    launch: [...ssh, `${launcherCheck} || exit 1; ${mediaCheck}\n${launch.at(-1)}`],
  };
}

/** @param {string} source @param {string} destination */
async function copyPayloadFile(source, destination) {
  const stat = await lstat(source);
  if (!stat.isFile() || !stat.size)
    throw new Error(`Expected a nonempty regular deploy file: ${source}`);
  await copyFile(source, destination);
}

/**
 * @param {{root: string, platform: string, appId: string, bundle: string,
 *          descriptorPath: string, requirementsFile?: string}} app
 * @param {string} stage
 */
async function stagePayload(app, stage) {
  const build = path.join(app.root, 'build', app.platform);
  const consumer = path.join(build, 'native', 'consumer', app.platform, app.appId);
  const source = app.requirementsFile ? build : consumer;
  /** @param {string} file @param {string} dest */
  const stageFile = (file, dest) => copyPayloadFile(file, path.join(stage, dest));

  await stageFile(
    app.requirementsFile ? app.bundle : path.join(consumer, 'app.bundle.js'),
    'app.bundle.js'
  );
  await stageFile(app.descriptorPath, 'native-app.json');
  if (app.requirementsFile) {
    await stageFile(app.requirementsFile, 'rnqnx-app.json');
  } else {
    const executable = path.join(consumer, app.appId);
    await access(executable, constants.X_OK);
    await stageFile(executable, app.appId);
    if (app.platform === 'qnx') {
      const libraries = (await readdir(consumer)).filter((name) =>
        /^libhermesvm(?:lean)?\.so$/.test(name)
      );
      if (!libraries.length) throw new Error('The native QNX build did not stage its Hermes VM.');
      for (const name of libraries) await stageFile(path.join(consumer, name), name);
    }
  }

  const icons = path.join(source, 'icons');
  const names = (await readdir(icons)).filter((name) => /^icon-\d+\.png$/.test(name));
  if (!names.length) throw new Error('The native app did not stage its icon set.');
  await mkdir(path.join(stage, 'icons'));
  for (const name of names) await stageFile(path.join(icons, name), path.join('icons', name));
}

/**
 * @param {string} command @param {string[]} args
 * @param {{stdin?: number|'ignore', env?: NodeJS.ProcessEnv, failure: string}} options
 */
async function checkedCommand(command, args, { stdin = 'ignore', env = process.env, failure }) {
  await new Promise((resolve, reject) => {
    const child = spawn(command, args, { stdio: [stdin, 'inherit', 'inherit'], env });
    child.once('error', (error) =>
      reject(new Error(`${failure}: ${error.message}`, { cause: error }))
    );
    child.once('close', (code, signal) => {
      if (code === 0) resolve(undefined);
      else reject(new Error(`${failure} (${command} exit ${signal ?? code})`));
    });
  });
}

/**
 * @param {ReturnType<typeof planProjectDeployment>} plan
 * @param {Parameters<typeof stagePayload>[0]} app
 */
export async function deployProjectPayload(plan, app) {
  const tmp = await mkdtemp(path.join(os.tmpdir(), 'rnqnx-deploy-'));
  try {
    const stage = path.join(tmp, 'payload');
    await mkdir(stage);
    await stagePayload(app, stage);
    if (plan.qtVideo) {
      for (const asset of await referencedAssets(app.root, true)) {
        const target = path.join(stage, asset.staged);
        await mkdir(path.dirname(target), { recursive: true });
        await copyPayloadFile(asset.source, target);
      }
    }
    const archive = path.join(tmp, 'payload.tgz');
    await checkedCommand('tar', ['-czf', archive, '-C', stage, ...(await readdir(stage))], {
      env: { ...process.env, COPYFILE_DISABLE: '1' },
      failure: 'Could not archive the app payload',
    });
    // No live tar writer to strand if SSH rejects the connection or exits early.
    const input = await open(archive, 'r');
    try {
      await checkedCommand('ssh', plan.deploy, {
        stdin: input.fd,
        failure: `Deploy to ${plan.device}:${plan.remoteDir} failed`,
      });
    } finally {
      await input.close();
    }
  } finally {
    await rm(tmp, { recursive: true, force: true });
  }
}

/** @param {ReturnType<typeof planProjectDeployment>} plan */
export async function launchDeployedProject(plan) {
  await checkedCommand('ssh', plan.launch, { failure: `Launch on ${plan.device} failed` });
}
