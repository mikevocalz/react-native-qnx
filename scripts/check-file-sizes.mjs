#!/usr/bin/env node
// SPDX-License-Identifier: MIT

// Repository weight guard. Fails when a change adds a file larger than the size
// limit, adds an uncompressed raster image, or grows an existing file past the
// limit. Files already in the base commit are not re-checked: rewriting their
// bytes would break the checksums that evidence receipts pin, and only a history
// rewrite (an owner decision) would reclaim their space. See
// docs/evidence/README.md for the retention policy.
//
// Usage:
//   node scripts/check-file-sizes.mjs                 # base = merge-base(origin/main, HEAD)
//   node scripts/check-file-sizes.mjs --base <rev>    # base = <rev>, compared tree to tree
//   options: --head <rev> (default HEAD), --max-bytes <n> (default 1048576),
//            --allowlist <file> (default scripts/file-size-allowlist.json),
//            --repo <dir> (default current directory)
//
// --base compares the two trees directly, so it needs only the two commits and
// no shared history; CI passes the pull request's base commit after a depth-1
// fetch. Without --base the script uses the merge base, like
// `git diff origin/main...HEAD`.

import { spawnSync } from 'node:child_process';
import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const DEFAULT_MAX_BYTES = 1024 * 1024;
export const DEFAULT_ALLOWLIST = 'scripts/file-size-allowlist.json';

/** Raster formats stored without compression. Commit PNG, JPEG or WebP instead. */
export const UNCOMPRESSED_IMAGE_EXTENSIONS = new Set([
  '.bmp',
  '.dib',
  '.tif',
  '.tiff',
  '.ppm',
  '.pgm',
  '.pbm',
  '.pnm',
  '.pam',
  '.tga',
  '.xwd',
]);

/**
 * @typedef {{ path: string, reason: string }} AllowEntry
 * @typedef {{ path: string, kind: 'too-large' | 'grew-past-limit' | 'uncompressed-image', bytes: number, previousBytes?: number }} Violation
 * @typedef {{ status: 'A' | 'M' | 'R', path: string, oldPath: string }} Change
 */

/** @param {string} cwd @param {string[]} args */
function git(cwd, args) {
  const result = spawnSync('git', args, { cwd, encoding: 'utf8', maxBuffer: 256 * 1024 * 1024 });
  if (result.error) throw result.error;
  if (result.status !== 0) {
    throw new Error(`git ${args.join(' ')} failed (${result.status}): ${result.stderr.trim()}`);
  }
  return result.stdout;
}

/** @param {number} bytes */
export function formatBytes(bytes) {
  if (bytes >= 1024 * 1024) return `${(bytes / (1024 * 1024)).toFixed(2)} MiB`;
  if (bytes >= 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
  return `${bytes} B`;
}

/**
 * Reads and validates the allowlist. Every entry needs a path and a reason. A path
 * ending in "/" covers every file below that directory.
 * @param {string} file
 * @returns {AllowEntry[]}
 */
export function loadAllowlist(file) {
  if (!existsSync(file)) return [];
  const parsed = JSON.parse(readFileSync(file, 'utf8'));
  const entries = parsed?.entries;
  if (!Array.isArray(entries)) {
    throw new Error(`${file}: expected an object with an "entries" array`);
  }
  return entries.map((entry, index) => {
    if (typeof entry?.path !== 'string' || entry.path.trim() === '') {
      throw new Error(`${file}: entries[${index}] needs a non-empty "path"`);
    }
    if (typeof entry.reason !== 'string' || entry.reason.trim().length < 10) {
      throw new Error(
        `${file}: entries[${index}] (${entry.path}) needs a "reason" of at least 10 characters`
      );
    }
    if (entry.path.includes('*')) {
      throw new Error(
        `${file}: entries[${index}] uses a wildcard; list the file or a directory ending in "/"`
      );
    }
    return { path: entry.path, reason: entry.reason };
  });
}

/** @param {string} file @param {AllowEntry[]} allowlist */
export function isAllowed(file, allowlist) {
  return allowlist.some((entry) =>
    entry.path.endsWith('/') ? file.startsWith(entry.path) : file === entry.path
  );
}

/**
 * Lists files added, modified or renamed between two trees. Renames count as moves,
 * not additions, so relocating an existing receipt is not new weight.
 * @param {string} cwd @param {string} base @param {string} head
 * @returns {Change[]}
 */
export function listChanges(cwd, base, head) {
  const out = git(cwd, [
    'diff',
    '--name-status',
    '-z',
    '-M',
    '--no-ext-diff',
    '--diff-filter=AMR',
    base,
    head,
    '--',
  ]);
  const fields = out.split('\0');
  /** @type {Change[]} */
  const changes = [];
  for (let i = 0; i < fields.length - 1;) {
    const status = fields[i++];
    if (status.startsWith('R')) {
      const oldPath = fields[i++];
      const newPath = fields[i++];
      changes.push({ status: 'R', path: newPath, oldPath });
    } else if (status === 'A' || status === 'M') {
      const file = fields[i++];
      changes.push({ status, path: file, oldPath: file });
    } else {
      throw new Error(`Unexpected git diff status "${status}"`);
    }
  }
  return changes;
}

/**
 * Blob sizes for "<rev>:<path>" specs; null for anything that is not a blob
 * (a submodule commit, or a path missing at that revision).
 * @param {string} cwd @param {string[]} specs
 * @returns {Array<number | null>}
 */
function blobSizes(cwd, specs) {
  if (specs.length === 0) return [];
  const result = spawnSync('git', ['cat-file', '--batch-check=%(objecttype) %(objectsize)'], {
    cwd,
    input: `${specs.join('\n')}\n`,
    encoding: 'utf8',
    maxBuffer: 64 * 1024 * 1024,
  });
  if (result.error) throw result.error;
  if (result.status !== 0) throw new Error(`git cat-file failed: ${result.stderr.trim()}`);
  const lines = result.stdout.trimEnd().split('\n');
  return lines.map((line) => {
    const [type, size] = line.split(' ');
    return type === 'blob' ? Number(size) : null;
  });
}

/**
 * @param {{ cwd: string, base: string, head: string, maxBytes: number, allowlist: AllowEntry[] }} options
 * @returns {{ checked: number, violations: Violation[], allowed: string[] }}
 */
export function checkFileSizes({ cwd, base, head, maxBytes, allowlist }) {
  const changes = listChanges(cwd, base, head);
  const newSizes = blobSizes(
    cwd,
    changes.map((c) => `${head}:${c.path}`)
  );
  const oldSizes = blobSizes(
    cwd,
    changes.map((c) => (c.status === 'A' ? `${head}:${c.path}` : `${base}:${c.oldPath}`))
  );
  /** @type {Violation[]} */
  const violations = [];
  /** @type {string[]} */
  const allowed = [];
  changes.forEach((change, index) => {
    const bytes = newSizes[index];
    if (bytes === null) return;
    /** @type {Violation[]} */
    const found = [];
    if (change.status === 'A') {
      if (UNCOMPRESSED_IMAGE_EXTENSIONS.has(path.extname(change.path).toLowerCase())) {
        found.push({ path: change.path, kind: 'uncompressed-image', bytes });
      }
      if (bytes > maxBytes) found.push({ path: change.path, kind: 'too-large', bytes });
    } else {
      const previousBytes = oldSizes[index] ?? 0;
      if (bytes > maxBytes && previousBytes <= maxBytes) {
        found.push({ path: change.path, kind: 'grew-past-limit', bytes, previousBytes });
      }
    }
    if (found.length === 0) return;
    if (isAllowed(change.path, allowlist)) {
      allowed.push(change.path);
      return;
    }
    violations.push(...found);
  });
  return { checked: changes.length, violations, allowed };
}

/** @param {string} cwd @param {string} rev */
function resolveCommit(cwd, rev) {
  return git(cwd, ['rev-parse', '--verify', '--quiet', `${rev}^{commit}`]).trim();
}

/** @param {string[]} argv */
function parseArgs(argv) {
  /** @type {{ base?: string, head: string, maxBytes: number, allowlist?: string, repo: string }} */
  const options = { head: 'HEAD', maxBytes: DEFAULT_MAX_BYTES, repo: process.cwd() };
  for (let i = 0; i < argv.length; i++) {
    const arg = argv[i];
    const value = () => {
      const next = argv[++i];
      if (next === undefined || next.startsWith('--')) throw new Error(`${arg} needs a value`);
      return next;
    };
    if (arg === '--base') options.base = value();
    else if (arg === '--head') options.head = value();
    else if (arg === '--allowlist') options.allowlist = value();
    else if (arg === '--repo') options.repo = path.resolve(value());
    else if (arg === '--max-bytes') {
      const n = Number(value());
      if (!Number.isInteger(n) || n <= 0) throw new Error('--max-bytes must be a positive integer');
      options.maxBytes = n;
    } else if (arg === '--help' || arg === '-h') {
      console.log(
        'Usage: node scripts/check-file-sizes.mjs [--base <rev>] [--head <rev>] [--max-bytes <n>] [--allowlist <file>] [--repo <dir>]'
      );
      process.exit(0);
    } else {
      throw new Error(`Unknown argument: ${arg}`);
    }
  }
  return options;
}

function main() {
  let options;
  try {
    options = parseArgs(process.argv.slice(2));
  } catch (error) {
    console.error(`check-file-sizes: ${error instanceof Error ? error.message : error}`);
    process.exitCode = 2;
    return;
  }
  const cwd = options.repo;
  try {
    const head = resolveCommit(cwd, options.head);
    let base;
    if (options.base) {
      base = resolveCommit(cwd, options.base);
    } else {
      try {
        base = git(cwd, ['merge-base', 'origin/main', head]).trim();
      } catch {
        throw new Error(
          'no merge base with origin/main; run `git fetch origin main` or pass --base <rev>'
        );
      }
    }
    const allowlistFile = path.resolve(cwd, options.allowlist ?? DEFAULT_ALLOWLIST);
    const allowlist = loadAllowlist(allowlistFile);
    const { checked, violations, allowed } = checkFileSizes({
      cwd,
      base,
      head,
      maxBytes: options.maxBytes,
      allowlist,
    });
    const limit = formatBytes(options.maxBytes);
    for (const file of allowed) console.log(`allowlisted: ${file}`);
    if (violations.length === 0) {
      console.log(
        `check-file-sizes: ${checked} added or changed file(s) since ${base.slice(0, 12)} are within ${limit} and use compressed image formats.`
      );
      return;
    }
    /** @type {Map<string, string[]>} */
    const byPath = new Map();
    for (const v of violations) {
      const reasons = byPath.get(v.path) ?? [];
      if (v.kind === 'uncompressed-image') {
        reasons.push('uncompressed image; convert it to PNG (lossless) or WebP/JPEG');
      } else if (v.kind === 'too-large') {
        reasons.push(`new file is larger than ${limit}`);
      } else {
        reasons.push(`grew from ${formatBytes(v.previousBytes ?? 0)}, past ${limit}`);
      }
      byPath.set(v.path, reasons);
    }
    const sizes = new Map(violations.map((v) => [v.path, v.bytes]));
    console.error(`check-file-sizes: ${byPath.size} file(s) rejected since ${base.slice(0, 12)}:`);
    for (const [file, reasons] of byPath) {
      console.error(`  ${file} (${formatBytes(sizes.get(file) ?? 0)}): ${reasons.join('; ')}`);
    }
    console.error(
      `Compress or trim the file (gzip a log, keep the excerpt that proves the claim), attach it to a release or workflow artifact and record its SHA-256, or add it to ${path.relative(cwd, allowlistFile)} with a reason. See docs/evidence/README.md.`
    );
    process.exitCode = 1;
  } catch (error) {
    console.error(`check-file-sizes: ${error instanceof Error ? error.message : error}`);
    process.exitCode = 2;
  }
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main();
}
