import { spawn } from 'node:child_process';
import { open, realpath } from 'node:fs/promises';
import { constants } from 'node:fs';
import path from 'node:path';
import { ICON_SIZES } from './app-identity.mjs';
import { targetSshArgs } from './dev-server.mjs';

/** @typedef {{device:string,remoteDir:string,launcher?:string,identity?:string,knownHosts?:string,runtime?:string}} Target */

/** @param {Target} target */
export function deploymentPlan(target) {
  const { remoteDir: dir, launcher, runtime } = target;
  if (
    !/^\/[a-zA-Z0-9._-]+(?:\/[a-zA-Z0-9._-]+)*$/.test(dir) ||
    dir.split('/').some((part) => part === '.' || part === '..')
  )
    throw new Error(
      '--remote-dir must be a new absolute directory without traversal or shell characters.'
    );
  if (runtime && !launcher)
    throw new Error('--runtime deployment requires --launcher pointing to the installed runner.');
  const binary = dir + '/consumer';
  const ssh = targetSshArgs({ ...target, launcher: launcher ?? binary });
  const command = runtime
    ? launcher +
      ' --replace --bundle ' +
      dir +
      '/app.bundle.js --app-requirements ' +
      dir +
      '/rnqnx-app.json'
    : (launcher ? launcher + ' ' : '') + binary + ' --replace';
  const files = runtime
    ? ['app.bundle.js', 'rnqnx-app.json']
    : ['consumer', 'app.bundle.js', ...ICON_SIZES.map((size) => 'icons/icon-' + size + '.png')];
  const start =
    'umask 077; cd ' +
    dir +
    ' || exit 1; ' +
    (runtime ? '' : 'chmod 700 consumer || exit 1; ') +
    'test -x ' +
    (launcher ?? binary) +
    ' || exit 1; nohup ' +
    command +
    ' </dev/null >launch.log 2>&1 & pid=$!; sleep 1; kill -0 "$pid"';
  return { ssh, files, start };
}

/** @param {string[]} args @param {number} [fd] */
function execute(args, fd) {
  return new Promise((resolve, reject) => {
    const child = spawn('ssh', args, {
      stdio: [fd ?? 'ignore', 'inherit', 'inherit'],
      timeout: 180000,
      killSignal: 'SIGKILL',
    });
    child.once('error', reject);
    child.once('close', (code, signal) =>
      code === 0 ? resolve(undefined) : reject(new Error('ssh failed (' + (signal ?? code) + ')'))
    );
  });
}

/**
 * Stage into a new private directory. Never replace files of a running app.
 * @param {Target} target
 * @param {{root:string,bundle:string,executable?:string}} local
 * @param {typeof execute} [send]
 */
export async function deployProject(target, local, send = execute) {
  const { ssh, files, start } = deploymentPlan(target);
  const dir = target.remoteDir;
  const root = await realpath(local.root);
  if (!target.runtime && !local.executable) throw new Error('Missing consumer executable.');
  const handles = [];
  try {
    for (const name of files) {
      const file =
        name === 'consumer'
          ? String(local.executable)
          : name === 'app.bundle.js'
            ? local.bundle
            : path.join(root, name);
      if (
        (await realpath(file)) !== path.resolve(file) ||
        !path.resolve(file).startsWith(root + path.sep)
      )
        throw new Error('Unexpected deployment path for ' + name);
      const handle = await open(
        file,
        constants.O_RDONLY | constants.O_NOFOLLOW | constants.O_NONBLOCK
      );
      handles.push({ handle, name });
      const stat = await handle.stat();
      if (!stat.isFile() || !stat.size || stat.size > 1024 ** 3)
        throw new Error('Expected a bounded regular file for ' + name);
    }
    await send([
      ...ssh,
      'umask 077; mkdir ' + dir + (target.runtime ? '' : ' && mkdir ' + dir + '/icons'),
    ]);
    for (const { handle, name } of handles) {
      const size = (await handle.stat()).size;
      const dest = dir + '/' + name;
      await send(
        [...ssh, 'umask 077; cat > ' + dest + ' && test "$(wc -c < ' + dest + ')" -eq ' + size],
        handle.fd
      );
    }
    await send([...ssh, start]);
  } catch (error) {
    throw new Error(
      'Deployment or launch failed at ' + dir + ' (inspect launch.log if present): ' + String(error)
    );
  } finally {
    await Promise.all(handles.map(({ handle }) => handle.close()));
  }
}
