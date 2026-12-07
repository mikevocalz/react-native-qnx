import assert from 'node:assert/strict';
import vm from 'node:vm';
import path from 'node:path';
import { createRequire } from 'node:module';

const loadPackage = createRequire(import.meta.url);
const { transformFileSync } = loadPackage('@babel/core');
const { createAnimationResolveRequest } = loadPackage(
  '../../packages/metro-config-qnx/src/animation/resolver.js'
);
const config = {
  configFile: false,
  babelrc: false,
  presets: [
    loadPackage.resolve('@react-native/babel-preset', {
      paths: [path.dirname(loadPackage.resolve('@react-native/metro-config'))],
    }),
  ],
};
const packages = [
  ['react-native-worklets', 'src/runLoop/uiRuntime/requestAnimationFrame.ts'],
  ['react-native-reanimated', 'src/mappers.native.ts'],
];
const resolved = packages.map(([name, request]) =>
  path.join(path.dirname(loadPackage.resolve(name + '/package.json')), request)
);
/** @type {string | undefined} */
let observedOrigin;
const resolve = createAnimationResolveRequest(
  (/** @type {{originModulePath: string}} */ context, /** @type {string} */ filePath) => {
    observedOrigin = context.originModulePath;
    return { type: 'sourceFile', filePath };
  }
);
const origin = { originModulePath: import.meta.filename };
const [frames, mappers] = resolved.map((filePath) => {
  assert.equal(resolve(origin, filePath, 'ios').filePath, filePath);
  const replaced = resolve(origin, filePath, 'qnx').filePath;
  assert.notEqual(replaced, filePath);
  resolve({ originModulePath: replaced }, './dependency', 'qnx');
  assert.equal(observedOrigin, filePath);
  return replaced;
});

for (const filePath of resolved) {
  const duplicate = path.join('/another-consumer', filePath);
  assert.equal(resolve(origin, duplicate, 'qnx').filePath, duplicate);
}

/** @typedef {(time: number) => void} Frame */
/** @typedef {() => void} Task */
/** @type {Frame[]} */
const native = [];
/** @type {Task[]} */
const microtasks = [];
const ui = vm.createContext({
  __nativeRequestAnimationFrame: (/** @type {Frame} */ fn) => native.push(fn),
  queueMicrotask: (/** @type {Task} */ fn) => microtasks.push(fn),
  __drainMicrotasks: () => {
    while (microtasks.length) microtasks.shift()?.();
  },
  require(/** @type {string} */ name) {
    if (name === './isSharedValue')
      return { isSharedValue: (/** @type {any} */ v) => v?._isReanimatedSharedValue === true };
    if (name === 'react-native-worklets')
      return { scheduleOnUI: (/** @type {Task} */ task) => task() };
    return loadPackage(name);
  },
});
ui.global = ui;
/** @param {string} file */
function load(file) {
  const transformed = transformFileSync(file, config);
  assert.ok(transformed?.code);
  ui.exports = {};
  vm.runInContext('(function(){' + transformed.code + '\n})();', ui, { filename: file });
  return ui.exports;
}
let tick = 0;
function flush() {
  assert.equal(native.length, 1, 'UI work must coalesce behind one native frame');
  native.shift()?.(++tick * 16);
}

load(frames).setupRequestAnimationFrame();
const { startMapper, stopMapper } = load(mappers);
let runs = 0;
/** @type {Task | undefined} */
let dirty;
const input = {
  _isReanimatedSharedValue: true,
  addListener(/** @type {number} */ _id, /** @type {Task} */ fn) {
    dirty = fn;
  },
  removeListener() {
    dirty = undefined;
  },
};
const id = startMapper(() => {
  ++runs;
}, [input]);
flush();
assert.equal(runs, 1);
assert.equal(native.length, 0, 'a clean mapper and empty UI queue must both stay idle');
assert.ok(dirty);
dirty();
dirty();
flush();
assert.equal(runs, 2);
assert.equal(native.length, 0);
let finalized = false;
ui.__requestMapperRunFinalizer(() => {
  finalized = true;
});
flush();
assert.equal(finalized, true);
let drained = false;
ui.queueMicrotask(() => {
  drained = true;
});
flush();
assert.equal(drained, true);
assert.equal(native.length, 0);
ui.requestAnimationFrame(() => ui.requestAnimationFrame(() => {}));
flush();
flush();
assert.equal(native.length, 0, 'nested frame requests must eventually settle');
stopMapper(id);
flush();
assert.equal(dirty, undefined);
assert.equal(native.length, 0);
console.log(
  'QNX frame queue settled, then woke for dirty mapper, finalizer, microtask and nested frame'
);
