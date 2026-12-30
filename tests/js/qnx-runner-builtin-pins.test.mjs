import assert from 'node:assert/strict';
import { execFileSync } from 'node:child_process';
import { readFile } from 'node:fs/promises';

// The Pi 400 runner manifest lists the native packages the runner links, and
// `rnqnx analyze` accepts an app only when each package matches at the same
// version (stockRunnerVerdict). The list must follow the pins the build and
// new projects use; a second hand-written copy drifts on every upgrade.
const { CONSUMER_CONTRACT } =
  await import('../../packages/react-native-qnx-cli/src/consumer-contract.mjs');
const { stockRunnerVerdict } = await import('../../packages/react-native-qnx-cli/src/analyze.mjs');
const root = JSON.parse(await readFile('package.json', 'utf8'));
/** @type {Record<string, string>} */
const contract = CONSUMER_CONTRACT.routerPackages;

/** @type {import('../../packages/react-native-qnx-cli/src/runtime-compat.mjs').Builtins} */
const builtins = JSON.parse(
  execFileSync(process.execPath, ['scripts/runner/qnx-runner-builtins.mjs'], { encoding: 'utf8' })
);
assert.deepEqual(builtins.expoModules, []);
assert.deepEqual(builtins.nitroModules, []);
// Gesture Handler, Reanimated, Safe Area Context, Screens and Worklets.
assert.equal(builtins.fabricComponents.length, 5);

let compiledIn = 0;
for (const { package: name, version } of builtins.fabricComponents) {
  assert.equal(
    version,
    contract[name],
    `${name}: runner builtin must match the version new projects install`
  );
  // Packages compiled into the runner are root devDependencies.
  if (name in root.devDependencies) {
    compiledIn += 1;
    assert.equal(
      version,
      root.devDependencies[name],
      `${name}: runner builtin must match the build`
    );
  }
}
assert.equal(compiledIn, 3, 'Gesture Handler, Reanimated and Worklets are compiled in');

// A project made by `rnqnx create` must be covered by the stock runner.
const app = {
  nitroModules: [],
  expoModules: [],
  fabricComponents: builtins.fabricComponents.map((ref) => ({
    package: ref.package,
    version: contract[ref.package],
  })),
};
assert.equal(stockRunnerVerdict(app, builtins).sufficient, true);

const pack = await readFile('scripts/pack-qnx-runner.sh', 'utf8');
assert.match(
  pack,
  /node scripts\/runner\/qnx-runner-builtins\.mjs > "\$stage\.builtins"/,
  'pack-qnx-runner.sh must take the builtins from qnx-runner-builtins.mjs'
);
