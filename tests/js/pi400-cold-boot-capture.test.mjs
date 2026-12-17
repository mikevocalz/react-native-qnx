// The capture.json written by scripts/pi400-cold-boot-capture.mjs must pass
// scripts/lib/qualification.mjs only when 20 consecutive power cycles passed.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { mkdtempSync, rmSync, writeFileSync, mkdirSync } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import {
  attemptRecord,
  bmpLooksDrawn,
  captureDocument,
  desktopState,
  parseBootTime,
  parseProcesses,
  trailingPasses,
} from '../../scripts/lib/cold-boot-capture.mjs';
import { qualify, verifyArtifacts } from '../../scripts/lib/qualification.mjs';

const pidinInfo = `CPU:AARCH64 Release:8.0.0  FreeMem:3582MB/4032MB BootTime:Dec 15 12:50:06 UTC 2026
Processes: 37, Threads: 257`;
assert.equal(parseBootTime(pidinInfo), 'Dec 15 12:50:06 UTC 2026');
assert.throws(() => parseBootTime('no boot time here'), /BootTime/);

const stock = parseProcesses(`  663575 io-hid
  696344 /data/pi400-graphics-compat/sbin/drm-rpi4
  835600 screen
56012821 /data/rnqnx-winmgr/rnqnx-winmgr
56082457 sh
56131611 demolauncher`);
const state = desktopState(stock, 'org.rnqnx.');
assert.equal(state.stockDesktop, true);
assert.deepEqual(state.windowManager, ['rnqnx-winmgr']);
const withApp = desktopState([...stock, { pid: 9, name: 'org.rnqnx.showcase' }], 'org.rnqnx.');
assert.equal(
  withApp.stockDesktop,
  false,
  'an app running at boot is autostart, not the stock desktop'
);
assert.deepEqual(withApp.appsAtBoot, ['9 org.rnqnx.showcase']);
assert.equal(
  desktopState(
    stock.filter((p) => p.name !== 'demolauncher'),
    'org.rnqnx.'
  ).stockDesktop,
  false
);

/** A 32-bit BMP whose pixels come from colour(x, y).
 * @param {number} width @param {number} height @param {(x: number, y: number) => number} colour */
function bmp(width, height, colour) {
  const stride = width * 4;
  const data = Buffer.alloc(54 + stride * height);
  data.write('BM', 0, 'latin1');
  data.writeUInt32LE(data.length, 2);
  data.writeUInt32LE(54, 10);
  data.writeUInt32LE(40, 14);
  data.writeInt32LE(width, 18);
  data.writeInt32LE(height, 22);
  data.writeUInt16LE(1, 26);
  data.writeUInt16LE(32, 28);
  for (let y = 0; y < height; y += 1)
    for (let x = 0; x < width; x += 1) data.writeUInt32LE(colour(x, y), 54 + y * stride + x * 4);
  return data;
}
assert.equal(bmpLooksDrawn(bmp(640, 480, () => 0)).drawn, false, 'black frame');
assert.equal(bmpLooksDrawn(bmp(640, 480, (x, y) => (x * 997 + y * 7919) & 0xffffff)).drawn, true);
assert.equal(bmpLooksDrawn(bmp(100, 100, (x) => x)).drawn, false, 'too small');
assert.equal(bmpLooksDrawn(Buffer.from('not a bitmap')).drawn, false);

const dir = mkdtempSync(path.join(os.tmpdir(), 'rnqnx-cold-boot-'));
try {
  const start = Date.parse('2026-12-16T18:00:00.000Z');
  /** @type {ReturnType<typeof attemptRecord>[]} */
  const attempts = [];
  /** @type {{path: string, sha256: string}[]} */
  const artifacts = [];
  for (let n = 1; n <= 21; n += 1) {
    const log = `cycles/${String(n).padStart(2, '0')}/boot.log`;
    mkdirSync(path.join(dir, path.dirname(log)), { recursive: true });
    const text = `cycle ${n}\n`;
    writeFileSync(path.join(dir, log), text);
    artifacts.push({ path: log, sha256: createHash('sha256').update(text).digest('hex') });
    const failed = n === 1;
    attempts.push(
      attemptRecord({
        sequence: n,
        bootId: `pi400 BootTime Dec 16 18:${String(n).padStart(2, '0')}:00 UTC 2026`,
        startedAt: new Date(start + n * 600000),
        completedAt: new Date(start + n * 600000 + 300000),
        graphicsReady: true,
        appReady: !failed,
        recoveryAvailable: true,
        log,
        problems: failed ? ['the app did not start and draw after the by-hand launch'] : [],
      })
    );
  }
  assert.equal(attempts[0].status, 'failed');
  assert.match(String(attempts[0].reason), /by-hand launch/);
  assert.equal(trailingPasses(attempts), 20);
  const provenance = {
    sourceCommit: 'a'.repeat(40),
    lockfileSha256: 'b'.repeat(64),
    binarySha256: 'c'.repeat(64),
    bundleSha256: 'd'.repeat(64),
    board: 'Raspberry Pi 400',
    image: 'QNX qnxpi 8.0.0 RaspberryPi400 aarch64le',
    runtime: 'org.rnqnx.showcase',
    captureMethod: 'test',
    limitations: 'test',
  };
  const document = captureDocument({ provenance, recoveryProcedure: 'test', attempts, artifacts });
  const report = qualify(document);
  assert.equal(report.captureComplete, true, JSON.stringify(report.blockers));
  assert.equal('consecutiveFinalPowerCycles' in report && report.consecutiveFinalPowerCycles, 20);
  assert.equal((await verifyArtifacts(document, dir)).verifiedFiles, 21);

  // Nineteen passes after the failure is one short.
  const short = captureDocument({
    provenance,
    recoveryProcedure: 'test',
    attempts: attempts.slice(0, 20),
    artifacts,
  });
  assert.equal(qualify(short).captureComplete, false);
  // A repeated boot identity is a relaunch, not a new boot.
  const repeated = structuredClone(attempts);
  repeated[5].bootId = repeated[4].bootId;
  assert.throws(
    () =>
      qualify(
        captureDocument({ provenance, recoveryProcedure: 'test', attempts: repeated, artifacts })
      ),
    /Duplicate boot identity/
  );
} finally {
  rmSync(dir, { recursive: true, force: true });
}
console.log('pi400-cold-boot-capture.test.mjs passed');
