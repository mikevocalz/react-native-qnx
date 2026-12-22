#!/usr/bin/env node
// After `changeset version`, write the new @rn-qnx versions into the CLI's
// consumer contract, which is what `rnqnx create` puts in a new app's
// package.json. scripts/release-pack.mjs refuses to pack when they differ.
import { readFile, writeFile } from 'node:fs/promises';
import path from 'node:path';
import { fileURLToPath } from 'node:url';
import { PLATFORM_PACKAGES } from './release-pack.mjs';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const contractPath = path.join(root, 'packages/react-native-qnx-cli/src/consumer-contract.mjs');

/** @param {string} dir */
async function version(dir) {
  return JSON.parse(await readFile(path.join(root, 'packages', dir, 'package.json'), 'utf8'))
    .version;
}

/** @param {string} source @returns {Promise<string>} */
export async function syncContract(source) {
  let next = source;
  for (const dir of PLATFORM_PACKAGES) {
    const pattern = new RegExp(`('@rn-qnx/${dir}': )'[^']+'`, 'g');
    next = next.replace(pattern, `$1'${await version(dir)}'`);
  }
  return next.replace(/(cliVersion: )'[^']+'/, `$1'${await version('react-native-qnx-cli')}'`);
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  const source = await readFile(contractPath, 'utf8');
  const next = await syncContract(source);
  if (next !== source) await writeFile(contractPath, next);
  console.log(
    next === source ? 'Consumer contract already current.' : 'Consumer contract updated.'
  );
}
