#!/usr/bin/env node
// Pack every package an npm release of React Native QNX publishes, and print
// exactly what would be published: name, version, archive and SHA-256.
//
//   node scripts/release-pack.mjs --out <dir>
//
// Nothing is published here. .github/workflows/npm-publish.yml runs this, then
// `npm publish <archive> --provenance` for each entry, in this order, only when
// started by hand and approved in its npm-publish environment.
import { createHash } from 'node:crypto';
import { spawnSync } from 'node:child_process';
import { cp, mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import { packCli } from './pack-cli.mjs';
import {
  packPlatformPackages,
  packedFilename,
} from '../packages/react-native-qnx-cli/src/create-project.mjs';
import { CONSUMER_CONTRACT } from '../packages/react-native-qnx-cli/src/consumer-contract.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

// Directory names under packages/, in publish order: an app created by the CLI
// depends on these, so they go first, then the CLI, then npm create's entry.
export const PLATFORM_PACKAGES = Object.freeze([
  'react-native-qnx',
  'metro-config-qnx',
  'expo-qnx-config-plugins',
  'expo-router-qnx',
]);
// react-native-marathon and metro-config-marathon stay out: the Marathon scope
// is frozen (docs/releases/release-units.json), so `rnqnx create --with-marathon`
// needs --packages vendor until it is released.
export const CLI_PACKAGE = '@rn-qnx/react-native-qnx-cli';
export const CREATE_PACKAGE = '@rn-qnx/create-app';

/** @param {string} file */
async function sha256(file) {
  return createHash('sha256')
    .update(await readFile(file))
    .digest('hex');
}

/** Every @rn-qnx version a release publishes must be the same, and must be
 * the version the CLI's consumer contract writes into new apps. */
export async function releaseVersion() {
  /** @param {string} dir */
  const manifest = async (dir) =>
    JSON.parse(await readFile(path.join(root, 'packages', dir, 'package.json'), 'utf8'));
  /** @type {Map<string, string>} */
  const versions = new Map();
  for (const dir of [...PLATFORM_PACKAGES, 'react-native-qnx-cli', 'create-app']) {
    const { name, version } = await manifest(dir);
    versions.set(name, version);
  }
  /** @type {Record<string, string>} */
  const contract = {
    ...CONSUMER_CONTRACT.packages,
    ...CONSUMER_CONTRACT.routerPackages,
    ...CONSUMER_CONTRACT.marathonPackages,
    [CLI_PACKAGE]: CONSUMER_CONTRACT.cliVersion,
  };
  for (const [name, version] of versions)
    if (name in contract && contract[name] !== version)
      throw new Error(
        `${name} is ${version} but the consumer contract says ${contract[name]}. Run pnpm version-packages.`
      );
  const distinct = new Set(versions.values());
  if (distinct.size !== 1)
    throw new Error(`Released packages must share one version: ${[...versions].join(', ')}`);
  return [...distinct][0];
}

/** Pack create-app with its workspace dependency on the CLI made exact.
 * @param {string} out @param {string} version */
async function packCreateApp(out, version) {
  const stage = await mkdtemp(path.join(tmpdir(), 'rnqnx-create-app-'));
  try {
    const source = path.join(root, 'packages', 'create-app');
    const manifest = JSON.parse(await readFile(path.join(source, 'package.json'), 'utf8'));
    for (const file of manifest.files) await cp(path.join(source, file), path.join(stage, file));
    manifest.dependencies[CLI_PACKAGE] = version;
    await writeFile(path.join(stage, 'package.json'), JSON.stringify(manifest, null, 2) + '\n');
    const packed = spawnSync(
      'npm',
      ['pack', '--ignore-scripts', '--json', '--pack-destination', out],
      {
        cwd: stage,
        encoding: 'utf8',
        env: { ...process.env, npm_config_ignore_scripts: 'true' },
      }
    );
    if (packed.status !== 0) throw new Error(`npm pack failed: ${packed.stderr}`);
    return path.join(out, packedFilename(JSON.parse(packed.stdout)));
  } finally {
    await rm(stage, { recursive: true, force: true });
  }
}

/** @param {{out: string}} options */
export async function releasePack(options) {
  const out = path.resolve(options.out);
  await mkdir(out, { recursive: true });
  const version = await releaseVersion();
  /** @type {{name: string, version: string, file: string, sha256: string}[]} */
  const entries = [];
  const staging = await mkdtemp(path.join(tmpdir(), 'rnqnx-release-'));
  try {
    const artifacts = await packPlatformPackages([...PLATFORM_PACKAGES], out, staging);
    for (const dir of PLATFORM_PACKAGES) {
      const name = '@rn-qnx/' + dir;
      const artifact = artifacts[name];
      const file = path.join(out, path.basename(artifact.file));
      entries.push({ name, version: artifact.version, file, sha256: artifact.sha256 });
    }
  } finally {
    await rm(staging, { recursive: true, force: true });
  }
  const cli = await packCli({ out });
  entries.push({ name: CLI_PACKAGE, version, file: cli.file, sha256: await sha256(cli.file) });
  const create = await packCreateApp(out, version);
  entries.push({ name: CREATE_PACKAGE, version, file: create, sha256: await sha256(create) });
  const report = { version, published: false, packages: entries };
  await writeFile(path.join(out, 'release.json'), JSON.stringify(report, null, 2) + '\n');
  return report;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const { values } = parseArgs({ options: { out: { type: 'string' } } });
  if (!values.out) {
    console.error('Usage: node scripts/release-pack.mjs --out <dir>');
    process.exit(2);
  }
  console.log(JSON.stringify(await releasePack({ out: values.out }), null, 2));
}
