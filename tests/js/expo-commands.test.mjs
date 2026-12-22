import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import {
  lstat,
  mkdir,
  mkdtemp,
  readFile,
  readdir,
  realpath,
  rm,
  utimes,
  writeFile,
} from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { PassThrough } from 'node:stream';
import { cliEntry, createArguments } from '../../packages/create-app/index.mjs';
import {
  appScripts,
  isSourceCheckout,
  registryPlatformPackages,
} from '../../packages/react-native-qnx-cli/src/create-project.mjs';
import { CONSUMER_CONTRACT } from '../../packages/react-native-qnx-cli/src/consumer-contract.mjs';
import {
  GENERATED,
  defaultAppId,
  expoCreateMain,
  expoRunMain,
  planPrebuild,
  prebuild,
  prebuildMain,
} from '../../packages/react-native-qnx-cli/src/expo-commands.mjs';
import { NEEDS_DEVICE_EXIT } from '../../packages/react-native-qnx-cli/src/run.mjs';
import { useIdentityToolInEnvironment } from './helpers/identity-tool.mjs';

// Host-side coverage of the Expo-style commands: create, prebuild, run and
// the npm create entry. Metro is a stand-in that writes a deterministic bundle
// and the identity tool is the JS stand-in (helpers/identity-tool.mjs), so
// this proves the command wiring and the generated files, not Metro, Qt or a
// board. qnx-create-app.yml runs prebuild:qnx in a really installed app with
// the real Metro and identity tool.
await useIdentityToolInEnvironment();
const bin = path.resolve('packages/react-native-qnx-cli/src/bin.mjs');
const temporary = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-expo-commands-')));
let checks = 0;

/** @param {unknown} value @param {string} message */
function ok(value, message) {
  assert.ok(value, message);
  checks++;
}

/** @template T @param {() => Promise<T>} run */
async function captured(run) {
  const log = console.log;
  const error = console.error;
  let out = '';
  let err = '';
  console.log = (/** @type {unknown[]} */ ...parts) => (out += parts.join(' ') + '\n');
  console.error = (/** @type {unknown[]} */ ...parts) => (err += parts.join(' ') + '\n');
  try {
    return { result: await run(), out, err };
  } finally {
    console.log = log;
    console.error = error;
  }
}

/** A minimal app with a stand-in Metro whose bundle is its entry file's text.
 * @param {string} name */
async function fixture(name) {
  const project = path.join(temporary, name);
  await mkdir(path.join(project, 'node_modules/metro'), { recursive: true });
  await writeFile(path.join(project, 'package.json'), JSON.stringify({ name, version: '1.0.0' }));
  await writeFile(
    path.join(project, 'app.json'),
    JSON.stringify({
      expo: {
        name: 'Notes',
        slug: 'notes',
        extra: { rnqnx: { appId: 'org.example.notes', componentName: 'main' } },
      },
    })
  );
  await writeFile(path.join(project, 'index.js'), 'globalThis.version = 1;\n');
  await writeFile(path.join(project, 'metro.config.js'), 'module.exports = {};\n');
  await writeFile(
    path.join(project, 'node_modules/metro/package.json'),
    JSON.stringify({ name: 'metro', version: '0.0.0-test', bin: 'cli.js' })
  );
  await writeFile(
    path.join(project, 'node_modules/metro/cli.js'),
    [
      "const { readFileSync, writeFileSync } = require('node:fs');",
      'const args = process.argv.slice(2);',
      "const out = args[args.indexOf('--out') + 1];",
      "const platform = args[args.indexOf('--platform') + 1];",
      "writeFileSync(out, '// ' + platform + '\\n' + readFileSync(args[1], 'utf8'));",
      '',
    ].join('\n')
  );
  return project;
}

/** inode and mtime of every generated file. @param {string} dir */
async function stamps(dir) {
  /** @type {Record<string, string>} */
  const files = {};
  const walk = async (/** @type {string} */ current) => {
    for (const entry of await readdir(current, { withFileTypes: true })) {
      const full = path.join(current, entry.name);
      if (entry.isDirectory()) await walk(full);
      else {
        const stat = await lstat(full);
        files[path.relative(dir, full)] = `${stat.ino}:${stat.mtimeMs}:${stat.size}`;
      }
    }
  };
  await walk(dir);
  return files;
}

/** @param {string} dir */
async function pinTimes(dir) {
  const old = new Date('2001-01-01T00:00:00Z');
  for (const entry of await readdir(dir, { withFileTypes: true, recursive: true }))
    if (entry.isFile()) await utimes(path.join(entry.parentPath, entry.name), old, old);
}

try {
  // --- pure helpers ---
  ok(defaultAppId('my-app') === 'org.example.my_app', 'app id from a directory name');
  ok(defaultAppId('2048 Game') === 'org.example.game', 'leading digits are dropped');
  assert.throws(() => defaultAppId('123'), /Pass --app-id/);
  checks++;
  const registryScripts = appScripts(['qnx'], 'registry');
  ok(
    registryScripts.qnx === 'rnqnx run qnx' &&
      registryScripts['prebuild:qnx'] === 'rnqnx prebuild --platform qnx' &&
      registryScripts.start === 'expo start',
    'registry app scripts call rnqnx'
  );
  ok(
    appScripts(['qnx', 'marathon'], 'vendor').marathon.startsWith('node "') &&
      appScripts(['qnx', 'marathon'], 'vendor')['prebuild:marathon'].endsWith(
        '--platform marathon'
      ),
    'vendor app scripts call this checkout by path'
  );
  ok(isSourceCheckout(), 'this checkout is a source checkout');
  const registry = registryPlatformPackages(false);
  ok(
    Object.keys(registry).sort().join() ===
      [
        '@rn-qnx/expo-qnx-config-plugins',
        '@rn-qnx/expo-router-qnx',
        '@rn-qnx/metro-config-qnx',
        '@rn-qnx/react-native-qnx',
      ].join() &&
      Object.values(registry).every(
        (v) => v === CONSUMER_CONTRACT.packages['@rn-qnx/react-native-qnx']
      ),
    'registry packages at the consumer contract version'
  );

  // --- create, registry mode ---
  const created = path.join(temporary, 'notes-app');
  const dry = await captured(() =>
    expoCreateMain([created, '--packages', 'registry', '--dry-run'])
  );
  const plan = JSON.parse(dry.out);
  ok(
    plan.identity.appId === 'org.example.notes_app' &&
      plan.identity.displayName === 'notes-app' &&
      plan.packages === 'registry' &&
      plan.scripts.qnx === 'rnqnx run qnx',
    'create --dry-run derives the identity and plans registry scripts'
  );
  const made = await captured(() =>
    expoCreateMain([
      created,
      '--name',
      'Notes',
      '--app-id',
      'org.example.notes',
      '--packages',
      'registry',
    ])
  );
  ok(made.result === 0, 'create succeeds');
  const manifest = JSON.parse(await readFile(path.join(created, 'package.json'), 'utf8'));
  ok(
    manifest.dependencies['@rn-qnx/react-native-qnx'] === '0.1.0' &&
      manifest.devDependencies['@rn-qnx/react-native-qnx-cli'] === CONSUMER_CONTRACT.cliVersion &&
      manifest.scripts.qnx === 'rnqnx run qnx' &&
      manifest.scripts['prebuild:qnx'] === 'rnqnx prebuild --platform qnx' &&
      manifest.scripts.start === 'expo start',
    'registry app depends on published packages and the CLI'
  );
  ok(
    !Object.values(manifest.dependencies).some((v) => String(v).startsWith('file:')),
    'registry app has no file: links'
  );
  await assert.rejects(lstat(path.join(created, 'vendor')));
  checks++;
  const workspace = await readFile(path.join(created, 'pnpm-workspace.yaml'), 'utf8');
  ok(
    workspace.includes('expo-modules-autolinking@58.1.0.patch') &&
      !workspace.includes('file:vendor'),
    'registry app keeps the reviewed patches without vendor overrides'
  );
  const sources = JSON.parse(await readFile(path.join(created, 'platform-packages.json'), 'utf8'));
  ok(sources.source === 'npm-registry' && sources.published === true, 'source receipt says npm');
  const app = JSON.parse(await readFile(path.join(created, 'app.json'), 'utf8'));
  ok(
    app.expo.name === 'Notes' &&
      app.expo.extra.rnqnx.appId === 'org.example.notes' &&
      app.expo.plugins[0][0] === '@rn-qnx/expo-qnx-config-plugins',
    'app.json carries the identity and the config plugin'
  );
  await assert.rejects(expoCreateMain([created, '--packages', 'registry']), /exists/);
  checks++;
  await assert.rejects(
    expoCreateMain([path.join(temporary, 'bad'), '--packages', 'git']),
    /registry or vendor/
  );
  checks++;
  await assert.rejects(
    expoCreateMain([path.join(temporary, 'dual'), '--with-marathon', '--packages', 'registry']),
    /Marathon packages are not released/
  );
  checks++;

  // --- prebuild ---
  const project = await fixture('prebuild-app');
  const dryPrebuild = JSON.parse(
    (await captured(() => prebuildMain(['--project', project, '--dry-run']))).out
  );
  ok(
    dryPrebuild.steps.map((/** @type {{step: string}} */ s) => s.step).join() ===
      'config,bundle,native-descriptor,expo-modules',
    'prebuild --dry-run lists the steps'
  );
  await assert.rejects(lstat(path.join(project, 'build')));
  checks++;

  const first = await captured(() => prebuild({ project }));
  const outcome = Object.fromEntries(first.result.results.map((r) => [r.step, r.status]));
  ok(
    outcome.bundle === 'created' &&
      outcome['native-descriptor'] === 'done' &&
      outcome['expo-modules'] === 'skipped',
    'first prebuild bundles and writes the descriptor'
  );
  const descriptor = JSON.parse(
    await readFile(path.join(project, 'build/qnx/native-app.json'), 'utf8')
  );
  ok(
    descriptor.appId === 'org.example.notes' &&
      descriptor.displayName === 'Notes' &&
      descriptor.componentName === 'main' &&
      descriptor.shortName === 'Notes' &&
      descriptor.labelFit?.status &&
      Array.isArray(descriptor.icon?.files ?? descriptor.icon?.sizes ?? [1]),
    'descriptor has identity, tile label and icon'
  );
  ok(
    (await readFile(path.join(project, 'build/qnx/app.bundle.js'), 'utf8')).startsWith('// qnx\n'),
    'bundle comes from the project Metro for qnx'
  );
  ok(
    (await readdir(path.join(project, 'build/qnx/icons'))).some((f) => f.startsWith('icon-')),
    'icon set generated'
  );

  await pinTimes(path.join(project, 'build'));
  const before = await stamps(path.join(project, 'build'));
  const second = await captured(() => prebuild({ project }));
  ok(
    second.result.results.find((r) => r.step === 'bundle')?.status === 'unchanged',
    'second prebuild keeps the identical bundle'
  );
  assert.deepEqual(
    await stamps(path.join(project, 'build')),
    before,
    'second prebuild changes no file'
  );
  checks++;
  ok(
    !(await readdir(path.join(project, 'build/qnx'))).some((f) => f.startsWith('.prebuild-')),
    'no staged bundle left behind'
  );

  // A changed entry replaces the bundle and the descriptor's bundle hash only.
  await writeFile(path.join(project, 'index.js'), 'globalThis.version = 2;\n');
  const third = await captured(() => prebuild({ project }));
  ok(
    third.result.results.find((r) => r.step === 'bundle')?.status === 'replaced',
    'changed app rebundles'
  );
  const after = JSON.parse(await readFile(path.join(project, 'build/qnx/native-app.json'), 'utf8'));
  ok(
    after.bundleSha256 !== descriptor.bundleSha256 && after.appId === descriptor.appId,
    'descriptor follows the new bundle'
  );

  // A changed identity stops prebuild until --clean.
  const appJson = JSON.parse(await readFile(path.join(project, 'app.json'), 'utf8'));
  appJson.expo.extra.rnqnx.appId = 'org.example.renamed';
  await writeFile(path.join(project, 'app.json'), JSON.stringify(appJson));
  await assert.rejects(
    captured(() => prebuild({ project })),
    /native-app\.json/
  );
  checks++;
  await writeFile(path.join(project, 'build/qnx/keep.txt'), 'mine\n');
  const cleaned = await captured(() => prebuild({ project, clean: true }));
  ok(cleaned.result.results[0].step === 'clean', '--clean runs first');
  ok(
    JSON.parse(await readFile(path.join(project, 'build/qnx/native-app.json'), 'utf8')).appId ===
      'org.example.renamed',
    '--clean regenerates from the new config'
  );
  ok(
    (await readFile(path.join(project, 'build/qnx/keep.txt'), 'utf8')) === 'mine\n',
    '--clean removes only generated files'
  );
  ok(GENERATED.includes('native-app.json') && !GENERATED.includes('keep.txt'), 'generated list');

  // --no-bundle keeps a bundle made elsewhere and needs one.
  const kept = await captured(() => prebuild({ project, bundle: false }));
  ok(
    kept.result.results.find((r) => r.step === 'bundle')?.status === 'kept',
    '--no-bundle keeps the bundle'
  );
  await assert.rejects(
    prebuild({ project, clean: true, bundle: false }),
    /--clean deletes the bundle/
  );
  ok(
    (await lstat(path.join(project, 'build/qnx/app.bundle.js'))).isFile(),
    '--clean with --no-bundle is refused before anything is removed'
  );
  await writeFile(path.join(project, 'build/qnx/.prebuild-leftover.js'), 'x');
  await captured(() => prebuild({ project, clean: true }));
  await assert.rejects(lstat(path.join(project, 'build/qnx/.prebuild-leftover.js')));
  checks++;
  const bare = await fixture('no-bundle-app');
  await assert.rejects(prebuild({ project: bare, bundle: false }), /--no-bundle needs/);
  checks++;

  // Marathon uses its own Metro config.
  await writeFile(path.join(project, 'metro.marathon.config.js'), 'module.exports = {};\n');
  const marathon = await captured(() => prebuild({ project, platform: 'marathon' }));
  ok(
    marathon.result.results.find((r) => r.step === 'expo-modules')?.status === 'skipped' &&
      (await readFile(path.join(project, 'build/marathon/app.bundle.js'), 'utf8')).startsWith(
        '// marathon\n'
      ),
    'marathon prebuild bundles for marathon'
  );
  await assert.rejects(planPrebuild({ project, platform: 'ios' }), /qnx or marathon/);
  checks++;

  // An app that depends on expo plans the Expo module link step.
  const withExpo = await fixture('expo-app');
  await writeFile(
    path.join(withExpo, 'package.json'),
    JSON.stringify({ name: 'expo-app', dependencies: { expo: '58.1.1' } })
  );
  ok(
    (await planPrebuild({ project: withExpo })).steps.at(-1)?.detail === 'build/qnx/expo-modules',
    'expo apps get Expo module link files'
  );

  // --- run ---
  const noDevice = await captured(() => expoRunMain(['qnx', '--project', project], undefined, {}));
  ok(
    noDevice.result === NEEDS_DEVICE_EXIT && noDevice.err.includes('RNQNX_DEVICE'),
    'run without a board exits 3 and names what is needed'
  );
  const devPlan = await captured(() =>
    expoRunMain(['--project', project, '--dry-run'], 'qnx', {
      RNQNX_DEVICE: 'qnxuser@pi400.local',
      RNQNX_RUNNER_DIR: '/data/home/qnxuser/rnqnx-runners/runner-1',
    })
  );
  const dev = JSON.parse(devPlan.out);
  ok(
    dev.action === 'dry-run' &&
      JSON.stringify(dev).includes('qnxuser@pi400.local') &&
      JSON.stringify(dev).includes('--dev-server') &&
      JSON.stringify(dev).includes('org.example.renamed'),
    'run:qnx plans Metro and the runner launch from env and the Expo config'
  );
  // With Expo CLI installed, qnx runs expo start; Marathon, which Expo CLI
  // does not serve, defaults to the rnqnx server instead of failing.
  await mkdir(path.join(project, 'node_modules/expo/bin'), { recursive: true });
  await writeFile(
    path.join(project, 'node_modules/expo/package.json'),
    JSON.stringify({ name: 'expo', version: '58.1.1' })
  );
  await writeFile(path.join(project, 'node_modules/expo/bin/cli'), '');
  const board = {
    RNQNX_DEVICE: 'user@board.local',
    RNQNX_RUNNER_DIR: '/data/home/qnxuser/rnqnx-runners/runner-1',
  };
  /** @param {string} platform */
  const server = async (platform) =>
    JSON.parse(
      (
        await captured(() =>
          expoRunMain([platform, '--project', project, '--dry-run'], undefined, board)
        )
      ).out
    ).metro.server;
  ok((await server('qnx')) === 'expo start', 'run qnx uses Expo CLI when installed');
  ok((await server('marathon')) === 'project start', 'run marathon uses the rnqnx server');
  const release = JSON.parse(
    (
      await captured(() =>
        expoRunMain(
          [
            'qnx',
            '--release',
            '--project',
            project,
            '--device',
            'qnxuser@pi400.local',
            '--launcher',
            '/data/home/qnxuser/apps/notes/run-app.sh',
            '--dry-run',
          ],
          undefined,
          {}
        )
      )
    ).out
  );
  ok(
    release.mode === 'release' &&
      release.prebuild
        .map((/** @type {{step: string}} */ s) => s.step)
        .includes('native-descriptor') &&
      release.run.steps.includes('deploy') &&
      release.run.launch.args.includes('qnxuser@pi400.local'),
    'run --release plans prebuild, build, deploy and launch'
  );
  await assert.rejects(
    expoRunMain(['qnx', '--release', '--port', '9000', '--project', project], undefined, {}),
    /development option/
  );
  checks++;
  await assert.rejects(
    expoRunMain(['windows', '--project', project], undefined, {}),
    /qnx or marathon/
  );
  checks++;
  const late = await captured(() => expoRunMain(['--project', project, 'marathon'], undefined, {}));
  ok(
    late.result === NEEDS_DEVICE_EXIT && late.err.includes('run marathon'),
    'platform after options'
  );
  await assert.rejects(
    expoRunMain(['qnx', '--identity-tool', '/x', '--project', project], undefined, {}),
    /applies with --release/
  );
  checks++;

  // The bin routes the Expo-style names.
  for (const command of ['prebuild', 'run', 'run:qnx', 'start', 'create']) {
    const help = spawnSync(process.execPath, [bin, command, '--help'], { encoding: 'utf8' });
    ok(help.status === 0 && help.stdout.includes('React Native QNX'), `rnqnx ${command} --help`);
  }
  const top = spawnSync(process.execPath, [bin, '--help'], { encoding: 'utf8' });
  ok(
    top.stdout.includes('rnqnx prebuild') && top.stdout.includes('run:qnx'),
    'top-level help lists them'
  );

  // --- npm create @rn-qnx/app ---
  ok(cliEntry() === bin, 'create-app runs the workspace CLI');
  ok(
    (await createArguments(['my-app', '--name', 'X'])).join() === 'my-app,--name,X',
    'directory passes through'
  );
  ok((await createArguments(['--help'])).join() === '--help', 'help passes through');
  const input = Object.assign(new PassThrough(), { isTTY: true });
  const output = new PassThrough();
  const asked = createArguments(['--name', 'X'], input, output);
  input.end('my-dir\n');
  ok((await asked).join() === 'my-dir,--name,X', 'a terminal is asked for the directory');
  await assert.rejects(
    createArguments(['--name', 'X'], Object.assign(new PassThrough(), { isTTY: false })),
    /Name the new app directory/
  );
  checks++;
  const createAppBin = path.resolve('packages/create-app/index.mjs');
  const viaNpmCreate = spawnSync(
    process.execPath,
    [createAppBin, path.join(temporary, 'from-npm-create'), '--packages', 'registry', '--dry-run'],
    { encoding: 'utf8' }
  );
  ok(
    viaNpmCreate.status === 0 &&
      JSON.parse(viaNpmCreate.stdout).identity.appId === 'org.example.from_npm_create',
    'npm create entry runs rnqnx create'
  );

  console.log(
    `expo-commands: ${checks} checks passed (stand-in Metro and identity tool, no board)`
  );
} finally {
  await rm(temporary, { recursive: true, force: true });
}
