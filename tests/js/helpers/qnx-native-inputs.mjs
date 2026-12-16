import { mkdir, writeFile } from 'node:fs/promises';
import path from 'node:path';

/** Placeholder Qt for QNX, host Qt and QNX Hermes trees under `root`, shaped
 * the way project build-native checks them. Planning only: nothing compiles.
 * @param {string} root */
export async function qnxNativeInputsForTests(root) {
  const qt = path.join(root, 'qt-qnx');
  const qtHost = path.join(root, 'qt-host');
  const hermes = path.join(root, 'hermes-qnx');
  for (const prefix of [qt, qtHost]) {
    await mkdir(path.join(prefix, 'lib/cmake/Qt6'), { recursive: true });
    await writeFile(path.join(prefix, 'lib/cmake/Qt6/Qt6Config.cmake'), '');
  }
  await mkdir(path.join(hermes, 'lib'), { recursive: true });
  await writeFile(path.join(hermes, 'lib/libhermesvmlean.so'), '');
  return { qt, qtHost, hermes };
}
