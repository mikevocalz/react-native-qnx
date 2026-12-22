import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtemp, mkdir, writeFile, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';

const runner = path.join(process.cwd(), 'scripts/run-js-tests.mjs');
const temporary = await mkdtemp(path.join(tmpdir(), 'rnqnx-test-runner-'));
/** @param {string[]} [args] */
function run(args = []) {
  const result = spawnSync(process.execPath, [runner, ...args], {
    cwd: temporary,
    encoding: 'utf8',
    timeout: 10000,
  });
  assert.equal(result.error, undefined);
  return result;
}
try {
  assert.equal(run().status, 1, 'missing test directory must fail');
  await mkdir(path.join(temporary, 'tests/js'), { recursive: true });
  assert.equal(run().status, 1, 'empty test directory must fail');
  await writeFile(
    path.join(temporary, 'tests/js/missing-input.test.mjs'),
    "import { readFile } from 'node:fs/promises';\nawait readFile('missing-receipt.json');\n"
  );
  const missingInput = run();
  assert.equal(missingInput.status, 1, 'ENOENT inside a test must not turn the suite into a skip');
  assert.match(missingInput.stdout + missingInput.stderr, /ENOENT/);
  assert.match(missingInput.stdout, /fail 1/);

  // A failing file does not hide the files after it: each runs in its own
  // process and every failure is reported.
  await writeFile(
    path.join(temporary, 'tests/js/zz-later.test.mjs'),
    "console.log('later file ran');\n"
  );
  const both = run();
  assert.equal(both.status, 1, 'one failing file still fails the suite');
  assert.match(both.stdout, /later file ran/);
  assert.match(both.stdout, /pass 1/);
  assert.match(both.stdout, /fail 1/);

  // A name filter runs only the matching files.
  const filtered = run(['zz-later']);
  assert.equal(filtered.status, 0, filtered.stdout + filtered.stderr);
  assert.match(filtered.stdout, /Running 1 JavaScript test file/);
  assert.equal(run(['no-such-file']).status, 1, 'a filter that matches nothing must fail');
  console.log('js-runner.test.mjs passed (missing, empty, failing, later and filtered suites)');
} finally {
  await rm(temporary, { recursive: true, force: true });
}
