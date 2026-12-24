// SPDX-License-Identifier: MIT
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import {
  mkdirSync,
  mkdtempSync,
  readdirSync,
  readFileSync,
  realpathSync,
  rmSync,
  writeFileSync,
} from 'node:fs';
import { tmpdir } from 'node:os';
import { join } from 'node:path';
import { fileURLToPath } from 'node:url';

import { GENERATORS, findNitroConfigs } from '../../scripts/codegen.mjs';

// scripts/codegen.mjs is the one entry point for committed generated code. These
// checks keep it complete: a new *-codegen.mjs script or package.json check that
// the runner does not call would otherwise drift without the required CI job
// noticing. The generators themselves run in `pnpm codegen:check`.
const root = fileURLToPath(new URL('../..', import.meta.url));
const runner = join(root, 'scripts/codegen.mjs');

// Every committed-output generator is registered, once, and exists.
// fabric-codegen.mjs writes into the CMake build directory only (ADR-0029).
const BUILD_TIME_ONLY = new Set(['scripts/fabric-codegen.mjs']);
const onDisk = readdirSync(join(root, 'scripts'))
  .filter((name) => /-codegen\.mjs$/.test(name))
  .map((name) => `scripts/${name}`)
  .filter((script) => !BUILD_TIME_ONLY.has(script))
  .sort();
const registered = GENERATORS.map((g) => g.script);
assert.deepEqual([...registered].sort(), onDisk, 'scripts/codegen.mjs GENERATORS is incomplete');
assert.equal(new Set(registered).size, registered.length, 'a generator is listed twice');
assert.equal(new Set(GENERATORS.map((g) => g.name)).size, GENERATORS.length);
for (const script of registered) {
  assert.match(
    readFileSync(join(root, script), 'utf8'),
    /--check/,
    `${script} must support --check`
  );
}

// Each per-generator package.json check calls a registered generator, and the
// aggregate scripts call the runner.
const pkg = JSON.parse(readFileSync(join(root, 'package.json'), 'utf8'));
assert.equal(pkg.scripts.codegen, 'node scripts/codegen.mjs --write');
assert.equal(pkg.scripts['codegen:check'], 'node scripts/codegen.mjs --check');
for (const [name, command] of Object.entries(pkg.scripts)) {
  const match = /^node (scripts\/[\w-]+-codegen\.mjs) --check$/.exec(String(command));
  if (match)
    assert.ok(registered.includes(match[1]), `${name} runs ${match[1]}, not in the runner`);
}

// Nitrogen guard: finds nested nitro.json, ignores node_modules.
const temp = mkdtempSync(join(realpathSync(tmpdir()), 'codegen-runner-'));
try {
  mkdirSync(join(temp, 'a/b'), { recursive: true });
  mkdirSync(join(temp, 'c/node_modules/dep'), { recursive: true });
  writeFileSync(join(temp, 'c/node_modules/dep/nitro.json'), '{}');
  assert.deepEqual(findNitroConfigs(temp), []);
  writeFileSync(join(temp, 'a/b/nitro.json'), '{}');
  assert.deepEqual(findNitroConfigs(temp), [join(temp, 'a/b/nitro.json')]);
} finally {
  rmSync(temp, { recursive: true, force: true });
}

// CLI argument handling (exit 2) and --list; no generator runs here.
/** @param {string[]} args */
const run = (args) => spawnSync(process.execPath, [runner, ...args], { encoding: 'utf8' });
assert.equal(run([]).status, 2);
assert.equal(run(['--write', '--check']).status, 2);
assert.equal(run(['--check', '--only', 'no-such-generator']).status, 2);
assert.equal(run(['--bogus']).status, 2);
const listed = run(['--list']);
assert.equal(listed.status, 0, listed.stderr);
for (const g of GENERATORS) assert.match(listed.stdout, new RegExp(`^${g.name} `, 'm'));

console.log('codegen-runner: registry, package scripts, Nitrogen guard and CLI checks passed');
