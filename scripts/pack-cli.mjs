#!/usr/bin/env node
// Pack @rn-qnx/react-native-qnx-cli as one tarball that works without this
// checkout. The CLI reads templates, platform package sources, the reviewed
// pnpm policy and patches relative to the repository root, so the tarball
// carries the same layout: its root stands in for the checkout, and `rnqnx`
// is packages/react-native-qnx-cli/src/bin.mjs inside it.
//
//   node scripts/pack-cli.mjs --out <dir>
//
// Then, on a machine with Node 26 and no checkout:
//   npx --yes <dir>/rn-qnx-react-native-qnx-cli-<version>.tgz project create ...
//
// Nothing is published. The archive holds MIT-licensed sources from this
// repository only: no QNX SDP file, no Qt binary and no runner.
import { spawnSync } from 'node:child_process';
import { cp, lstat, mkdir, mkdtemp, readFile, readdir, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

// Paths below the repository root that the CLI reads at run time.
export const CLI_PAYLOAD = Object.freeze([
  'LICENSE',
  'THIRD_PARTY_NOTICES.md',
  'pnpm-workspace.yaml',
  'patches',
  'template',
  'native/app-identity',
  'packages/react-native-qnx-cli/src',
  'packages/react-native-qnx-cli/package.json',
  'packages/react-native-qnx',
  'packages/metro-config-qnx',
  'packages/expo-router-qnx',
  'packages/expo-qnx-config-plugins',
  'packages/react-native-marathon',
  'packages/metro-config-marathon',
  'packages/qnx-devtools/src',
  'packages/expo-qnx/src',
  'packages/expo-qnx-autolinking',
]);
const SKIP = new Set(['node_modules', 'build', '.DS_Store']);

/** @param {string} source @param {string} dest */
async function copyTree(source, dest) {
  const stat = await lstat(source);
  if (stat.isSymbolicLink()) throw new Error(`Refusing to pack a symlink: ${source}`);
  if (stat.isDirectory()) {
    await mkdir(dest, { recursive: true });
    for (const name of (await readdir(source)).sort()) {
      if (SKIP.has(name)) continue;
      await copyTree(path.join(source, name), path.join(dest, name));
    }
    return;
  }
  await cp(source, dest);
}

/** @param {{out: string}} options */
export async function packCli(options) {
  const cli = JSON.parse(
    await readFile(path.join(root, 'packages/react-native-qnx-cli/package.json'), 'utf8')
  );
  const workspace = JSON.parse(await readFile(path.join(root, 'package.json'), 'utf8'));
  const stage = await mkdtemp(path.join(tmpdir(), 'rnqnx-cli-pack-'));
  try {
    for (const relative of CLI_PAYLOAD)
      await copyTree(path.join(root, relative), path.join(stage, relative));
    // The root manifest of the stand-in checkout. devDependencies are never
    // installed from a package; the CLI reads them as this release's pins
    // (runner versions, Nitro ABI), exactly as it reads the checkout's.
    const manifest = {
      name: cli.name,
      version: cli.version,
      description: 'React Native QNX command line: create, run and package Expo apps for QNX',
      license: 'MIT',
      keywords: ['react-native', 'expo', 'qnx', 'cli', 'prebuild'],
      homepage:
        'https://github.com/mikevocalz/react-native-qnx/blob/main/docs/getting-started/cli-commands.md',
      bugs: { url: 'https://github.com/mikevocalz/react-native-qnx/issues' },
      repository: {
        type: 'git',
        url: 'git+https://github.com/mikevocalz/react-native-qnx.git',
        directory: 'packages/react-native-qnx-cli',
      },
      type: 'module',
      bin: {
        rnqnx: 'packages/react-native-qnx-cli/src/bin.mjs',
        'react-native-qnx': 'packages/react-native-qnx-cli/src/bin.mjs',
      },
      exports: { './package.json': './package.json' },
      publishConfig: { access: 'public', provenance: true },
      engines: cli.engines,
      packageManager: workspace.packageManager,
      files: [...CLI_PAYLOAD],
      devDependencies: {
        'react-native': workspace.devDependencies['react-native'],
        'nitro-core': workspace.devDependencies['nitro-core'],
        expo: workspace.devDependencies.expo,
      },
    };
    await writeFile(path.join(stage, 'package.json'), JSON.stringify(manifest, null, 2) + '\n');
    await mkdir(options.out, { recursive: true });
    const packed = spawnSync(
      'npm',
      ['pack', '--ignore-scripts', '--json', '--pack-destination', path.resolve(options.out)],
      {
        cwd: stage,
        encoding: 'utf8',
        env: { ...process.env, npm_config_ignore_scripts: 'true', COPYFILE_DISABLE: '1' },
      }
    );
    if (packed.status !== 0) throw new Error(`npm pack failed: ${packed.stderr}`);
    const info = JSON.parse(packed.stdout);
    const entry = Array.isArray(info) ? info[0] : Object.values(info)[0];
    return {
      file: path.join(path.resolve(options.out), entry.filename),
      entries: entry.entryCount,
      size: entry.size,
    };
  } finally {
    await rm(stage, { recursive: true, force: true });
  }
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const { values } = parseArgs({ options: { out: { type: 'string' } } });
  if (!values.out) {
    console.error('Usage: node scripts/pack-cli.mjs --out <dir>');
    process.exit(2);
  }
  const result = await packCli({ out: values.out });
  const { createHash } = await import('node:crypto');
  const sha256 = createHash('sha256')
    .update(await readFile(result.file))
    .digest('hex');
  console.log(
    JSON.stringify(
      { file: result.file, sha256, size: result.size, entries: result.entries },
      null,
      2
    )
  );
}
