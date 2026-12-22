const t = Date.now();
const ms = globalThis.RNQNX_BLOCK_MS || 5000;
while (Date.now() - t < ms) {
  // Busy-wait: this fixture blocks the JS thread on purpose.
}
globalThis.blockEndedAt = Date.now();
