#!/usr/bin/env node
// Fetches the pinned sources of third-party Nitro packages that are not on
// npm (the Nitro v1 ports), for scripts/nitro-qnx-variant.mjs.
//
// Usage:
//   node scripts/fetch-nitro-package-sources.mjs --manifest <upstream.json> --out <dir>
//
// upstream.json:
//   {
//     "packages": {
//       "react-native-vision-camera": {
//         "repository": "owner/repo",       // GitHub
//         "commit": "<40-hex sha>",
//         "path": "packages/react-native-vision-camera",
//         "treeSha256": "<hex>",             // over the files kept, see treeHash()
//         "keep": ["nitro.json", "src", "cpp"], // optional, default below
//         "marker": "nitro.json"             // optional file that must exist
//       }
//     }
//   }
//
// By default only `nitro.json`, `package.json`, `tsconfig.json` and `src/` are
// kept. `keep` replaces that list, for a package whose own C++ is built too or
// for a plain source tree; `marker` then names the file that proves the path
// is right. Each package lands in <out>/<name>. A tree hash mismatch fails, so a moved tag or
// a rewritten archive cannot change what gets built. `--print-hashes` prints
// the hashes instead of checking them, for updating a pin.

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
  writeFileSync,
} from 'node:fs';
import { tmpdir } from 'node:os';
import { join, relative, resolve, sep } from 'node:path';
import { fileURLToPath } from 'node:url';

const kept = ['nitro.json', 'package.json', 'tsconfig.json', 'src'];

/**
 * @param {string} dir
 * @param {string[]} [files]
 * @returns {string[]}
 */
function walk(dir, files = []) {
  for (const entry of readdirSync(dir).sort()) {
    const path = join(dir, entry);
    if (statSync(path).isDirectory()) walk(path, files);
    else files.push(path);
  }
  return files;
}

/** sha256 over "<relative path>\0<sha256 of content>\n" for every file, sorted. */
export function treeHash(/** @type {string} */ dir) {
  const hash = createHash('sha256');
  for (const file of walk(dir)) {
    const rel = relative(dir, file).split(sep).join('/');
    const content = createHash('sha256').update(readFileSync(file)).digest('hex');
    hash.update(`${rel}\0${content}\n`);
  }
  return hash.digest('hex');
}

/**
 * @param {string[]} argv
 * @returns {{ manifest: string, out: string, printHashes: boolean }}
 */
function parseArgs(argv) {
  let printHashes = false;
  let manifest = '';
  let out = '';
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === '--print-hashes') printHashes = true;
    else if (argv[i] === '--manifest') manifest = argv[++i] ?? '';
    else if (argv[i] === '--out') out = argv[++i] ?? '';
    else throw new Error(`unknown argument ${argv[i]}`);
  }
  if (!manifest || !out) throw new Error('--manifest and --out are required');
  return { manifest, out, printHashes };
}

/**
 * @param {string} url
 * @param {string} destination
 */
async function download(url, destination) {
  const response = await fetch(url, { redirect: 'follow' });
  if (!response.ok) throw new Error(`${url}: HTTP ${response.status}`);
  writeFileSync(destination, Buffer.from(await response.arrayBuffer()));
}

/** @param {string[]} argv */
export async function run(argv) {
  const args = parseArgs(argv);
  const manifest = JSON.parse(readFileSync(resolve(args.manifest), 'utf8'));
  const out = resolve(args.out);
  mkdirSync(out, { recursive: true });
  const work = mkdtempSync(join(process.env.TMPDIR ?? tmpdir(), 'nitro-package-sources-'));
  /** @type {Record<string, string>} */
  const results = {};
  try {
    /** @type {Record<string, { repository: string, commit: string, path: string, treeSha256: string, keep?: string[], marker?: string }>} */
    const packages = manifest.packages ?? {};
    for (const [name, pin] of Object.entries(packages)) {
      if (!/^[\w.-]+\/[\w.-]+$/.test(pin.repository)) throw new Error(`${name}: bad repository`);
      if (!/^[0-9a-f]{40}$/.test(pin.commit)) throw new Error(`${name}: commit must be a full sha`);
      if (!pin.path || pin.path.includes('..')) throw new Error(`${name}: bad path`);
      const keep = pin.keep ?? kept;
      const marker = pin.marker ?? 'nitro.json';
      for (const entry of [...keep, marker]) {
        if (!entry || entry.startsWith('/') || entry.split('/').includes('..'))
          throw new Error(`${name}: bad kept path ${entry}`);
      }
      const archive = join(work, `${name}.tar.gz`);
      await download(`https://codeload.github.com/${pin.repository}/tar.gz/${pin.commit}`, archive);
      const extracted = join(work, name);
      mkdirSync(extracted);
      const untar = spawnSync('tar', ['-xzf', archive, '-C', extracted, '--strip-components=1'], {
        encoding: 'utf8',
      });
      if (untar.status !== 0) throw new Error(`${name}: tar failed\n${untar.stderr}`);
      const source = join(extracted, pin.path);
      const target = join(out, name);
      rmSync(target, { recursive: true, force: true });
      mkdirSync(target);
      for (const entry of keep) {
        if (existsSync(join(source, entry)))
          cpSync(join(source, entry), join(target, entry), { recursive: true });
      }
      if (!existsSync(join(target, marker)))
        throw new Error(`${name}: no ${marker} at ${pin.path}`);
      const hash = treeHash(target);
      results[name] = hash;
      if (!args.printHashes && hash !== pin.treeSha256) {
        rmSync(target, { recursive: true, force: true });
        throw new Error(`${name}: tree hash ${hash} does not match the pin ${pin.treeSha256}`);
      }
    }
  } finally {
    rmSync(work, { recursive: true, force: true });
  }
  return results;
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  run(process.argv.slice(2)).then(
    (results) => {
      for (const [name, hash] of Object.entries(results)) console.log(`${name} ${hash}`);
    },
    (error) => {
      console.error(`fetch-nitro-package-sources: ${error.message}`);
      process.exit(1);
    }
  );
}
