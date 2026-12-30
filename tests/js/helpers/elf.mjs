/** Builds a minimal little-endian ELF64 shared object or executable that only
 * carries a dynamic section, enough for DT_NEEDED and DT_RUNPATH readers.
 * @param {{needed?: string[], runpath?: string, machine?: number}} options */
export function fakeElf({ needed = [], runpath = '', machine = 62 } = {}) {
  const strings = ['\0'];
  /** @param {string} value */
  const add = (value) => {
    const offset = strings.join('').length;
    strings.push(value + '\0');
    return offset;
  };
  const tags = needed.map((name) => [1n, BigInt(add(name))]);
  if (runpath) tags.push([29n, BigInt(add(runpath))]);
  const strtab = Buffer.from(strings.join(''));
  const dynamicSize = (tags.length + 2) * 16;
  const base = 64 + 2 * 56;
  const strOffset = base + dynamicSize;
  tags.push([5n, BigInt(strOffset)], [0n, 0n]);
  const header = Buffer.alloc(base);
  Buffer.from([127, 69, 76, 70, 2, 1, 1]).copy(header);
  header.writeUInt16LE(3, 16);
  header.writeUInt16LE(machine, 18);
  header.writeBigUInt64LE(64n, 32);
  header.writeUInt16LE(64, 52);
  header.writeUInt16LE(56, 54);
  header.writeUInt16LE(2, 56);
  const total = strOffset + strtab.length;
  /** @param {number} at @param {number} type @param {number} offset @param {number} size */
  const phdr = (at, type, offset, size) => {
    header.writeUInt32LE(type, at);
    header.writeBigUInt64LE(BigInt(offset), at + 8);
    header.writeBigUInt64LE(BigInt(offset), at + 16);
    header.writeBigUInt64LE(BigInt(size), at + 32);
    header.writeBigUInt64LE(BigInt(size), at + 40);
  };
  phdr(64, 1, 0, total);
  phdr(120, 2, base, dynamicSize);
  const dynamic = Buffer.alloc(dynamicSize);
  tags.forEach(([tag, value], index) => {
    dynamic.writeBigInt64LE(tag, index * 16);
    dynamic.writeBigUInt64LE(value, index * 16 + 8);
  });
  return Buffer.concat([header, dynamic, strtab]);
}
