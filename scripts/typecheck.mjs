#!/usr/bin/env node
// `pnpm typecheck`: runs `tsc --noEmit` for every TypeScript project in the
// repository, checks the repository's own declaration files, and fails when a
// TypeScript file in packages/ belongs to no project.
//
// Each project runs with --skipLibCheck false so that the hand-written .d.ts
// files shipped in packages/ are checked too (skipLibCheck skips every .d.ts,
// ours included). Diagnostics inside node_modules are third-party: they are
// counted and listed by file, not failed on. React Native 0.88.1's own
// types_generated/ has such errors.
import { spawn } from 'node:child_process';
import { execFileSync } from 'node:child_process';
import { createRequire } from 'node:module';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');
const require = createRequire(import.meta.url);
const tsc = path.join(path.dirname(require.resolve('typescript/package.json')), 'bin', 'tsc');

/** Every TypeScript project, relative to the repository root. */
export const PROJECTS = [
  // scripts/, tests/js and the CLI's JavaScript, checked through JSDoc.
  'tsconfig.json',
  // Declaration files of packages that keep no tsconfig of their own.
  'tsconfig.declarations.json',
  'packages/react-native-qnx/tsconfig.json',
  'packages/react-native-qnx/tsconfig.svg-overlay.json',
  'packages/qnx-nitro-runtime/tsconfig.json',
  'packages/react-native-marathon/tsconfig.json',
  'packages/metro-config-qnx/tsconfig.json',
  'packages/metro-config-marathon/tsconfig.json',
  // Type-level tests of the public declarations.
  'tests/types/adaptive.tsconfig.json',
  'tests/types/public-api.tsconfig.json',
  'tests/types/metro-config.tsconfig.json',
];

/** TypeScript files in packages/ that no project checks, and why. */
export const UNCHECKED = new Map([
  [
    'packages/metro-config-qnx/src/animation/mappers.native.ts',
    'Copy of react-native-reanimated 4.7.1 src/mappers.native.ts that Metro swaps in; its ' +
      'relative imports only resolve inside that release, and the copy only applies to it.',
  ],
  [
    'packages/metro-config-qnx/src/animation/requestAnimationFrame.ts',
    'Copy of react-native-worklets 0.13.1 src/runLoop/uiRuntime/requestAnimationFrame.ts; ' +
      'same reason as mappers.native.ts.',
  ],
]);

const TS_FILE = /\.(?:ts|tsx|mts|cts)$/;
// `file(line,col): error TS1234: message` or `error TS1234: message`.
const DIAGNOSTIC = /^(?:(.+?)\(\d+,\d+\): )?error TS\d+:/;

/**
 * @param {string[]} args
 * @returns {Promise<{code: number | null, output: string}>}
 */
function runTsc(args) {
  return new Promise((resolve, reject) => {
    const child = spawn(process.execPath, [tsc, ...args], { cwd: root });
    let output = '';
    child.stdout.on('data', (chunk) => (output += chunk));
    child.stderr.on('data', (chunk) => (output += chunk));
    child.on('error', reject);
    child.on('close', (code) => resolve({ code, output }));
  });
}

/**
 * Splits tsc output into diagnostics, each with its continuation lines.
 * @param {string} output
 * @returns {{file: string | undefined, text: string}[]}
 */
export function parseDiagnostics(output) {
  /** @type {{file: string | undefined, text: string}[]} */
  const diagnostics = [];
  for (const line of output.split('\n')) {
    if (line.trim() === '') continue;
    const match = DIAGNOSTIC.exec(line);
    if (match) {
      diagnostics.push({ file: match[1], text: line });
      continue;
    }
    const last = diagnostics.at(-1);
    if (last && /^\s/.test(line)) last.text += '\n' + line;
    else diagnostics.push({ file: undefined, text: line });
  }
  return diagnostics;
}

/** @param {string | undefined} file */
const isThirdParty = (file) => file !== undefined && /(?:^|[\\/])node_modules[\\/]/.test(file);

/**
 * @param {string} project
 * @returns {Promise<{project: string, failures: string[], ignored: Map<string, number>}>}
 */
async function checkProject(project) {
  const { code, output } = await runTsc([
    '--noEmit',
    '--pretty',
    'false',
    '--skipLibCheck',
    'false',
    '-p',
    project,
  ]);
  const failures = [];
  /** @type {Map<string, number>} */
  const ignored = new Map();
  for (const diagnostic of parseDiagnostics(output)) {
    if (isThirdParty(diagnostic.file)) {
      const file = /** @type {string} */ (diagnostic.file);
      const name = file.slice(file.lastIndexOf('node_modules') + 'node_modules/'.length);
      ignored.set(name, (ignored.get(name) ?? 0) + 1);
    } else {
      failures.push(diagnostic.text);
    }
  }
  if (code !== 0 && failures.length === 0 && ignored.size === 0) {
    failures.push(`tsc exited with ${code} and printed no diagnostics:\n${output}`);
  }
  return { project, failures, ignored };
}

/** @param {string} project @returns {Promise<string[]>} */
async function listFiles(project) {
  const { code, output } = await runTsc(['--listFilesOnly', '-p', project]);
  if (code !== 0) throw new Error(`tsc --listFilesOnly -p ${project} failed:\n${output}`);
  return output
    .split('\n')
    .filter(Boolean)
    .map((file) => path.relative(root, file).split(path.sep).join('/'));
}

/** @returns {Promise<string[]>} */
async function coverageFailures() {
  const tracked = execFileSync('git', ['ls-files', 'packages'], { cwd: root, encoding: 'utf8' })
    .split('\n')
    .filter((file) => TS_FILE.test(file));
  const checked = new Set((await Promise.all(PROJECTS.map(listFiles))).flat());
  const failures = [];
  for (const file of tracked) {
    if (UNCHECKED.has(file)) {
      if (checked.has(file)) failures.push(`${file} is checked; remove it from UNCHECKED.`);
    } else if (!checked.has(file)) {
      failures.push(`${file} is in no TypeScript project; add it to a tsconfig in PROJECTS.`);
    }
  }
  for (const file of UNCHECKED.keys()) {
    if (!tracked.includes(file)) failures.push(`${file} is in UNCHECKED but not tracked.`);
  }
  return failures;
}

async function main() {
  const [results, coverage] = await Promise.all([
    Promise.all(PROJECTS.map(checkProject)),
    coverageFailures(),
  ]);
  let failed = false;
  for (const { project, failures, ignored } of results) {
    const thirdParty = [...ignored].map(([file, count]) => `${file} (${count})`).join(', ');
    if (failures.length > 0) {
      failed = true;
      console.error(`✗ ${project}\n${failures.join('\n')}`);
    } else {
      console.log(`✓ ${project}`);
    }
    if (thirdParty) console.log(`  third-party diagnostics, not failed on: ${thirdParty}`);
  }
  if (coverage.length > 0) {
    failed = true;
    console.error(`✗ TypeScript coverage of packages/\n${coverage.join('\n')}`);
  } else {
    console.log(
      `✓ every TypeScript file in packages/ is in a project (${UNCHECKED.size} listed exceptions)`
    );
  }
  process.exitCode = failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  await main();
}
