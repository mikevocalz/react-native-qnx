// SPDX-License-Identifier: MIT
// The Hermes tag and commit are pinned in several files. They must agree, or
// one build path accepts a source tree another rejects.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';

/** @param {string} file */
const read = (file) => readFileSync(new URL(`../../${file}`, import.meta.url), 'utf8');

const prepare = read('scripts/prepare-hermes-qnx.sh');
const cmake = read('cmake/dependencies/Hermes.cmake');
const workflow = read('.github/workflows/hermes-qnx-source-check.yml');

/**
 * @param {string} text
 * @param {RegExp} pattern
 * @param {string} label
 */
const capture = (text, pattern, label) => {
  const match = pattern.exec(text);
  assert.ok(match, `${label} not found`);
  return match[1];
};

const tag = capture(prepare, /^EXPECTED_TAG="([^"]+)"/m, 'prepare-hermes-qnx.sh EXPECTED_TAG');
const commit = capture(
  prepare,
  /^EXPECTED_COMMIT="([0-9a-f]{40})"/m,
  'prepare-hermes-qnx.sh EXPECTED_COMMIT'
);

test('prepare-hermes-qnx.sh and Hermes.cmake pin the same tag', () => {
  assert.equal(capture(cmake, /RNQNX_HERMES_EXPECTED_TAG "([^"]+)"/, 'cmake tag'), tag);
});

test('prepare-hermes-qnx.sh and Hermes.cmake pin the same commit', () => {
  assert.equal(
    capture(cmake, /RNQNX_HERMES_EXPECTED_COMMIT "([0-9a-f]{40})"/, 'cmake commit'),
    commit
  );
});

test('prepare-hermes-qnx.sh source directory names the pinned release', () => {
  const release = tag.replace(/^hermes-v/, '');
  assert.match(prepare, new RegExp(`third-party/hermes-${release.replaceAll('.', '\\.')}`));
});

test('the Hermes source check workflow audits the pinned commit', () => {
  const commits = new Set(
    workflow
      .split('\n')
      .filter((line) => line.includes('hermes'))
      .join('\n')
      .match(/\b[0-9a-f]{40}\b/g)
  );
  assert.deepEqual([...commits], [commit]);
});
