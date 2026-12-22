#!/usr/bin/env node
// SPDX-License-Identifier: MIT
// Checks that source files added on this branch carry an MIT SPDX header.
//
//   node scripts/check-spdx-headers.mjs [--base <ref>] [file ...]
//
// With no files it checks every file that `git diff --diff-filter=A
// <base>...HEAD` lists as added, where <base> is --base, else $SPDX_BASE, else
// origin/main. Existing files are not checked, so the repository adopts the
// header one new file at a time. Renamed and modified files are not "added".
// Third-party, vendored and generated paths are skipped (see isExempt).
import { execFileSync } from 'node:child_process';
import { readFileSync } from 'node:fs';
import path from 'node:path';

export const EXTENSIONS = new Set([
  '.cpp',
  '.h',
  '.hpp',
  '.c',
  '.mjs',
  '.js',
  '.ts',
  '.tsx',
  '.qml',
  '.cmake',
  '.py',
  '.sh',
]);

// The header must be in the first lines, after an optional shebang.
export const HEADER_LINES = 10;
// The whole expression must be MIT: only a comment closer may follow it.
const HEADER = /SPDX-License-Identifier:[ \t]*MIT[ \t]*(?:\*\/|-->)?[ \t\r]*$/m;

// Paths whose files are not ours to license or are written by a generator.
const EXEMPT_SEGMENTS = new Set([
  'node_modules',
  'third_party',
  'third-party',
  '3rdparty',
  'vendor',
  'generated',
]);
const EXEMPT_PREFIXES = ['patches/', 'docs/evidence/'];

/** @param {string} file repository-relative path with forward slashes */
export function isExempt(file) {
  if (EXEMPT_PREFIXES.some((prefix) => file.startsWith(prefix))) return true;
  return file.split('/').some((segment) => EXEMPT_SEGMENTS.has(segment));
}

/** @param {string} file */
export function needsHeader(file) {
  const normalized = file.replaceAll('\\', '/');
  return EXTENSIONS.has(path.extname(normalized).toLowerCase()) && !isExempt(normalized);
}

/** @param {string} text */
export function hasSpdxHeader(text) {
  return text.split(/\r?\n/, HEADER_LINES).some((line) => HEADER.test(line));
}

/**
 * @param {string} base
 * @param {string} cwd
 * @returns {string[]}
 */
export function addedFiles(base, cwd) {
  try {
    execFileSync('git', ['rev-parse', '--verify', '--quiet', `${base}^{commit}`], {
      cwd,
      stdio: 'ignore',
    });
  } catch {
    throw new Error(
      `Base ref ${base} is not available. Fetch it (git fetch origin main) or pass --base <ref>.`
    );
  }
  const out = execFileSync(
    'git',
    ['diff', '--name-only', '--diff-filter=A', '-z', `${base}...HEAD`],
    { cwd, encoding: 'utf8' }
  );
  return out.split('\0').filter(Boolean);
}

/**
 * @param {string[]} files repository-relative paths
 * @param {string} cwd
 * @returns {{ checked: string[], missing: string[] }}
 */
export function check(files, cwd) {
  const checked = files.filter(needsHeader);
  const missing = checked.filter(
    (file) => !hasSpdxHeader(readFileSync(path.join(cwd, file), 'utf8'))
  );
  return { checked, missing };
}

/** @param {string[]} argv */
function parseArgs(argv) {
  /** @type {string | undefined} */
  let base;
  /** @type {string[]} */
  const files = [];
  for (let i = 0; i < argv.length; i += 1) {
    const arg = argv[i];
    if (arg === '--base') {
      base = argv[++i];
      if (!base) throw new Error('--base needs a ref');
    } else if (arg === '--help' || arg === '-h') {
      return { help: true, base, files };
    } else {
      files.push(arg);
    }
  }
  return { help: false, base, files };
}

function main() {
  const { help, base, files } = parseArgs(process.argv.slice(2));
  if (help) {
    console.log('Usage: node scripts/check-spdx-headers.mjs [--base <ref>] [file ...]');
    return;
  }
  const cwd = process.cwd();
  const ref = base ?? process.env.SPDX_BASE ?? 'origin/main';
  const list = files.length > 0 ? files : addedFiles(ref, cwd);
  const { checked, missing } = check(list, cwd);
  if (missing.length > 0) {
    console.error('New source files without "SPDX-License-Identifier: MIT" in their first lines:');
    for (const file of missing) console.error(`  ${file}`);
    console.error('Add a comment such as "// SPDX-License-Identifier: MIT" (or "#" for');
    console.error('.cmake, .py and .sh) at the top of each file. See CONTRIBUTING.md.');
    process.exitCode = 1;
    return;
  }
  const scope = files.length > 0 ? 'given' : `added since ${ref}`;
  console.log(`SPDX headers: checked ${checked.length} source file(s) ${scope}; all carry MIT.`);
}

if (import.meta.main) {
  try {
    main();
  } catch (error) {
    console.error(error instanceof Error ? error.message : error);
    process.exitCode = 1;
  }
}
