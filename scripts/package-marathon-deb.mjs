// Build a local Debian package for a prepared Marathon bundle and a matching Linux host.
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
import { marathonEntry } from '../packages/react-native-qnx-cli/src/marathon-entry.mjs';
import { boundedFile, projectPath } from '../packages/react-native-qnx-cli/src/project-path.mjs';

const [project, host, version, output] = process.argv.slice(2);
if (!output || !/^\d+(\.\d+)*$/.test(version) || process.argv.length !== 6)
  throw new Error('Usage: node scripts/package-marathon-deb.mjs PROJECT HOST 1.0.0 OUTPUT.deb');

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

const appDir = '/usr/lib/rnqnx/' + appId;
const entry = marathonEntry(app, { appDir, exec: 'sh ' + appDir + '/launch' });
/** @type {{size: number, sha256: string}[]} */
const iconSizes = app.icon.sizes;
const icon = iconSizes.find((item) => item.size === 128);
if (!icon) throw new Error('Missing 128px icon. Run prepare-native again.');
const bundle = await projectPath(build, path.relative(build, app.bundle));
const png = await projectPath(build, 'icons/icon-128.png');
await boundedFile(host, 1024 ** 3);
const stage = await mkdtemp(path.join(tmpdir(), 'rnqnx-deb-'));
const tree = path.join(stage, 'root');
const target = tree + appDir;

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
  await mkdir(tree + '/usr/share/applications', { recursive: true });
  await mkdir(tree + '/DEBIAN');
  await checkedCopy(bundle, target + '/app.bundle.js', app.bundleSha256);
  await checkedCopy(png, tree + entry.icon, icon.sha256);
  await copyFile(host, target + '/host');
  await chmod(target + '/host', 0o755);
  const elf = await readFile(target + '/host');
  const arch = new Map([
    [62, 'amd64'],
    [183, 'arm64'],
  ]).get(elf.readUInt16LE(18));
  if (!arch || !elf.subarray(0, 6).equals(Buffer.from([127, 69, 76, 70, 2, 1])))
    throw new Error('Expected a 64-bit x86 or ARM Linux ELF host');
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
  await writeFile(tree + '/usr/share/applications/' + entry.fileName, entry.desktop);
  const control = [
    'Package: rnqnx-' + appId.toLowerCase().replaceAll('_', '-'),
    'Version: ' + version,
    'Architecture: ' + arch,
    'Maintainer: Local build <local@localhost>',
    'Description: Local React Native Marathon application ' + appId,
    '',
  ];
  await writeFile(tree + '/DEBIAN/control', control.join('\n'));
  const deb = stage + '/app.deb';
  execFileSync('dpkg-deb', ['--build', '--root-owner-group', tree, deb]);
  await copyFile(deb, output, constants.COPYFILE_EXCL);
} finally {
  await rm(stage, { recursive: true, force: true });
}
