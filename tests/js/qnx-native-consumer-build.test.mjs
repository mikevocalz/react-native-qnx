import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import {
  copyFile,
  lstat,
  mkdir,
  mkdtemp,
  readFile,
  realpath,
  rm,
  writeFile,
} from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import {
  buildJobs,
  planNativeBuild,
  buildNativeMain,
} from '../../packages/react-native-qnx-cli/src/build-native.mjs';
import { generateIconSet } from '../../packages/react-native-qnx-cli/src/app-identity.mjs';
import { identityToolForTests } from './helpers/identity-tool.mjs';

const root = await realpath(await mkdtemp(path.join(tmpdir(), 'rnqnx-native-build-')));
const project = path.join(root, 'my app');
await mkdir(path.join(project, 'assets'), { recursive: true });
const iconSource = path.join(project, 'assets', 'icon.png');
await copyFile(path.join(process.cwd(), 'template/qnx/assets/icon.png'), iconSource);
const identityTool = await identityToolForTests();
await writeFile(
  path.join(project, 'app.json'),
  JSON.stringify({
    expo: {
      name: 'My App',
      icon: './assets/icon.png',
      extra: { rnqnx: { appId: 'org.example.myapp', componentName: 'main' } },
    },
  })
);
let count = 0;
const linuxHost = process.platform === 'linux';
/** @type {string[]} */
const skipped = [];
/** @param {() => Promise<void>} fn @param {string} label */
async function caseNamed(fn, label) {
  try {
    await fn();
  } catch (error) {
    throw new Error(`${label} failed`, { cause: error });
  }
  count++;
}
/**
 * Cases that plan the Linux host preview or the Marathon Linux client. On a
 * non-Linux host the same call must be refused with the host error, which is
 * the behavior those hosts get; the Linux-only assertions are reported as not
 * run instead of passing silently.
 * @param {() => Promise<void>} fn
 * @param {string} label
 * @param {() => Promise<unknown>} refused
 * @param {RegExp} hostError
 */
async function linuxCase(fn, label, refused, hostError) {
  if (linuxHost) return caseNamed(fn, label);
  await caseNamed(() => assert.rejects(refused(), hostError), `${label} (host refusal)`);
  skipped.push(label);
}
/** @param {'qnx'|'marathon'} platform @param {string} [filename] */
async function createDescriptor(platform, filename = 'app.bundle.js') {
  const dir = path.join(project, 'build', platform);
  await mkdir(dir, { recursive: true });
  const bundle = path.join(dir, filename);
  const bytes = Buffer.from('real local JS fixture');
  await writeFile(bundle, bytes);
  const icons = path.join(dir, 'icons');
  const icon = await generateIconSet(identityTool.tool, iconSource, icons, (size) =>
    path.join(icons, `icon-${size}.png`)
  );
  await writeFile(
    path.join(dir, 'native-app.json'),
    JSON.stringify(
      {
        schemaVersion: 1,
        generatedBy: 'react-native-qnx/prepare-native-v1',
        appId: 'org.example.myapp',
        displayName: 'My App',
        componentName: 'main',
        platform,
        bundle,
        bundleSha256: createHash('sha256').update(bytes).digest('hex'),
        window: { controls: 'macos', titleBarStyle: 'default' },
        shortName: 'My App',
        icon,
        labelFit: {
          target: platform,
          status: 'not-measured',
          reason: 'fixture',
          deviceMeasured: false,
        },
      },
      null,
      2
    ) + '\n'
  );
  return { dir, bundle };
}
try {
  await createDescriptor('qnx');
  await createDescriptor('marathon');
  await caseNamed(async () => {
    // @expo/config resolves the app config relative to package.json, as Expo CLI does.
    await assert.rejects(planNativeBuild(project, 'qnx'), /needs a package\.json/);
    await writeFile(
      path.join(project, 'package.json'),
      JSON.stringify({ name: 'my-app', version: '1.0.0', private: true })
    );
  }, 'Expo project without package.json rejects');
  await linuxCase(
    async () => {
      const plan = await planNativeBuild(project, 'qnx', true);
      assert.equal(plan.platform, 'qnx');
      assert.equal(plan.preview, true);
      assert.equal(plan.nativeBuildVerified, false);
      assert.ok(plan.configure.includes('-DRNQNX_CONSUMER_HOST_PREVIEW=ON'));
      assert.equal(plan.build[0], 'cmake');
      assert.equal(plan.build[1], '--build');
      assert.match(plan.output, /org\.example\.myapp/);
    },
    'explicit Linux preview',
    () => planNativeBuild(project, 'qnx', true),
    /requires a Linux development host/
  );
  await linuxCase(
    async () => {
      const plan = await planNativeBuild(project, 'marathon');
      assert.equal(plan.platform, 'marathon');
      assert.equal(plan.configure[2], 'linux-host-renderer');
      assert.ok(plan.configure.includes('-DRNQNX_BUILD_MARATHON_HOST=ON'));
      assert.ok(plan.configure.includes('-DRNQNX_ENABLE_WINDOW_CHROME=OFF'));
      assert.ok(plan.configure.includes('-DRNQNX_ENABLE_INPUT_LIFECYCLE=ON'));
      assert.ok(!plan.configure.includes('-DRNQNX_CONSUMER_HOST_PREVIEW=ON'));
      assert.ok(plan.output.includes('/marathon/'));
    },
    'Marathon Linux target',
    () => planNativeBuild(project, 'marathon'),
    /requires Linux/
  );
  await caseNamed(async () => {
    await assert.rejects(planNativeBuild(project, 'marathon', true), /host-preview/);
    await assert.rejects(planNativeBuild(project, 'bogus'), /qnx or marathon/);
    await assert.rejects(planNativeBuild(project, 'qnx'), /matching Hermes.*hbc/);
  }, 'target rejection');
  await caseNamed(async () => {
    await createDescriptor('qnx', 'app.hbc');
    const previousHost = process.env.QNX_HOST;
    const previousTarget = process.env.QNX_TARGET;
    try {
      delete process.env.QNX_HOST;
      delete process.env.QNX_TARGET;
      await assert.rejects(planNativeBuild(project, 'qnx'), /QNX_HOST and QNX_TARGET/);
      process.env.QNX_HOST = '/placeholder/qnx-host';
      process.env.QNX_TARGET = '/placeholder/qnx-target';
      // Qt for QNX, host Qt and the QNX Hermes tree must be named and exist.
      const inputs = path.join(root, 'native-inputs');
      const qt = path.join(inputs, 'qt-qnx');
      const qtHost = path.join(inputs, 'qt-host');
      const hermes = path.join(inputs, 'hermes-qnx');
      await assert.rejects(planNativeBuild(project, 'qnx'), /--qt or RNQNX_QT_QNX/);
      await assert.rejects(
        planNativeBuild(project, 'qnx', false, false, { qt, qtHost, hermes }),
        /lib\/cmake\/Qt6\/Qt6Config\.cmake/
      );
      for (const prefix of [qt, qtHost]) {
        await mkdir(path.join(prefix, 'lib/cmake/Qt6'), { recursive: true });
        await writeFile(path.join(prefix, 'lib/cmake/Qt6/Qt6Config.cmake'), '');
      }
      await assert.rejects(
        planNativeBuild(project, 'qnx', false, false, { qt, qtHost, hermes }),
        /hermes:qnx:prepare/
      );
      await mkdir(path.join(hermes, 'lib'), { recursive: true });
      await writeFile(path.join(hermes, 'lib/libhermesvmlean.so'), '');
      const plan = await planNativeBuild(project, 'qnx', false, false, { qt, qtHost, hermes });
      assert.ok(plan.configure.includes('-DRNQNX_QT_QNX_PREFIX=' + qt));
      assert.ok(plan.configure.includes('-DQt6_DIR=' + path.join(qt, 'lib/cmake/Qt6')));
      assert.ok(plan.configure.includes('-DQT_HOST_PATH=' + qtHost));
      assert.ok(plan.configure.includes('-DRNQNX_HERMES_QNX_DIR=' + hermes));
      assert.equal(plan.configure[2], 'qnx-aarch64-release');
      assert.deepEqual(plan.build.slice(-2), ['--parallel', buildJobs()]);
      assert.equal(buildJobs({}), '2');
      assert.equal(buildJobs({ CMAKE_BUILD_PARALLEL_LEVEL: '6' }), '6');
      assert.throws(() => buildJobs({ CMAKE_BUILD_PARALLEL_LEVEL: '0' }), /whole number/);
      assert.ok(plan.configure.includes('-DRNQNX_BUILD_REACT_QNX=ON'));
      assert.ok(plan.configure.includes('-DRNQNX_BUILD_HERMES_QNX=ON'));
      assert.ok(!plan.configure.includes('-DRNQNX_CONSUMER_HOST_PREVIEW=ON'));
    } finally {
      if (previousHost === undefined) delete process.env.QNX_HOST;
      else process.env.QNX_HOST = previousHost;
      if (previousTarget === undefined) delete process.env.QNX_TARGET;
      else process.env.QNX_TARGET = previousTarget;
      await createDescriptor('qnx');
    }
  }, 'QNX requires SDK and full native React/Hermes graph');
  await linuxCase(
    async () => {
      const file = path.join(project, 'build/qnx/app.bundle.js');
      await writeFile(file, 'changed');
      await assert.rejects(planNativeBuild(project, 'qnx', true), /stale/);
      await writeFile(file, 'real local JS fixture');
    },
    'stale bundle rejects',
    () => planNativeBuild(project, 'qnx', true),
    /requires a Linux development host/
  );
  await linuxCase(
    async () => {
      const file = path.join(project, 'build/marathon/native-app.json');
      const doc = JSON.parse(await readFile(file, 'utf8'));
      doc.appId = 'org.example.wrong';
      await writeFile(file, JSON.stringify(doc));
      await assert.rejects(planNativeBuild(project, 'marathon'), /stale/);
      doc.appId = 'org.example.myapp';
      await writeFile(file, JSON.stringify(doc));
    },
    'identity drift rejects',
    () => planNativeBuild(project, 'marathon'),
    /requires Linux/
  );
  await linuxCase(
    async () => {
      const file = path.join(project, 'build/marathon/icons/icon-16.png');
      const original = await readFile(file);
      await writeFile(file, 'tampered');
      await assert.rejects(planNativeBuild(project, 'marathon'), /stale/);
      await writeFile(file, original);
      const app = path.join(project, 'app.json');
      const config = JSON.parse(await readFile(app, 'utf8'));
      config.expo.extra.rnqnx.shortName = 'Mine';
      await writeFile(app, JSON.stringify(config));
      await assert.rejects(planNativeBuild(project, 'marathon'), /stale/);
      delete config.expo.extra.rnqnx.shortName;
      await writeFile(app, JSON.stringify(config));
    },
    'icon and tile label drift rejects',
    () => planNativeBuild(project, 'marathon'),
    /requires Linux/
  );
  await caseNamed(async () => {
    await assert.rejects(
      buildNativeMain([
        '--project',
        project,
        '--platform',
        'qnx',
        '--host-preview',
        '--host-preview',
      ]),
      /Duplicate/
    );
    await assert.rejects(
      buildNativeMain(['--project', project, '--platform', 'bogus']),
      /qnx or marathon/
    );
  }, 'duplicate/invalid CLI');
  await linuxCase(
    async () => {
      const plan = await planNativeBuild(project, 'qnx', true);
      await assert.rejects(lstat(plan.buildDir), { code: 'ENOENT' });
      const rc = await buildNativeMain(['--project', project, '--host-preview', '--dry-run']);
      assert.equal(rc, 0);
      await assert.rejects(lstat(plan.buildDir), { code: 'ENOENT' });
    },
    'dry run does not create build',
    () => buildNativeMain(['--project', project, '--host-preview', '--dry-run']),
    /requires a Linux development host/
  );
  console.log(
    'Native consumer build planning: ' +
      count +
      ' checks passed (no native build or device claim).' +
      (skipped.length
        ? ` Linux-only assertions not run on ${process.platform} (host refusal asserted instead): ${skipped.join('; ')}.`
        : '')
  );
} finally {
  await rm(root, { recursive: true, force: true });
  if (!identityTool.real)
    await rm(path.dirname(identityTool.tool), { recursive: true, force: true });
}
