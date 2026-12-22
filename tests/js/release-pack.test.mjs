import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { mkdtemp, readFile, readdir, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { PLATFORM_PACKAGES, releasePack, releaseVersion } from '../../scripts/release-pack.mjs';
import { syncContract } from '../../scripts/sync-release-versions.mjs';

// What an npm release would publish: every package packs, shares one version
// that matches the consumer contract, carries no workspace: ranges and holds
// no build output. Nothing is published.
let checks = 0;
const out = await mkdtemp(path.join(tmpdir(), 'rnqnx-release-pack-'));
try {
  const version = await releaseVersion();
  const report = await releasePack({ out });
  assert.equal(report.published, false);
  assert.deepEqual(
    report.packages.map((/** @type {{name: string}} */ p) => p.name),
    [
      ...PLATFORM_PACKAGES.map((dir) => '@rn-qnx/' + dir),
      '@rn-qnx/react-native-qnx-cli',
      '@rn-qnx/create-app',
    ],
    'publish order: platform packages, CLI, npm create entry'
  );
  checks += 2;
  for (const entry of report.packages) {
    assert.equal(entry.version, version, `${entry.name} at the release version`);
    assert.match(entry.sha256, /^[0-9a-f]{64}$/);
    const manifest = JSON.parse(
      spawnSync('tar', ['-xzOf', entry.file, 'package/package.json'], { encoding: 'utf8' }).stdout
    );
    assert.equal(manifest.name, entry.name);
    assert.ok(
      !JSON.stringify(manifest).includes('workspace:'),
      `${entry.name} has no workspace: ranges`
    );
    assert.equal(manifest.publishConfig?.access, 'public', `${entry.name} publishes public`);
    const listing = spawnSync('tar', ['-tzf', entry.file], { encoding: 'utf8' }).stdout;
    assert.ok(
      !/node_modules|\/build\/|qnxsdp-env/.test(listing),
      `${entry.name} holds no build output`
    );
    checks += 5;
  }
  const create = report.packages[report.packages.length - 1];
  assert.ok(create);
  const createManifest = JSON.parse(
    spawnSync('tar', ['-xzOf', create.file, 'package/package.json'], { encoding: 'utf8' }).stdout
  );
  assert.equal(createManifest.dependencies['@rn-qnx/react-native-qnx-cli'], version);
  assert.equal(createManifest.bin['create-app'], 'index.mjs');
  checks += 2;
  assert.ok((await readdir(out)).includes('release.json'));
  assert.deepEqual(JSON.parse(await readFile(path.join(out, 'release.json'), 'utf8')), report);
  checks += 2;

  // sync-release-versions writes package versions into the contract.
  const contract = "    '@rn-qnx/react-native-qnx': '9.9.9',\n  cliVersion: '9.9.9',\n";
  const synced = await syncContract(contract);
  assert.equal(
    synced,
    `    '@rn-qnx/react-native-qnx': '${version}',\n  cliVersion: '${version}',\n`
  );
  checks++;
  console.log(`release-pack: ${checks} checks passed (nothing published)`);
} finally {
  await rm(out, { recursive: true, force: true });
}
