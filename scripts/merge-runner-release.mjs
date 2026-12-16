#!/usr/bin/env node
// Merge several `rnqnx runner pack` output directories (one runner each) into
// one release directory: every archive, one rnqnx-runner-manifest.json that
// lists them all, each runner's descriptor as rnqnx-runtime-<id>.json, a
// <archive>.sha256 per archive and SHA256SUMS over every file. Each archive is
// checked against its own manifest entry first.
//
//   node scripts/merge-runner-release.mjs --out <empty dir> <pack dir> [<pack dir>...]
//
// It creates no release; publish-runner-release.mjs --dir <out> does that.
import { createHash } from 'node:crypto';
import { copyFile, mkdir, readFile, readdir, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { parseArgs } from 'node:util';
import {
  checkRunnerContents,
  listTarGz,
  validateRunnerManifest,
} from '../packages/react-native-qnx-cli/src/runner.mjs';
import { canonicalJson } from '../packages/react-native-qnx-cli/src/runner-pack.mjs';

/** @param {string} file */
async function sha256Of(file) {
  return createHash('sha256')
    .update(await readFile(file))
    .digest('hex');
}

/** @param {{out: string, dirs: string[]}} options */
export async function mergeRunnerRelease(options) {
  if (!options.dirs.length) throw new Error('Name at least one pack output directory.');
  await mkdir(options.out, { recursive: true });
  if ((await readdir(options.out)).length) throw new Error(`${options.out} is not empty.`);
  /** @type {import('../packages/react-native-qnx-cli/src/runner.mjs').RunnerEntry[]} */
  const runners = [];
  let publishedAt = '';
  for (const dir of options.dirs) {
    const manifest = validateRunnerManifest(
      JSON.parse(await readFile(path.join(dir, 'rnqnx-runner-manifest.json'), 'utf8'))
    );
    if (manifest.runners.length !== 1)
      throw new Error(`${dir}: expected one runner, found ${manifest.runners.length}.`);
    const [entry] = manifest.runners;
    if (runners.some((r) => r.id === entry.id || r.url === entry.url))
      throw new Error(`Runner ${entry.id} (${entry.url}) appears twice.`);
    const archive = path.join(dir, entry.url);
    if ((await sha256Of(archive)) !== entry.sha256)
      throw new Error(`${archive} does not match its manifest entry.`);
    checkRunnerContents(entry, await listTarGz(archive));
    await copyFile(archive, path.join(options.out, entry.url));
    await copyFile(
      path.join(dir, 'rnqnx-runtime.json'),
      path.join(options.out, `rnqnx-runtime-${entry.id}.json`)
    );
    await writeFile(
      path.join(options.out, `${entry.url}.sha256`),
      `${entry.sha256}  ${entry.url}\n`
    );
    runners.push(entry);
    if (manifest.publishedAt > publishedAt) publishedAt = manifest.publishedAt;
  }
  const merged = validateRunnerManifest({
    schema: 'rnqnx-runner-manifest/v1',
    publishedAt,
    runners,
  });
  await writeFile(path.join(options.out, 'rnqnx-runner-manifest.json'), canonicalJson(merged));
  const names = (await readdir(options.out)).filter((name) => name !== 'SHA256SUMS').sort();
  const lines = [];
  for (const name of names) lines.push(`${await sha256Of(path.join(options.out, name))}  ${name}`);
  await writeFile(path.join(options.out, 'SHA256SUMS'), lines.join('\n') + '\n');
  return {
    out: options.out,
    runners: runners.map((r) => ({ id: r.id, target: r.target, sha256: r.sha256 })),
  };
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const { values, positionals } = parseArgs({
    allowPositionals: true,
    options: { out: { type: 'string' } },
  });
  if (!values.out || !positionals.length) {
    console.error('Usage: node scripts/merge-runner-release.mjs --out <empty dir> <pack dir>...');
    process.exit(2);
  }
  try {
    console.log(
      JSON.stringify(await mergeRunnerRelease({ out: values.out, dirs: positionals }), null, 2)
    );
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exit(1);
  }
}
