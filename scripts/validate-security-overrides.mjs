import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';

const workspace = await readFile('pnpm-workspace.yaml', 'utf8');
const expected = {
  'css-select>css-what': '8.1.0',
  'source-map-js': '1.2.2',
  '@expo/cli>compression': '1.8.2',
  'react-devtools-core>shell-quote': '1.12.0',
  'nitrogen>zod': '4.6.6',
  '@expo/fingerprint>minimatch': '11.0.25',
  'cross-spawn@7': '7.1.1',
  'terser@5': '5.51.3',
  '@expo/xcpretty>js-yaml': '4.3.3',
  'ws@7': '7.5.16',
  'ws@8': '8.23.4',
  'simple-plist>plist': '5.2.2',
};
for (const [name, version] of Object.entries(expected)) {
  assert.ok(
    workspace
      .split('\n')
      .some(
        (line) => line.trim() === `'${name}': ${version}` || line.trim() === `${name}: ${version}`
      ),
    `Missing audited security override ${name}@${version}`
  );
}
assert.doesNotMatch(workspace, /GHSA-86w9-cpqp-85rv|audit:\s+ignore:/);
console.log('Security override policy present; registry audit and compat smoke required.');
