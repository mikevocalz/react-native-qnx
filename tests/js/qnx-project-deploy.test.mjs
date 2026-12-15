import assert from 'node:assert/strict';
import { randomBytes } from 'node:crypto';
import { chmod, mkdir, mkdtemp, readFile, readdir, rm, symlink, writeFile } from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { setTimeout as delay } from 'node:timers/promises';
import {
  deployProjectPayload,
  launchDeployedProject,
  planProjectDeployment,
} from '../../packages/react-native-qnx-cli/src/run-deploy.mjs';
import { runMain, runProject } from '../../packages/react-native-qnx-cli/src/run.mjs';

const tmp = await mkdtemp(path.join(os.tmpdir(), 'rnqnx-project-deploy-test-'));
const originalEnv = { ...process.env };
const launcher = path.join(tmp, 'board', 'app', 'run-app.sh');
const remoteDir = path.dirname(launcher);
const root = path.join(tmp, 'local app');
const build = path.join(root, 'build', 'qnx');
const appId = 'org.example.deploy';
const consumer = path.join(build, 'native', 'consumer', 'qnx', appId);
const requirementsFile = path.join(build, 'rnqnx-app.json');
const bundle = path.join(build, 'app.bundle.hbc');
const descriptorPath = path.join(build, 'native-app.json');
const options = { device: 'qnxuser@qnx.test', launcher };
const app = { root, platform: 'qnx', appId, bundle, descriptorPath };
const marker = path.join(tmp, 'launch.txt');
const sshLog = path.join(tmp, 'ssh.log');
try {
  const bin = path.join(tmp, 'bin');
  await mkdir(bin);
  // No network: a test-only SSH shim handles commands on a disposable local directory.
  await writeFile(
    path.join(bin, 'ssh'),
    `#!/bin/sh
printf '%s\n' ssh >> "$RNQNX_TEST_SSH_LOG"
[ "$RNQNX_TEST_SSH_FAIL" != 1 ] || exit 255
while [ "$1" != -- ]; do shift || exit 2; done
shift 2
if [ "$RNQNX_TEST_SSH_TRUNCATE" = 1 ]; then
  head -c 64 | sh -c "$1"
  exit "$?"
fi
exec sh -c "$1"
`,
    { mode: 0o755 }
  );
  process.env.PATH = `${bin}${path.delimiter}${originalEnv.PATH}`;
  process.env.RNQNX_TEST_SSH_LOG = sshLog;
  process.env.RNQNX_TEST_LAUNCH_LOG = marker;
  await mkdir(remoteDir, { recursive: true });
  await mkdir(path.join(consumer, 'icons'), { recursive: true });
  await mkdir(path.join(build, 'icons'));
  await writeFile(launcher, '#!/bin/sh\nprintf "%s\\n" "$@" > "$RNQNX_TEST_LAUNCH_LOG"\n', {
    mode: 0o755,
  });
  const largeBundle = randomBytes(1024 * 1024);
  await writeFile(bundle, largeBundle);
  await writeFile(descriptorPath, '{}\n');
  await writeFile(requirementsFile, '{"modules":[]}\n');
  await writeFile(path.join(build, 'icons', 'icon-32.png'), 'runner icon');
  await writeFile(path.join(consumer, 'app.bundle.js'), 'native bytecode fixture');
  await writeFile(path.join(consumer, 'icons', 'icon-32.png'), 'native icon');
  await writeFile(path.join(consumer, appId), 'consumer executable', { mode: 0o755 });
  await writeFile(path.join(consumer, 'libhermesvmlean.so'), 'lean Hermes');
  await writeFile(path.join(consumer, 'ApplicationIdentity.generated.h'), 'build-only');

  for (const malformed of [
    `${remoteDir}/non'portable.sh`,
    '/run-app.sh',
    '/app/../run-app.sh',
    `${launcher}\n`,
  ]) {
    assert.throws(() => planProjectDeployment({ ...options, launcher: malformed }), /--launcher/);
    await assert.rejects(
      runProject({ ...options, project: root, launcher: malformed }),
      /--launcher/
    );
    await assert.rejects(
      runMain(['--dry-run', '--device', options.device, '--launcher', malformed]),
      /--launcher/
    );
  }
  await assert.rejects(readFile(sshLog), { code: 'ENOENT' });

  const plan = planProjectDeployment(options);
  assert.equal(plan.remoteDir, remoteDir);
  await deployProjectPayload(plan, { ...app, requirementsFile });
  assert.deepEqual(await readFile(path.join(remoteDir, 'app.bundle.js')), largeBundle);
  assert.equal(await readFile(path.join(remoteDir, 'rnqnx-app.json'), 'utf8'), '{"modules":[]}\n');
  assert.equal(await readFile(path.join(remoteDir, 'native-app.json'), 'utf8'), '{}\n');
  assert.equal(await readFile(path.join(remoteDir, 'icons', 'icon-32.png'), 'utf8'), 'runner icon');
  await launchDeployedProject(plan);
  let launched = '';
  for (let i = 0; i < 40 && launched !== '--replace\n'; i++) {
    await delay(25);
    launched = await readFile(marker, 'utf8').catch(() => '');
  }
  assert.equal(launched, '--replace\n');

  await deployProjectPayload(plan, app);
  assert.equal(
    await readFile(path.join(remoteDir, 'app.bundle.js'), 'utf8'),
    'native bytecode fixture'
  );
  assert.equal(await readFile(path.join(remoteDir, 'libhermesvmlean.so'), 'utf8'), 'lean Hermes');
  assert.equal(await readFile(path.join(remoteDir, appId), 'utf8'), 'consumer executable');
  assert.equal(await readFile(path.join(remoteDir, 'icons', 'icon-32.png'), 'utf8'), 'native icon');
  await assert.rejects(readFile(path.join(remoteDir, 'ApplicationIdentity.generated.h')), {
    code: 'ENOENT',
  });

  // An immediate authentication/connection failure must return even for a large archive.
  process.env.RNQNX_TEST_SSH_FAIL = '1';
  const start = Date.now();
  await assert.rejects(
    deployProjectPayload(plan, { ...app, requirementsFile }),
    /Deploy .*exit 255/
  );
  assert.ok(Date.now() - start < 5000, 'an early SSH exit does not strand the archiver');
  await assert.rejects(launchDeployedProject(plan), /Launch .*exit 255/);
  delete process.env.RNQNX_TEST_SSH_FAIL;

  process.env.RNQNX_TEST_SSH_TRUNCATE = '1';
  await assert.rejects(deployProjectPayload(plan, { ...app, requirementsFile }), /Deploy .*exit/);
  delete process.env.RNQNX_TEST_SSH_TRUNCATE;
  assert.equal(
    await readFile(path.join(remoteDir, 'app.bundle.js'), 'utf8'),
    'native bytecode fixture'
  );
  assert.ok(!(await readdir(remoteDir)).some((name) => name.startsWith('.rnqnx-deploy-')));

  const mediaPlan = planProjectDeployment({ ...options, qtVideo: true });
  const media = path.join(root, 'assets/media');
  const remoteMedia = path.join(remoteDir, 'assets/assets/media');
  await mkdir(media, { recursive: true });
  await writeFile(
    path.join(root, 'App.js'),
    "require('./assets/media/clip.mp4');require('./assets/media/test tone.wav');"
  );
  await writeFile(path.join(media, 'test tone.wav'), 'tone');
  await writeFile(path.join(media, 'extra.wav'), 'unreferenced');
  await assert.rejects(deployProjectPayload(mediaPlan, app), /does not exist/);
  await symlink(bundle, path.join(media, 'clip.mp4'));
  await assert.rejects(deployProjectPayload(mediaPlan, app), /linked or non-regular/);
  await rm(path.join(media, 'clip.mp4'));
  await writeFile(path.join(media, 'clip.mp4'), 'video');
  process.env.RNQNX_MEDIA_ROOT = path.join(tmp, 'runtime');
  await mkdir(path.join(process.env.RNQNX_MEDIA_ROOT, 'lib'), { recursive: true });
  await writeFile(path.join(process.env.RNQNX_MEDIA_ROOT, 'lib/libQt6Multimedia.so.6'), 'qt');
  await assert.rejects(deployProjectPayload(mediaPlan, app), /Deploy .*exit 1/);
  await writeFile(launcher, '#!/bin/sh\necho "$RNQNX_MEDIA_ROOT $1" > "$RNQNX_TEST_LAUNCH_LOG"\n');
  await deployProjectPayload(mediaPlan, app);
  await launchDeployedProject(mediaPlan);
  const expected = process.env.RNQNX_MEDIA_ROOT + ' --replace\n';
  for (let i = 0; i < 40 && launched !== expected; i++) {
    await delay(25);
    launched = await readFile(marker, 'utf8').catch(() => '');
  }
  assert.equal(launched, expected);
  assert.deepEqual((await readdir(remoteMedia)).sort(), ['clip.mp4', 'test tone.wav']);
  assert.equal(await readFile(path.join(remoteMedia, 'clip.mp4'), 'utf8'), 'video');
  await rm(remoteMedia, { recursive: true });
  await symlink(media, remoteMedia);
  await assert.rejects(deployProjectPayload(mediaPlan, app), /Deploy .*exit 1/);

  await chmod(launcher, 0o644);
  await assert.rejects(deployProjectPayload(plan, { ...app, requirementsFile }), /Deploy .*exit 1/);
  await assert.rejects(launchDeployedProject(plan), /Launch .*exit 1/);
  assert.equal(
    await readFile(path.join(remoteDir, 'app.bundle.js'), 'utf8'),
    'native bytecode fixture'
  );
  await rm(path.join(consumer, 'libhermesvmlean.so'));
  await assert.rejects(deployProjectPayload(plan, app), /did not stage its Hermes VM/);
} finally {
  for (const key of [
    'PATH',
    'RNQNX_TEST_SSH_LOG',
    'RNQNX_TEST_LAUNCH_LOG',
    'RNQNX_TEST_SSH_FAIL',
    'RNQNX_MEDIA_ROOT',
  ]) {
    if (originalEnv[key] === undefined) delete process.env[key];
    else process.env[key] = originalEnv[key];
  }
  await rm(tmp, { recursive: true, force: true });
}
console.log(
  'QNX project deploy: host validation, runner and native payloads, replace and SSH errors passed'
);
