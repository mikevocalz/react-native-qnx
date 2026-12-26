import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { lstat, mkdir, mkdtemp, readFile, realpath, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { packCli } from '../../scripts/pack-cli.mjs';

// The packed CLI must create and add to apps with no checkout present: unpack
// it into an empty directory and run it from there.
let checks = 0;
const temporary = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-cli-pack-')));
try {
  const packed = await packCli({ out: path.join(temporary, 'out') });
  ok(/rn-qnx-react-native-qnx-cli-\d+\.\d+\.\d+\.tgz$/.test(packed.file), 'archive name');
  const listing = spawnSync('tar', ['-tzf', packed.file], { encoding: 'utf8' }).stdout.split('\n');
  for (const entry of [
    'package/packages/react-native-qnx-cli/src/bin.mjs',
    'package/template/templates.json',
    'package/pnpm-workspace.yaml',
    'package/packages/expo-qnx-config-plugins/index.js',
    'package/native/app-identity/CMakeLists.txt',
  ])
    ok(listing.includes(entry), `archive holds ${entry}`);
  ok(
    !listing.some((entry) => /node_modules|\/build\/|\.so(\.\d+)*$|qnxsdp-env/.test(entry)),
    'archive holds no dependencies, build output or SDP files'
  );

  const unpacked = path.join(temporary, 'cli');
  await mkdir(unpacked);
  spawnSync('tar', ['-xzf', packed.file, '-C', unpacked]);
  const manifest = JSON.parse(await readFile(path.join(unpacked, 'package/package.json'), 'utf8'));
  ok(manifest.bin.rnqnx === 'packages/react-native-qnx-cli/src/bin.mjs', 'bin entry');
  ok(!manifest.dependencies, 'the CLI installs no dependencies');
  const bin = path.join(unpacked, 'package', manifest.bin.rnqnx);

  const help = spawnSync(process.execPath, [bin, 'runner', '--help'], { encoding: 'utf8' });
  ok(
    help.status === 0 &&
      help.stdout.includes('releases/download/runners-') &&
      help.stdout.includes('runner install'),
    'packed runner help names the published manifest'
  );

  const app = path.join(temporary, 'apps', 'notes');
  await mkdir(path.dirname(app));
  const created = spawnSync(
    process.execPath,
    [
      bin,
      'project',
      'create',
      '--project',
      app,
      '--app-id',
      'org.example.notes',
      '--name',
      'Notes',
      '--packages',
      'vendor',
    ],
    { encoding: 'utf8', cwd: temporary }
  );
  ok(created.status === 0, `create from the packed CLI: ${created.stderr}`);
  const skill = path.join(app, '.agents', 'skills', 'rnqnx', 'SKILL.md');
  ok((await readFile(skill, 'utf8')).includes('name: rnqnx'), 'installed CLI ships the app skill');
  const appManifest = JSON.parse(await readFile(path.join(app, 'package.json'), 'utf8'));
  for (const name of [
    '@rn-qnx/react-native-qnx',
    '@rn-qnx/metro-config-qnx',
    '@rn-qnx/expo-router-qnx',
    '@rn-qnx/expo-qnx-config-plugins',
  ]) {
    ok(appManifest.dependencies[name].startsWith('file:vendor/'), `${name} vendored`);
    await lstat(path.join(app, appManifest.dependencies[name].slice('file:'.length)));
  }
  ok(
    appManifest.scripts.qnx === 'rnqnx run qnx',
    'a vendor app made by an installed CLI calls rnqnx, not a cache path'
  );
  ok(
    (await readFile(path.join(app, 'pnpm-workspace.yaml'), 'utf8')).includes(
      'expo-modules-autolinking@58.1.0.patch'
    ),
    'created app carries the Expo CLI qnx platform patch'
  );
  // Outside a checkout the default is the published packages, and the app's
  // scripts call the rnqnx it installs as a devDependency.
  const registryApp = path.join(temporary, 'apps', 'registry');
  const registry = spawnSync(process.execPath, [bin, 'create', registryApp, '--name', 'Registry'], {
    encoding: 'utf8',
    cwd: temporary,
  });
  ok(registry.status === 0, `create defaults to npm packages: ${registry.stderr}`);
  const registryManifest = JSON.parse(
    await readFile(path.join(registryApp, 'package.json'), 'utf8')
  );
  ok(
    registryManifest.dependencies['@rn-qnx/react-native-qnx'] === manifest.version &&
      registryManifest.devDependencies['@rn-qnx/react-native-qnx-cli'] === manifest.version &&
      registryManifest.scripts.qnx === 'rnqnx run qnx' &&
      registryManifest.scripts['prebuild:qnx'] === 'rnqnx prebuild --platform qnx',
    'registry app pins the published packages and calls rnqnx'
  );
  ok(
    manifest.publishConfig?.provenance === true &&
      manifest.repository?.directory === 'packages/react-native-qnx-cli' &&
      manifest.bin['react-native-qnx'] === manifest.bin.rnqnx,
    'packed manifest is ready for a provenance publish'
  );
  for (const command of ['prebuild', 'run:qnx', 'start']) {
    const help = spawnSync(process.execPath, [bin, command, '--help'], { encoding: 'utf8' });
    ok(help.status === 0, `packed rnqnx ${command} --help`);
  }
  ok(
    listing.includes('package/packages/expo-qnx/src/cli.mjs') &&
      listing.includes('package/packages/expo-qnx-autolinking/src/index.js'),
    'archive holds the Expo module link step prebuild loads'
  );
  console.log(`packed CLI: ${checks} checks passed (created an app with no checkout present)`);
} finally {
  await rm(temporary, { recursive: true, force: true });
}

/** @param {unknown} value @param {string} message */
function ok(value, message) {
  assert.ok(value, message);
  checks++;
}
