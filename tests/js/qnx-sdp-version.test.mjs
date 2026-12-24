// SPDX-License-Identifier: MIT
// QNX SDP version assertion (cmake/RnqnxQnxSdp.cmake) through both real QNX
// toolchain files. A fixture SDP supplies nto_version.h and a qcc that only
// prints a `qcc -V` target list in the format recorded in
// docs/evidence/s5-vm-lane-2026-11-21/cross-build-local/qcc-V.txt. The
// projects enable no language, so nothing is compiled and no licensed SDP,
// QNX target or device is used.
import test from 'node:test';
import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { chmodSync, mkdirSync, mkdtempSync, rmSync, writeFileSync } from 'node:fs';
import { tmpdir } from 'node:os';
import { join, resolve } from 'node:path';

const root = resolve(import.meta.dirname, '../..');
const toolchains = {
  aarch64: join(root, 'vnext/cmake/qnx-aarch64le.toolchain.cmake'),
  generic: join(root, 'cmake/toolchains/qnx-8.0.cmake'),
};
/** @param {string} command @param {string[]} args @param {NodeJS.ProcessEnv} [env] */
const run = (command, args, env = process.env) =>
  spawnSync(command, args, { encoding: 'utf8', timeout: 60_000, env });

const generator = (() => {
  if (run('cmake', ['--version']).status !== 0) return null;
  if (run('ninja', ['--version']).status === 0) return 'Ninja';
  if (run('make', ['--version']).status === 0) return 'Unix Makefiles';
  return null;
})();

const recorded = [
  'cc: targets available in /opt/qnx800/host/linux/x86_64/etc/qcc:',
  '\t12.2.0,gcc_ntox86_64\t(default)',
  '\t12.2.0,gcc_ntoaarch64le',
  '\t12.2.0,gcc_ntox86_64_cxx',
  '\t12.2.0,gcc_ntox86_64_gpp',
  '\t12.2.0,gcc_ntoaarch64le_cxx',
  '\t12.2.0,gcc_ntoaarch64le_gpp',
].join('\n');

/**
 * @param {import('node:test').TestContext} t
 * @param {{ nto?: string | null, qcc?: string, qccStatus?: number, toolchain?: string,
 *   env?: Record<string, string>, defines?: string[] }} [options]
 */
function configure(t, options = {}) {
  const dir = mkdtempSync(join(tmpdir(), 'rnqnx-sdp-version-'));
  t.after(() => rmSync(dir, { recursive: true, force: true }));
  const host = join(dir, 'sdp/host/linux/x86_64');
  const target = join(dir, 'sdp/target/qnx');
  mkdirSync(join(host, 'usr/bin'), { recursive: true });
  mkdirSync(join(target, 'usr/include/sys'), { recursive: true });
  const nto = options.nto === undefined ? '800' : options.nto;
  if (nto !== null)
    writeFileSync(
      join(target, 'usr/include/sys/nto_version.h'),
      `#ifndef _NTO_VERSION\n#define _NTO_VERSION ${nto}\n#endif\n`
    );
  const listing = (options.qcc ?? recorded).replaceAll("'", '');
  const tools = ['qcc', 'q++'];
  for (const prefix of ['aarch64-unknown-nto-qnx8.0.0', 'x86_64-pc-nto-qnx8.0.0'])
    tools.push(`${prefix}-ar`, `${prefix}-ranlib`);
  for (const tool of tools) {
    const file = join(host, 'usr/bin', tool);
    writeFileSync(file, `#!/bin/sh\nprintf '%s\\n' '${listing}'\nexit ${options.qccStatus ?? 0}\n`);
    chmodSync(file, 0o755);
  }
  const src = join(dir, 'src');
  mkdirSync(src);
  writeFileSync(
    join(src, 'CMakeLists.txt'),
    'cmake_minimum_required(VERSION 3.20)\nproject(sdp_check NONE)\n'
  );
  /** @type {NodeJS.ProcessEnv} */
  const env = { ...process.env, QNX_HOST: host, QNX_TARGET: target, ...options.env };
  if (!options.env || !('RNQNX_QNX_SDP_VERSION' in options.env)) delete env.RNQNX_QNX_SDP_VERSION;
  const result = run(
    'cmake',
    [
      '-G',
      /** @type {string} */ (generator),
      '-S',
      src,
      '-B',
      join(dir, 'build'),
      `-DCMAKE_TOOLCHAIN_FILE=${options.toolchain ?? toolchains.aarch64}`,
      ...(options.defines ?? []),
    ],
    env
  );
  return { status: result.status, out: `${result.stdout}${result.stderr}` };
}

/** @param {import('node:test').TestContext} t */
function needsCmake(t) {
  if (generator) return true;
  t.skip('CMake with Ninja or Make unavailable; the SDP check was not exercised');
  return false;
}

test('a declared SDP 8.0.5 with GCC 12.2.0 configures without warnings through both toolchains', (t) => {
  if (!needsCmake(t)) return;
  for (const toolchain of Object.values(toolchains)) {
    const r = configure(t, { toolchain, env: { RNQNX_QNX_SDP_VERSION: '8.0.5' } });
    assert.equal(r.status, 0, r.out);
    assert.match(
      r.out,
      /QNX SDP: 8\.0\.5 \(declared\), _NTO_VERSION 800, gcc_ntoaarch64le GCC 12\.2\.0/
    );
    assert.doesNotMatch(r.out, /CMake Warning|Unsupported QNX SDP/);
  }
});

test('the x86_64 generic toolchain checks the gcc_ntox86_64 target, not a _cxx variant', (t) => {
  if (!needsCmake(t)) return;
  const r = configure(t, {
    toolchain: toolchains.generic,
    defines: ['-DQNX_TARGET_ARCH=x86_64', '-DRNQNX_QNX_SDP_VERSION=8.0.6'],
  });
  assert.equal(r.status, 0, r.out);
  assert.match(
    r.out,
    /QNX SDP: 8\.0\.6 \(declared\), _NTO_VERSION 800, gcc_ntox86_64 GCC 12\.2\.0/
  );
});

test('an undeclared update level configures with a warning that says how to declare it', (t) => {
  if (!needsCmake(t)) return;
  const r = configure(t);
  assert.equal(r.status, 0, r.out);
  assert.match(r.out, /QNX SDP update level not declared/);
  assert.match(r.out, /qnxsoftwarecenter_clt -listInstalled/);
  assert.match(r.out, /QNX SDP: not declared, _NTO_VERSION 800/);
});

test('an SDP older than 8.0.5 stops configure unless RNQNX_ALLOW_UNSUPPORTED_SDP is ON', (t) => {
  if (!needsCmake(t)) return;
  let r = configure(t, { env: { RNQNX_QNX_SDP_VERSION: '8.0.2' } });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /declares QNX SDP 8\.0\.2, but this repository needs 8\.0\.5 or newer/);
  assert.match(r.out, /-DRNQNX_ALLOW_UNSUPPORTED_SDP=ON/);
  r = configure(t, {
    env: { RNQNX_QNX_SDP_VERSION: '8.0.2' },
    defines: ['-DRNQNX_ALLOW_UNSUPPORTED_SDP=ON'],
  });
  assert.equal(r.status, 0, r.out);
  assert.match(r.out, /Continuing because RNQNX_ALLOW_UNSUPPORTED_SDP is ON/);
  // -D wins over the environment.
  r = configure(t, {
    env: { RNQNX_QNX_SDP_VERSION: '8.0.2' },
    defines: ['-DRNQNX_QNX_SDP_VERSION=8.0.5'],
  });
  assert.equal(r.status, 0, r.out);
  r = configure(t, { env: { RNQNX_QNX_SDP_VERSION: '8.0' } });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /RNQNX_QNX_SDP_VERSION='8\.0' is not a version such as 8\.0\.5/);
});

test('a QNX 7.1 sysroot, a missing target and an unlicensed qcc each stop configure', (t) => {
  if (!needsCmake(t)) return;
  const env = { RNQNX_QNX_SDP_VERSION: '8.0.5' };
  let r = configure(t, {
    env,
    nto: '710',
    qcc: 'cc: targets\n\t8.3.0,gcc_ntoaarch64le\t(default)',
  });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /QNX 7\.1 sysroot \(_NTO_VERSION 710\)/);
  assert.match(r.out, /gcc_ntoaarch64le uses GCC 8\.3\.0, but QNX SDP 8\.0\.5 ships GCC 12\.2\.0/);
  r = configure(t, { env, nto: null });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /Could not read _NTO_VERSION/);
  r = configure(t, { env, qcc: 'cc: targets\n\t12.2.0,gcc_ntoaarch64le_cxx' });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /does not list the gcc_ntoaarch64le target/);
  r = configure(t, {
    env,
    qcc: "You don't have a valid license for this product",
    qccStatus: 1,
  });
  assert.notEqual(r.status, 0, r.out);
  assert.match(r.out, /-V failed \(1\): You dont have a valid license/);
  assert.match(r.out, /verify-qnx-license\.sh/);
});
