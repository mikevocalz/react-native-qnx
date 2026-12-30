// Finds the shared libraries a Linux host takes from its own build tree.
import { existsSync, readFileSync } from 'node:fs';
import path from 'node:path';

/** Reads DT_NEEDED and DT_RUNPATH/DT_RPATH from a little-endian ELF64 file.
 * @param {Buffer} elf @returns {{needed: string[], runpath: string[]}} */
export function readDynamic(elf) {
  const empty = { needed: [], runpath: [] };
  if (elf.length < 64) return empty;
  const phoff = Number(elf.readBigUInt64LE(32));
  const phentsize = elf.readUInt16LE(54);
  const phnum = elf.readUInt16LE(56);
  /** @type {{vaddr: number, offset: number, filesz: number}[]} */
  const loads = [];
  let dynamic = null;
  for (let index = 0; index < phnum; index++) {
    const at = phoff + index * phentsize;
    if (at + 56 > elf.length) return empty;
    const type = elf.readUInt32LE(at);
    const segment = {
      offset: Number(elf.readBigUInt64LE(at + 8)),
      vaddr: Number(elf.readBigUInt64LE(at + 16)),
      filesz: Number(elf.readBigUInt64LE(at + 32)),
    };
    if (type === 1) loads.push(segment);
    if (type === 2) dynamic = segment;
  }
  if (!dynamic) return empty;
  /** @param {number} vaddr */
  const fileOffset = (vaddr) => {
    const load = loads.find((item) => vaddr >= item.vaddr && vaddr < item.vaddr + item.filesz);
    return load ? vaddr - load.vaddr + load.offset : -1;
  };
  /** @type {number[]} */
  const needed = [];
  /** @type {number[]} */
  const runpath = [];
  let strtab = -1;
  for (let at = dynamic.offset; at + 16 <= dynamic.offset + dynamic.filesz; at += 16) {
    const tag = Number(elf.readBigInt64LE(at));
    const value = Number(elf.readBigUInt64LE(at + 8));
    if (tag === 0) break;
    if (tag === 1) needed.push(value);
    if (tag === 5) strtab = fileOffset(value);
    if (tag === 15 || tag === 29) runpath.push(value);
  }
  if (strtab < 0) return empty;
  /** @param {number} value */
  const text = (value) => {
    const start = strtab + value;
    return elf.toString('utf8', start, elf.indexOf(0, start));
  };
  return {
    needed: needed.map(text),
    runpath: runpath.flatMap((value) => text(value).split(':')).filter(Boolean),
  };
}

/** Where the build machine keeps shared libraries. */
export const systemLibraryDirs = [
  '/usr/lib/x86_64-linux-gnu',
  '/usr/lib/aarch64-linux-gnu',
  '/lib/x86_64-linux-gnu',
  '/lib/aarch64-linux-gnu',
  '/usr/lib64',
  '/usr/lib',
];

/** ICU's soname carries its major version, and the host takes whichever one the
 * build machine has. Flatpak runtimes and other distributions ship another, so
 * it travels with the application. */
const versionedSystemLibrary = /^libicu[a-z0-9]+\.so\.\d+$/;

/** Libraries the host and its libraries need that sit in the host's build tree
 * (the directory above the host's own), found through the host's RUNPATH, plus
 * the build machine's ICU. Qt and the C runtime are left to the target.
 * @param {string} host @param {string[]} [systemDirs]
 * @returns {string[]} Absolute library paths. */
export function buildTreeLibraries(host, systemDirs = systemLibraryDirs) {
  const hostDir = path.dirname(path.resolve(host));
  const treeRoot = path.dirname(hostDir);
  const inTree = (/** @type {string} */ dir) => dir === treeRoot || dir.startsWith(treeRoot + '/');
  /** @type {Map<string, string>} */
  const found = new Map();
  /** @param {string} file @param {string} origin */
  const visit = (file, origin) => {
    const { needed, runpath } = readDynamic(readFileSync(file));
    const dirs = runpath
      .map((dir) => path.resolve(dir.replaceAll('$ORIGIN', origin).replaceAll('${ORIGIN}', origin)))
      .filter(inTree);
    for (const name of needed) {
      if (found.has(name)) continue;
      const searched = versionedSystemLibrary.test(name) ? [...dirs, ...systemDirs] : dirs;
      const dir = searched.find((item) => existsSync(path.join(item, name)));
      if (!dir) continue;
      const library = path.join(dir, name);
      found.set(name, library);
      visit(library, dir);
    }
  };
  visit(path.resolve(host), hostDir);
  return [...found.values()];
}
