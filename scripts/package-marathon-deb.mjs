// Build a local Debian, RPM or Flatpak package for a prepared Marathon bundle and a matching Linux host.
import { execFileSync } from 'node:child_process';
import { createHash } from 'node:crypto';
import { constants } from 'node:fs';
import {
  chmod,
  copyFile,
  mkdir,
  mkdtemp,
  readFile,
  realpath,
  rm,
  writeFile,
} from 'node:fs/promises';
import { tmpdir } from 'node:os';
import path from 'node:path';
import { stageFlatpakRuntime } from './marathon-flatpak-runtime.mjs';
import { marathonEntry } from '../packages/react-native-qnx-cli/src/marathon-entry.mjs';
import { boundedFile, projectPath } from '../packages/react-native-qnx-cli/src/project-path.mjs';
import { buildTreeLibraries } from './marathon-host-libs.mjs';

const [project, host, version, output] = process.argv.slice(2);
if (!output || !/^\d+(\.\d+)*$/.test(version) || process.argv.length !== 6)
  throw new Error(
    'Usage: node scripts/package-marathon-deb.mjs PROJECT HOST 1.0.0 OUTPUT.{deb,rpm,flatpak}'
  );

const format = path.extname(output);
if (!['.deb', '.rpm', '.flatpak'].includes(format))
  throw new Error('Expected .deb, .rpm or .flatpak');
const sandbox = format === '.flatpak';
const root = await realpath(project);
const build = await projectPath(root, 'build/marathon');
const descriptor = await projectPath(build, 'native-app.json');
await boundedFile(descriptor, 65536);
const app = JSON.parse(await readFile(descriptor, 'utf8'));
const { appId, displayName, componentName } = app;
if (
  app.platform !== 'marathon' ||
  app.schemaVersion !== 1 ||
  typeof appId !== 'string' ||
  appId.length > 240 ||
  typeof componentName !== 'string' ||
  !/^[A-Za-z][A-Za-z0-9_]{0,127}$/.test(componentName) ||
  typeof displayName !== 'string' ||
  !displayName ||
  displayName.trim() !== displayName ||
  displayName.length > 128 ||
  /[\x00-\x1f\x7f-\x9f\u2028\u2029]/u.test(displayName)
)
  throw new Error('Invalid Marathon identity');
if (app.nitroModules?.length || app.expoModules?.length)
  throw new Error('Custom module sets need a separately qualified runner');

// Sizes the freedesktop hicolor theme and `flatpak build-export` accept.
const hicolorSizes = [16, 20, 22, 24, 32, 36, 48, 64, 72, 96, 128, 192, 256, 512];
const appDir = sandbox ? '/app' : '/usr/lib/rnqnx/' + appId;
const entry = marathonEntry(app, { appDir, exec: 'sh ' + appDir + '/launch' });
/** @type {{size: number, sha256: string}[]} */
const iconSizes = app.icon.sizes;
const icon = iconSizes.find((item) => item.size === 128);
if (!icon) throw new Error('Missing 128px icon. Run prepare-native again.');
const bundle = await projectPath(build, path.relative(build, app.bundle));
const png = await projectPath(build, 'icons/icon-128.png');
const iconEdge = pngEdge(await readIconHeader(png), 'icons/icon-128.png');
await boundedFile(host, 1024 ** 3);
const stage = await mkdtemp(path.join(tmpdir(), 'rnqnx-package-'));
const tree = path.join(stage, 'root');
const target = sandbox ? tree + '/files' : tree + appDir;
const share = (sandbox ? target : tree + '/usr') + '/share';

/** @param {string} file First 24 bytes of a PNG: signature, IHDR length and type, width, height. */
async function readIconHeader(file) {
  await boundedFile(file, 256 * 1024 * 1024);
  return (await readFile(file)).subarray(0, 24);
}

/** Pixel edge of a square PNG that Flatpak, deb and rpm can all install.
 * @param {Buffer} header @param {string} name */
function pngEdge(header, name) {
  if (
    header.length < 24 ||
    !header.subarray(0, 8).equals(Buffer.from('89504e470d0a1a0a', 'hex')) ||
    header.toString('latin1', 12, 16) !== 'IHDR'
  )
    throw new Error(name + ' is not a PNG image');
  const width = header.readUInt32BE(16);
  const height = header.readUInt32BE(20);
  if (width !== height)
    throw new Error(name + ' is ' + width + 'x' + height + '; icons must be square');
  if (width > 512)
    throw new Error(
      name +
        ' is ' +
        width +
        'x' +
        height +
        '; the largest supported size is 512x512. Run prepare-native again.'
    );
  if (!hicolorSizes.includes(width))
    throw new Error(
      name + ' is ' + width + 'x' + height + '; supported sizes are ' + hicolorSizes.join(', ')
    );
  return width;
}

/** @param {string} source @param {string} destination @param {string} digest */
async function checkedCopy(source, destination, digest) {
  await boundedFile(source, 256 * 1024 * 1024);
  await copyFile(source, destination);
  await chmod(destination, 0o644);
  const actual = createHash('sha256')
    .update(await readFile(destination))
    .digest('hex');
  if (actual !== digest) throw new Error('Stale bundle or icon. Run prepare-native again.');
}

try {
  process.umask(0o022);
  await mkdir(target + '/icons', { recursive: true });
  await mkdir(share + '/applications', { recursive: true });

  await checkedCopy(bundle, target + '/app.bundle.js', app.bundleSha256);
  await checkedCopy(png, target + '/icons/icon-128.png', icon.sha256);
  await copyFile(host, target + '/host');
  await chmod(target + '/host', 0o755);
  const elf = await readFile(target + '/host');
  const arch = new Map([
    [62, 'amd64'],
    [183, 'arm64'],
  ]).get(elf.readUInt16LE(18));
  if (!arch || !elf.subarray(0, 6).equals(Buffer.from([127, 69, 76, 70, 2, 1])))
    throw new Error('Expected a 64-bit x86 or ARM Linux ELF host');
  // The host's RUNPATH points into its build tree, which the target does not
  // have. Ship the libraries it takes from there (Hermes, JSI) in lib/, where
  // the host's $ORIGIN/lib RUNPATH and Flatpak's /app/lib both find them.
  // RNQNX_FLATPAK_NATIVE_RUNTIME names an explicit Hermes/JSI directory for
  // Flatpak and replaces this discovery.
  const libraries =
    sandbox && process.env.RNQNX_FLATPAK_NATIVE_RUNTIME ? [] : buildTreeLibraries(host);
  if (libraries.length) await mkdir(target + '/lib');
  for (const library of libraries) {
    await boundedFile(library, 1024 ** 3);
    await copyFile(library, target + '/lib/' + path.basename(library));
    await chmod(target + '/lib/' + path.basename(library), 0o755);
  }
  /** @param {string} value */
  const quote = (value) => "'" + value.replaceAll("'", "'\\''") + "'";
  const args = [
    appDir + '/host',
    '--app-id',
    appId,
    '--app-name',
    displayName,
    '--component-name',
    componentName,
    '--bundle',
    appDir + '/app.bundle.js',
    '--window-icon',
    entry.icon,
  ];
  await writeFile(target + '/launch', '#!/bin/sh\nexec ' + args.map(quote).join(' ') + '\n');

  const desktop = share + '/applications/' + entry.fileName;
  const name = 'rnqnx-' + appId.toLowerCase().replaceAll('_', '-');
  const machine = arch === 'amd64' ? 'x86_64' : 'aarch64';
  const artifact = stage + '/app' + format;
  if (sandbox) {
    if (appId.split('.').length < 3)
      throw new Error('Flatpak requires a reverse DNS application ID');
    const runtime = process.env.RNQNX_FLATPAK_RUNTIME;
    if (!runtime || !/^[A-Za-z][A-Za-z0-9_.]+\/[A-Za-z0-9_.-]+$/.test(runtime))
      throw new Error('Set RNQNX_FLATPAK_RUNTIME to the matching runtime ID/branch');
    const [id, branch] = runtime.split('/');
    const nativeRuntime = process.env.RNQNX_FLATPAK_NATIVE_RUNTIME;
    if (nativeRuntime)
      await stageFlatpakRuntime(await realpath(nativeRuntime), target, elf.readUInt16LE(18));
    const icons = share + '/icons/hicolor/' + iconEdge + 'x' + iconEdge + '/apps';
    await mkdir(icons, { recursive: true });
    await copyFile(target + '/icons/icon-128.png', icons + '/' + appId + '.png');
    await chmod(target + '/launch', 0o755);
    const exported = entry.desktop
      .replace(/^Exec=.*$/m, 'Exec=/app/launch')
      .replace(/^Icon=.*$/m, 'Icon=' + appId);
    await writeFile(desktop, exported);
    const metadata = [
      '[Application]',
      'name=' + appId,
      'runtime=' + id + '/' + machine + '/' + branch,
      'command=/app/launch',
      '',
    ];
    await writeFile(tree + '/metadata', metadata.join('\n'));
    execFileSync('flatpak', [
      'build-finish',
      '--socket=wayland',
      '--device=dri',
      ...(nativeRuntime ? ['--env=LD_LIBRARY_PATH=/app/lib'] : []),
      tree,
    ]);
    const repo = stage + '/repo';
    execFileSync('flatpak', ['build-export', '--arch=' + machine, repo, tree, 'stable']);
    execFileSync('flatpak', ['build-bundle', '--arch=' + machine, repo, artifact, appId, 'stable']);
  } else if (format === '.rpm') {
    await writeFile(desktop, entry.desktop);
    const spec = [
      'Name: ' + name,
      'Version: ' + version,
      'Release: 1',
      'Summary: Local Marathon application ' + appId,
      'License: LicenseRef-Local',
      'Source0: payload.tar',
      '%global debug_package %{nil}',
      '%description',
      'Local Marathon application ' + appId,
      '%install',
      'mkdir -p "%{buildroot}"',
      'tar -xf "%{SOURCE0}" -C "%{buildroot}"',
      '%files',
      '%defattr(-,root,root,-)',
      appDir,
      '/usr/share/applications/' + entry.fileName,
      '',
    ];
    await writeFile(stage + '/app.spec', spec.join('\n'));
    await mkdir(stage + '/SOURCES');
    execFileSync('tar', ['-cf', stage + '/SOURCES/payload.tar', '-C', tree, 'usr']);
    execFileSync('rpmbuild', [
      '-bb',
      '--target',
      machine,
      '--define',
      '_topdir ' + stage,
      '--define',
      '_rpmfilename app.rpm',
      stage + '/app.spec',
    ]);
    await copyFile(stage + '/RPMS/app.rpm', artifact);
  } else {
    await writeFile(desktop, entry.desktop);
    await mkdir(tree + '/DEBIAN');
    const control = [
      'Package: rnqnx-' + appId.toLowerCase().replaceAll('_', '-'),
      'Version: ' + version,
      'Architecture: ' + arch,
      'Maintainer: Local build <local@localhost>',
      'Description: Local React Native Marathon application ' + appId,
      '',
    ];
    await writeFile(tree + '/DEBIAN/control', control.join('\n'));
    execFileSync('dpkg-deb', ['--build', '--root-owner-group', tree, artifact]);
  }
  await copyFile(artifact, output, constants.COPYFILE_EXCL);
} finally {
  await rm(stage, { recursive: true, force: true });
}
