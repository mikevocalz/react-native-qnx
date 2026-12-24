#!/usr/bin/env node
// SPDX-License-Identifier: MIT

// Single entry point for every committed code generator in the repository.
//
//   pnpm codegen          # node scripts/codegen.mjs --write: regenerate everything
//   pnpm codegen:check    # node scripts/codegen.mjs --check: fail on any drift
//   node scripts/codegen.mjs --check --only qt-svg,rive
//   node scripts/codegen.mjs --list
//
// Each generator stays a standalone script with its own --write/--check (other
// docs, CMake comments and workflows name them). This runner calls them in a
// fixed order, keeps going after a failure so one run names every stale
// generator, then applies the repository's Nitrogen guard. Every generator here
// reads only sources and node_modules: no network, no native build output.
//
// Not included: scripts/fabric-codegen.mjs. It generates third-party Fabric
// sources (Reanimated, Gesture Handler) into the CMake build directory at build
// time and nothing it writes is committed. See ADR-0029.

import { spawnSync } from 'node:child_process';
import { readdirSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), '..');

/**
 * Fixed order: Nitro bindings first (they gate the native ABI), then the
 * Fabric component generators.
 * @type {ReadonlyArray<{ name: string, script: string, output: string }>}
 */
export const GENERATORS = [
  {
    name: 'nitro-platform',
    script: 'scripts/nitro-platform-codegen.mjs',
    output: 'packages/qnx-nitro-runtime/cpp/generated, native/platform/linux-host/nitro/generated',
  },
  {
    name: 'window-api',
    script: 'scripts/window-api-codegen.mjs',
    output: 'packages/qnx-nitro-runtime/cpp/generated/WindowBindings.hpp, window.d.ts',
  },
  {
    name: 'qt-svg',
    script: 'scripts/qt-svg-codegen.mjs',
    output: 'vnext/generated/react/renderer/components/RnqnxQtSvg',
  },
  {
    name: 'qt-video',
    script: 'scripts/qt-video-codegen.mjs',
    output: 'vnext/generated/react/renderer/components/RnqnxQtVideo',
  },
  {
    name: 'qt-rnsvg',
    script: 'scripts/qt-rnsvg-codegen.mjs',
    output: 'vnext/generated/react/renderer/components/rnsvg',
  },
  {
    name: 'qt-native-ui',
    script: 'scripts/qt-native-ui-codegen.mjs',
    output:
      'vnext/generated/react/renderer/components/{RnqnxQtDrawer,RnqnxQtTabBar,RnqnxExpoImage}',
  },
  {
    name: 'rive',
    script: 'scripts/rive-codegen.mjs',
    output: 'vnext/generated/react/renderer/components/RnqnxRive',
  },
];

/**
 * Nitrogen has no QNX target (ADR-0029), so a nitro.json anywhere under
 * packages/ would mean a module expects generation this repository cannot do.
 * @param {string} directory
 * @returns {string[]}
 */
export function findNitroConfigs(directory) {
  /** @type {string[]} */
  const configs = [];
  for (const entry of readdirSync(directory, { withFileTypes: true })) {
    if (entry.name === 'node_modules') continue;
    const fullPath = path.join(directory, entry.name);
    if (entry.isDirectory()) configs.push(...findNitroConfigs(fullPath));
    else if (entry.isFile() && entry.name === 'nitro.json') configs.push(fullPath);
  }
  return configs;
}

/** @param {string[]} argv */
function parseArgs(argv) {
  /** @type {{ mode?: '--write' | '--check', only?: string[], list: boolean }} */
  const options = { list: false };
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i];
    if (arg === '--write' || arg === '--check') {
      if (options.mode && options.mode !== arg)
        throw new Error('Pass --write or --check, not both');
      options.mode = arg;
    } else if (arg === '--only') {
      const value = argv[++i];
      if (!value) throw new Error('--only needs a comma-separated list of generator names');
      options.only = value.split(',').map((name) => name.trim());
    } else if (arg === '--list') {
      options.list = true;
    } else {
      throw new Error(`Unknown argument: ${arg}`);
    }
  }
  if (!options.list && !options.mode) {
    throw new Error('Usage: node scripts/codegen.mjs --write|--check [--only a,b] | --list');
  }
  const known = new Set(GENERATORS.map((g) => g.name));
  for (const name of options.only ?? []) {
    if (!known.has(name)) {
      throw new Error(`Unknown generator "${name}"; known: ${[...known].join(', ')}`);
    }
  }
  return options;
}

const MAX_OUTPUT_LINES = 40;

/**
 * Indents a child's output and keeps the first lines, where its error message is.
 * @param {string} text @param {string} script
 */
const indent = (text, script = '<script>') => {
  const lines = text
    .trimEnd()
    .split('\n')
    .filter((line) => line.length > 0);
  const kept = lines.slice(0, MAX_OUTPUT_LINES).map((line) => `    ${line}`);
  if (lines.length > MAX_OUTPUT_LINES) {
    kept.push(
      `    ... ${lines.length - MAX_OUTPUT_LINES} more line(s); run node ${script} for all of it`
    );
  }
  return kept.join('\n');
};

function main() {
  let options;
  try {
    options = parseArgs(process.argv.slice(2));
  } catch (error) {
    console.error(`codegen: ${error instanceof Error ? error.message : error}`);
    process.exitCode = 2;
    return;
  }
  if (options.list) {
    for (const g of GENERATORS) console.log(`${g.name.padEnd(14)} ${g.script} -> ${g.output}`);
    return;
  }
  const mode = /** @type {'--write' | '--check'} */ (options.mode);
  const selected = options.only
    ? GENERATORS.filter((g) => options.only?.includes(g.name))
    : GENERATORS;

  /** @type {string[]} */
  const failed = [];
  for (const generator of selected) {
    const started = process.hrtime.bigint();
    const result = spawnSync(process.execPath, [path.join(root, generator.script), mode], {
      cwd: root,
      encoding: 'utf8',
    });
    const ms = Number((process.hrtime.bigint() - started) / 1_000_000n);
    const ok = result.status === 0 && !result.error;
    console.log(`${ok ? 'ok  ' : 'FAIL'} ${generator.name} (${generator.script}, ${ms} ms)`);
    const output = `${result.stdout ?? ''}${result.stderr ?? ''}`;
    if (!ok) {
      failed.push(generator.name);
      if (result.error) console.log(indent(String(result.error)));
      if (output.trim()) console.log(indent(output, `${generator.script} ${mode}`));
    }
  }

  if (!options.only) {
    const configs = findNitroConfigs(path.join(root, 'packages'));
    if (configs.length === 0) {
      console.log('ok   nitrogen guard (no nitro.json under packages/)');
    } else {
      failed.push('nitrogen-guard');
      console.log('FAIL nitrogen guard');
      console.log(
        indent(
          `${configs.map((c) => path.relative(root, c)).join('\n')}\n` +
            'A nitro.json expects Nitrogen output, and Nitrogen has no QNX target. Add the spec to ' +
            'scripts/nitro-platform-codegen.mjs with a --check, or add the target upstream (ADR-0029).'
        )
      );
    }
  }

  if (failed.length > 0) {
    const fix =
      mode === '--check'
        ? `Run \`pnpm codegen\` (or \`node scripts/codegen.mjs --write --only ${failed.filter((f) => f !== 'nitrogen-guard').join(',') || '<name>'}\`) and commit the result.`
        : 'Fix the error above and run `pnpm codegen` again.';
    console.error(`codegen ${mode.slice(2)} failed: ${failed.join(', ')}. ${fix}`);
    process.exitCode = 1;
    return;
  }
  console.log(`codegen ${mode.slice(2)} passed (${selected.length} generators).`);
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main();
}
