import { crc32, deflateSync } from 'node:zlib';

/** Builds a valid solid-colour RGB PNG of the given edge length from raw bytes. */
export function solidPng(/** @type {number} */ size) {
  /** @param {string} type @param {Buffer} payload */
  const chunk = (type, payload) => {
    const bytes = Buffer.concat([Buffer.from(type), payload]);
    const length = Buffer.alloc(4);
    const checksum = Buffer.alloc(4);
    length.writeUInt32BE(payload.length);
    checksum.writeUInt32BE(crc32(bytes));
    return Buffer.concat([length, bytes, checksum]);
  };
  const header = Buffer.alloc(13);
  header.writeUInt32BE(size, 0);
  header.writeUInt32BE(size, 4);
  header[8] = 8;
  header[9] = 2;
  return Buffer.concat([
    Buffer.from('89504e470d0a1a0a', 'hex'),
    chunk('IHDR', header),
    chunk('IDAT', deflateSync(Buffer.alloc((size * 3 + 1) * size))),
    chunk('IEND', Buffer.alloc(0)),
  ]);
}
