#!/usr/bin/env node
// SPDX-License-Identifier: MIT
// Install the exact release artifacts outside the monorepo before publishing.
import { createHash } from 'node:crypto';
import { execFileSync } from 'node:child_process';
import { mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { CONSUMER_CONTRACT } from '../packages/react-native-qnx-cli/src/consumer-contract.mjs';
import { CLI_PACKAGE, CREATE_PACKAGE, PLATFORM_PACKAGES } from './release-pack.mjs';

const artifacts = process.argv[2];
if (!artifacts || process.argv.length !== 3) {
  throw new Error('Usage: node scripts/verify-release-install.mjs <release-directory>');
}
const dir = path.resolve(artifacts);
const report = JSON.parse(await readFile(path.join(dir, 'release.json'), 'utf8'));
const names = [...PLATFORM_PACKAGES.map((name) => '@rn-qnx/' + name), CLI_PACKAGE, CREATE_PACKAGE];
/** @type {{name: string, version: string, file: string, sha256: string}[]} */
const entries = report.packages;
if (report.published !== false || entries.length !== names.length) {
  throw new Error('Expected the complete unpublished npm release.');
}
const work = await mkdtemp(path.join(tmpdir(), 'rnqnx-registry-install-'));
try {
  const deps = { ...CONSUMER_CONTRACT.packages, ...CONSUMER_CONTRACT.routerPackages };
  /** @type {Record<string, string>} */
  const dependencies = { ...deps, 'react-native-svg': '15.16.2' };
  for (const [index, name] of names.entries()) {
    const entry = entries[index];
    if (entry.name !== name || entry.version !== report.version) {
      throw new Error(`Wrong release identity for ${name}`);
    }
    const file = path.join(dir, path.basename(entry.file));
    const hash = createHash('sha256')
      .update(await readFile(file))
      .digest('hex');
    if (hash !== entry.sha256) throw new Error(`${name}: artifact checksum mismatch`);
    dependencies[name] = 'file:' + file;
  }
  await writeFile(
    path.join(work, 'package.json'),
    JSON.stringify({
      name: 'rnqnx-clean-release-test',
      version: '0.0.0',
      private: true,
      dependencies,
    })
  );
  execFileSync(
    'npm',
    [
      'install',
      '--ignore-scripts',
      '--strict-peer-deps',
      '--engine-strict',
      '--no-audit',
      '--no-fund',
    ],
    { cwd: work, stdio: 'inherit', timeout: 5 * 60 * 1000 }
  );
  for (const name of names) {
    const installed = JSON.parse(
      await readFile(path.join(work, 'node_modules', name, 'package.json'), 'utf8')
    );
    if (installed.name !== name || installed.version !== report.version) {
      throw new Error(`${name}: installed artifact identity mismatch`);
    }
  }
  const output = execFileSync(
    process.execPath,
    [
      path.join(work, 'node_modules', CREATE_PACKAGE, 'index.mjs'),
      'sample-app',
      '--packages',
      'registry',
    ],
    { cwd: work, encoding: 'utf8', timeout: 60 * 1000 }
  );
  const sample = JSON.parse(await readFile(path.join(work, 'sample-app', 'package.json'), 'utf8'));
  for (const name of names.slice(0, PLATFORM_PACKAGES.length)) {
    if (sample.dependencies[name] !== report.version) {
      throw new Error(`${name}: generated application has the wrong registry pin`);
    }
  }
  if (sample.devDependencies[CLI_PACKAGE] !== report.version) {
    throw new Error('Generated application has the wrong registry CLI pin.');
  }
  console.log(output.trim(), '\nVerified clean npm installation and registry-mode scaffolding.');
} finally {
  await rm(work, { recursive: true, force: true });
}
