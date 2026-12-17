import assert from 'node:assert/strict';
import { cp, mkdir, mkdtemp, readFile, writeFile, symlink, rm } from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { syncDocs } from '../../scripts/lib/docs-model.mjs';

const root = process.cwd();
const temporary = await mkdtemp(path.join(tmpdir(), 'rnqnx-docs-'));
try {
  for (const file of [
    'package.json',
    '.project-state.json',
    'README.md',
    'docs',
    'LICENSE',
    'THIRD_PARTY_NOTICES.md',
    'SECURITY.md',
    'CODE_OF_CONDUCT.md',
    'CONTRIBUTING.md',
    'TODO.md',
    // Linked from the compatibility matrix and the getting-started and v1 pages,
    // which syncDocs checks for existing link targets and heading anchors.
    'apps/performance-lab/README.md',
    'packages/expo-image-qnx/README.md',
    'packages/expo-qnx/README.md',
    'packages/expo-router-qnx/README.md',
    'packages/qnx-devtools/README.md',
    'scripts/qt-public/README.md',
    'scripts/qt-public/patches/qtbase-qnx-software-grab.patch',
    'scripts/qualify-qnx-evidence.mjs',
    'docs-site/README.md',
    'docs-site/scripts/freeze-candidate.mjs',
    // Linked from the software keyboard section of docs/component-support.md.
    'tests/cpp/MarathonKeyboardTest.cpp',
    'tests/cpp/TextInputImeHintsTest.cpp',
    'tests/js/marathon-keyboard-avoiding-view.test.mjs',
  ]) {
    await mkdir(path.dirname(path.join(temporary, file)), { recursive: true });
    await cp(path.join(root, file), path.join(temporary, file), { recursive: true });
  }
  await symlink(path.join(root, 'node_modules'), path.join(temporary, 'node_modules'), 'dir');
  const baseline = await syncDocs(temporary);
  assert.equal(baseline.components, 24);
  assert.equal(baseline.gates, 11);
  // Exercise the actual pending set without requiring specific gates to stay open.
  const gateFile = path.join(temporary, 'docs/releases/v1-readiness.json');
  const gates = await readFile(gateFile, 'utf8');
  const pending = JSON.parse(gates).gates.filter(
    (/** @type {{status: string}} */ gate) => !['passed', 'waived'].includes(gate.status)
  );
  if (pending.length) {
    await assert.rejects(syncDocs(temporary, false, true), (error) => {
      assert.ok(error instanceof Error);
      const [heading, ...rows] = error.message.split('\n');
      assert.equal(heading, 'v1 is not release-ready:');
      assert.deepEqual(
        rows,
        pending.map(
          (/** @type {{id: string, status: string, title: string}} */ gate) =>
            `  ${gate.id} ${gate.status}: ${gate.title}`
        )
      );
      return true;
    });
  } else {
    await syncDocs(temporary, false, true);
  }
  const stateFile = path.join(temporary, '.project-state.json');
  const state = await readFile(stateFile, 'utf8');
  await writeFile(stateFile, state.replace('0.88.1', '0.88.0-rc.3'));
  await assert.rejects(syncDocs(temporary), /project-state.json is stale/);
  await syncDocs(temporary, true);
  assert.equal(await readFile(stateFile, 'utf8'), state);
  const manifestFile = path.join(temporary, 'package.json');
  const manifest = await readFile(manifestFile, 'utf8');
  await writeFile(manifestFile, manifest.replace('"react": "19.3.0"', '"react": "0.0.0"'));
  await assert.rejects(
    syncDocs(temporary, true),
    /react: installed .* disagrees with package.json/
  );
  assert.equal(
    await readFile(stateFile, 'utf8'),
    state,
    'drift must fail before rewriting records'
  );
  await writeFile(manifestFile, manifest);
  const supportFile = path.join(temporary, 'docs/component-support.json');
  const support = await readFile(supportFile, 'utf8');
  const invalid = JSON.parse(support);
  invalid.components[0].evidence.pi400 = [];
  await writeFile(supportFile, JSON.stringify(invalid));
  await assert.rejects(syncDocs(temporary), /Device result requires evidence/);
  invalid.components[0] = JSON.parse(support).components[0];
  invalid.components[0].pi4Qsti = 'scoped';
  await writeFile(supportFile, JSON.stringify(invalid));
  await assert.rejects(syncDocs(temporary), /Device result requires evidence: View\/pi4Qsti/);
  invalid.components[0] = JSON.parse(support).components[0];
  invalid.components.push(invalid.components[0]);
  await writeFile(supportFile, JSON.stringify(invalid));
  await assert.rejects(syncDocs(temporary), /duplicate component/);
  await writeFile(supportFile, support);
  const unproven = JSON.parse(gates);
  unproven.gates[0].evidence = [];
  unproven.gates[0].status = 'passed';
  await writeFile(gateFile, JSON.stringify(unproven));
  await assert.rejects(syncDocs(temporary), /Passed release gate requires evidence/);
  const incomplete = JSON.parse(gates);
  incomplete.gates.pop();
  await writeFile(gateFile, JSON.stringify(incomplete));
  await assert.rejects(syncDocs(temporary), /retain every required release gate/);
  const waiver = {
    by: 'Owner',
    at: '2026-12-16',
    reason: 'Test reason.',
    followUp: 'Test follow-up.',
  };
  const unsigned = JSON.parse(gates);
  unsigned.gates[0].status = 'waived';
  unsigned.gates[0].waiver = { ...waiver, followUp: ' ' };
  await writeFile(gateFile, JSON.stringify(unsigned));
  await assert.rejects(syncDocs(temporary), /Waived release gate requires waiver/);
  const stray = JSON.parse(gates);
  stray.gates[0].status = 'pending';
  stray.gates[0].waiver = waiver;
  await writeFile(gateFile, JSON.stringify(stray));
  await assert.rejects(syncDocs(temporary), /Only a waived release gate may carry a waiver/);
  const waived = JSON.parse(gates);
  for (const gate of waived.gates) {
    gate.status = 'passed';
    delete gate.waiver;
  }
  waived.gates[0].status = 'waived';
  waived.gates[0].waiver = waiver;
  await writeFile(gateFile, JSON.stringify(waived));
  await syncDocs(temporary, true);
  const result = await syncDocs(temporary, false, true);
  assert.deepEqual(result.waived, [
    `${waived.gates[0].id}: waived by Owner on 2026-12-16. Test reason. Follow-up: Test follow-up.`,
  ]);
  await writeFile(gateFile, gates);
  await syncDocs(temporary, true);
  const readmeFile = path.join(temporary, 'README.md');
  const readme = await readFile(readmeFile, 'utf8');
  const staleSummary = readme.replace(
    /(<!-- generated:component-summary:start -->[\s\S]*?\| `View` +\|) partial/,
    '$1 unverified'
  );
  assert.notEqual(staleSummary, readme, 'the fixture must change the generated summary');
  await writeFile(readmeFile, staleSummary);
  await assert.rejects(syncDocs(temporary), /README.md is stale/);
  await writeFile(readmeFile, readme);
  await writeFile(readmeFile, readme.replace('generated:dependencies:end', 'missing-marker'));
  await assert.rejects(syncDocs(temporary), /Missing or duplicate generated markers/);
  await writeFile(readmeFile, readme);
  const guide = path.join(temporary, 'docs/getting-started/qnx-cli.md');
  const guideText = await readFile(guide, 'utf8');
  await writeFile(guide, `${guideText}\n[gone](../../README.md#no-such-heading)\n`);
  await assert.rejects(
    syncDocs(temporary),
    /#no-such-heading, which is not a heading in README.md/
  );
  await writeFile(guide, `${guideText}\n[gone](missing-page.md)\n`);
  await assert.rejects(syncDocs(temporary), /ENOENT/);
  await writeFile(guide, guideText);
  console.log(
    'docs-validation.test.mjs passed (stale pins, installed drift, evidence requirements, duplicate components, markers and release blockers)'
  );
} finally {
  await rm(temporary, { recursive: true, force: true });
}
