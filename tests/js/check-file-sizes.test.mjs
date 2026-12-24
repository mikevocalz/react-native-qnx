// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdirSync, mkdtempSync, realpathSync, renameSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';

import {
  checkFileSizes,
  isAllowed,
  listChanges,
  loadAllowlist,
} from '../../scripts/check-file-sizes.mjs';

// Throwaway repository: a base commit holding one large existing receipt, and a
// branch that adds, grows and moves files. Exercises the module API and the CLI
// (exit codes, --base, the merge-base default and the allowlist).
const script = fileURLToPath(new URL('../../scripts/check-file-sizes.mjs', import.meta.url));
const temp = mkdtempSync(join(realpathSync(tmpdir()), 'file-size-guard-'));
const repo = join(temp, 'repo');
const LIMIT = 1000;

/** @param {string[]} args @param {string} [cwd] */
function git(args, cwd = repo) {
  const result = spawnSync('git', args, {
    cwd,
    encoding: 'utf8',
    env: {
      ...process.env,
      GIT_CONFIG_GLOBAL: '/dev/null',
      GIT_CONFIG_NOSYSTEM: '1',
      GIT_AUTHOR_NAME: 'fixture',
      GIT_AUTHOR_EMAIL: 'fixture@example.invalid',
      GIT_COMMITTER_NAME: 'fixture',
      GIT_COMMITTER_EMAIL: 'fixture@example.invalid',
    },
  });
  assert.equal(result.status, 0, `git ${args.join(' ')}: ${result.stderr}`);
  return result.stdout.trim();
}

/** @param {string} file @param {number} bytes @param {string} [fill] */
function put(file, bytes, fill = 'x') {
  const absolute = join(repo, file);
  mkdirSync(dirname(absolute), { recursive: true });
  writeFileSync(absolute, fill.repeat(bytes));
}

/** @param {string[]} args */
function cli(args) {
  return spawnSync(
    process.execPath,
    [script, '--repo', repo, '--max-bytes', String(LIMIT), ...args],
    {
      encoding: 'utf8',
    }
  );
}

try {
  mkdirSync(repo);
  git(['init', '--quiet', '--initial-branch=main']);
  put('docs/evidence/old/build.log', 5 * LIMIT); // existing receipt above the limit
  put('docs/evidence/old/frame.bmp', 10); // existing uncompressed image
  put('src/small.txt', 10);
  put('src/grows.txt', 10);
  put('src/already-big.txt', 2 * LIMIT);
  put('src/moved.txt', 3 * LIMIT, 'm');
  git(['add', '.']);
  git(['commit', '--quiet', '-m', 'base']);
  const base = git(['rev-parse', 'HEAD']);
  // The CLI's default base is merge-base(origin/main, HEAD).
  git(['update-ref', 'refs/remotes/origin/main', base]);

  git(['checkout', '--quiet', '-b', 'feature']);
  put('docs/evidence/new/ok.log', LIMIT); // exactly the limit: accepted
  put('docs/evidence/new/huge.log', LIMIT + 1);
  put('docs/evidence/new/frame.BMP', 20); // small, but uncompressed
  put('docs/evidence/new/frame.tiff', 20);
  put('docs/evidence/new/frame.png', 20);
  put('src/grows.txt', LIMIT + 50); // crosses the limit in this change
  put('src/already-big.txt', 3 * LIMIT); // was already above it
  put('src/small.txt', 20);
  mkdirSync(join(repo, 'lib'), { recursive: true });
  renameSync(join(repo, 'src/moved.txt'), join(repo, 'lib/moved.txt')); // a move, not new weight
  git(['add', '-A']);
  git(['commit', '--quiet', '-m', 'feature']);
  const head = git(['rev-parse', 'HEAD']);

  // listChanges: statuses, renames reported once under the new path.
  const changes = listChanges(repo, base, head);
  const byPath = new Map(changes.map((c) => [c.path, c]));
  assert.equal(byPath.get('lib/moved.txt')?.status, 'R');
  assert.equal(byPath.get('lib/moved.txt')?.oldPath, 'src/moved.txt');
  assert.equal(byPath.get('docs/evidence/new/huge.log')?.status, 'A');
  assert.equal(byPath.get('src/grows.txt')?.status, 'M');
  assert.equal(byPath.has('docs/evidence/old/build.log'), false);

  // checkFileSizes: exactly the expected findings.
  const result = checkFileSizes({ cwd: repo, base, head, maxBytes: LIMIT, allowlist: [] });
  const found = result.violations.map((v) => `${v.kind}:${v.path}`).sort();
  assert.deepEqual(found, [
    'grew-past-limit:src/grows.txt',
    'too-large:docs/evidence/new/huge.log',
    'uncompressed-image:docs/evidence/new/frame.BMP',
    'uncompressed-image:docs/evidence/new/frame.tiff',
  ]);
  const grew = result.violations.find((v) => v.kind === 'grew-past-limit');
  assert.equal(grew?.previousBytes, 10);
  assert.equal(grew?.bytes, LIMIT + 50);

  // Allowlist: exact file and directory prefix.
  const allowlist = [
    { path: 'docs/evidence/new/huge.log', reason: 'fixture: proves exact-path entries' },
    { path: 'src/', reason: 'fixture: proves directory entries' },
  ];
  assert.equal(isAllowed('src/grows.txt', allowlist), true);
  assert.equal(isAllowed('srcx/grows.txt', allowlist), false);
  assert.equal(isAllowed('docs/evidence/new/huge.log.gz', allowlist), false);
  const allowedResult = checkFileSizes({ cwd: repo, base, head, maxBytes: LIMIT, allowlist });
  assert.deepEqual(allowedResult.allowed.sort(), ['docs/evidence/new/huge.log', 'src/grows.txt']);
  assert.deepEqual(allowedResult.violations.map((v) => v.path).sort(), [
    'docs/evidence/new/frame.BMP',
    'docs/evidence/new/frame.tiff',
  ]);

  // Allowlist validation: a reason is mandatory and wildcards are refused.
  const badAllowlist = join(temp, 'bad.json');
  writeFileSync(badAllowlist, JSON.stringify({ entries: [{ path: 'a.bin', reason: '' }] }));
  assert.throws(() => loadAllowlist(badAllowlist), /needs a "reason"/);
  writeFileSync(
    badAllowlist,
    JSON.stringify({ entries: [{ path: 'docs/*.bmp', reason: 'fixture wildcard entry' }] })
  );
  assert.throws(() => loadAllowlist(badAllowlist), /wildcard/);
  assert.deepEqual(loadAllowlist(join(temp, 'missing.json')), []);

  // CLI with the merge-base default: fails, names each offending file once.
  const failing = cli([]);
  assert.equal(failing.status, 1, failing.stdout + failing.stderr);
  assert.match(failing.stderr, /4 file\(s\) rejected/);
  assert.match(failing.stderr, /docs\/evidence\/new\/huge\.log .*larger than/);
  assert.match(failing.stderr, /frame\.BMP .*uncompressed image/);
  assert.match(failing.stderr, /src\/grows\.txt .*grew from 10 B/);
  assert.doesNotMatch(failing.stderr, /already-big|moved\.txt|old\/build\.log|frame\.png/);

  // CLI with --base and a repository allowlist covering every finding: passes.
  const allowFile = join(repo, 'scripts/file-size-allowlist.json');
  mkdirSync(dirname(allowFile), { recursive: true });
  writeFileSync(
    allowFile,
    JSON.stringify({
      entries: [
        ...allowlist,
        { path: 'docs/evidence/new/frame.BMP', reason: 'fixture: byte-exact capture' },
        { path: 'docs/evidence/new/frame.tiff', reason: 'fixture: byte-exact capture' },
      ],
    })
  );
  const passing = cli(['--base', base]);
  assert.equal(passing.status, 0, passing.stdout + passing.stderr);
  assert.match(passing.stdout, /allowlisted: docs\/evidence\/new\/huge\.log/);

  // An unchanged tree passes; bad arguments and unknown revisions exit 2.
  const same = cli(['--base', head]);
  assert.equal(same.status, 0, same.stderr);
  assert.match(same.stdout, /0 added or changed file\(s\)/);
  assert.equal(cli(['--max-bytes', '0']).status, 2);
  assert.equal(cli(['--base', 'no-such-revision']).status, 2);
  assert.equal(cli(['--bogus']).status, 2);
  git(['update-ref', '-d', 'refs/remotes/origin/main']);
  const noBase = cli([]);
  assert.equal(noBase.status, 2);
  assert.match(noBase.stderr, /pass --base/);

  console.log('check-file-sizes: guard tests passed');
} finally {
  rmSync(temp, { recursive: true, force: true });
}
