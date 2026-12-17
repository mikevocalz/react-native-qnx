import { readFile, access, writeFile } from 'node:fs/promises';
import { existsSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import { format } from 'prettier';

/** @param {string} file */
async function json(file) {
  return JSON.parse(await readFile(file, 'utf8'));
}

/** @param {string} source */
function withoutCodeFences(source) {
  return source.replace(/^```[\s\S]*?^```/gm, '');
}

/**
 * GitHub heading anchors: lowercase, markup and punctuation dropped, spaces to hyphens.
 * @param {string} source
 */
function markdownAnchors(source) {
  const anchors = new Set();
  for (const match of withoutCodeFences(source).matchAll(/^#{1,6}\s+(.+?)\s*#*\s*$/gm)) {
    anchors.add(
      match[1]
        .toLowerCase()
        .replace(/[`*_]/g, '')
        .replace(/[^\p{L}\p{N}\- ]/gu, '')
        .replace(/ /g, '-')
    );
  }
  return anchors;
}

/**
 * @param {string} root
 * @param {string} directory
 * @returns {Promise<string[]>}
 */
async function markdownIn(root, directory) {
  const { readdir } = await import('node:fs/promises');
  const found = [];
  for (const entry of await readdir(path.join(root, directory), { withFileTypes: true })) {
    const relative = `${directory}/${entry.name}`;
    if (entry.isDirectory()) found.push(...(await markdownIn(root, relative)));
    else if (entry.name.endsWith('.md')) found.push(relative);
  }
  return found;
}

/**
 * Resolves `<name>/package.json`. A few packages (@legendapp/list) publish an
 * `exports` map that does not list it, so `require.resolve` throws
 * ERR_PACKAGE_PATH_NOT_EXPORTED; those are found by directory instead.
 * @param {NodeJS.Require} require
 * @param {string} name
 */
function resolvePackageJson(require, name) {
  try {
    return require.resolve(`${name}/package.json`);
  } catch (error) {
    if (/** @type {NodeJS.ErrnoException} */ (error).code !== 'ERR_PACKAGE_PATH_NOT_EXPORTED') {
      throw error;
    }
    for (const directory of require.resolve.paths(name) ?? []) {
      const candidate = path.join(directory, name, 'package.json');
      if (existsSync(candidate)) return candidate;
    }
    throw error;
  }
}

/** @param {string} root */
export async function dependencyBaseline(root) {
  const manifest = await json(path.join(root, 'package.json'));
  const require = createRequire(path.join(root, 'package.json'));
  const direct = manifest.devDependencies;
  for (const [name, version] of Object.entries(direct)) {
    const installed = await json(resolvePackageJson(require, name));
    if (installed.version !== version) {
      throw new Error(
        `${name}: installed ${installed.version} disagrees with package.json ${version}`
      );
    }
  }
  const expoRequire = createRequire(require.resolve('expo/package.json'));
  const rnPath = require.resolve('react-native/package.json');
  const rn = await json(rnPath);
  return {
    reactNative: direct['react-native'],
    react: direct.react,
    expo: direct.expo,
    metro: direct.metro,
    reactNativeMetroConfig: direct['@react-native/metro-config'],
    babelPresetExpo: direct['babel-preset-expo'],
    nitroCore: direct['nitro-core'],
    nitroModules: direct['react-native-nitro-modules'],
    nitrogen: direct.nitrogen,
    typescript: direct.typescript,
    codegenTypescript: direct['@typescript/typescript6'],
    node: manifest.engines.node,
    packageManager: manifest.packageManager,
    expoModulesCore: (await json(expoRequire.resolve('expo-modules-core/package.json'))).version,
    expoMetro: (await json(expoRequire.resolve('@expo/metro/package.json'))).version,
    expoMetroConfig: (await json(expoRequire.resolve('@expo/metro-config/package.json'))).version,
    hermesCompiler: rn.dependencies['hermes-compiler'],
    hermesSource: (
      await readFile(path.join(path.dirname(rnPath), 'sdks/.hermesv1version'), 'utf8')
    ).trim(),
  };
}

/** @param {string} root @param {string[]} paths */
async function checkEvidence(root, paths) {
  if (!Array.isArray(paths)) throw new Error('Evidence must be an array of repository paths');
  for (const file of paths) {
    if (typeof file !== 'string' || !file.startsWith('docs/evidence/') || file.includes('..')) {
      throw new Error(`Evidence must be a local docs/evidence path: ${file}`);
    }
    await access(path.join(root, file));
  }
}

/** @param {string} value */
function cell(value) {
  return value.replaceAll('|', '\\|').replaceAll('\n', ' ');
}

/** @param {string} root @param {boolean} [write] @param {boolean} [release] */
export async function syncDocs(root, write = false, release = false) {
  const baseline = await dependencyBaseline(root);
  const support = await json(path.join(root, 'docs/component-support.json'));
  const record = await json(path.join(root, 'docs/releases/v1-readiness.json'));
  if (
    support.schemaVersion !== 1 ||
    !Array.isArray(support.components) ||
    !support.components.length
  ) {
    throw new Error('Invalid component support schema');
  }
  if (record.schemaVersion !== 1 || !Array.isArray(record.gates) || !record.gates.length) {
    throw new Error('Invalid v1 readiness schema');
  }
  const names = new Set();
  const counts = new Map();
  const rows = [];
  const summaryRows = [];
  for (const component of support.components) {
    if (
      typeof component.name !== 'string' ||
      !/^[A-Za-z][A-Za-z0-9]*$/.test(component.name) ||
      names.has(component.name)
    ) {
      throw new Error(`Invalid or duplicate component: ${component.name}`);
    }
    names.add(component.name);
    if (!['supported', 'partial', 'no-op', 'unverified', 'unsupported'].includes(component.host)) {
      throw new Error(`Invalid host status: ${component.name}`);
    }
    const devices = [];
    for (const lane of ['pi400', 'pi4Qsti']) {
      if (!['scoped', 'unverified', 'failed'].includes(component[lane])) {
        throw new Error(`Invalid device status: ${component.name}/${lane}`);
      }
      if (component[lane] !== 'unverified' && !component.evidence?.[lane]?.length) {
        throw new Error(`Device result requires evidence: ${component.name}/${lane}`);
      }
      await checkEvidence(root, component.evidence?.[lane]);
      const evidence = component.evidence[lane]
        .map(
          (/** @type {string} */ p) =>
            `[${path.posix.basename(p, path.posix.extname(p))}](${path.posix.relative('docs', p)})`
        )
        .join(', ');
      devices.push(`${component[lane]}${evidence ? ` (${evidence})` : ''}`);
    }
    if (typeof component.notes !== 'string' || !component.notes.trim()) {
      throw new Error(`Missing component limits: ${component.name}`);
    }
    // QEMU VM evidence is kept apart from the board lanes. It never changes
    // the pi400 or pi4Qsti status.
    let vmNote = '';
    if (component.vm !== undefined) {
      if (
        !['scoped', 'failed'].includes(component.vm.status) ||
        typeof component.vm.summary !== 'string' ||
        !component.vm.summary.trim() ||
        !component.vm.evidence?.length
      ) {
        throw new Error(`Invalid vm evidence: ${component.name}`);
      }
      await checkEvidence(root, component.vm.evidence);
      const links = component.vm.evidence
        .map(
          (/** @type {string} */ p) =>
            `[${path.posix.basename(p, path.posix.extname(p))}](${path.posix.relative('docs', p)})`
        )
        .join(', ');
      vmNote = ` QEMU VM evidence, not a board (${component.vm.status}): ${component.vm.summary} (${links})`;
    }
    summaryRows.push(`| \`${component.name}\` | ${component.host} | ${component.pi400} |`);
    counts.set(component.host, (counts.get(component.host) ?? 0) + 1);
    rows.push(
      `| \`${component.name}\` | ${component.host} | ${devices.join(' | ')} | ${cell(component.notes + vmNote)} |`
    );
  }
  const ids = new Set();
  for (const gate of record.gates) {
    if (
      typeof gate.id !== 'string' ||
      ids.has(gate.id) ||
      !['blocked', 'pending', 'passed', 'waived'].includes(gate.status) ||
      typeof gate.acceptance !== 'string' ||
      !gate.acceptance.trim() ||
      typeof gate.title !== 'string'
    ) {
      throw new Error(`Invalid or duplicate release gate: ${gate.id}`);
    }
    ids.add(gate.id);
    await checkEvidence(root, gate.evidence);
    if (gate.status === 'passed' && !gate.evidence.length) {
      throw new Error(`Passed release gate requires evidence: ${gate.id}`);
    }
    // An owner waiver lets v1 ship with the gate still unmet. It is never counted
    // as passed, and it must say who waived it, when, why and what closes it.
    if (
      gate.status === 'waived' &&
      !['by', 'at', 'reason', 'followUp'].every(
        (key) => typeof gate.waiver?.[key] === 'string' && gate.waiver[key].trim()
      )
    ) {
      throw new Error(
        `Waived release gate requires waiver by, at, reason and followUp: ${gate.id}`
      );
    }
    if (gate.status !== 'waived' && gate.waiver !== undefined) {
      throw new Error(`Only a waived release gate may carry a waiver: ${gate.id}`);
    }
  }
  const requiredGates = [
    'distribution',
    'ci',
    'cold-boot',
    'device-parity',
    'performance',
    'developer-path',
    'documentation',
    'app-identity',
    'window-chrome',
    'expo',
    'dependencies',
  ];
  if (ids.size !== requiredGates.length || requiredGates.some((id) => !ids.has(id))) {
    throw new Error('The v1 record must retain every required release gate.');
  }
  const state = {
    schemaVersion: 2,
    project: 'react-native-qnx',
    generatedBy: 'pnpm docs:sync',
    dependencyBaseline: baseline,
    evidenceBaseline: record.evidenceBaseline,
    // Released once every gate is passed or carries an owner waiver.
    activeMilestone: record.gates.every((/** @type {{status: string}} */ gate) =>
      ['passed', 'waived'].includes(gate.status)
    )
      ? 'v1.0.0 released; ' +
        record.gates
          .filter((/** @type {{status: string}} */ gate) => gate.status === 'waived')
          .map((/** @type {{id: string}} */ gate) => `${gate.id} waived by the owner`)
          .join(', ')
      : 'v1 preparation; release gates remain open',
    releaseGates: record.gates.map((/** @type {{id: string, status: string}} */ gate) => ({
      id: gate.id,
      status: gate.status,
    })),
    historicalState: 'docs/handoff/HISTORY_THROUGH_2026_11_07.md',
  };
  const dependencies =
    '| Component | Pinned / resolved version |\n| --- | --- |\n' +
    Object.entries(baseline)
      .map(([name, version]) => `| ${name} | \`${version}\` |`)
      .join('\n');
  const components =
    '| Component | Host | Pi 400 / custom image | Pi 4 QSTI | Behavior and limits |\n| --- | --- | --- | --- | --- |\n' +
    rows.join('\n') +
    `\n\n${names.size} components: ` +
    [...counts].map(([status, count]) => `${count} ${status}`).join(', ') +
    '.';
  const gates =
    '| Gate | Status | Acceptance evidence required |\n| --- | --- | --- |\n' +
    record.gates
      .map(
        (/** @type {{title: string, status: string, acceptance: string}} */ gate) =>
          `| ${cell(gate.title)} | ${gate.status} | ${cell(gate.acceptance)} |`
      )
      .join('\n');
  const outputs = new Map([
    [
      '.project-state.json',
      await format(JSON.stringify(state), { parser: 'json', printWidth: 100 }),
    ],
  ]);
  for (const [file, key, block] of [
    [
      'README.md',
      'component-summary',
      '| Component | Host | Pi 400 |\n| --- | --- | --- |\n' + summaryRows.join('\n'),
    ],
    ['README.md', 'dependencies', dependencies],
    ['docs/getting-started/compatibility-matrix.md', 'dependencies', dependencies],
    ['docs/v1/release-notes.md', 'dependencies', dependencies],
    ['docs/component-support.md', 'components', components],
    ['docs/releases/v1-readiness.md', 'gates', gates],
  ]) {
    const source = outputs.get(file) ?? (await readFile(path.join(root, file), 'utf8'));
    const start = `<!-- generated:${key}:start -->`;
    const end = `<!-- generated:${key}:end -->`;
    if (
      source.split(start).length !== 2 ||
      source.split(end).length !== 2 ||
      source.indexOf(end) < source.indexOf(start)
    ) {
      throw new Error(`Missing or duplicate generated markers: ${file}`);
    }
    const updated =
      source.slice(0, source.indexOf(start) + start.length) +
      '\n\n' +
      block +
      '\n\n' +
      source.slice(source.indexOf(end));
    outputs.set(
      file,
      await format(updated, { parser: 'markdown', printWidth: 100, proseWrap: 'preserve' })
    );
  }
  for (const [file, expected] of outputs) {
    if (write) await writeFile(path.join(root, file), expected);
    else if ((await readFile(path.join(root, file), 'utf8')) !== expected) {
      throw new Error(`${file} is stale. Run pnpm docs:sync and review the generated diff.`);
    }
  }
  const documents = [...new Set([...outputs.keys()])]
    .filter((file) => file.endsWith('.md'))
    .concat([
      'docs/handoff/CURRENT_STATE.md',
      'docs/policy/premium-components.md',
      'docs/adr/index.md',
      'TODO.md',
      'THIRD_PARTY_NOTICES.md',
      'SECURITY.md',
      'CODE_OF_CONDUCT.md',
    ])
    .concat(await markdownIn(root, 'docs/getting-started'))
    .concat(await markdownIn(root, 'docs/v1'));
  const headingAnchors = new Map();
  for (const file of new Set(documents)) {
    const source = await readFile(path.join(root, file), 'utf8');
    for (const match of withoutCodeFences(source).matchAll(/(?<!!)\[[^\]]*\]\(([^)\s]+)\)/g)) {
      const [rawTarget, fragment] = match[1].split('#');
      if (/^[a-z]+:/i.test(match[1])) continue;
      const target = rawTarget
        ? path.resolve(root, path.dirname(file), decodeURIComponent(rawTarget))
        : path.join(root, file);
      await access(target);
      if (fragment && target.endsWith('.md')) {
        if (!headingAnchors.has(target)) {
          headingAnchors.set(target, markdownAnchors(await readFile(target, 'utf8')));
        }
        if (!headingAnchors.get(target).has(decodeURIComponent(fragment))) {
          throw new Error(
            `${file} links to #${fragment}, which is not a heading in ${path.relative(root, target)}`
          );
        }
      }
    }
  }
  if (release) {
    const open = record.gates.filter(
      (/** @type {{status: string}} */ gate) => !['passed', 'waived'].includes(gate.status)
    );
    if (open.length)
      throw new Error(
        `v1 is not release-ready:\n${open.map((/** @type {{id: string, status: string, title: string}} */ gate) => `  ${gate.id} ${gate.status}: ${gate.title}`).join('\n')}`
      );
  }
  return {
    components: names.size,
    gates: record.gates.length,
    waived: record.gates
      .filter((/** @type {{status: string}} */ gate) => gate.status === 'waived')
      .map(
        (
          /** @type {{id: string, waiver: {by: string, at: string, reason: string, followUp: string}}} */ gate
        ) =>
          `${gate.id}: waived by ${gate.waiver.by} on ${gate.waiver.at}. ${gate.waiver.reason} Follow-up: ${gate.waiver.followUp}`
      ),
  };
}
