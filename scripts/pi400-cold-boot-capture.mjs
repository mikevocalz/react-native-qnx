#!/usr/bin/env node
// Supervised cold-boot capture for the Pi 400 (cold-boot gate, ADR-0023).
//
// Run it once from the repository root on the Mac that reaches the board. With
// --plug shelly:<ip> or --plug kasa:<ip> it switches the board's smart plug off,
// waits 10 s and switches it on for every cycle. Without --plug it speaks each
// step through the Mac's `say` ("unplug now", "plug in now", "cycle 7 passed,
// 7 of 20 in a row") and detects the power loss and the boot itself, so the
// person only pulls and reinserts the cable when it speaks; no keypresses. For every cycle it waits for SSH, reads the boot identity, the
// boot log, uptime and the desktop processes, checks that the board booted to
// the stock desktop with no app and with unchanged boot files, takes a Screen
// capture, launches the app by hand over SSH, checks it is running, captures
// again and stops it. It stops after 20 consecutive passing cycles (or
// --cycles N) and writes capture.json for scripts/qualify-qnx-evidence.mjs,
// then runs that check with --match-checkout --require-complete.
//
// It never reboots the board, never edits a boot file and never starts
// anything at boot. Nothing here runs unless you start it.

import { spawn, spawnSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { existsSync, mkdirSync, readFileSync, writeFileSync } from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { parseArgs } from 'node:util';
import {
  BOOT_FILES,
  attemptRecord,
  bmpLooksDrawn,
  captureDocument,
  desktopState,
  parseBootTime,
  parseProcesses,
  trailingPasses,
} from './lib/cold-boot-capture.mjs';
import { parsePlug, setPlug } from './lib/power-plug.mjs';

const USAGE = `usage: node scripts/pi400-cold-boot-capture.mjs [options]
  --board USER@HOST     board login (default qnxuser@192.168.2.2)
  --identity FILE       SSH key (default ~/qnx-pi400-8.0.5/pr102-ssh/id_ed25519)
  --known-hosts FILE    (default ~/qnx-pi400-8.0.5/pr102-ssh/pr104-sdk-trusted-hosts)
  --launcher PATH       by-hand app launcher on the board (default /data/home/qnxuser/run-chrome-app.sh)
  --app-dir PATH        directory of the launched app (default /data/home/qnxuser/rnqnx-tile-1)
  --app-id ID           (default org.rnqnx.showcase)
  --cycles N            consecutive passing power cycles to collect (default 20)
  --max-attempts N      stop after this many cycles in total (default 40)
  --out DIR             (default artifacts/qualification/cold-boot-<UTC time>)
  --boot-timeout S      seconds to wait for SSH after power returns (default 300)
  --plug KIND:IP        switch power with a smart plug instead of by hand:
                        shelly:<ip> (Gen1 /relay/0 or Gen2 /rpc/Switch.Set) or
                        kasa:<ip> (python-kasa CLI if installed, else TCP 9999)
  --off-seconds S       time the plug stays off per cycle (default 10)
  --quiet               print the prompts only; do not speak them with macOS say
  --check-only          run one cycle's checks on the current boot without a power
                        cycle, to confirm the setup; the result does not count
`;

const { values } = parseArgs({
  options: {
    board: { type: 'string', default: 'qnxuser@192.168.2.2' },
    identity: {
      type: 'string',
      default: path.join(os.homedir(), 'qnx-pi400-8.0.5/pr102-ssh/id_ed25519'),
    },
    'known-hosts': {
      type: 'string',
      default: path.join(os.homedir(), 'qnx-pi400-8.0.5/pr102-ssh/pr104-sdk-trusted-hosts'),
    },
    launcher: { type: 'string', default: '/data/home/qnxuser/run-chrome-app.sh' },
    'app-dir': { type: 'string', default: '/data/home/qnxuser/rnqnx-tile-1' },
    'app-id': { type: 'string', default: 'org.rnqnx.showcase' },
    cycles: { type: 'string', default: '20' },
    'max-attempts': { type: 'string', default: '40' },
    out: { type: 'string' },
    'boot-timeout': { type: 'string', default: '300' },
    'check-only': { type: 'boolean', default: false },
    plug: { type: 'string' },
    quiet: { type: 'boolean', default: false },
    'off-seconds': { type: 'string', default: '10' },
    help: { type: 'boolean', default: false },
  },
});
if (values.help) {
  process.stdout.write(USAGE);
  process.exit(0);
}

const root = process.cwd();
if (!existsSync(path.join(root, 'scripts/qualify-qnx-evidence.mjs')))
  throw new Error('Run from the react-native-qnx repository root.');
const checkOnly = values['check-only'] === true;
const wanted = checkOnly ? 1 : Number(values.cycles);
const maxAttempts = Number(values['max-attempts']);
const bootTimeout = Number(values['boot-timeout']) * 1000;
if (!(wanted >= 1 && maxAttempts >= wanted && bootTimeout > 0)) throw new Error(USAGE);
const plug = values.plug ? parsePlug(values.plug) : null;
const offSeconds = Number(values['off-seconds']);
if (!(offSeconds >= 5)) throw new Error('--off-seconds must be at least 5.');
// Reach the plug before the first cycle. Switching on a plug that is already
// on changes nothing and proves the address and protocol.
if (plug) console.log(`plug reachable: ${await setPlug(plug, true)}`);
const appId = String(values['app-id']);
const appPrefix = appId.split('.').slice(0, 2).join('.') + '.';
const out = path.resolve(
  values.out ??
    path.join(
      'artifacts/qualification',
      `cold-boot-${new Date().toISOString().replace(/[:.]/g, '-')}`
    )
);
mkdirSync(path.join(out, 'cycles'), { recursive: true });

const sshArgs = [
  '-i',
  String(values.identity),
  '-o',
  `UserKnownHostsFile=${values['known-hosts']}`,
  '-o',
  'BatchMode=yes',
  '-o',
  'ConnectTimeout=5',
  '-o',
  'LogLevel=ERROR',
];
/** @param {string} command @param {number} [timeout] */
function ssh(command, timeout = 60000) {
  const result = spawnSync('ssh', [...sshArgs, String(values.board), command], {
    encoding: 'utf8',
    timeout,
  });
  return { ok: result.status === 0, out: `${result.stdout ?? ''}${result.stderr ?? ''}` };
}
/** @param {string} remote @param {string} local */
function scp(remote, local) {
  const result = spawnSync('scp', ['-q', ...sshArgs, `${values.board}:${remote}`, local], {
    timeout: 120000,
  });
  return result.status === 0;
}
const sleep = (/** @type {number} */ ms) => new Promise((resolve) => setTimeout(resolve, ms));
const sha256 = (/** @type {Buffer | string} */ data) =>
  createHash('sha256').update(data).digest('hex');
const say = (/** @type {string} */ text) =>
  process.stdout.write(`${new Date().toISOString()} ${text}\n`);
/** Print and, on macOS without --quiet, speak a prompt. `say` runs detached so
 * capture never waits for speech. */
const speak = (/** @type {string} */ text) => {
  say(text);
  if (process.platform === 'darwin' && !values.quiet)
    spawn('say', [text], { stdio: 'ignore', detached: true }).unref();
};
/** The board's address answers ping (2 s). Faster than SSH at noticing a cut. */
const pings = () =>
  spawnSync(
    'ping',
    [
      '-c',
      '1',
      process.platform === 'darwin' ? '-t' : '-W',
      '2',
      String(values.board).split('@').pop() ?? '',
    ],
    {
      stdio: 'ignore',
    }
  ).status === 0;
const git = (/** @type {string[]} */ args) =>
  spawnSync('git', args, { cwd: root, encoding: 'utf8' }).stdout.trim();

/** Boot identity: BootTime plus the board's own clock reading, so two boots
 * in the same second cannot share an id. */
function bootIdentity() {
  const info = ssh('pidin info; date -u +%s', 15000);
  if (!info.ok) return null;
  try {
    return { bootTime: parseBootTime(info.out), raw: info.out };
  } catch {
    return null;
  }
}

async function waitFor(
  /** @type {() => boolean} */ check,
  /** @type {number} */ limit,
  /** @type {number} */ step = 3000
) {
  const end = Date.now() + limit;
  while (Date.now() < end) {
    if (check()) return true;
    await sleep(step);
  }
  return false;
}

// Baseline before the first cycle: the boot files and the app binary.
say(`Pi 400 cold-boot capture into ${out}`);
if (!checkOnly && !plug)
  speak(
    `Cold boot capture starting. ${wanted} power cycles. I will tell you when to unplug and plug in the Pi.`
  );
const baseline = ssh(
  `uname -a; sha256sum ${BOOT_FILES.join(' ')} ${values['app-dir']}/${appId} ${values['app-dir']}/app.bundle.js 2>&1`
);
if (!baseline.ok) throw new Error(`Cannot reach ${values.board}: ${baseline.out}`);
writeFileSync(path.join(out, 'baseline.txt'), baseline.out);
const bootFileLines = (/** @type {string} */ text) =>
  text
    .split('\n')
    .filter((line) => BOOT_FILES.some((file) => line.includes(file)))
    .join('\n');
const baselineBootFiles = bootFileLines(baseline.out);
let previous = bootIdentity();
if (!previous) throw new Error('The board did not report a BootTime.');

/** @type {ReturnType<typeof attemptRecord>[]} */
const attempts = [];
/** @type {{path: string, sha256: string}[]} */
const artifacts = [];
const record = (/** @type {string} */ relative, /** @type {Buffer | string} */ data) => {
  writeFileSync(path.join(out, relative), data);
  artifacts.push({ path: relative, sha256: sha256(data) });
};

while (trailingPasses(attempts) < wanted && attempts.length < maxAttempts) {
  const sequence = attempts.length + 1;
  const dir = `cycles/${String(sequence).padStart(2, '0')}`;
  mkdirSync(path.join(out, dir), { recursive: true });
  /** @type {string[]} */
  const plugLines = [];
  /** @type {string[]} */
  const problems = [];
  if (!checkOnly && plug) {
    say(
      `Cycle ${sequence}: switching ${values.plug} off (${trailingPasses(attempts)}/${wanted} consecutive so far).`
    );
    plugLines.push(`${new Date().toISOString()} ${await setPlug(plug, false)}`);
  } else if (!checkOnly) {
    speak(`Cycle ${sequence}. Unplug the Pi now.`);
  }
  if (!checkOnly) {
    // Repeat the spoken prompt every minute until the board drops off the network.
    let nextReminder = Date.now() + 60000;
    const lost = await waitFor(
      () => {
        if (!pings() && !ssh('true', 8000).ok) return true;
        if (!plug && Date.now() > nextReminder) {
          speak('Still waiting. Unplug the Pi now.');
          nextReminder = Date.now() + 60000;
        }
        return false;
      },
      plug ? 60000 : 30 * 60 * 1000
    );
    if (!lost)
      throw new Error(`Cycle ${sequence}: the board still answers SSH; power was not cut.`);
  }
  const startedAt = new Date();
  if (!checkOnly && plug) {
    await new Promise((resolve) => setTimeout(resolve, offSeconds * 1000));
    plugLines.push(`${new Date().toISOString()} ${await setPlug(plug, true)}`);
  } else if (!checkOnly) {
    say(`Cycle ${sequence}: power loss detected; waiting ${offSeconds} s before asking for power.`);
    await sleep(offSeconds * 1000);
    speak('Plug the Pi back in now.');
  }
  const lines = [
    `cycle ${sequence}`,
    ...plugLines,
    `power loss observed ${startedAt.toISOString()}`,
  ];
  // A Pi 400 reaches SSH about a minute after power returns; remind once at 2 min.
  const remindAt = Date.now() + 120000;
  let reminded = checkOnly || Boolean(plug);
  const up = await waitFor(() => {
    if (ssh('true', 8000).ok) return true;
    if (!reminded && Date.now() > remindAt && !pings()) {
      speak('Still waiting for the Pi to start. Check that it is plugged in.');
      reminded = true;
    }
    return false;
  }, bootTimeout);
  const sshUpAt = new Date();
  lines.push(`ssh reachable ${up ? sshUpAt.toISOString() : 'never'}`);
  let bootId = `unreachable-${sequence}-${startedAt.toISOString()}`;
  let graphicsReady = false;
  let appReady = false;
  let recoveryAvailable = false;
  if (!up) problems.push(`no SSH within ${values['boot-timeout']} s after power loss`);
  else {
    // Let the desktop finish starting: the launcher is the last stock piece.
    await waitFor(() => /demolauncher/.test(ssh('sudo -n pidin -F "%a %N"').out), 90000);
    const identity = bootIdentity();
    if (!identity || (!checkOnly && identity.bootTime === previous?.bootTime))
      problems.push(`BootTime did not change (${identity?.bootTime ?? 'unread'}): not a new boot`);
    if (identity) bootId = `pi400 BootTime ${identity.bootTime}`;
    lines.push('--- pidin info', identity?.raw ?? '(unread)');
    const clock = ssh('date -u; sudo -n pidin -p 1 -F "%a %N %J" 2>&1 | head -3');
    lines.push('--- board clock and procnto', clock.out);
    const before = ssh('sudo -n pidin -F "%a %N %A"');
    lines.push('--- processes before the by-hand launch', before.out);
    const state = desktopState(parseProcesses(before.out), appPrefix);
    lines.push('--- desktop state', JSON.stringify(state));
    if (!state.stockDesktop)
      problems.push(`not the stock desktop at boot: ${JSON.stringify(state)}`);
    const hid = ssh('ls -l /dev/io-hid/io-hid /dev/screen 2>&1');
    lines.push('--- input and display nodes', hid.out);
    if (!/io-hid/.test(hid.out) || /No such file/.test(hid.out))
      problems.push('io-hid or Screen node missing');
    const files = ssh(`sha256sum ${BOOT_FILES.join(' ')} 2>&1`);
    lines.push('--- boot files', files.out);
    if (bootFileLines(files.out) !== baselineBootFiles)
      problems.push('a boot file changed since the baseline');
    const slog = ssh('sudo -n slog2info 2>/dev/null', 120000);
    record(`${dir}/slog2info.txt`, slog.out || '(empty)\n');
    // Desktop frame from Screen.
    ssh(
      'sudo -n screenshot -file=/tmp/coldboot-desktop.bmp && sudo -n chmod 644 /tmp/coldboot-desktop.bmp'
    );
    const desktopBmp = path.join(out, dir, 'desktop.bmp');
    if (scp('/tmp/coldboot-desktop.bmp', desktopBmp)) {
      const data = readFileSync(desktopBmp);
      artifacts.push({ path: `${dir}/desktop.bmp`, sha256: sha256(data) });
      const drawn = bmpLooksDrawn(data);
      lines.push('--- desktop capture', JSON.stringify(drawn));
      graphicsReady = drawn.drawn && state.display.length === 2;
      if (!drawn.drawn) problems.push(`desktop capture is not a drawn frame: ${drawn.reason}`);
    } else problems.push('desktop capture could not be copied');
    // Recovery: SSH answers, the desktop watcher that falls back to the stock
    // window manager runs, and the stock launcher is present.
    recoveryAvailable =
      /rnqnx-wm-watcher|fullscreen-winmgr/.test(before.out) && state.launcher.length > 0;
    if (!recoveryAvailable) problems.push('no desktop fallback watcher or stock window manager');
    // By-hand launch over SSH, after the boot finished.
    const launchedAt = new Date();
    ssh(`nohup sh ${values.launcher} > /dev/null 2>&1 < /dev/null &`, 20000);
    const running = await waitFor(
      () => new RegExp(appId.replace(/\./g, '\\.')).test(ssh('sudo -n pidin -F "%a %N"').out),
      60000
    );
    await sleep(8000);
    lines.push(
      `--- by-hand launch ${launchedAt.toISOString()} via ${values.launcher}: ${running ? 'running' : 'not running'}`
    );
    const after = ssh('sudo -n pidin -F "%a %N %A"');
    lines.push(after.out);
    ssh(
      'sudo -n screenshot -file=/tmp/coldboot-app.bmp && sudo -n chmod 644 /tmp/coldboot-app.bmp'
    );
    const appBmp = path.join(out, dir, 'app.bmp');
    if (scp('/tmp/coldboot-app.bmp', appBmp)) {
      const data = readFileSync(appBmp);
      artifacts.push({ path: `${dir}/app.bmp`, sha256: sha256(data) });
      const drawn = bmpLooksDrawn(data);
      lines.push('--- app capture', JSON.stringify(drawn));
      appReady = running && drawn.drawn;
    }
    if (!appReady) problems.push('the app did not start and draw after the by-hand launch');
    // Stop the app the way the launcher does (SIGTERM by pid).
    const pids = parseProcesses(after.out)
      .filter((process) => process.name === appId)
      .map((process) => process.pid);
    if (pids.length) ssh(`kill ${pids.join(' ')}`);
    if (pids.length > 1) problems.push(`more than one ${appId} process: ${pids.join(' ')}`);
    previous = identity ?? previous;
  }
  const completedAt = new Date();
  lines.push(`--- problems`, problems.length ? problems.join('\n') : 'none');
  record(`${dir}/boot.log`, lines.join('\n') + '\n');
  const attempt = attemptRecord({
    sequence,
    bootId,
    startedAt,
    completedAt,
    graphicsReady,
    appReady,
    recoveryAvailable,
    log: `${dir}/boot.log`,
    problems,
  });
  attempts.push(attempt);
  say(`Cycle ${sequence}: ${attempt.status}${problems.length ? ` (${problems.join('; ')})` : ''}`);
  if (!checkOnly)
    speak(
      attempt.status === 'passed'
        ? `Cycle ${sequence} passed, ${trailingPasses(attempts)} of ${wanted} in a row.`
        : `Cycle ${sequence} failed. The count starts again.`
    );
}

/** @param {string} suffix */
const hashOf = (suffix) =>
  /^([0-9a-f]{64})\s/.exec(
    baseline.out.split('\n').find((line) => line.trim().endsWith(suffix)) ?? ''
  )?.[1];
const document = captureDocument({
  provenance: {
    sourceCommit: git(['rev-parse', 'HEAD']),
    lockfileSha256: sha256(readFileSync(path.join(root, 'pnpm-lock.yaml'))),
    binarySha256: hashOf(`/${appId}`) ?? '0'.repeat(64),
    bundleSha256: hashOf('/app.bundle.js') ?? '0'.repeat(64),
    board: 'Raspberry Pi 400, custom BCM2711 QNX 8.0.0 image (ADR-0023); not a stock Pi 4 QSTI',
    image: baseline.out.split('\n')[0] || 'uname unread',
    runtime: `${appId} from ${values['app-dir']}, launched by hand with ${values.launcher}`,
    captureMethod:
      (plug
        ? `The smart plug ${values.plug} was switched off for ${offSeconds} s and on again for each cycle while`
        : 'A person pulled and restored the Pi 400 power for each cycle while') +
      ' scripts/pi400-cold-boot-capture.mjs watched SSH; BootTime from pidin info, slog2info, pidin process lists, boot-file hashes and Screen captures per cycle.',
    limitations:
      'The power cut is observed as SSH loss and a new BootTime; the script cannot see the cable. Screen captures are composited frames read through Screen, not HDMI output.',
  },
  recoveryProcedure:
    'If the desktop does not come up, the boot keeps SSH and the rnqnx-wm-watcher fallback to the stock fullscreen-winmgr; restart the window manager and demolauncher as in docs/handoff/HANDOFF_2026-11-13.md, Desktop recovery. A board that does not answer SSH is power-cycled again with the plug or by hand.',
  attempts,
  artifacts,
});
const capturePath = path.join(out, checkOnly ? 'check-only.json' : 'capture.json');
writeFileSync(capturePath, JSON.stringify(document, null, 2) + '\n');
say(
  `Wrote ${capturePath}: ${trailingPasses(attempts)} consecutive passing power cycles of ${attempts.length}.`
);
if (checkOnly) {
  say(
    `Check-only cycle ${attempts[0].status}. Nothing here counts toward the gate; start without --check-only to capture.`
  );
  process.exit(attempts[0].status === 'passed' ? 0 : 1);
}
const check = spawnSync(
  process.execPath,
  ['scripts/qualify-qnx-evidence.mjs', capturePath, '--match-checkout', '--require-complete'],
  { cwd: root, encoding: 'utf8' }
);
writeFileSync(
  path.join(out, 'qualify.txt'),
  `${check.stdout}${check.stderr}exit=${check.status}\n`
);
process.stdout.write(check.stdout + check.stderr);
say(`qualify-qnx-evidence exit ${check.status}. Results in ${out}.`);
speak(
  check.status === 0
    ? 'Cold boot capture finished and qualified. You can leave the Pi running.'
    : 'Cold boot capture finished but did not qualify. See the terminal.'
);
process.exitCode = check.status ?? 1;
