#!/usr/bin/env node
// Runs every tests/js/*.test.{mjs,ts} file under the Node test runner, each in
// its own process, and reports every failure instead of stopping at the first.
//
//   pnpm test:js                      all files, one at a time
//   pnpm test:js -- qnx-runner        only files whose name contains a filter
//   pnpm test:js -- --coverage        also write coverage/js/lcov.info
//   pnpm test:js -- --junit=out.xml   also write a JUnit report (CI)
//
// RNQNX_JS_TEST_CONCURRENCY sets how many files run at once (default 1: some
// files bind fixed ports or share temporary paths).

import { spawnSync } from 'node:child_process';
import { mkdirSync, readdirSync } from 'node:fs';
import path from 'node:path';

const root = process.cwd();
const testDir = path.join(root, 'tests', 'js');

const args = process.argv.slice(2).filter((arg) => arg !== '--');
const coverage = args.includes('--coverage');
const junit = args.find((arg) => arg.startsWith('--junit='))?.slice('--junit='.length);
const filters = args.filter((arg) => !arg.startsWith('--'));

const files = readdirSync(testDir)
  .filter((file) => file.endsWith('.test.mjs') || file.endsWith('.test.ts'))
  .filter((file) => filters.length === 0 || filters.some((filter) => file.includes(filter)))
  .sort()
  .map((file) => path.join('tests', 'js', file));

if (files.length === 0) {
  console.error(
    filters.length === 0
      ? 'No JavaScript tests found in tests/js.'
      : `No test file matches ${filters.join(', ')}.`
  );
  process.exit(1);
}

const concurrency = Number.parseInt(process.env.RNQNX_JS_TEST_CONCURRENCY ?? '1', 10);
if (!Number.isInteger(concurrency) || concurrency < 1) {
  console.error('RNQNX_JS_TEST_CONCURRENCY must be a whole number of 1 or more.');
  process.exit(1);
}

const nodeArgs = [
  '--test',
  `--test-concurrency=${concurrency}`,
  '--test-reporter=spec',
  '--test-reporter-destination=stdout',
];
if (junit) {
  mkdirSync(path.dirname(path.resolve(junit)), { recursive: true });
  nodeArgs.push('--test-reporter=junit', `--test-reporter-destination=${junit}`);
}
if (coverage) {
  mkdirSync(path.join(root, 'coverage', 'js'), { recursive: true });
  nodeArgs.push(
    '--experimental-test-coverage',
    '--test-coverage-exclude=tests/**',
    '--test-coverage-exclude=**/node_modules/**',
    '--test-reporter=lcov',
    '--test-reporter-destination=coverage/js/lcov.info'
  );
}

console.log(`Running ${files.length} JavaScript test file(s), ${concurrency} at a time.`);
// A runner started from inside a test (tests/js/js-runner.test.mjs) must not
// inherit the parent's child-process protocol, or it reports to the parent
// instead of exiting with its own status.
const env = { ...process.env };
delete env.NODE_TEST_CONTEXT;
const result = spawnSync(process.execPath, [...nodeArgs, ...files], {
  stdio: 'inherit',
  cwd: root,
  env,
});
if (result.error) {
  console.error(result.error);
  process.exit(1);
}
process.exit(result.status ?? 1);
