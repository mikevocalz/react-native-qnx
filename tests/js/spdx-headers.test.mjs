// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { execFileSync, spawnSync } from 'node:child_process';
import { mkdir, mkdtemp, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { hasSpdxHeader, isExempt, needsHeader } from '../../scripts/check-spdx-headers.mjs';

const script = path.resolve('scripts/check-spdx-headers.mjs');

// Unit rules.
assert.equal(hasSpdxHeader('// SPDX-License-Identifier: MIT\nint x;\n'), true);
assert.equal(hasSpdxHeader('#!/bin/sh\n# SPDX-License-Identifier: MIT\n'), true);
assert.equal(hasSpdxHeader('/* SPDX-License-Identifier: MIT */\n'), true);
assert.equal(hasSpdxHeader('// SPDX-License-Identifier: Apache-2.0\n'), false);
assert.equal(
  hasSpdxHeader('// SPDX-License-Identifier: MIT-0\n'),
  false,
  'MIT-0 is another license'
);
assert.equal(hasSpdxHeader('int x;\n'), false);
assert.equal(
  hasSpdxHeader('// SPDX-License-Identifier: MIT OR GPL-3.0-only\n'),
  false,
  'a compound expression is not MIT-only'
);
assert.equal(hasSpdxHeader('<!-- SPDX-License-Identifier: MIT -->\n'), true);
assert.equal(
  hasSpdxHeader(`${'\n'.repeat(10)}// SPDX-License-Identifier: MIT\n`),
  false,
  'the header must be near the top'
);
for (const file of ['a.cpp', 'a.h', 'a.hpp', 'a.c', 'a.mjs', 'a.js', 'a.ts', 'a.tsx', 'a.qml']) {
  assert.equal(needsHeader(`src/${file}`), true, file);
}
for (const file of ['x/CMakeLists.cmake', 'tool.py', 'run.sh'])
  assert.equal(needsHeader(file), true);
for (const file of ['README.md', 'package.json', 'CMakeLists.txt', 'icon.png']) {
  assert.equal(needsHeader(file), false, file);
}
assert.equal(isExempt('packages/qnx-nitro-runtime/cpp/generated/X.binding.cpp'), true);
assert.equal(isExempt('vnext/third_party/lib/a.c'), true);
assert.equal(isExempt('patches/react-native@0.88.1.patch'), true);
assert.equal(isExempt('docs/evidence/run/script.sh'), true);
assert.equal(isExempt('vnext/src/runtime/QtJsThread.cpp'), false);

// End to end in a throwaway repository: only files added after the base are
// checked, so an old file without a header and a modified one pass.
const repo = await mkdtemp(path.join(tmpdir(), 'rnqnx-spdx-'));
try {
  /** @param {string[]} args */
  const git = (...args) =>
    execFileSync('git', ['-c', 'user.name=test', '-c', 'user.email=test@example.com', ...args], {
      cwd: repo,
      stdio: 'pipe',
    });
  /** @param {string} file @param {string} text */
  const put = async (file, text) => {
    await mkdir(path.dirname(path.join(repo, file)), { recursive: true });
    await writeFile(path.join(repo, file), text);
  };
  /** @param {string[]} args */
  const run = (...args) =>
    spawnSync(process.execPath, [script, ...args], { cwd: repo, encoding: 'utf8', timeout: 30000 });

  git('init', '-q', '-b', 'base');
  await put('src/old.cpp', 'int old;\n');
  await put('src/renamed.ts', 'export const a = 1;\n');
  git('add', '.');
  git('commit', '-q', '-m', 'base');
  git('checkout', '-q', '-b', 'work');
  await put('src/old.cpp', 'int old;\nint changed;\n');
  git('mv', 'src/renamed.ts', 'src/moved.ts');
  await put('src/good.cpp', '// SPDX-License-Identifier: MIT\nint good;\n');
  await put('scripts/good.sh', '#!/bin/sh\n# SPDX-License-Identifier: MIT\necho ok\n');
  await put('src/bad.ts', 'export const bad = 1;\n');
  await put('src/generated/out.cpp', 'int generated;\n');
  await put('docs/notes.md', 'no header needed\n');
  git('add', '.');
  git('commit', '-q', '-m', 'work');

  const failing = run('--base', 'base');
  assert.equal(failing.status, 1, failing.stdout + failing.stderr);
  assert.match(failing.stderr, /src\/bad\.ts/);
  for (const file of ['old.cpp', 'moved.ts', 'good.cpp', 'good.sh', 'out.cpp', 'notes.md']) {
    assert.doesNotMatch(failing.stderr, new RegExp(file.replace('.', '\\.')), file);
  }

  await put('src/bad.ts', '// SPDX-License-Identifier: MIT\nexport const bad = 1;\n');
  git('commit', '-q', '-am', 'header');
  const passing = run('--base', 'base');
  assert.equal(passing.status, 0, passing.stdout + passing.stderr);
  assert.match(passing.stdout, /checked 3 source file\(s\) added since base; all carry MIT/);

  const viaEnv = spawnSync(process.execPath, [script], {
    cwd: repo,
    encoding: 'utf8',
    env: { ...process.env, SPDX_BASE: 'base' },
  });
  assert.equal(viaEnv.status, 0, viaEnv.stderr);

  const missingBase = run('--base', 'no-such-ref');
  assert.equal(missingBase.status, 1);
  assert.match(missingBase.stderr, /Base ref no-such-ref is not available/);

  const explicit = run('src/old.cpp');
  assert.equal(explicit.status, 1, 'explicit files are checked even when not new');
} finally {
  await rm(repo, { recursive: true, force: true });
}

console.log('spdx-headers tests passed');
