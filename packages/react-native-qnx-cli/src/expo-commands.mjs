import { randomBytes } from 'node:crypto';
import { lstat, readFile, readdir, realpath, rename, rm } from 'node:fs/promises';
import path from 'node:path';
import { parseArgs } from 'node:util';
import { createProjectMain } from './create-project.mjs';
import { devMain, startMain } from './dev-server.mjs';
import { resolveDevice } from './devices.mjs';
import { loadExpoConfig } from './expo-config.mjs';
import { quietly, refreshNativeDescriptor } from './native-descriptor.mjs';
import { projectMain } from './project.mjs';
import { projectPath } from './project-path.mjs';
import { NEEDS_DEVICE_EXIT, runMain } from './run.mjs';
import { runDesktopMain } from './run-desktop.mjs';

// Expo-style commands for an app: create, prebuild, run <platform> and start.
//
// Expo CLI cannot run `expo prebuild --platform qnx` or `expo run:qnx`: its
// platform list is fixed in @expo/platforms and its run commands are a closed
// switch (docs/adr/0026-expo-commands-for-out-of-tree-platforms.md). Like
// expo-desktop (`expo-desktop prebuild`, `node --run macos`) and Legend Spark
// (`npm create @legendapp/spark`, `npm run macos`), the platform ships these as
// its own commands and the created app calls them from package.json scripts.
// iOS, Android and web keep using Expo CLI unchanged.

export const PLATFORMS = Object.freeze(['qnx', 'marathon']);

/** Files prebuild generates below build/<platform>/; --clean removes only these. */
export const GENERATED = Object.freeze([
  'app.bundle.js',
  'app.bundle.hbc',
  'native-app.json',
  'icons',
  'rnqnx-app.json',
  'expo-modules',
]);

const prebuildHelp = `React Native QNX - generate the native project for an Expo app
  rnqnx prebuild [--platform qnx|marathon] [--project .] [--clean]
                 [--no-bundle] [--arch aarch64|x86_64] [--identity-tool <path>]
                 [--dry-run]

The QNX and Marathon counterpart of npx expo prebuild. It resolves app.json or
app.config.js/ts through @expo/config, config plugins included, then writes
build/<platform>/ (generated; keep it out of git):

  app.bundle.js     production Metro bundle (--no-bundle keeps the existing one)
  native-app.json   app id, name, component, window chrome, bundle hash,
                    Nitro and Expo modules
  icons/            the icon set, from expo.icon or extra.rnqnx.icon
  expo-modules/     CMake link files for Expo modules that declare qnx support
                    (qnx only, apps that depend on expo)

The app name (extra.rnqnx.shortName, else expo.name) must fit the launcher
tile on one line; prebuild fails with the measured overflow instead of
truncating. A second run with the same config changes no file. --clean removes
the generated files above first, like expo prebuild --clean. Nothing is
installed, built with the SDP, copied to a board or launched.
`;

const runHelp = `React Native QNX - run an Expo app on a board
  rnqnx run [qnx|marathon] --device <user@host> (--runner <board dir> | --launcher <remote script>)
            [--project .] [--port 8081] [--metro expo|rnqnx] [--host-address <addr>]
            [--identity <ssh key>] [--known-hosts <file>] [--reset-cache] [--dry-run]
  rnqnx run [qnx|marathon] --release --device <user@host> --launcher <remote script>
            [--runtime <rnqnx-runtime.json>] [--project .] [--identity-tool <path>] [...]
  rnqnx run:qnx ...   same as rnqnx run qnx
  rnqnx run desktop   preview on this computer, no board or SDP (run desktop --help)

The counterpart of npx expo run:ios. The platform defaults to qnx.
--device takes user@host or a name saved with "rnqnx devices add", and defaults
to RNQNX_DEVICE, then to the saved default. --runner defaults to the runner
saved with the device, then to RNQNX_RUNNER_DIR, so an app can keep
"qnx": "rnqnx run qnx" in package.json.

Development (default): starts Metro (Expo CLI when the app depends on expo)
and launches the development client on the board with Fast Refresh. --runner
is a prebuilt runner that "rnqnx runner install" put on the board; the app's
id, name, icon and window chrome are passed to it from the Expo config.
--launcher is a launcher next to your own RNQNX_ENABLE_DEV_SUPPORT=ON build.

--release runs prebuild (bundle, native-app.json, icons), then builds with
the SDP (or checks the bundle against a prebuilt runner given with --runtime),
copies the app to the directory of --launcher and launches it.

Exit 3 means a step needs the board, the SDP or a runner first; the output
names it. --dry-run prints the plan as JSON and changes nothing.
`;

const createHelp = `React Native QNX - create an Expo app for QNX
  rnqnx create <directory> [--app-id org.example.notes] [--name Notes]
               [--component-name main] [--template qnx-router] [--with-marathon]
               [--packages registry|vendor] [--dry-run]

Same as npm create @rn-qnx/app. --name defaults to the directory name and
--app-id to org.example.<directory name>. --packages registry depends on the published
@rn-qnx packages; vendor packs them from this CLI into vendor/. The default is
vendor in a source checkout and registry otherwise. Nothing is installed.
`;

/** @param {string | undefined} value */
function platformOf(value) {
  const platform = value ?? 'qnx';
  if (!PLATFORMS.includes(platform)) throw new Error('Use platform qnx or marathon.');
  return platform;
}

/** @param {string} file */
async function exists(file) {
  try {
    await lstat(file);
    return true;
  } catch (error) {
    if (error instanceof Error && 'code' in error && error.code === 'ENOENT') return false;
    throw error;
  }
}

/** @param {string} a @param {string} b */
async function sameBytes(a, b) {
  const [left, right] = await Promise.all([readFile(a), readFile(b)]);
  return left.equals(right);
}

/** Bundle into a fresh file, then keep the existing bundle when the bytes
 * match, so an unchanged app keeps its bundle's inode and mtime.
 * @param {string} root @param {string} platform @returns {Promise<'created'|'replaced'|'unchanged'>} */
async function bundleInPlace(root, platform) {
  const target = await projectPath(root, `build/${platform}/app.bundle.js`, true);
  const staged = `build/${platform}/.prebuild-${randomBytes(6).toString('hex')}.js`;
  const stagedPath = path.join(root, staged);
  try {
    const code = await quietly(() =>
      projectMain(['bundle', '--project', root, '--platform', platform, '--out', staged])
    );
    if (code !== 0) throw new Error(`Metro exited with ${code} while bundling for ${platform}.`);
    if (await exists(target)) {
      const stat = await lstat(target);
      if (stat.isSymbolicLink() || !stat.isFile())
        throw new Error(`build/${platform}/app.bundle.js must be a regular file.`);
      if (await sameBytes(target, stagedPath)) return 'unchanged';
      await rename(stagedPath, target);
      return 'replaced';
    }
    await rename(stagedPath, target);
    return 'created';
  } finally {
    await rm(stagedPath, { force: true });
  }
}

/** @param {string} root */
async function dependsOnExpo(root) {
  const manifest = JSON.parse(await readFile(path.join(root, 'package.json'), 'utf8'));
  return Boolean(manifest.dependencies?.expo ?? manifest.devDependencies?.expo);
}

/**
 * The prebuild plan, in order. Each step is run by `prebuild` unless dryRun.
 * @param {{project: string, platform?: string, clean?: boolean, bundle?: boolean, arch?: string}} options
 */
export async function planPrebuild(options) {
  const platform = platformOf(options.platform);
  if (options.arch !== undefined && !['aarch64', 'x86_64'].includes(options.arch))
    throw new Error('Use --arch aarch64 or x86_64.');
  if (options.clean && options.bundle === false)
    throw new Error('--clean deletes the bundle that --no-bundle keeps; use one of them.');
  const root = await realpath(path.resolve(options.project));
  const expo = await loadExpoConfig(root);
  const steps = [];
  if (options.clean)
    steps.push({ step: 'clean', files: GENERATED.map((f) => `build/${platform}/${f}`) });
  steps.push({ step: 'config', detail: `${expo.exp.name} from ${expo.files.join(', ')}` });
  steps.push({
    step: 'bundle',
    detail:
      options.bundle === false ? 'keep the existing bundle' : `build/${platform}/app.bundle.js`,
  });
  steps.push({ step: 'native-descriptor', detail: `build/${platform}/native-app.json and icons/` });
  const expoModules = platform === 'qnx' && (await dependsOnExpo(root));
  steps.push({
    step: 'expo-modules',
    detail: expoModules ? 'build/qnx/expo-modules' : 'skipped: qnx apps that depend on expo only',
  });
  return { root, platform, arch: options.arch ?? 'aarch64', steps, expoModules };
}

/**
 * Run prebuild. Returns the per-step outcome.
 * @param {{project: string, platform?: string, clean?: boolean, bundle?: boolean,
 *   arch?: string, identityTool?: string}} options
 */
export async function prebuild(options) {
  const plan = await planPrebuild(options);
  const { root, platform } = plan;
  /** @type {{step: string, status: string, detail: string}[]} */
  const results = [];
  if (options.clean) {
    for (const file of GENERATED) {
      const target = await projectPath(root, `build/${platform}/${file}`);
      await rm(target, { recursive: true, force: true });
    }
    // Staging left by an interrupted prebuild or project bundle.
    const directory = path.join(root, 'build', platform);
    const entries = (await exists(directory)) ? await readdir(directory) : [];
    for (const name of entries)
      if (name.startsWith('.prebuild-') || name.startsWith('.rnqnx-bundle-'))
        await rm(await projectPath(root, `build/${platform}/${name}`), {
          recursive: true,
          force: true,
        });
    results.push({ step: 'clean', status: 'done', detail: `generated files in build/${platform}` });
  }
  if (options.bundle === false) {
    const existing = path.join(root, `build/${platform}/app.bundle.js`);
    if (!(await exists(existing)))
      throw new Error(`--no-bundle needs build/${platform}/app.bundle.js; run without it first.`);
    results.push({ step: 'bundle', status: 'kept', detail: `build/${platform}/app.bundle.js` });
  } else {
    const outcome = await bundleInPlace(root, platform);
    results.push({ step: 'bundle', status: outcome, detail: `build/${platform}/app.bundle.js` });
  }
  const { configuration } = await refreshNativeDescriptor({
    root,
    platform,
    bundle: `build/${platform}/app.bundle.js`,
    identityTool: options.identityTool ?? process.env.RNQNX_IDENTITY_TOOL,
  });
  results.push({
    step: 'native-descriptor',
    status: 'done',
    detail: `build/${platform}/native-app.json for ${configuration.appId} (${configuration.displayName})`,
  });
  if (plan.expoModules) {
    // Loaded here: Expo module discovery needs the app's installed expo.
    const { main: expoQnxMain } = await import('../../expo-qnx/src/cli.mjs');
    try {
      await quietly(() =>
        expoQnxMain([
          'prepare',
          '--project',
          root,
          '--arch',
          plan.arch,
          '--out',
          'build/qnx/expo-modules',
        ])
      );
    } catch (error) {
      const message = error instanceof Error ? error.message : String(error);
      // expo-qnx prepare never overwrites: changed modules mean changed files.
      if (!message.includes('choose a new --out')) throw error;
      throw new Error(
        `${message}\nThe Expo module link files changed. Run rnqnx prebuild --clean to regenerate them.`
      );
    }
    results.push({ step: 'expo-modules', status: 'done', detail: 'build/qnx/expo-modules' });
  } else {
    results.push({
      step: 'expo-modules',
      status: 'skipped',
      detail: platform === 'qnx' ? 'the app does not depend on expo' : 'qnx only',
    });
  }
  return { root, platform, results };
}

/** @param {string[]} argv */
export async function prebuildMain(argv) {
  const { values, positionals } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      project: { type: 'string' },
      platform: { type: 'string', short: 'p' },
      clean: { type: 'boolean' },
      'no-bundle': { type: 'boolean' },
      arch: { type: 'string' },
      'identity-tool': { type: 'string' },
      'dry-run': { type: 'boolean' },
    },
  });
  if (values.help) {
    console.log(prebuildHelp);
    return 0;
  }
  if (positionals.length) throw new Error('prebuild accepts no positional arguments.');
  const options = {
    project: values.project ?? '.',
    platform: values.platform,
    clean: values.clean,
    bundle: !values['no-bundle'],
    arch: values.arch,
    identityTool: values['identity-tool'],
  };
  if (values['dry-run']) {
    const { root, platform, steps } = await planPrebuild(options);
    console.log(
      JSON.stringify({ action: 'dry-run', command: 'prebuild', root, platform, steps }, null, 2)
    );
    return 0;
  }
  const { platform, results } = await prebuild(options);
  for (const { step, status, detail } of results)
    console.log(`${step.padEnd(18)} ${status.padEnd(10)} ${detail}`);
  console.log(`\nbuild/${platform} is ready. Next: rnqnx run ${platform} --device <user@host> ...`);
  return 0;
}

/** @param {string[]} argv arguments after `run` or `run:<platform>` @param {string} [fixed]
 * @param {NodeJS.ProcessEnv} [env] */
export async function expoRunMain(argv, fixed, env = process.env) {
  // The host preview takes its own options: it has no board, SDP or launcher.
  if (!fixed && argv[0] === 'desktop') return runDesktopMain(argv.slice(1), { env });
  const { values, positionals } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      project: { type: 'string' },
      device: { type: 'string', short: 'd' },
      runner: { type: 'string' },
      launcher: { type: 'string' },
      runtime: { type: 'string' },
      release: { type: 'boolean' },
      port: { type: 'string' },
      metro: { type: 'string' },
      'host-address': { type: 'string' },
      identity: { type: 'string' },
      'known-hosts': { type: 'string' },
      'identity-tool': { type: 'string' },
      'reset-cache': { type: 'boolean' },
      'dry-run': { type: 'boolean' },
    },
  });
  if (values.help) {
    console.log(runHelp);
    return 0;
  }
  if (positionals.length > (fixed ? 0 : 1))
    throw new Error('run takes one platform: qnx, marathon or desktop.');
  const platform = platformOf(fixed ?? positionals[0]);
  const project = values.project ?? '.';
  const board = await resolveDevice(values.device ?? env.RNQNX_DEVICE, {
    env,
    interactive: Boolean(process.stdin.isTTY && process.stdout.isTTY) && !values['dry-run'],
  });
  const device = board?.host;
  // A saved board names its own runner; RNQNX_RUNNER_DIR covers the others.
  const runner =
    values.runner ?? (values.launcher ? undefined : (board?.runner ?? env.RNQNX_RUNNER_DIR));
  /** @param {string} flag @param {string | undefined} value */
  const opt = (flag, value) => (value === undefined ? [] : [flag, value]);
  const ssh = [
    ...opt('--identity', values.identity ?? board?.identity),
    ...opt('--known-hosts', values['known-hosts'] ?? board?.knownHosts),
  ];

  if (values.release) {
    for (const flag of /** @type {const} */ (['port', 'metro', 'host-address', 'reset-cache']))
      if (values[flag] !== undefined)
        throw new Error(`--${flag} is a development option; it does not apply with --release.`);
    if (values.runner !== undefined)
      throw new Error('--release deploys next to --launcher; use --runtime for a prebuilt runner.');
    const args = [
      '--project',
      project,
      '--platform',
      platform,
      ...opt('--runtime', values.runtime),
      ...opt('--device', device),
      ...opt('--launcher', values.launcher),
      ...opt('--identity-tool', values['identity-tool']),
      ...ssh,
    ];
    if (values['dry-run']) {
      const plan = await planPrebuild({ project, platform });
      let runPlan = '';
      const log = console.log;
      console.log = (/** @type {string} */ text) => (runPlan += text);
      try {
        await runMain([...args, '--dry-run']);
      } finally {
        console.log = log;
      }
      console.log(
        JSON.stringify(
          {
            action: 'dry-run',
            command: 'run',
            mode: 'release',
            platform,
            prebuild: plan.steps,
            run: JSON.parse(runPlan),
          },
          null,
          2
        )
      );
      return 0;
    }
    const { results } = await prebuild({
      project,
      platform,
      identityTool: values['identity-tool'] ?? env.RNQNX_IDENTITY_TOOL,
    });
    for (const { step, status, detail } of results)
      console.log(`${step.padEnd(18)} ${status.padEnd(13)} ${detail}`);
    return runMain(args);
  }

  if (values.runtime !== undefined)
    throw new Error(
      '--runtime applies with --release; the development client checks the runner itself.'
    );
  if (values['identity-tool'] !== undefined)
    throw new Error('--identity-tool applies with --release, where prebuild makes the icon set.');
  if (!device || (!runner && !values.launcher)) {
    console.error(
      [
        `rnqnx run ${platform} needs a board${device ? ' runner' : ''}.`,
        device
          ? ''
          : '  --device <user@host>   or set RNQNX_DEVICE, or save it: rnqnx devices add <name> <user@host>',
        '  --runner <board dir>   a prebuilt runner from: rnqnx runner install --target qnx-aarch64-pi400 --device <user@host>',
        '                         (or set RNQNX_RUNNER_DIR)',
        '  --launcher <script>    your own development build',
        'To preview on this computer instead: rnqnx run desktop',
        'To generate the native project without a board: rnqnx prebuild',
      ]
        .filter(Boolean)
        .join('\n')
    );
    return NEEDS_DEVICE_EXIT;
  }
  return devMain([
    '--project',
    project,
    '--platform',
    platform,
    '--device',
    device,
    ...opt('--runner', runner),
    ...opt('--launcher', values.launcher),
    ...opt('--port', values.port),
    // Expo CLI serves only the qnx platform; Marathon uses the rnqnx server.
    ...opt('--metro', values.metro ?? (platform === 'marathon' ? 'rnqnx' : undefined)),
    ...opt('--host-address', values['host-address']),
    ...ssh,
    ...(values['reset-cache'] ? ['--reset-cache'] : []),
    ...(values['dry-run'] ? ['--dry-run'] : []),
  ]);
}

/** `rnqnx start`: Metro with Fast Refresh for the development client.
 * @param {string[]} argv */
export async function expoStartMain(argv) {
  return startMain(argv);
}

/** org.example.<name> from a directory name. @param {string} name */
export function defaultAppId(name) {
  const segment = name
    .normalize('NFKD')
    .replace(/[^A-Za-z0-9]+/g, '_')
    .replace(/^[^A-Za-z]+/, '')
    .replace(/_+$/, '')
    .toLowerCase();
  if (!segment)
    throw new Error('Pass --app-id: no identifier can be made from the directory name.');
  return `org.example.${segment}`;
}

/** @param {string[]} argv */
export async function expoCreateMain(argv) {
  const { values, positionals, tokens } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    tokens: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      'app-id': { type: 'string' },
      name: { type: 'string' },
      'component-name': { type: 'string' },
      template: { type: 'string' },
      'with-marathon': { type: 'boolean' },
      packages: { type: 'string' },
      'dry-run': { type: 'boolean' },
    },
  });
  if (values.help || argv.length === 0) {
    console.log(createHelp);
    return 0;
  }
  if (positionals.length !== 1)
    throw new Error('Name one new directory: rnqnx create <directory>.');
  const directory = positionals[0];
  const base = path.basename(path.resolve(directory));
  const passthrough = tokens
    .filter((token) => token.kind === 'option' && !['help', 'app-id', 'name'].includes(token.name))
    .flatMap((token) =>
      token.kind === 'option'
        ? [token.rawName, ...(token.value === undefined ? [] : [token.value])]
        : []
    );
  return createProjectMain([
    '--project',
    directory,
    '--app-id',
    values['app-id'] ?? defaultAppId(base),
    '--name',
    values.name ?? base,
    ...passthrough,
  ]);
}
