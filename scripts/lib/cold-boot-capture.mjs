// Pure parts of the Pi 400 cold-boot capture (scripts/pi400-cold-boot-capture.mjs):
// reading what the board reports after each power cycle and assembling the
// capture.json that scripts/qualify-qnx-evidence.mjs checks. Nothing here talks
// to the board, so tests can feed it recorded output.

/** Processes that make up the stock desktop on the Pi 400 image
 * (docs/handoff/HANDOFF_2026-11-13.md, "What runs on the Pi"). */
export const DESKTOP_PROCESSES = Object.freeze({
  display: ['drm-rpi4', 'screen'],
  windowManager: ['rnqnx-winmgr', 'fullscreen-winmgr'],
  launcher: ['demolauncher'],
});

/** Boot-time files whose bytes must not change between cycles. A change means
 * someone added a boot hook, which ADR-0023 forbids for this gate. */
export const BOOT_FILES = Object.freeze([
  '/system/etc/startup/full_startup.sh',
  '/system/etc/startup/rnqnx-desktop.sh',
  '/system/etc/startup/post_startup.sh',
]);

/** @param {string} text output of `pidin info` @returns {string} */
export function parseBootTime(text) {
  const match = /BootTime:\s*([A-Z][a-z]{2} +\d{1,2} \d{2}:\d{2}:\d{2} [A-Z]+ \d{4})/.exec(text);
  if (!match) throw new Error('pidin info printed no BootTime.');
  return match[1].replace(/ +/g, ' ');
}

/** Process names from `pidin -F "%a %N"` (pid, then the name).
 * @param {string} text @returns {{pid: number, name: string}[]} */
export function parseProcesses(text) {
  return text
    .split('\n')
    .map((line) => /^\s*(\d+)\s+(\S+)/.exec(line))
    .filter((match) => match !== null)
    .map((match) => ({ pid: Number(match[1]), name: match[2].split('/').pop() ?? match[2] }));
}

/** Which desktop pieces are up, and whether any app was running before the
 * by-hand launch (an app at boot would mean autostart).
 * @param {{pid: number, name: string}[]} processes @param {string} appPrefix */
export function desktopState(processes, appPrefix) {
  const names = new Set(processes.map((process) => process.name));
  const has = (/** @type {readonly string[]} */ list) => list.filter((name) => names.has(name));
  const display = has(DESKTOP_PROCESSES.display);
  const windowManager = has(DESKTOP_PROCESSES.windowManager);
  const launcher = has(DESKTOP_PROCESSES.launcher);
  const appsAtBoot = processes.filter((process) => process.name.startsWith(appPrefix));
  return {
    display,
    windowManager,
    launcher,
    appsAtBoot: appsAtBoot.map((process) => `${process.pid} ${process.name}`),
    stockDesktop:
      display.length === DESKTOP_PROCESSES.display.length &&
      windowManager.length > 0 &&
      launcher.length > 0 &&
      appsAtBoot.length === 0,
  };
}

/** True when a Screen capture is a drawn frame: an uncompressed 24 or 32 bit
 * BMP of at least 320x240 with more than 64 distinct colours in a sample grid.
 * A black, blank or single-colour frame fails.
 * @param {Buffer} bmp */
export function bmpLooksDrawn(bmp) {
  if (bmp.length < 54 || bmp.toString('latin1', 0, 2) !== 'BM')
    return { drawn: false, reason: 'not a BMP' };
  const offset = bmp.readUInt32LE(10);
  const width = bmp.readInt32LE(18);
  const height = Math.abs(bmp.readInt32LE(22));
  const bits = bmp.readUInt16LE(28);
  const compression = bmp.readUInt32LE(30);
  if ((bits !== 24 && bits !== 32) || (compression !== 0 && compression !== 3))
    return { drawn: false, reason: `unsupported BMP (${bits} bpp, compression ${compression})` };
  if (width < 320 || height < 240) return { drawn: false, reason: `frame is ${width}x${height}` };
  const bytes = bits / 8;
  const stride = Math.ceil((width * bytes) / 4) * 4;
  if (offset + stride * height > bmp.length) return { drawn: false, reason: 'BMP is truncated' };
  const colours = new Set();
  for (let y = 0; y < height; y += Math.max(1, Math.floor(height / 48))) {
    for (let x = 0; x < width; x += Math.max(1, Math.floor(width / 64))) {
      const at = offset + y * stride + x * bytes;
      colours.add(bmp.readUIntLE(at, 3));
    }
  }
  return colours.size > 64
    ? { drawn: true, width, height, colours: colours.size }
    : { drawn: false, reason: `only ${colours.size} colours in the sample`, width, height };
}

/** One attempt in the shape qualify() reads. A failed attempt keeps its reason.
 * @param {{sequence: number, bootId: string, startedAt: Date, completedAt: Date,
 *   graphicsReady: boolean, appReady: boolean, recoveryAvailable: boolean,
 *   log: string, problems: string[]}} input */
export function attemptRecord(input) {
  const passed =
    input.problems.length === 0 && input.graphicsReady && input.appReady && input.recoveryAvailable;
  return {
    sequence: input.sequence,
    bootId: input.bootId,
    startedAt: input.startedAt.toISOString(),
    completedAt: input.completedAt.toISOString(),
    reset: 'power-cycle',
    status: passed ? 'passed' : 'failed',
    graphicsReady: input.graphicsReady,
    appReady: input.appReady,
    recoveryAvailable: input.recoveryAvailable,
    log: input.log,
    ...(passed ? {} : { reason: input.problems.join('; ') || 'a readiness check failed' }),
  };
}

/** Consecutive passing power cycles at the end of the list. */
export function trailingPasses(/** @type {{status: string}[]} */ attempts) {
  let count = 0;
  for (
    let index = attempts.length - 1;
    index >= 0 && attempts[index].status === 'passed';
    index -= 1
  )
    count += 1;
  return count;
}

/** The capture.json document for scripts/qualify-qnx-evidence.mjs.
 * @param {{provenance: Record<string, string>, recoveryProcedure: string,
 *   attempts: object[], artifacts: {path: string, sha256: string}[]}} input */
export function captureDocument(input) {
  return {
    schemaVersion: 1,
    kind: 'cold-boot',
    provenance: { lane: 'qnx-physical', ...input.provenance },
    recoveryProcedure: input.recoveryProcedure,
    attempts: input.attempts,
    artifacts: input.artifacts,
  };
}
