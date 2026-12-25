#!/usr/bin/env node
// Builds the QNX C++ variant of a third-party Nitro v1 package.
//
// Nitro has no QNX platform decorator: nitrogen's platform schema is
// `apple | android`. So this script copies the package's TypeScript sources
// to a temporary directory, rewrites every `@Apple(...)`/`@Android(...)`
// decorator to `language: 'c++'`, replaces HybridView specs (nitrogen refuses
// C++ views) with type-only stubs, runs the pinned nitrogen over the copy and
// copies out the shared C++ plus one platform's `Hybrid*SpecClass.cpp`
// registration files. It also writes `QnxRegister<Module>.cpp`, which
// registers every constructible class under the same `<namespace>.<Name>`
// keys the generated JavaScript looks up.
//
// Nothing is written into the upstream package. The generated directory is a
// build output; check it in nowhere.
//
// Usage:
//   node scripts/nitro-qnx-variant.mjs --package <dir> --config <qnx-nitro.json> --out <dir>
//
// qnx-nitro.json:
//   {
//     "sources": "src",                        // copied verbatim, default "src"
//     "implementations": {                     // every class with a constructor
//       "CameraFactory": { "className": "VisionCamera", "include": "VisionCamera.hpp" }
//     },
//     "views": ["PreviewView"],                // HybridView classes to drop
//     "resolve": { "react-native-nitro-image": "../react-native-nitro-image" }
//   }
//
// `resolve` paths are relative to the config file; `--resolve <pkg>=<dir>`
// adds or overrides one. They make cross-module spec imports resolvable from
// the temporary copy.

import { spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import {
  cpSync,
  existsSync,
  mkdirSync,
  mkdtempSync,
  readFileSync,
  readdirSync,
  rmSync,
  statSync,
  symlinkSync,
  writeFileSync,
} from 'node:fs';
import { tmpdir } from 'node:os';
import { basename, dirname, join, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

const repoRoot = resolve(dirname(fileURLToPath(import.meta.url)), '..');

export class VariantError extends Error {}

/**
 * @typedef {{ className: string, include: string }} Implementation
 * @typedef {{ key: string, className: string }} Registration
 * @typedef {{ package: string, config: string, out: string, resolve: Record<string, string> }} Args
 */

/**
 * @param {string} message
 * @returns {never}
 */
function fail(message) {
  throw new VariantError(message);
}

/**
 * Returns the index just past the `)` that closes the `(` at `open`.
 * @param {string} source
 * @param {number} open
 * @returns {number}
 */
function matchParen(source, open) {
  let depth = 0;
  let quote = '';
  for (let i = open; i < source.length; i++) {
    const c = source[i];
    if (quote) {
      if (c === '\\') i++;
      else if (c === quote) quote = '';
      continue;
    }
    if (c === "'" || c === '"' || c === '`') quote = c;
    else if (c === '(') depth++;
    else if (c === ')') {
      depth--;
      if (depth === 0) return i + 1;
    }
  }
  fail(`unbalanced decorator starting at offset ${open}`);
}

const decoratorPattern = /@(Apple|Android|iOS)\s*\(/g;

/**
 * Rewrites the platform decorators of one spec file to C++.
 * Returns { source, classes } where classes lists every decorated class with
 * whether it declares an implementation (a constructible root).
 * @param {string} source
 * @param {Record<string, Implementation>} implementations
 * @param {string} [file]
 */
export function rewriteDecorators(source, implementations, file = '<spec>') {
  /** @type {Array<{ name: string, constructible: boolean }>} */
  const classes = [];
  let out = '';
  let last = 0;
  /** @type {Array<{ platform: string, text: string }>} */
  let pending = [];
  decoratorPattern.lastIndex = 0;
  for (let m = decoratorPattern.exec(source); m; m = decoratorPattern.exec(source)) {
    const open = source.indexOf('(', m.index);
    const end = matchParen(source, open);
    pending.push({ platform: m[1], text: source.slice(open + 1, end - 1) });
    // Find the class these decorators belong to: the next `class X`.
    const rest = source.slice(end);
    const nextDecorator = rest.search(/^\s*@(Apple|Android|iOS)\s*\(/);
    if (nextDecorator === 0) {
      // Drop this decorator and the whitespace before the next one; the
      // replacement pair is written where the last one ends.
      out += source.slice(last, m.index);
      last = end + (/^\s*/.exec(rest)?.[0].length ?? 0);
      decoratorPattern.lastIndex = last;
      continue;
    }
    const cls = /^\s*export\s+declare\s+(?:abstract\s+)?class\s+(\w+)/.exec(rest);
    if (!cls) fail(`${file}: decorator is not followed by an exported declare class`);
    const name = cls[1];
    const hasImplementation = pending.some((d) => /\bimplementation\s*:/.test(d.text));
    const flags = new Set();
    for (const d of pending) {
      for (const flag of ['allowMultipleImplementations', 'allowInheritance']) {
        if (new RegExp(`\\b${flag}\\s*:\\s*true\\b`).test(d.text)) flags.add(flag);
      }
    }
    let options;
    if (hasImplementation) {
      const impl = implementations[name];
      if (!impl) fail(`${file}: class ${name} is constructible; add it to "implementations"`);
      if (!/^[A-Za-z_]\w*$/.test(impl.className)) fail(`${name}: invalid className`);
      if (!/^[\w./+-]+\.hpp$/.test(impl.include)) fail(`${name}: include must be a .hpp path`);
      options = `language: 'c++', implementation: { className: '${impl.className}', include: '"${impl.include}"' }`;
    } else {
      options = ["language: 'c++'", ...[...flags].sort().map((f) => `${f}: true`)].join(', ');
    }
    out += source.slice(last, m.index);
    out += `@Apple({ ${options} })\n@Android({ ${options} })`;
    last = end;
    classes.push({ name, constructible: hasImplementation });
    pending = [];
    decoratorPattern.lastIndex = end;
  }
  if (pending.length) fail(`${file}: trailing decorator without a class`);
  out += source.slice(last);
  return { source: out, classes };
}

/**
 * A HybridView spec keeps its file and every other export (prop types, method
 * picks), but the view class loses its decorators and its HybridView base, so
 * nitrogen sees an ordinary declaration and generates nothing for it.
 * @param {string} source
 * @param {string} view
 */
export function viewStub(source, view) {
  const pattern = new RegExp(`class\\s+${view}\\s+extends\\s+HybridView\\b`);
  const match = pattern.exec(source);
  if (!match) fail(`view ${view} is not declared as "extends HybridView"`);
  // Strip the decorators directly above `export declare class`, last first.
  let head = source.slice(0, match.index).replace(/export\s+declare\s*$/, '');
  for (;;) {
    const trimmed = head.trimEnd();
    if (!trimmed.endsWith(')')) break;
    const all = [...trimmed.matchAll(/@(Apple|Android|iOS)\s*\(/g)];
    if (all.length === 0) break;
    const at = all[all.length - 1].index ?? 0;
    const end = matchParen(trimmed, trimmed.indexOf('(', at));
    if (end !== trimmed.length) break;
    head = trimmed.slice(0, at);
  }
  if (/@(Apple|Android|iOS)\s*\(/.test(head.slice(head.lastIndexOf('\n', head.length - 2)))) {
    fail(`view ${view}: could not strip its decorators`);
  }
  return (
    `${head.trimEnd()}\n\n// nitro-qnx-variant: ${view} is a QNX Fabric component, not a Nitro C++ view.\n` +
    `export declare class ${view}` +
    source
      .slice(match.index + match[0].length)
      // nitrogen generates no JS class for it, so the re-export has no target.
      .replace(new RegExp(`^export \\* from '#nitro/${view}'\\s*$`, 'm'), '')
  );
}

/**
 * @param {string} dir
 * @param {string[]} [files]
 */
function walk(dir, files = []) {
  for (const entry of readdirSync(dir)) {
    if (entry === 'node_modules') continue;
    const path = join(dir, entry);
    if (statSync(path).isDirectory()) walk(path, files);
    else files.push(path);
  }
  return files;
}

/**
 * @param {string[]} argv
 * @returns {Args}
 */
function parseArgs(argv) {
  /** @type {Record<string, string>} */
  const args = {};
  /** @type {Record<string, string>} */
  const resolved = {};
  for (let i = 0; i < argv.length; i += 2) {
    const key = argv[i];
    if (!key.startsWith('--') || i + 1 >= argv.length) fail(`bad argument ${key}`);
    if (key === '--resolve') {
      const [name, path] = argv[i + 1].split('=');
      if (!name || !path) fail('--resolve takes <package>=<dir>');
      resolved[name] = resolve(path);
    } else {
      args[key.slice(2)] = argv[i + 1];
    }
  }
  for (const required of ['package', 'config', 'out']) {
    if (!args[required]) fail(`--${required} is required`);
  }
  return { package: args.package, config: args.config, out: args.out, resolve: resolved };
}

/**
 * Pulls `registerHybridClass("ns.Name", X::Class::get())` lines out of the generated OnLoad.
 * @param {string} onLoadSource
 * @returns {Registration[]}
 */
export function registrations(onLoadSource) {
  /** @type {Registration[]} */
  const found = [];
  const pattern = /registerHybridClass\(\s*"([\w.]+)"\s*,\s*([\w:]+)::Class::get\(\)\s*\)/g;
  for (let m = pattern.exec(onLoadSource); m; m = pattern.exec(onLoadSource)) {
    found.push({ key: m[1], className: m[2] });
  }
  return found;
}

/**
 * @param {string} moduleName
 * @param {string[]} cxxNamespace
 * @param {Registration[]} entries
 */
export function renderRegister(moduleName, cxxNamespace, entries) {
  const ns = `::margelo::nitro::${cxxNamespace.join('::')}`;
  const qualify = (/** @type {string} */ className) =>
    className.includes('::') ? className : `${ns}::${className}`;
  const header = (/** @type {string} */ className) =>
    `<${moduleName}/${className.split('::').pop()}.hpp>`;
  const lines = [
    '// Generated by scripts/nitro-qnx-variant.mjs. Do not edit.',
    `// Registers the ${moduleName} Nitro classes with the QNX host under the`,
    '// keys the generated JavaScript looks up. rnqnx::nitro::registerNitroPackage',
    '// queues it; installQnxNitroRuntime runs it before margelo::nitro::install.',
    '#include <NitroModules/HybridClassRegistry.hpp>',
    ...[...new Set(entries.map((e) => header(e.className)))].map((h) => `#include ${h}`),
    '',
    'namespace rnqnx::nitro::packages {',
    '',
    `void register${moduleName}() {`,
    '  using margelo::nitro::HybridClassRegistry;',
  ];
  for (const { key, className } of entries) {
    lines.push(`  if (!HybridClassRegistry::hasHybridClass("${key}")) {`);
    lines.push(
      `    HybridClassRegistry::registerHybridClass("${key}", ${qualify(className)}::Class::get());`
    );
    lines.push('  }');
  }
  lines.push('}', '', '} // namespace rnqnx::nitro::packages', '');
  return lines.join('\n');
}

/** @param {string} path */
function sha256(path) {
  return createHash('sha256').update(readFileSync(path)).digest('hex');
}

/** @param {string[]} argv */
export function run(argv) {
  const args = parseArgs(argv);
  const packageDir = resolve(args.package);
  const configPath = resolve(args.config);
  const outDir = resolve(args.out);
  const config = JSON.parse(readFileSync(configPath, 'utf8'));
  const nitroJson = JSON.parse(readFileSync(join(packageDir, 'nitro.json'), 'utf8'));
  const moduleName = nitroJson.apple?.moduleName ?? nitroJson.android?.cxxLibName;
  if (!moduleName || !/^\w+$/.test(moduleName)) fail('nitro.json has no usable module name');
  const sourcesDir = config.sources ?? 'src';
  /** @type {Record<string, Implementation>} */
  const implementations = config.implementations ?? {};
  /** @type {Set<string>} */
  const views = new Set(config.views ?? []);

  const work = resolve(mkdtempSync(join(process.env.TMPDIR ?? tmpdir(), 'nitro-qnx-variant-')));
  try {
    const pkg = join(work, basename(packageDir));
    mkdirSync(pkg);
    cpSync(join(packageDir, 'nitro.json'), join(pkg, 'nitro.json'));
    cpSync(join(packageDir, 'package.json'), join(pkg, 'package.json'));
    if (existsSync(join(packageDir, 'tsconfig.json'))) {
      cpSync(join(packageDir, 'tsconfig.json'), join(pkg, 'tsconfig.json'));
    }
    cpSync(join(packageDir, sourcesDir), join(pkg, sourcesDir), {
      recursive: true,
      filter: (src) => basename(src) !== 'node_modules',
    });

    // Module resolution for the copy: rnqnx's own node_modules (pinned
    // nitrogen, nitro-core, react-native-nitro-modules) plus `resolve` entries.
    const nodeModules = join(pkg, 'node_modules');
    mkdirSync(nodeModules);
    // The pinned Nitro packages are linked. Cross-module packages are copied
    // without their node_modules, so their own `react-native-nitro-modules`
    // imports resolve to the same pinned copy instead of their checkout's.
    for (const name of ['react-native-nitro-modules', 'nitro-core']) {
      const target = join(repoRoot, 'node_modules', name);
      if (!existsSync(target)) fail(`${name} is not installed; run pnpm install`);
      symlinkSync(target, join(nodeModules, name), 'dir');
    }
    const resolveEntries = {
      ...Object.fromEntries(
        Object.entries(config.resolve ?? {}).map(([n, rel]) => [
          n,
          resolve(dirname(configPath), rel),
        ])
      ),
      ...(args.resolve ?? {}),
    };
    for (const [name, target] of Object.entries(resolveEntries)) {
      if (!existsSync(join(target, 'package.json')))
        fail(`resolve.${name}: no package at ${target}`);
      const copy = join(nodeModules, name);
      mkdirSync(dirname(copy), { recursive: true });
      cpSync(target, copy, {
        recursive: true,
        filter: (src) =>
          !['node_modules', 'android', 'apple', 'ios', 'lib'].includes(basename(src)),
      });
      // Point type resolution at the TypeScript sources: `lib/` is a build
      // output the checkout may not have.
      const manifestPath = join(copy, 'package.json');
      const manifest = JSON.parse(readFileSync(manifestPath, 'utf8'));
      if (!manifest.source) fail(`resolve.${name}: package.json has no "source" entry`);
      const entry = existsSync(join(copy, `${manifest.source}.ts`))
        ? `${manifest.source}.ts`
        : manifest.source;
      if (!existsSync(join(copy, entry))) fail(`resolve.${name}: ${entry} does not exist`);
      manifest.types = entry;
      delete manifest.exports;
      writeFileSync(manifestPath, `${JSON.stringify(manifest, null, 2)}\n`);
    }

    const seenViews = new Set();
    const allClasses = [];
    for (const file of walk(join(pkg, sourcesDir))) {
      if (!file.endsWith('.nitro.ts')) continue;
      const source = readFileSync(file, 'utf8');
      const view = [...views].find((v) =>
        new RegExp(`class\\s+${v}\\s+extends\\s+HybridView\\b`).test(source)
      );
      if (view) {
        // A `.nitro.ts` file must declare a HybridObject, so the stub drops
        // the suffix; imports of it are rewritten below.
        rmSync(file);
        writeFileSync(file.replace(/\.nitro\.ts$/, '.ts'), viewStub(source, view));
        seenViews.add(view);
        continue;
      }
      if (/extends\s+HybridView\b/.test(source)) {
        fail(`${relative(pkg, file)} declares a HybridView not listed in "views"`);
      }
      const rewritten = rewriteDecorators(source, implementations, relative(pkg, file));
      writeFileSync(file, rewritten.source);
      allClasses.push(...rewritten.classes);
    }
    for (const v of views) if (!seenViews.has(v)) fail(`view ${v} was not found`);
    if (views.size > 0) {
      const viewImport = new RegExp(`(['"][^'"]*/(?:${[...views].join('|')}))\\.nitro(['"])`, 'g');
      for (const file of walk(join(pkg, sourcesDir))) {
        if (!/\.tsx?$/.test(file)) continue;
        const source = readFileSync(file, 'utf8');
        const rewritten = source.replace(viewImport, '$1$2');
        if (rewritten !== source) writeFileSync(file, rewritten);
      }
    }
    for (const name of Object.keys(implementations)) {
      if (!allClasses.some((c) => c.name === name && c.constructible)) {
        fail(`implementation ${name} matches no constructible class`);
      }
    }

    const nitrogen = join(repoRoot, 'node_modules', '.bin', 'nitrogen');
    if (!existsSync(nitrogen)) fail('pinned nitrogen is not installed; run pnpm install');
    const generatedRoot = join(pkg, 'nitrogen', 'generated');
    const result = spawnSync(nitrogen, ['--out', generatedRoot], {
      cwd: pkg,
      encoding: 'utf8',
      env: { ...process.env, FORCE_COLOR: '0' },
    });
    if (result.status !== 0) {
      fail(`nitrogen exited ${result.status}\n${result.stdout}\n${result.stderr}`);
    }

    const shared = join(generatedRoot, 'shared', 'c++');
    const platform = join(generatedRoot, 'android', 'c++');
    if (!existsSync(shared) || !existsSync(platform)) {
      fail(`nitrogen wrote no C++ output\n${result.stdout}`);
    }
    rmSync(outDir, { recursive: true, force: true });
    mkdirSync(outDir, { recursive: true });
    cpSync(shared, join(outDir, 'shared'), { recursive: true });

    const classFiles = walk(platform).filter((f) => /Hybrid\w+SpecClass\.cpp$/.test(f));
    if (classFiles.length === 0) fail('no Hybrid*SpecClass.cpp files were generated');
    mkdirSync(join(outDir, 'classes'));
    for (const file of classFiles) cpSync(file, join(outDir, 'classes', basename(file)));
    for (const file of walk(platform)) {
      const apple = file.replace(`${join('android', 'c++')}`, join('apple', 'c++'));
      if (classFiles.includes(file) && existsSync(apple) && sha256(apple) !== sha256(file)) {
        fail(`${basename(file)} differs between apple and android; the variant is not portable`);
      }
    }

    const onLoad = walk(generatedRoot).find((f) => /OnLoad\.cpp$/.test(f));
    if (!onLoad) fail('no generated OnLoad.cpp to read registrations from');
    const entries = registrations(readFileSync(onLoad, 'utf8'));
    if (entries.length === 0) fail('the generated OnLoad.cpp registers no classes');
    writeFileSync(
      join(outDir, `QnxRegister${moduleName}.cpp`),
      renderRegister(moduleName, nitroJson.cxxNamespace, entries)
    );

    const manifest = {
      module: moduleName,
      cxxNamespace: nitroJson.cxxNamespace,
      package: JSON.parse(readFileSync(join(packageDir, 'package.json'), 'utf8')).version,
      nitrogen: JSON.parse(
        readFileSync(join(repoRoot, 'node_modules', 'nitrogen', 'package.json'), 'utf8')
      ).version,
      registrations: entries.map((e) => e.key),
      views: [...views],
    };
    writeFileSync(join(outDir, 'qnx-variant.json'), `${JSON.stringify(manifest, null, 2)}\n`);
    return manifest;
  } finally {
    // NITRO_QNX_VARIANT_KEEP=1 leaves the rewritten copy for debugging.
    if (process.env.NITRO_QNX_VARIANT_KEEP === '1') console.error(`kept ${work}`);
    else rmSync(work, { recursive: true, force: true });
  }
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  try {
    const manifest = run(process.argv.slice(2));
    console.log(`nitro-qnx-variant: ${manifest.module}, ${manifest.registrations.length} classes`);
  } catch (error) {
    console.error(`nitro-qnx-variant: ${error instanceof Error ? error.message : error}`);
    process.exit(1);
  }
}
