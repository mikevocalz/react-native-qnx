// SPDX-License-Identifier: MIT
import { execFile, spawn } from 'node:child_process';
import { randomBytes } from 'node:crypto';
import { lstat, mkdir, realpath, rename, rm } from 'node:fs/promises';
import net from 'node:net';
import path from 'node:path';
import { parseArgs, promisify } from 'node:util';
import {
  hasExpoCli,
  parsePort,
  startDevServer,
  startExpoCli,
  waitForPackager,
} from './dev-server.mjs';
import { loadExpoConfig } from './expo-config.mjs';
import { validateAppIdentity } from './prepare-native.mjs';
import { launchCheck } from './runner-tools.mjs';
import {
  DEFAULT_RUNNER_MANIFEST,
  checkoutRunnerVersions,
  fetchRunner,
  loadRunnerManifest,
  publishedVersion,
  selectRunner,
} from './runner.mjs';
import { bundleProfile, readRuntimeDescriptor } from './runtime-compat.mjs';

// `rnqnx run desktop`: the app in a window on this computer, on the same Fabric
// and Qt Quick renderer the QNX runner uses, with no QNX SDP and no board. It
// downloads the host runner published for the app's React Native version, the
// way Legend Spark downloads Spark Runner on first launch, and serves the qnx
// bundle with Fast Refresh. It previews JavaScript and layout; it says nothing
// about QNX Screen, the board's GPU or its libraries.

const execFileAsync = promisify(execFile);
const EXECUTABLE = 'rnqnx-host';

export const desktopHelp = `React Native QNX - preview an app on this computer
  rnqnx run desktop [--project .] [--port 8081] [--metro expo|rnqnx] [--reset-cache]
                    [--manifest <url>] [--runner <dir>] [--qt-dir <Qt prefix>]
                    [--screenshot <file.png>] [--dry-run]

No QNX SDP and no board. Downloads the prebuilt host runner for the app's
React Native version (macOS arm64, Linux x86_64), checks its size and SHA-256,
unpacks it once into the runner cache, starts Metro and opens the app with
Fast Refresh. Closing the window stops Metro.

--runner <dir> uses a runner you built or unpacked instead of downloading one.
--manifest <url> (or RNQNX_RUNNER_MANIFEST) reads another runner manifest.
--qt-dir <prefix> (or RNQNX_QT_DIR) is the desktop Qt the runner loads; without
it, qtpaths6 or qtpaths on PATH is asked. It must be the Qt 6 version the
runner was built with or a later one, with Qt WebSockets.
--screenshot renders the first frame to a PNG and exits, for CI.

This is a preview of JavaScript and layout on the host renderer. It is not
evidence of a QNX run: use rnqnx run qnx for a board.
`;

/** The host runner target for this computer.
 * @param {string} [platform] @param {string} [arch] */
export function hostTarget(platform = process.platform, arch = process.arch) {
  const targets = /** @type {Record<string, string>} */ ({
    'darwin-arm64': 'macos-arm64',
    'darwin-x64': 'macos-x86_64',
    'linux-x64': 'linux-x86_64',
    'linux-arm64': 'linux-aarch64',
  });
  const target = targets[`${platform}-${arch}`];
  if (!target)
    throw new Error(
      `There is no host runner for ${platform} ${arch}. Use macOS or Linux${platform === 'win32' ? ' (WSL 2 may work as Linux; it is untested)' : ''}, or run on a board: rnqnx run qnx --help.`
    );
  return target;
}

/** @param {string} text @returns {[number, number, number]} */
function version(text) {
  const match = /^(\d+)\.(\d+)\.(\d+)/.exec(text.trim());
  if (!match) throw new Error(`Cannot read the Qt version ${JSON.stringify(text)}.`);
  return [Number(match[1]), Number(match[2]), Number(match[3])];
}

/** Qt 6 releases stay binary compatible for programs built with an earlier
 * 6.x (https://doc.qt.io/qt-6/qt-releases.html), and the runner links
 * no private Qt symbols, so a newer 6.x works and an older one does not.
 * @param {string} installed @param {string} required */
export function qtSatisfies(installed, required) {
  const have = version(installed);
  const want = version(required);
  if (have[0] !== want[0]) return false;
  return have[1] === want[1] ? have[2] >= want[2] : have[1] > want[1];
}

/**
 * The desktop Qt to load: its version, libraries, plugins and QML modules.
 * @param {string | undefined} prefix
 */
export async function findQt(prefix) {
  const candidates = prefix
    ? ['qtpaths6', 'qtpaths'].map((name) => path.join(path.resolve(prefix), 'bin', name))
    : ['qtpaths6', 'qtpaths'];
  for (const command of candidates) {
    /** @param {string} key */
    const query = async (key) => (await execFileAsync(command, ['--query', key])).stdout.trim();
    try {
      return {
        version: await query('QT_VERSION'),
        libraries: await query('QT_INSTALL_LIBS'),
        plugins: await query('QT_INSTALL_PLUGINS'),
        qml: await query('QT_INSTALL_QML'),
      };
    } catch (error) {
      if (!(error instanceof Error && 'code' in error && error.code === 'ENOENT')) throw error;
    }
  }
  return null;
}

/** @param {string} required */
function installQtHint(required) {
  return [
    `Install Qt ${required} for this computer with the Qt WebSockets module, then pass --qt-dir <prefix> or set RNQNX_QT_DIR:`,
    '  the Qt Online Installer: https://doc.qt.io/qt-6/get-and-install-qt.html',
    `  or aqtinstall: https://aqtinstall.readthedocs.io (aqt install-qt ${process.platform === 'darwin' ? 'mac desktop ' + required + ' clang_64' : 'linux desktop ' + required + ' linux_gcc_64'} -m qtwebsockets)`,
  ].join('\n');
}

/** Environment that makes the runner load this Qt.
 * @param {NonNullable<Awaited<ReturnType<typeof findQt>>>} qt
 * @param {NodeJS.ProcessEnv} env @param {string} [platform] */
export function qtEnvironment(qt, env, platform = process.platform) {
  const library = platform === 'darwin' ? 'DYLD_FRAMEWORK_PATH' : 'LD_LIBRARY_PATH';
  return {
    ...env,
    [library]: [qt.libraries, env[library]].filter(Boolean).join(path.delimiter),
    QT_PLUGIN_PATH: qt.plugins,
    QML_IMPORT_PATH: qt.qml,
  };
}

/** @param {string} file */
async function isFile(file) {
  try {
    return (await lstat(file)).isFile();
  } catch {
    return false;
  }
}

/**
 * Unpack a verified archive next to itself, once. A private staging directory
 * is renamed into place, so an interrupted unpack is never used.
 * @param {string} archive
 */
export async function unpackHostRunner(archive) {
  const destination = path.join(path.dirname(archive), 'unpacked');
  if (await isFile(path.join(destination, EXECUTABLE))) return destination;
  const staging = `${destination}.${randomBytes(6).toString('hex')}`;
  await mkdir(staging, { mode: 0o700 });
  try {
    await execFileAsync('tar', ['-xzf', archive, '-C', staging]);
    for (const file of [EXECUTABLE, 'rnqnx-runtime.json'])
      if (!(await isFile(path.join(staging, file))))
        throw new Error(`${path.basename(archive)} has no ${file}; it is not a host runner.`);
    await rm(destination, { recursive: true, force: true });
    await rename(staging, destination);
  } finally {
    await rm(staging, { recursive: true, force: true });
  }
  return destination;
}

/**
 * The manifest entry for this computer and this app's React Native version.
 * @param {string} root @param {string} target @param {string} manifestSource
 * @param {typeof fetch | undefined} fetchImpl
 */
async function publishedRunner(root, target, manifestSource, fetchImpl) {
  const { manifest, manifestUrl } = await loadRunnerManifest(manifestSource, { fetchImpl });
  const pinned = await checkoutRunnerVersions();
  const app = await bundleProfile(root, undefined);
  const entry = selectRunner(manifest, target, {
    reactNativeQnx: pinned.reactNativeQnx,
    reactNative: app.reactNative ?? pinned.reactNative,
    hermes: publishedVersion(manifest, target, 'hermes'),
    qt: publishedVersion(manifest, target, 'qt'),
    sdp: null,
  });
  return { entry, manifestUrl };
}

/** @param {number} port */
function portAnswers(port) {
  return new Promise((resolve) => {
    const socket = net.connect({ port, host: '127.0.0.1' });
    socket.once('connect', () => {
      socket.destroy();
      resolve(true);
    });
    socket.once('error', () => resolve(false));
  });
}

/** @param {string[]} argv
 * @param {{env?: NodeJS.ProcessEnv, fetchImpl?: typeof fetch}} [options] */
export async function runDesktopMain(argv, options = {}) {
  const env = options.env ?? process.env;
  const { values, positionals } = parseArgs({
    args: argv,
    strict: true,
    allowPositionals: true,
    options: {
      help: { type: 'boolean', short: 'h' },
      project: { type: 'string' },
      port: { type: 'string' },
      metro: { type: 'string' },
      manifest: { type: 'string' },
      runner: { type: 'string' },
      'qt-dir': { type: 'string' },
      screenshot: { type: 'string' },
      'reset-cache': { type: 'boolean' },
      'dry-run': { type: 'boolean' },
    },
  });
  if (values.help) {
    console.log(desktopHelp);
    return 0;
  }
  if (positionals.length) throw new Error('run desktop accepts no positional arguments.');
  if (values.runner && values.manifest) throw new Error('Pass --runner or --manifest, not both.');
  const port = parsePort(values.port);
  const root = await realpath(path.resolve(values.project ?? '.'));
  const metro = values.metro ?? ((await hasExpoCli(root)) ? 'expo' : 'rnqnx');
  if (!['expo', 'rnqnx'].includes(metro)) throw new Error('Use --metro expo or --metro rnqnx.');

  const expo = await loadExpoConfig(root);
  const rnqnx = expo.exp.extra?.rnqnx ?? {};
  const identity = validateAppIdentity({
    appId: rnqnx.appId,
    componentName: rnqnx.componentName,
    displayName: expo.exp.name,
  });
  const manifestSource = values.manifest ?? env.RNQNX_RUNNER_MANIFEST ?? DEFAULT_RUNNER_MANIFEST;
  const url = `http://127.0.0.1:${port}`;
  const args = [
    '--app-id',
    identity.appId,
    '--app-name',
    identity.displayName,
    '--component-name',
    identity.componentName,
    '--dev-server',
    url,
    ...(values.screenshot ? ['--screenshot', path.resolve(values.screenshot)] : []),
  ];
  if (values['dry-run']) {
    console.log(
      JSON.stringify(
        {
          action: 'dry-run',
          command: 'run',
          platform: 'desktop',
          target: values.runner ? null : hostTarget(),
          runner: values.runner ? path.resolve(values.runner) : { manifest: manifestSource },
          metro: { server: metro, project: root, platform: 'qnx', port },
          args,
        },
        null,
        2
      )
    );
    return 0;
  }

  /** @type {string} */
  let runnerDir;
  if (values.runner) runnerDir = path.resolve(values.runner);
  else {
    const { entry, manifestUrl } = await publishedRunner(
      root,
      hostTarget(),
      manifestSource,
      options.fetchImpl
    );
    const fetched = await fetchRunner(entry, manifestUrl, { fetchImpl: options.fetchImpl });
    runnerDir = await unpackHostRunner(fetched.archive);
    console.log(`Runner ${entry.id} (${fetched.action}).`);
  }
  const executable = path.join(runnerDir, EXECUTABLE);
  if (!(await isFile(executable))) throw new Error(`No ${EXECUTABLE} in ${runnerDir}.`);
  const runtime = path.join(runnerDir, 'rnqnx-runtime.json');
  // Refuse a mismatched runner before Metro starts, as run qnx does.
  await launchCheck({ runtime, project: root });

  const required = String((await readRuntimeDescriptor(runtime)).versions.qt);
  const qt = await findQt(values['qt-dir'] ?? env.RNQNX_QT_DIR);
  if (!qt) throw new Error(`No Qt found.\n${installQtHint(required)}`);
  if (!qtSatisfies(qt.version, required))
    throw new Error(
      `This runner was built with Qt ${required}; found Qt ${qt.version} in ${qt.libraries}.\n${installQtHint(required)}`
    );

  // Another project's Metro on this port would answer the readiness check and
  // the window would open that project.
  if (await portAnswers(port))
    throw new Error(`Port ${port} is already in use. Stop that server or pass --port <other>.`);

  /** @type {() => Promise<unknown>} */
  let stopMetro;
  if (metro === 'expo') {
    const server = await startExpoCli(root, port, Boolean(values['reset-cache']));
    stopMetro = async () => {
      server.child.kill('SIGTERM');
      await server.exited;
    };
    try {
      await waitForPackager(port, server.exited);
    } catch (error) {
      await stopMetro();
      throw error;
    }
  } else {
    const server = await startDevServer({
      project: root,
      port,
      host: '127.0.0.1',
      resetCache: values['reset-cache'],
      interactive: true,
    });
    stopMetro = () => server.close();
  }

  console.log(`Opening ${identity.displayName} on this computer. Close the window to stop.`);
  const child = spawn(executable, args, { stdio: 'inherit', env: qtEnvironment(qt, env) });
  const stop = () => child.kill('SIGTERM');
  process.once('SIGINT', stop);
  process.once('SIGTERM', stop);
  try {
    return await new Promise((resolve, reject) => {
      child.once('error', reject);
      child.once('exit', (code, signal) => resolve(code ?? (signal ? 130 : 1)));
    });
  } finally {
    process.off('SIGINT', stop);
    process.off('SIGTERM', stop);
    await stopMetro();
  }
}
