// Stage only the open-source Hermes/JSI pair selected by the matching host build.
// Do not harvest arbitrary system libraries: Qt and the OS ABI belong to the chosen runtime.
import { constants } from 'node:fs';
import { chmod, copyFile, mkdir, open } from 'node:fs/promises';
import path from 'node:path';
import { boundedFile, projectPath } from '../packages/react-native-qnx-cli/src/project-path.mjs';

/** @param {string} directory @param {string} target @param {number} machine */
export async function stageFlatpakRuntime(directory, target, machine) {
  const libs = ['libhermesvm.so', 'libjsi.so'];
  const licenses = ['Hermes-LICENSE', 'ReactNative-JSI-LICENSE'];
  for (const lib of libs) {
    const source = await projectPath(directory, lib);
    await boundedFile(source, 256 * 1024 * 1024);
    const input = await open(source, 'r');
    try {
      const header = Buffer.alloc(20);
      const { bytesRead } = await input.read(header, 0, header.length, 0);
      if (
        bytesRead !== header.length ||
        !header.subarray(0, 6).equals(Buffer.from([127, 69, 76, 70, 2, 1])) ||
        header.readUInt16LE(16) !== 3 ||
        header.readUInt16LE(18) !== machine
      )
        throw new Error('Expected matching Linux ELF shared library: ' + lib);
    } finally {
      await input.close();
    }
    const dest = path.join(target, 'lib');
    await mkdir(dest, { recursive: true });
    // The packager may already have copied a library of the same name from the host's build tree.
    await copyFile(source, path.join(dest, lib));
    await chmod(path.join(dest, lib), 0o644);
  }
  for (const license of licenses) {
    const source = await projectPath(directory, license);
    await boundedFile(source, 65536);
    const dest = path.join(target, 'share/licenses/rnqnx');
    await mkdir(dest, { recursive: true });
    await copyFile(source, path.join(dest, license), constants.COPYFILE_EXCL);
    await chmod(path.join(dest, license), 0o644);
  }
}
