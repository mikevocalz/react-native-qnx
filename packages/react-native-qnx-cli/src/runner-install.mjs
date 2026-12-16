import { randomUUID } from 'node:crypto';
import { open } from 'node:fs/promises';
import { DEFAULT_BOARD_RUNNER_DIR, missingTargetLibraries } from './runner.mjs';
import { RUNNER_LAUNCHER, shellQuote, ssh, sshBase } from './runner-launch.mjs';

// `runner install`: copy a fetched, hash-checked runner archive to a board and
// unpack it into <dir>/<runner id>. The archive is unpacked in a private
// staging directory first and renamed into place, so an interrupted copy never
// replaces a working runner. The app payload a previous `project dev` left in
// <runner>/app is kept.

/**
 * @param {string} dir
 */
function boardDirectory(dir) {
  if (!/^\/[A-Za-z0-9._/-]+$/.test(dir) || dir.split('/').some((part) => part === '..'))
    throw new Error('--dir must be an absolute directory on the board (letters, digits, . _ - /).');
  return dir.replace(/\/+$/, '');
}

/**
 * The remote script that unpacks stdin into <dir>/<id>.
 * @param {string} dir @param {string} id
 */
export function installScript(dir, id) {
  const dest = `${dir}/${id}`;
  const stage = `${dir}/.rnqnx-install-${randomUUID()}`;
  return [
    'set -e',
    `mkdir -p ${shellQuote(dir)}`,
    `mkdir -m 700 ${shellQuote(stage)}`,
    `trap 'rm -rf ${stage}' 0`,
    `tar -xzf - -C ${shellQuote(stage)}`,
    `test -f ${shellQuote(`${stage}/rnqnx-runtime.json`)}`,
    `test -x ${shellQuote(`${stage}/${RUNNER_LAUNCHER}`)}`,
    `if [ -d ${shellQuote(`${dest}/app`)} ]; then mv ${shellQuote(`${dest}/app`)} ${shellQuote(`${stage}/app`)}; fi`,
    `rm -rf ${shellQuote(`${dest}.old`)}`,
    `if [ -d ${shellQuote(dest)} ]; then mv ${shellQuote(dest)} ${shellQuote(`${dest}.old`)}; fi`,
    `mv ${shellQuote(stage)} ${shellQuote(dest)}`,
    `rm -rf ${shellQuote(`${dest}.old`)}`,
  ].join('\n');
}

/**
 * @param {import('./runner.mjs').RunnerEntry} entry
 * @param {string} archive the verified archive from fetchRunner
 * @param {{device: string, dir?: string, identity?: string, knownHosts?: string}} options
 */
export async function installRunner(entry, archive, options) {
  if (!entry.target.startsWith('qnx-'))
    throw new Error(
      `${entry.target} is a host runner; unpack it on this computer instead (tar -xzf ${archive}).`
    );
  const dir = boardDirectory(options.dir ?? DEFAULT_BOARD_RUNNER_DIR);
  const base = sshBase(options);
  if (entry.targetLibraries?.length) {
    const listing = await ssh(
      [...base, '--', options.device, 'ls -1 /usr/lib /lib /proc/boot 2>/dev/null; true'],
      { capture: true }
    );
    const missing = missingTargetLibraries(entry, listing);
    if (missing.length)
      throw new Error(
        `${options.device} lacks libraries this runner loads from the target image: ${missing.join(', ')}. Install them from your licensed QNX SDP target image; the runner does not ship them.`
      );
  }
  const input = await open(archive, 'r');
  try {
    await ssh([...base, '--', options.device, installScript(dir, entry.id)], { stdin: input.fd });
  } finally {
    await input.close();
  }
  const runnerDir = `${dir}/${entry.id}`;
  return {
    installed: true,
    // The board listing above was compared with targetLibraries.
    targetLibrariesChecked: Boolean(entry.targetLibraries?.length),
    device: options.device,
    runnerDir,
    launcher: `${runnerDir}/${RUNNER_LAUNCHER}`,
    next: `rnqnx project dev --device ${options.device} --runner ${runnerDir}`,
  };
}
