import { lstat, readFile, rm } from 'node:fs/promises';
import path from 'node:path';
import { nativeConfiguration, prepareNativeMain } from './prepare-native.mjs';

/** Swallow a subcommand's JSON report; callers print their own summary.
 * @template T @param {() => Promise<T>} run @returns {Promise<T>} */
export async function quietly(run) {
  const log = console.log;
  console.log = () => {};
  try {
    return await run();
  } finally {
    console.log = log;
  }
}

/** @param {string} file */
async function isFile(file) {
  try {
    const stat = await lstat(file);
    return stat.isFile() && !stat.isSymbolicLink();
  } catch {
    return false;
  }
}

/**
 * Write build/<platform>/native-app.json and the icon set for `bundle`.
 *
 * native-app.json is generated. When the only difference from the existing
 * descriptor is the bundle (path or hash), it is replaced; any other difference
 * (app identity, window settings) still stops prepare-native, which names the
 * file to review. An unchanged descriptor and icon set keep their bytes, inode
 * and mtime.
 * @param {{root: string, platform: string, bundle: string, identityTool?: string}} options
 *   `bundle` is project-relative, below build/<platform>/.
 */
export async function refreshNativeDescriptor({ root, platform, bundle, identityTool }) {
  const descriptorPath = path.join(root, `build/${platform}/native-app.json`);
  if (await isFile(descriptorPath)) {
    const current = JSON.parse(await readFile(descriptorPath, 'utf8'));
    const { configuration: wanted } = await nativeConfiguration(root, platform, bundle);
    // The icon set and tile label are regenerated with the descriptor; compare
    // only the fields nativeConfiguration computes.
    const {
      bundle: _b1,
      bundleSha256: _h1,
      shortName: _s1,
      icon: _i1,
      labelFit: _l1,
      ...currentRest
    } = current;
    const { bundle: _b2, bundleSha256: _h2, ...wantedRest } = wanted;
    if (
      JSON.stringify(currentRest) === JSON.stringify(wantedRest) &&
      (current.bundle !== wanted.bundle || current.bundleSha256 !== wanted.bundleSha256)
    )
      await rm(descriptorPath);
  }
  // prepare-native always generates the icon set. It finds rnqnx_identity_tool
  // itself (and builds it when missing).
  await quietly(() =>
    prepareNativeMain([
      '--project',
      root,
      '--platform',
      platform,
      '--bundle',
      bundle,
      ...(identityTool ? ['--identity-tool', identityTool] : []),
    ])
  );
  const { configuration } = await nativeConfiguration(root, platform, bundle);
  return { descriptorPath, configuration };
}
