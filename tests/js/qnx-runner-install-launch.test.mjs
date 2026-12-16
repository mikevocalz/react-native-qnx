import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { chmod, mkdir, mkdtemp, readFile, realpath, rm, stat, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { devMain } from '../../packages/react-native-qnx-cli/src/dev-server.mjs';
import {
  installRunner,
  installScript,
} from '../../packages/react-native-qnx-cli/src/runner-install.mjs';
import {
  prepareRunnerApp,
  runnerAppArguments,
  runnerLaunchScript,
  shellQuote,
} from '../../packages/react-native-qnx-cli/src/runner-launch.mjs';

// `runner install` and `project dev --runner`, against a stand-in `ssh` that
// runs the remote script locally with sh. Host-only: no board, no runner
// binary. The archive is a synthetic runner with a launcher and a descriptor.

let checks = 0;
const ok = (/** @type {unknown} */ value, /** @type {string} */ message) => {
  assert.ok(value, message);
  checks++;
};
const temporary = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-runner-install-')));
const savedPath = process.env.PATH;
try {
  // Stand-in ssh: drop the options and the user@host, run the command here.
  const bin = path.join(temporary, 'bin');
  await mkdir(bin);
  await writeFile(
    path.join(bin, 'ssh'),
    `#!/bin/sh
while [ "$#" -gt 0 ]; do
  case "$1" in
    -o|-i) shift 2 ;;
    --) shift; break ;;
    *) break ;;
  esac
done
echo "$1" >> "${temporary}/ssh-devices.txt"
shift
exec sh -c "$1"
`
  );
  await chmod(path.join(bin, 'ssh'), 0o755);
  process.env.PATH = `${bin}:${savedPath}`;

  // A synthetic runner archive.
  const stage = path.join(temporary, 'stage');
  await mkdir(stage);
  await writeFile(path.join(stage, 'run-runner.sh'), '#!/bin/sh\necho "$@" > args.txt\n');
  await chmod(path.join(stage, 'run-runner.sh'), 0o755);
  const project = path.resolve('apps/expo-router-example');
  const reactNative = JSON.parse(
    await readFile(path.join(project, 'node_modules/react-native/package.json'), 'utf8')
  ).version;
  await writeFile(
    path.join(stage, 'rnqnx-runtime.json'),
    JSON.stringify({
      schema: 'rnqnx-runtime/v1',
      runnerId: 'qnx-test-runner',
      target: 'qnx-aarch64-pi400',
      versions: { reactNative, sdp: '8.0.5' },
      hermesBytecodeVersion: 99,
      nitroAbi: '1.0.0-nightly.141.gd8c0fd3b1c0d',
      builtins: { nitroModules: [], expoModules: [], fabricComponents: [] },
    })
  );
  const archive = path.join(temporary, 'runner.tar.gz');
  execFileSync('tar', ['-czf', archive, '-C', stage, 'run-runner.sh', 'rnqnx-runtime.json'], {
    env: { ...process.env, COPYFILE_DISABLE: '1' },
  });
  const bytes = await readFile(archive);
  const entry = {
    id: 'qnx-test-runner',
    target: 'qnx-aarch64-pi400',
    kind: 'development',
    versions: {},
    url: 'runner.tar.gz',
    sha256: createHash('sha256').update(bytes).digest('hex'),
    size: bytes.length,
    format: 'tar.gz',
    targetLibraries: ['libc.so.6'],
  };
  const boardDir = path.join(temporary, 'board');

  // The install script stages, checks and renames; nothing runs from the stage.
  const script = installScript(boardDir, 'qnx-test-runner');
  ok(/tar -xzf - -C .*\.rnqnx-install-/.test(script), 'install unpacks into a staging directory');
  ok(script.includes('test -x') && script.includes('rnqnx-runtime.json'), 'install checks payload');

  // A host runner is never sent to a board.
  await assert.rejects(
    installRunner({ ...entry, target: 'linux-x86_64' }, archive, {
      device: 'qnxuser@192.168.2.2',
      dir: boardDir,
    }),
    /host runner; unpack it on this computer/
  );
  checks++;
  // The board listing comes from `ls` over ssh; libc.so.6 is not in this
  // machine's /usr/lib listing on macOS, so require a library that cannot exist.
  await assert.rejects(
    installRunner({ ...entry, targetLibraries: ['libnot-a-real-lib.so.9'] }, archive, {
      device: 'qnxuser@192.168.2.2',
      dir: boardDir,
    }),
    /lacks libraries this runner loads from the target image: libnot-a-real-lib\.so\.9/
  );
  checks++;
  const installed = await installRunner({ ...entry, targetLibraries: undefined }, archive, {
    device: 'qnxuser@192.168.2.2',
    dir: boardDir,
  });
  ok(installed.runnerDir === `${boardDir}/qnx-test-runner`, 'install reports the runner directory');
  ok(installed.targetLibrariesChecked === false, 'no target libraries, nothing checked');
  const checkedInstall = await installRunner(
    { ...entry, targetLibraries: ['libc.so.6'] },
    archive,
    {
      device: 'qnxuser@192.168.2.2',
      dir: boardDir,
    }
  ).catch((error) => error);
  ok(
    checkedInstall instanceof Error
      ? /lacks libraries/.test(checkedInstall.message)
      : checkedInstall.targetLibrariesChecked === true,
    'a listed target library is checked on the board'
  );
  ok(
    (await stat(path.join(boardDir, 'qnx-test-runner', 'run-runner.sh'))).mode & 0o100,
    'launcher installed executable'
  );

  // A previous app payload survives a reinstall.
  await mkdir(path.join(installed.runnerDir, 'app'));
  await writeFile(path.join(installed.runnerDir, 'app', 'keep.txt'), 'kept');
  await installRunner({ ...entry, targetLibraries: undefined }, archive, {
    device: 'qnxuser@192.168.2.2',
    dir: boardDir,
  });
  ok(
    (await readFile(path.join(installed.runnerDir, 'app', 'keep.txt'), 'utf8')) === 'kept',
    'reinstall keeps <runner>/app'
  );

  // Identity, chrome and icon come from the Expo config.
  const launch = await runnerAppArguments(project, installed.runnerDir);
  const args = launch.args;
  const value = (/** @type {string} */ flag) => args[args.indexOf(flag) + 1];
  ok(value('--app-id') === 'org.rnqnx.routerexample', 'app id from extra.rnqnx.appId');
  ok(value('--app-name') === 'Router Example', 'name from expo.name');
  ok(value('--component-name') === 'RNQnxPlayground', 'component from extra.rnqnx');
  ok(value('--window-controls') === 'macos', 'controls from extra.rnqnx.window');
  ok(value('--title-bar-style') === 'default', 'title bar style from extra.rnqnx.window');
  ok(value('--window-size') === '1280x800', 'initial size from extra.rnqnx.window');
  ok(value('--window-icon') === `${installed.runnerDir}/app/icon.png`, 'icon copied beside runner');
  ok(
    value('--app-requirements') === `${installed.runnerDir}/app/rnqnx-app.json`,
    'runner preflight reads the app requirements'
  );

  // The remote command quotes every word.
  ok(shellQuote("Bob's Notes") === `'Bob'\\''s Notes'`, 'quotes a single quote');
  const remote = runnerLaunchScript(
    installed.runnerDir,
    ['--app-name', 'Notes Renamed'],
    'http://192.168.2.1:8081'
  );
  ok(
    remote.includes(
      `${installed.runnerDir}/run-runner.sh --replace --dev-server http://192.168.2.1:8081 --app-name 'Notes Renamed'`
    ) && remote.startsWith('nohup '),
    'launch script'
  );
  assert.throws(() => runnerLaunchScript('relative/dir', [], undefined), /absolute directory/);
  checks++;

  // prepareRunnerApp reads the board's descriptor, checks it and copies the
  // payload. A runner built for another React Native refuses the app.
  const prepared = await prepareRunnerApp({
    root: project,
    runnerDir: installed.runnerDir,
    device: 'qnxuser@192.168.2.2',
  });
  ok(prepared.runner === 'qnx-test-runner', 'runner descriptor read from the board');
  const requirements = JSON.parse(
    await readFile(path.join(installed.runnerDir, 'app', 'rnqnx-app.json'), 'utf8')
  );
  ok(requirements.reactNative === reactNative, 'rnqnx-app.json copied');
  ok(
    (await readFile(path.join(installed.runnerDir, 'app', 'icon.png'))).equals(
      await readFile(prepared.icon)
    ),
    'icon copied'
  );
  await writeFile(
    path.join(installed.runnerDir, 'rnqnx-runtime.json'),
    JSON.stringify({
      ...JSON.parse(await readFile(path.join(stage, 'rnqnx-runtime.json'), 'utf8')),
      versions: { reactNative: '0.1.0', sdp: '8.0.5' },
    })
  );
  await assert.rejects(
    prepareRunnerApp({ root: project, runnerDir: installed.runnerDir, device: 'qnxuser@h' }),
    /cannot load this app[\s\S]*React Native\s+runner 0\.1\.0/
  );
  checks++;

  // project dev --runner --dry-run: Expo CLI is the Metro server.
  const log = console.log;
  /** @type {string[]} */
  const lines = [];
  console.log = (/** @type {string} */ line) => lines.push(line);
  try {
    await devMain([
      '--project',
      project,
      '--device',
      'qnxuser@192.168.2.2',
      '--runner',
      installed.runnerDir,
      '--host-address',
      '192.168.2.1',
      '--dry-run',
    ]);
  } finally {
    console.log = log;
  }
  const plan = JSON.parse(lines.join('\n'));
  ok(plan.metro.server === 'expo start', 'Expo CLI runs Metro for an Expo app');
  ok(plan.app.appId === 'org.rnqnx.routerexample', 'plan names the app');
  ok(
    plan.ssh.args
      .at(-1)
      .includes('--dev-server http://192.168.2.1:8081 --app-id org.rnqnx.routerexample'),
    'plan launches the runner with the app identity'
  );
  await assert.rejects(
    devMain(['--device', 'qnxuser@h', '--runner', '/x', '--launcher', '/y', '--dry-run']),
    /not both/
  );
  checks++;
  console.log(
    `runner install and launch: ${checks} checks passed (stand-in ssh, synthetic runner)`
  );
} finally {
  process.env.PATH = savedPath;
  await rm(temporary, { recursive: true, force: true });
}
