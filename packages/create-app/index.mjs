#!/usr/bin/env node
// npm create @rn-qnx/app <directory> [-- --app-id org.example.notes --name Notes]
//
// npm turns `npm create @rn-qnx/app` into `npx @rn-qnx/create-app`. This runs
// `rnqnx create` from the matching @rn-qnx/react-native-qnx-cli, so the app is
// created by the same CLI it will use for prebuild and run.
import { spawnSync } from 'node:child_process';
import { readFileSync, realpathSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import { createInterface } from 'node:readline/promises';
import { fileURLToPath } from 'node:url';

const require = createRequire(import.meta.url);

/** The rnqnx entry of the installed CLI package. */
export function cliEntry() {
  const manifestPath = require.resolve('@rn-qnx/react-native-qnx-cli/package.json');
  const manifest = JSON.parse(readFileSync(manifestPath, 'utf8'));
  const bin = typeof manifest.bin === 'string' ? manifest.bin : manifest.bin?.rnqnx;
  if (typeof bin !== 'string') throw new Error('@rn-qnx/react-native-qnx-cli has no rnqnx bin.');
  return path.join(path.dirname(manifestPath), bin);
}

/** Arguments for `rnqnx create`: the directory first, prompting for it on a
 * terminal when it is missing.
 * @param {string[]} argv
 * @param {NodeJS.ReadableStream & {isTTY?: boolean}} [input]
 * @param {NodeJS.WritableStream} [output] */
export async function createArguments(argv, input = process.stdin, output = process.stdout) {
  if (argv.some((arg) => arg === '--help' || arg === '-h')) return ['--help'];
  if (argv.length && !argv[0].startsWith('-')) return argv;
  if (!input.isTTY) {
    throw new Error('Name the new app directory: npm create @rn-qnx/app my-app');
  }
  const prompt = createInterface({ input, output });
  try {
    const answer = (await prompt.question('App directory (my-app): ')).trim() || 'my-app';
    return [answer, ...argv];
  } finally {
    prompt.close();
  }
}

// Run when executed (npx links the bin), not when imported by a test.
const invoked = process.argv[1] ? realpathSync(process.argv[1]) : '';
if (invoked === fileURLToPath(import.meta.url)) {
  try {
    const args = await createArguments(process.argv.slice(2));
    const result = spawnSync(process.execPath, [cliEntry(), 'create', ...args], {
      stdio: 'inherit',
    });
    process.exitCode = result.status ?? 1;
  } catch (error) {
    console.error(`create-app: ${error instanceof Error ? error.message : error}`);
    process.exitCode = 1;
  }
}
