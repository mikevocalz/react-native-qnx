#!/usr/bin/env node
// Stage the bundled assets a QNX app's JavaScript require()s, at the paths the
// host resolves them from.
//
// `bundle-qnx` emits JavaScript only. Metro gives each asset a
// httpServerLocation of `/assets/<directory relative to the app root>`, and
// the host opens that path relative to the executable, so assets/icon.png in
// an app is read from <deploy dir>/assets/assets/icon.png.
//
// Usage:
//   node scripts/stage-gallery-assets.mjs --out <deploy dir> [--app <app dir>]
//   node scripts/stage-gallery-assets.mjs --check <deploy dir> [--app <app dir>]
//
// Staging copies every statically required asset. --check exits 1 when one is
// missing from the deploy dir or differs from its source. A require() of an
// asset that does not exist in the app fails both modes.
import { createHash } from 'node:crypto';
import { cp, mkdir, readFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

import { referencedAssets } from '../packages/react-native-qnx-cli/src/static-assets.mjs';
export { referencedAssets };

const sha256 = async (/** @type {string} */ file) =>
  createHash('sha256')
    .update(await readFile(file))
    .digest('hex');

/**
 * Assets that are not in `deployDir` with the source bytes.
 * @param {string} appRoot
 * @param {string} deployDir
 */
export async function missingFromDeploy(appRoot, deployDir) {
  /** @type {string[]} */
  const problems = [];
  for (const asset of await referencedAssets(appRoot)) {
    const target = path.join(deployDir, asset.staged);
    let actual;
    try {
      actual = await sha256(target);
    } catch {
      problems.push(`not staged: ${asset.staged} (required by ${asset.referencedBy.join(', ')})`);
      continue;
    }
    if (actual !== (await sha256(asset.source))) {
      problems.push(
        `stale: ${asset.staged} differs from ${path.relative(process.cwd(), asset.source)}`
      );
    }
  }
  return problems;
}

/**
 * @param {string} appRoot
 * @param {string} deployDir
 */
export async function stageAssets(appRoot, deployDir) {
  const assets = await referencedAssets(appRoot);
  for (const asset of assets) {
    const target = path.join(deployDir, asset.staged);
    await mkdir(path.dirname(target), { recursive: true });
    await cp(asset.source, target);
  }
  return assets.map((asset) => asset.staged);
}

/** @param {string[]} argv */
async function main(argv) {
  const repoRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
  let app = path.join(repoRoot, 'apps/component-gallery');
  /** @type {string | null} */
  let out = null;
  /** @type {string | null} */
  let check = null;
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === '--app') app = path.resolve(argv[++i] ?? '');
    else if (argv[i] === '--out') out = path.resolve(argv[++i] ?? '');
    else if (argv[i] === '--check') check = path.resolve(argv[++i] ?? '');
    else throw new Error(`unknown argument: ${argv[i]}`);
  }
  if (!out === !check) throw new Error('pass exactly one of --out <dir> or --check <dir>');
  if (check) {
    const problems = await missingFromDeploy(app, check);
    if (problems.length) {
      console.error(problems.join('\n'));
      process.exitCode = 1;
      return;
    }
    console.log(`all referenced assets are staged in ${check}`);
    return;
  }
  if (out === null) throw new Error('unreachable: --out is required');
  for (const staged of await stageAssets(app, out)) console.log(`staged ${staged}`);
}

if (import.meta.main) {
  main(process.argv.slice(2)).catch((error) => {
    console.error(error.message);
    process.exitCode = 1;
  });
}
