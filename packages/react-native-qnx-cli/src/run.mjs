import { spawn } from 'node:child_process';
import { existsSync } from 'node:fs';
import { cp, lstat, mkdir, mkdtemp, readFile, realpath, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { buildNativeMain } from './build-native.mjs';
import { launchCommand } from './dev-server.mjs';
import { loadExpoConfig } from './expo-config.mjs';
import { nativeConfiguration, prepareNativeMain } from './prepare-native.mjs';
import { writeAppRequirements } from './analyze.mjs';
import { launchCheck } from './runner-tools.mjs';

// `node --run qnx` in an app calls this. It walks the steps from config to
// launch, runs each one the host can do, and stops at the first one that needs
// something the host lacks (a bundle, the SDP, the board). It never reports a
// step it did not run as done.

export const NEEDS_DEVICE_EXIT = 3;

const help = `React Native QNX - build, deploy and launch an Expo app on QNX
  project run --project <directory> [--platform qnx|marathon] [--device <user@host>]
              [--launcher <remote script>] [--identity <ssh key>] [--known-hosts <file>]
              [--runtime <rnqnx-runtime.json>] [--dry-run]

--runtime names the prebuilt runner you launch on. Before anything is built or
copied, the runner and the bundle are compared on React Native version, Hermes
bytecode version and Nitro ABI; a mismatch prints both sides and exits 1.
It also writes build/<platform>/rnqnx-app.json, the modules the app needs; the
native runner checks it against its own rnqnx-runtime.json before running the
bundle.
With --runtime the native-build step is skipped: the runner is already built.
Without it the app's own native build is used and no comparison is needed.

Steps: config -> bundle -> native-descriptor -> native-build -> deploy -> launch.
Deploy copies the app payload (executable, staged bundle, icons, the Hermes
library, or for --runtime the bundle and rnqnx-app.json) into the directory
that holds --launcher, then the launch step runs <launcher> --replace on the
board: the app quits any running copy of itself first, so a run never leaves
two windows.
Fast Refresh: build with RNQNX_ENABLE_DEV_SUPPORT=ON, then project dev (or project start).
Exit 0 when every step ran, 3 when a step needs the board, the SDP or a
bundle first (the output names the command), 1 on failure.
--dry-run lists the steps and the launch command as JSON and runs none of them.
`;

/** @typedef {{step: string, status: 'done'|'needs bundle'|'needs SDP'|'needs device'|'not run'|'failed', detail: string}} RunStep */

/** @param {string} file */
async function isFile(file) {
  try {
    const stat = await lstat(file);
    return stat.isFile() && !stat.isSymbolicLink();
  } catch {
    return false;
  }
}

/** Swallow a subcommand's JSON report; run prints its own step table. */
async function quietly(/** @type {() => Promise<number>} */ run) {
  const log = console.log;
  console.log = () => {};
  try {
    return await run();
  } finally {
    console.log = log;
  }
}

/** What the launch step runs on the board: the launcher with --replace, so the
 * app quits any running copy of itself first.
 * @param {{device: string, launcher: string, identity?: string, knownHosts?: string}} options */
export function launchStepDetail(options) {
  const args = launchCommand(options).map((arg) => (/[\s<>&]/.test(arg) ? `'${arg}'` : arg));
  return `The launch step will run: ssh ${args.join(' ')}`;
}

const DEVICE = /^[A-Za-z0-9_][A-Za-z0-9._-]*@[A-Za-z0-9_[][A-Za-z0-9.:_[\]-]*$/;

/** ssh arguments shared by the deploy push and the launch, minus the remote
 * command. The device string is validated the same way launchCommand does.
 * @param {{device: string, identity?: string, knownHosts?: string}} options */
function sshBaseArgs(options) {
  if (!DEVICE.test(options.device)) throw new Error('--device must be user@host.');
  const args = ['-o', 'BatchMode=yes', '-o', 'ConnectTimeout=10'];
  if (options.identity) args.push('-i', options.identity);
  if (options.knownHosts) args.push('-o', `UserKnownHostsFile=${options.knownHosts}`);
  return args;
}

/** Copy the deploy payload into a fresh staging directory.
 * @param {{root: string, platform: string, appId: string, runtime: boolean,
 *   bundle: string, requirementsFile?: string, descriptorPath: string}} plan */
async function stageDeployPayload(plan) {
  const staging = await mkdtemp(path.join(os.tmpdir(), 'rnqnx-deploy-'));
  try {
    if (plan.runtime) {
      // The prebuilt runner is already on the board; it reads the staged
      // bundle and the module requirements next to its executable.
      await writeFile(path.join(staging, 'app.bundle.js'), await readFile(plan.bundle));
      if (plan.requirementsFile)
        await cp(plan.requirementsFile, path.join(staging, 'rnqnx-app.json'));
      if (await isFile(plan.descriptorPath))
        await cp(plan.descriptorPath, path.join(staging, 'native-app.json'));
    } else {
      // The consumer build stages executable, app.bundle.js, icons/ and the
      // Hermes library the binary links into build/<platform>/native/consumer/.
      const consumerDir = path.join(
        plan.root,
        'build',
        plan.platform,
        'native',
        'consumer',
        plan.platform,
        plan.appId
      );
      const stat = await lstat(consumerDir).catch(() => null);
      if (!stat?.isDirectory())
        throw new Error(`Consumer payload missing at ${path.relative(plan.root, consumerDir)}.`);
      await cp(consumerDir, staging, { recursive: true });
    }
    return staging;
  } catch (error) {
    await rm(staging, { recursive: true, force: true });
    throw error;
  }
}

/** Push the staged payload into the launcher's directory on the board.
 * @param {{device: string, identity?: string, knownHosts?: string}} options
 * @param {string} staging @param {string} remoteDir */
async function pushPayload(options, staging, remoteDir) {
  const remote = `mkdir -p '${remoteDir}' && tar -xzf - -C '${remoteDir}'`;
  const tar = spawn('tar', ['-czf', '-', '-C', staging, '.'], {
    stdio: ['ignore', 'pipe', 'inherit'],
    // bsdtar on macOS otherwise adds AppleDouble ._ entries the board cannot use.
    env: { ...process.env, COPYFILE_DISABLE: '1' },
  });
  const ssh = spawn('ssh', [...sshBaseArgs(options), '--', options.device, remote], {
    stdio: ['pipe', 'inherit', 'inherit'],
  });
  tar.stdout.pipe(ssh.stdin);
  const [tarCode, sshCode] = await Promise.all([
    new Promise((resolve) => tar.on('close', (code) => resolve(code ?? 1))),
    new Promise((resolve) => ssh.on('close', (code) => resolve(code ?? 1))),
  ]);
  if (tarCode !== 0 || sshCode !== 0)
    throw new Error(
      `deploy to ${options.device}:${remoteDir} failed (tar ${tarCode}, ssh ${sshCode})`
    );
}

/** Run the launch command on the board and wait for ssh to return.
 * @param {{device: string, launcher: string, identity?: string, knownHosts?: string}} options */
async function runLaunch(options) {
  const code = await new Promise((resolve, reject) => {
    const child = spawn('ssh', launchCommand(options), {
      stdio: ['ignore', 'inherit', 'inherit'],
    });
    child.on('error', reject);
    child.on('close', (c) => resolve(c ?? 1));
  });
  if (code !== 0) throw new Error(`launch on ${options.device} failed (ssh exit ${code})`);
}

/**
 * @param {{project: string, platform?: string, runtime?: string, device?: string, launcher?: string, identity?: string, knownHosts?: string, env?: NodeJS.ProcessEnv}} options
 * @returns {Promise<{steps: RunStep[], exitCode: number}>}
 */
export async function runProject(options) {
  const platform = options.platform ?? 'qnx';
  if (!['qnx', 'marathon'].includes(platform)) throw new Error('Use --platform qnx or marathon.');
  const env = options.env ?? process.env;
  const root = await realpath(path.resolve(options.project));
  /** @type {RunStep[]} */
  const steps = [];
  const stop = (/** @type {RunStep} */ step) => {
    steps.push(step);
    const rest = ['bundle', 'native-descriptor', 'native-build', 'deploy', 'launch'];
    for (const name of rest.slice(rest.indexOf(step.step) + 1))
      steps.push({ step: name, status: 'not run', detail: `waits for ${step.step}` });
    return { steps, exitCode: NEEDS_DEVICE_EXIT };
  };

  const expo = await loadExpoConfig(root);
  steps.push({
    step: 'config',
    status: 'done',
    detail: `${expo.exp.name} from ${expo.files.join(', ')} via @expo/config ${expo.loader.version}`,
  });

  const hbc = path.join(root, `build/${platform}/app.bundle.hbc`);
  const js = path.join(root, `build/${platform}/app.bundle.js`);
  // Use whichever bundle was produced last; a stale .hbc must not shadow a
  // newer .js (or the other way round).
  const candidates = [];
  for (const file of [hbc, js])
    if (await isFile(file)) candidates.push({ file, mtime: (await lstat(file)).mtimeMs });
  candidates.sort((a, b) => b.mtime - a.mtime);
  const bundle = candidates[0]?.file ?? null;
  if (!bundle)
    return stop({
      step: 'bundle',
      status: 'needs bundle',
      detail: `No build/${platform}/app.bundle.{hbc,js}. Run: rnqnx project bundle --project . --platform ${platform}`,
    });
  steps.push({ step: 'bundle', status: 'done', detail: path.relative(root, bundle) });

  // A prebuilt runner is a fixed native host. Compare it with this bundle
  // before the descriptor, build or copy steps spend any time.
  if (options.runtime) {
    const checked = await launchCheck({ runtime: options.runtime, project: root, bundle });
    steps.push({
      step: 'runner-check',
      status: 'done',
      detail:
        `runner ${checked.runner} matches this app on ${checked.compared} of 3 fields` +
        (checked.notChecked.length ? `; not checked: ${checked.notChecked.join(' ')}` : ''),
    });
  }

  // native-app.json is generated by this command. When the only change is a
  // rebuilt bundle (path or hash), replace it; any other difference (app
  // identity, window settings) still stops prepare-native.
  const descriptorPath = path.join(root, `build/${platform}/native-app.json`);
  if (await isFile(descriptorPath)) {
    const current = JSON.parse(await readFile(descriptorPath, 'utf8'));
    const { configuration: wanted } = await nativeConfiguration(
      root,
      platform,
      path.relative(root, bundle)
    );
    // The icon set and tile label are regenerated with the descriptor; compare
    // only the fields nativeConfiguration computes.
    const {
      bundle: _b1,
      bundleSha256: _h1,
      shortName: _s1,
      icon: _i1,
      labelFit: _l1,
      ...currentRest
    } = current;
    const { bundle: _b2, bundleSha256: _h2, ...wantedRest } = wanted;
    if (
      JSON.stringify(currentRest) === JSON.stringify(wantedRest) &&
      (current.bundle !== wanted.bundle || current.bundleSha256 !== wanted.bundleSha256)
    )
      await rm(descriptorPath);
  }
  // prepare-native always generates the icon set. It finds rnqnx_identity_tool
  // itself (and builds it when missing); pass on the one named in env.
  const identityTool = env.RNQNX_IDENTITY_TOOL;
  await quietly(() =>
    prepareNativeMain([
      '--project',
      root,
      '--platform',
      platform,
      '--bundle',
      path.relative(root, bundle),
      ...(identityTool ? ['--identity-tool', identityTool] : []),
    ])
  );
  const { configuration } = await nativeConfiguration(root, platform, path.relative(root, bundle));
  steps.push({
    step: 'native-descriptor',
    status: 'done',
    detail: `build/${platform}/native-app.json and icon set for ${configuration.appId}`,
  });

  if (options.runtime) {
    // The prebuilt runner reads this next to its executable and refuses the
    // app, before running it, when it lacks a module the app needs.
    const requirementsFile = path.join(root, `build/${platform}/rnqnx-app.json`);
    await writeAppRequirements(root, platform, requirementsFile);
    steps.push({
      step: 'runner-requirements',
      status: 'done',
      detail: `${path.relative(root, requirementsFile)}; deploy copies it next to the runner executable`,
    });
    steps.push({
      step: 'native-build',
      status: 'not run',
      detail: 'a prebuilt runner was given with --runtime; there is nothing to build',
    });
  } else {
    if (platform === 'qnx' && (!env.QNX_HOST || !env.QNX_TARGET))
      return stop({
        step: 'native-build',
        status: 'needs SDP',
        detail:
          'QNX_HOST and QNX_TARGET are not set. Source the SDP environment' +
          (existsSync(path.join(path.dirname(fileURLToPath(import.meta.url)), 'runner.mjs'))
            ? ', or download a prebuilt development runner: rnqnx runner fetch --help.'
            : '.'),
      });
    await quietly(() => buildNativeMain(['--project', root, '--platform', platform]));
    steps.push({ step: 'native-build', status: 'done', detail: `build/${platform}/native` });
  }

  if (!options.device)
    return stop({
      step: 'deploy',
      status: 'needs device',
      detail: 'No --device given. Connect the board and pass --device <host>.',
    });
  if (!options.launcher)
    return stop({
      step: 'deploy',
      status: 'needs device',
      detail:
        'Deploy needs --launcher <remote script>; the payload is copied into ' +
        "the script's directory, which is where the guarded run-app.sh looks for it.",
    });

  const remoteDir = path.posix.dirname(options.launcher);
  if (remoteDir === '/' || remoteDir === '.')
    return stop({
      step: 'deploy',
      status: 'needs device',
      detail: `--launcher must sit inside the app directory on the board, not ${options.launcher}.`,
    });

  let staging;
  try {
    staging = await stageDeployPayload({
      root,
      platform,
      appId: configuration.appId,
      runtime: Boolean(options.runtime),
      bundle,
      requirementsFile: options.runtime
        ? path.join(root, `build/${platform}/rnqnx-app.json`)
        : undefined,
      descriptorPath,
    });
    await pushPayload(options, staging, remoteDir);
  } catch (error) {
    steps.push({
      step: 'deploy',
      status: 'failed',
      detail: error instanceof Error ? error.message : String(error),
    });
    steps.push({ step: 'launch', status: 'not run', detail: 'deploy failed' });
    return { steps, exitCode: 1 };
  } finally {
    if (staging) await rm(staging, { recursive: true, force: true });
  }
  steps.push({
    step: 'deploy',
    status: 'done',
    detail: `payload copied to ${options.device}:${remoteDir}`,
  });

  try {
    await runLaunch({ ...options, device: options.device, launcher: options.launcher });
  } catch (error) {
    steps.push({
      step: 'launch',
      status: 'failed',
      detail: error instanceof Error ? error.message : String(error),
    });
    return { steps, exitCode: 1 };
  }
  steps.push({
    step: 'launch',
    status: 'done',
    detail: launchStepDetail({ ...options, device: options.device, launcher: options.launcher }),
  });
  return { steps, exitCode: 0 };
}

/** @param {string[]} argv */
export async function runMain(argv) {
  const { values, positionals } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      project: { type: 'string' },
      platform: { type: 'string' },
      runtime: { type: 'string' },
      device: { type: 'string' },
      launcher: { type: 'string' },
      identity: { type: 'string' },
      'known-hosts': { type: 'string' },
      'dry-run': { type: 'boolean' },
    },
  });
  if (values.help) {
    console.log(help);
    return 0;
  }
  if (positionals.length) throw new Error('project run accepts no positional arguments.');
  if (values['dry-run']) {
    const platform = values.platform ?? 'qnx';
    if (!['qnx', 'marathon'].includes(platform)) throw new Error('Use --platform qnx or marathon.');
    const launch =
      values.device && values.launcher
        ? {
            executable: 'ssh',
            args: launchCommand({
              device: values.device,
              launcher: values.launcher,
              identity: values.identity,
              knownHosts: values['known-hosts'],
            }),
          }
        : null;
    console.log(
      JSON.stringify(
        {
          action: 'dry-run',
          project: values.project ?? '.',
          platform,
          runtime: values.runtime ?? null,
          steps: [
            'config',
            'bundle',
            ...(values.runtime ? ['runner-check'] : []),
            'native-descriptor',
            'native-build',
            'deploy',
            'launch',
          ],
          deployDir: values.device && values.launcher ? path.posix.dirname(values.launcher) : null,
          launch,
        },
        null,
        2
      )
    );
    return 0;
  }
  const { steps, exitCode } = await runProject({
    project: values.project ?? '.',
    platform: values.platform,
    runtime: values.runtime,
    device: values.device,
    launcher: values.launcher,
    identity: values.identity,
    knownHosts: values['known-hosts'],
  });
  for (const { step, status, detail } of steps)
    console.log(`${step.padEnd(18)} ${status.padEnd(13)} ${detail}`);
  if (exitCode === NEEDS_DEVICE_EXIT)
    console.log('\nStopped before launch. Nothing above marked "not run" happened.');
  return exitCode;
}
