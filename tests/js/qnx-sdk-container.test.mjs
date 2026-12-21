import assert from 'node:assert/strict';
import { spawnSync } from 'node:child_process';
import { chmod, mkdir, mkdtemp, readFile, rm, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';

// Run the real Bash entry point. These inert CLIs model Docker's documented
// DOCKER_CONTEXT precedence and record every requested host/container operation.
// No Docker daemon, Colima VM, licensed SDK or QNX target is contacted.
const directory = await mkdtemp(path.join(os.tmpdir(), 'rnqnx-sdk-container-'));
const stateFile = path.join(directory, 'state.json');
const callsFile = path.join(directory, 'calls.json');
const script = path.resolve('scripts/qnx-sdk-container.sh');
const fixture = `#!/usr/bin/env node
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const stateFile = process.env.RNQNX_SDK_TEST_STATE;
const callsFile = process.env.RNQNX_SDK_TEST_CALLS;
const state = JSON.parse(fs.readFileSync(stateFile, 'utf8'));
const calls = JSON.parse(fs.readFileSync(callsFile, 'utf8'));
const command = path.basename(process.argv[1]);
const args = process.argv.slice(2);
calls.push({ command, args, context: process.env.DOCKER_CONTEXT ?? null,
  host: process.env.DOCKER_HOST ?? null });
fs.writeFileSync(callsFile, JSON.stringify(calls));
if (command === 'colima') {
  if (args[0] === 'list') {
    assert.deepEqual(args, ['list']);
    console.log('PROFILE STATUS ARCH CPUS MEMORY DISK RUNTIME');
    if (state.profileState !== null) console.log(state.profile + ' ' + state.profileState + ' aarch64 2 4GiB 100GiB docker');
  } else {
    assert.deepEqual(args, ['start', '--profile', state.profile]);
    assert.equal(state.profileState, 'Stopped', 'must not create or reconfigure a profile');
    if (state.failColimaStart) process.exit(71);
    state.profileState = 'Running';
    fs.writeFileSync(stateFile, JSON.stringify(state));
  }
} else {
  assert.equal(command, 'docker');
  // A nonempty DOCKER_CONTEXT takes precedence over DOCKER_HOST in Docker.
  if (process.env.DOCKER_CONTEXT) process.exit(73);
  assert.equal(process.env.DOCKER_HOST, 'unix://' + process.env.HOME + '/.colima/' + state.profile + '/docker.sock');
  if (args[0] === 'inspect') {
    assert.deepEqual(args, ['inspect', '--format', '{{.State.Status}}', state.container]);
    if (state.containerState === null) process.exit(1);
    console.log(state.containerState);
  } else if (args[0] === 'image') {
    assert.deepEqual(args, ['image', 'inspect', state.image]);
    process.exit(state.imageExists ? 0 : 1);
  } else if (args[0] === 'build') {
    assert.deepEqual(args, ['build', '--platform', 'linux/amd64', '--tag', state.image,
      '--file', state.dockerfile, path.dirname(state.dockerfile)]);
    if (state.failBuild) process.exit(74);
    state.imageExists = true;
    fs.writeFileSync(stateFile, JSON.stringify(state));
  } else if (args[0] === 'run') {
    assert.equal(state.containerState, null, 'must not recreate an existing container');
    assert.equal(state.imageExists, true, 'image must exist before the container');
    const mounts = [];
    for (let i = 0; i < args.length; i += 1) if (args[i] === '--mount') mounts.push(args[i + 1]);
    assert.deepEqual(args.filter((a, i) => a !== '--mount' && args[i - 1] !== '--mount'),
      ['run', '--detach', '--name', state.container, '--platform', 'linux/amd64',
        '--restart', 'no', '--workdir', '/work', state.image]);
    state.mounts = mounts;
    state.containerState = 'running';
    state.sdpPaths = ['/opt/qnx800/qnxsdp-env.sh'];
    fs.writeFileSync(stateFile, JSON.stringify(state));
  } else if (args[0] === 'start') {
    assert.deepEqual(args, ['start', state.container]);
    assert.ok(['created', 'exited'].includes(state.containerState));
    if (state.failDockerStart) process.exit(72);
    state.containerState = 'running';
    fs.writeFileSync(stateFile, JSON.stringify(state));
  } else {
    assert.deepEqual(args.slice(0, 4), ['exec', state.container, 'test', '-f']);
    assert.equal(args.length, 5);
    if (state.sdp !== null) assert.equal(args[4], state.sdp);
    process.exit(state.sdkExists && (state.sdp !== null || state.sdpPaths.includes(args[4])) ? 0 : 1);
  }
}
`;

/**
 * @param {Record<string, unknown>} changes
 * @param {string} command
 * @param {string[]} [extra] arguments after the subcommand
 */
async function runCase(changes, command = 'status', extra = []) {
  const state = {
    profile: 'default',
    profileState: 'Running',
    container: 'qnx805-build',
    containerState: 'running',
    sdp: '/work/qnx800/qnxsdp-env.sh',
    sdpPaths: ['/work/qnx800/qnxsdp-env.sh'],
    sdkExists: true,
    image: 'rnqnx-qnx-sdk-build:test',
    imageExists: false,
    dockerfile: path.resolve('tools/qnx-sdk-container/Dockerfile'),
    ...changes,
  };
  await writeFile(stateFile, JSON.stringify(state));
  await writeFile(callsFile, '[]');
  /** @type {NodeJS.ProcessEnv} */
  const env = {
    ...process.env,
    PATH: `${directory}${path.delimiter}${process.env.PATH ?? ''}`,
    DOCKER_CONTEXT: 'unrelated-daemon',
    DOCKER_HOST: 'tcp://unrelated.invalid:2375',
    COLIMA_PROFILE: state.profile,
    QNX_SDK_CONTAINER: state.container,
    QNX_SDK_IMAGE: state.image,
    RNQNX_SDK_TEST_STATE: stateFile,
    RNQNX_SDK_TEST_CALLS: callsFile,
  };
  if (state.sdp === null) delete env.QNX_SDK_ENV_FILE;
  else env.QNX_SDK_ENV_FILE = state.sdp;
  const result = spawnSync('bash', [script, command, ...extra], {
    env,
    encoding: 'utf8',
    timeout: 10000,
  });
  assert.ifError(result.error);
  const calls = JSON.parse(await readFile(callsFile, 'utf8'));
  const starts = calls.filter((/** @type {{args: string[]}} */ call) => call.args[0] === 'start');
  const state2 = JSON.parse(await readFile(stateFile, 'utf8'));
  return { ...result, calls, starts, state: state2 };
}

try {
  for (const command of ['colima', 'docker']) {
    const file = path.join(directory, command);
    await writeFile(file, fixture);
    await chmod(file, 0o755);
  }
  const originalContext = process.env.DOCKER_CONTEXT;
  const running = await runCase({});
  assert.equal(running.status, 0, running.stdout + running.stderr);
  assert.match(running.stdout, /All checks passed/);
  assert.equal(running.starts.length, 0, 'status must not start anything');
  assert.ok(
    running.calls
      .filter((/** @type {{command: string}} */ c) => c.command === 'docker')
      .every((/** @type {{context: string | null}} */ c) => c.context === null)
  );
  assert.equal(process.env.DOCKER_CONTEXT, originalContext, 'parent context must be unchanged');

  const stoppedStatus = await runCase({ profileState: 'Stopped' });
  assert.equal(stoppedStatus.status, 1);
  assert.equal(stoppedStatus.starts.length, 0);
  for (const changes of [
    { profileState: null },
    { containerState: null },
    { containerState: 'paused' },
  ]) {
    const missing = await runCase(changes, 'start');
    assert.equal(missing.status, 1);
    assert.equal(
      missing.starts.length,
      0,
      'missing/paused resources must not be created or started'
    );
  }

  const resumed = await runCase({ profileState: 'Stopped', containerState: 'exited' }, 'start');
  assert.equal(resumed.status, 0, resumed.stdout + resumed.stderr);
  assert.deepEqual(
    resumed.starts.map((/** @type {{command: string}} */ c) => c.command),
    ['colima', 'docker']
  );
  const created = await runCase({ containerState: 'created' }, 'start');
  assert.equal(created.status, 0);
  assert.equal(created.starts.length, 1);

  assert.equal((await runCase({ sdkExists: false })).status, 1);
  const failedVm = await runCase({ profileState: 'Stopped', failColimaStart: true }, 'start');
  assert.equal(failedVm.status, 71);
  assert.ok(failedVm.calls.every((/** @type {{command: string}} */ c) => c.command !== 'docker'));
  const failedContainer = await runCase(
    { containerState: 'exited', failDockerStart: true },
    'start'
  );
  assert.equal(failedContainer.status, 72);
  assert.ok(
    failedContainer.calls.every((/** @type {{args: string[]}} */ c) => c.args[0] !== 'exec')
  );

  assert.equal(
    (await runCase({ profile: 'qnx-dev', container: 'sdk-dev', sdp: '/sdk path/env.sh' })).status,
    0
  );
  const invalid = await runCase({}, 'remove');
  assert.equal(invalid.status, 2);
  assert.equal(invalid.calls.length, 0);
  assert.equal((await runCase({}, 'status', ['--sdp', '/x'])).status, 2);

  // Without QNX_SDK_ENV_FILE, status also accepts a created container's
  // /opt/qnx800 mount, after the original /work/qnx800 path.
  const optSdp = await runCase({ sdp: null, sdpPaths: ['/opt/qnx800/qnxsdp-env.sh'] });
  assert.equal(optSdp.status, 0, optSdp.stdout + optSdp.stderr);
  assert.match(optSdp.stdout, /PASS {2}\/opt\/qnx800\/qnxsdp-env\.sh exists/);
  const noSdp = await runCase({ sdp: null, sdpPaths: [] });
  assert.equal(noSdp.status, 1);
  assert.match(noSdp.stdout, /no qnxsdp-env\.sh at \/work\/qnx800\/qnxsdp-env\.sh \/opt\/qnx800/);

  // build-image: opt-in, builds only, and checks nothing that needs a container.
  const built = await runCase({ containerState: null }, 'build-image');
  assert.equal(built.status, 0, built.stdout + built.stderr);
  assert.equal(built.state.imageExists, true);
  assert.ok(built.calls.every((/** @type {{args: string[]}} */ c) => c.args[0] !== 'run'));
  assert.equal((await runCase({ failBuild: true }, 'build-image')).status, 74);

  // create: host-side validation happens before any VM or daemon call.
  const sdpRoot = path.join(directory, 'sdp root');
  const work = path.join(directory, 'work');
  const licence = path.join(directory, 'licence-home');
  await mkdir(sdpRoot, { recursive: true });
  await mkdir(work, { recursive: true });
  await mkdir(path.join(licence, '.qnx'), { recursive: true });
  for (const extra of [
    ['--sdp', sdpRoot],
    ['--work', work],
    ['--sdp', 'relative', '--work', work],
    ['--sdp', sdpRoot, '--work', work, '--other'],
  ]) {
    const bad = await runCase({ containerState: null }, 'create', extra);
    assert.ok([1, 2].includes(/** @type {number} */ (bad.status)), bad.stdout + bad.stderr);
    assert.equal(bad.calls.length, 0);
  }
  const noEnv = await runCase({ containerState: null }, 'create', [
    '--sdp',
    sdpRoot,
    '--work',
    work,
  ]);
  assert.equal(noEnv.status, 1);
  assert.match(noEnv.stdout, /has no qnxsdp-env\.sh/);
  assert.equal(noEnv.calls.length, 0);
  await writeFile(path.join(sdpRoot, 'qnxsdp-env.sh'), '');
  const noLicence = await runCase({ containerState: null }, 'create', [
    '--sdp',
    sdpRoot,
    '--work',
    work,
    '--qnx-home',
    work,
  ]);
  assert.equal(noLicence.status, 1);
  assert.match(noLicence.stdout, /has no \.qnx directory/);

  const created2 = await runCase(
    { containerState: null, profileState: 'Stopped', sdp: null, sdpPaths: [] },
    'create',
    ['--sdp', sdpRoot, '--work', work, '--qnx-home', licence]
  );
  assert.equal(created2.status, 0, created2.stdout + created2.stderr);
  assert.deepEqual(
    created2.calls
      .map((/** @type {{command: string, args: string[]}} */ c) => `${c.command} ${c.args[0]}`)
      .filter((/** @type {string} */ c) => !/ (list|inspect|exec)$/.test(c)),
    ['colima start', 'docker image', 'docker build', 'docker run']
  );
  assert.deepEqual(created2.state.mounts, [
    `type=bind,source=${sdpRoot},target=/opt/qnx800,readonly`,
    `type=bind,source=${work},target=/work`,
    `type=bind,source=${licence}/.qnx,target=/home/qnxbuild/.qnx`,
  ]);
  assert.match(created2.stdout, /PASS {2}\/opt\/qnx800\/qnxsdp-env\.sh exists in the container/);
  // An existing image is reused, and an existing container is never replaced.
  const reused = await runCase({ containerState: null, imageExists: true, sdp: null }, 'create', [
    '--sdp',
    sdpRoot,
    '--work',
    work,
  ]);
  assert.equal(reused.status, 0, reused.stdout + reused.stderr);
  assert.ok(reused.calls.every((/** @type {{args: string[]}} */ c) => c.args[0] !== 'build'));
  assert.equal(reused.state.mounts.length, 2);
  for (const containerState of ['running', 'exited']) {
    const exists = await runCase({ containerState }, 'create', ['--sdp', sdpRoot, '--work', work]);
    assert.equal(exists.status, 1);
    assert.match(exists.stdout, /already exists/);
    assert.ok(
      exists.calls.every(
        (/** @type {{args: string[]}} */ c) => !['run', 'build', 'start'].includes(c.args[0])
      )
    );
  }
  const noProfile = await runCase({ profileState: null, containerState: null }, 'create', [
    '--sdp',
    sdpRoot,
    '--work',
    work,
  ]);
  assert.equal(noProfile.status, 1);
  assert.ok(noProfile.calls.every((/** @type {{command: string}} */ c) => c.command !== 'docker'));
  console.log('qnx-sdk-container.test.mjs passed (28 inert host-command scenarios; no device run)');
} finally {
  await rm(directory, { recursive: true, force: true });
}
