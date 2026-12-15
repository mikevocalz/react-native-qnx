import { existsSync } from 'node:fs';
import { lstat, readFile, realpath, rm } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { buildNativeMain } from './build-native.mjs';
import {
  deployProjectPayload,
  launchDeployedProject,
  planProjectDeployment,
} from './run-deploy.mjs';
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
              [--runtime <rnqnx-runtime.json> | --input-lifecycle] [--qt-video] [--dry-run]

--input-lifecycle builds the native QNX app with React Native pointer dispatch.
--qt-video builds a native QNX media app and deploys its static media assets.
The guarded launcher and Qt Multimedia runtime must already be on the board.
A prebuilt runner must already include the input support the app needs.

--runtime names the prebuilt runner you launch on. Before anything is built or
copied, the runner and the bundle are compared on React Native version, Hermes
bytecode version and Nitro ABI; a mismatch prints both sides and exits 1.
It also writes build/<platform>/rnqnx-app.json, the modules the app needs; the
native runner checks it against its own rnqnx-runtime.json before running the
bundle.
With --runtime the native-build step is skipped: the runner is already built.
Without it the app's own native build is used and no comparison is needed.

Steps: config -> bundle -> native-descriptor -> native-build -> deploy -> launch.
Deploy copies the app payload into the directory of an existing executable
--launcher, then requests a detached <launcher> --replace on the board.
Exit 0 confirms deploy and SSH launch submission, not app startup.
Fast Refresh: build with RNQNX_ENABLE_DEV_SUPPORT=ON, then project dev (or project start).
Exit 3 when a step needs the board, the SDP or a bundle first (the output
names the command), 1 on failure.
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

/** @param {{platform?: string, runtime?: string, qtVideo?: boolean, inputLifecycle?: boolean}} options */
function checkNativeFeatures(options) {
  if (options.qtVideo && (options.runtime !== undefined || (options.platform ?? 'qnx') !== 'qnx'))
    throw new Error('--qt-video requires a native QNX build without --runtime.');
  if (
    options.inputLifecycle &&
    (options.runtime !== undefined || (options.platform ?? 'qnx') !== 'qnx')
  )
    throw new Error('--input-lifecycle requires a native QNX build without --runtime.');
}

/**
 * @param {{project: string, platform?: string, runtime?: string, qtVideo?: boolean, inputLifecycle?: boolean, device?: string, launcher?: string, identity?: string, knownHosts?: string, env?: NodeJS.ProcessEnv}} options
 * @returns {Promise<{steps: RunStep[], exitCode: number}>}
 */
export async function runProject(options) {
  checkNativeFeatures(options);
  const platform = options.platform ?? 'qnx';
  if (!['qnx', 'marathon'].includes(platform)) throw new Error('Use --platform qnx or marathon.');
  const deployment =
    options.device !== undefined && options.launcher !== undefined
      ? planProjectDeployment({ ...options, device: options.device, launcher: options.launcher })
      : null;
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
    await quietly(() =>
      buildNativeMain([
        '--project',
        root,
        '--platform',
        platform,
        ...(options.qtVideo ? ['--qt-video'] : []),
        ...(options.inputLifecycle ? ['--input-lifecycle'] : []),
      ])
    );
    steps.push({ step: 'native-build', status: 'done', detail: `build/${platform}/native` });
  }

  if (!deployment)
    return stop({
      step: 'deploy',
      status: 'needs device',
      detail: 'Pass --device <user@host> and --launcher <existing remote script> to deploy.',
    });

  try {
    await deployProjectPayload(deployment, {
      root,
      platform,
      appId: configuration.appId,
      bundle,
      requirementsFile: options.runtime
        ? path.join(root, `build/${platform}/rnqnx-app.json`)
        : undefined,
      descriptorPath,
    });
  } catch (error) {
    steps.push({
      step: 'deploy',
      status: 'failed',
      detail: error instanceof Error ? error.message : String(error),
    });
    steps.push({ step: 'launch', status: 'not run', detail: 'deploy failed' });
    return { steps, exitCode: 1 };
  }
  steps.push({
    step: 'deploy',
    status: 'done',
    detail: `payload copied to ${deployment.device}:${deployment.remoteDir}`,
  });

  try {
    await launchDeployedProject(deployment);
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
    detail: `sent ${options.launcher} --replace to ${deployment.device}; startup not checked`,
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
      'input-lifecycle': { type: 'boolean' },
      'qt-video': { type: 'boolean' },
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
    checkNativeFeatures({
      platform,
      runtime: values.runtime,
      inputLifecycle: values['input-lifecycle'],
      qtVideo: values['qt-video'],
    });
    if (!['qnx', 'marathon'].includes(platform)) throw new Error('Use --platform qnx or marathon.');
    const deployment =
      values.device !== undefined && values.launcher !== undefined
        ? planProjectDeployment({
            qtVideo: values['qt-video'],
            device: values.device,
            launcher: values.launcher,
            identity: values.identity,
            knownHosts: values['known-hosts'],
          })
        : null;
    console.log(
      JSON.stringify(
        {
          action: 'dry-run',
          project: values.project ?? '.',
          platform,
          runtime: values.runtime ?? null,
          inputLifecycle: !!values['input-lifecycle'],
          qtVideo: !!values['qt-video'],
          steps: [
            'config',
            'bundle',
            ...(values.runtime ? ['runner-check'] : []),
            'native-descriptor',
            'native-build',
            'deploy',
            'launch',
          ],
          deployDir: deployment?.remoteDir ?? null,
          launch: deployment ? { executable: 'ssh', args: deployment.launch } : null,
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
    inputLifecycle: values['input-lifecycle'],
    qtVideo: values['qt-video'],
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
