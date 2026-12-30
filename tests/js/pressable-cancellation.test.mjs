import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import vm from 'node:vm';

const require = createRequire(import.meta.url);
const rnRoot = path.dirname(require.resolve('react-native/package.json'));
// React Native 0.89.1 ships the null-target cancellation upstream: the Fabric
// renderer calls dispatchNativeEvent even when the event's target unmounted,
// and dispatchNativeEvent runs the responder step, then returns before DOM
// dispatch. 0.88.1 needed patches/react-native@0.88.1.patch, an opt-in
// guard for topTouchCancel; the pinned files below are the upstream ones.
const identities = {
  'Libraries/Renderer/implementations/ReactFabric-dev.js':
    '18d6fc81760465cebec525cd52e75b159641ccf345f0e38f56d34c054414828c',
  'Libraries/Renderer/implementations/ReactFabric-prod.js':
    'acea16f570697b8a1c271b3e523b008938989f4925c4b0d13b2b468001b82fea',
  'src/private/renderer/events/dispatchNativeEvent.js':
    '99ad55541afa36f831cf236bb45b1241e34df2470dbc42844f084d90ce587da3',
};
for (const [file, expected] of Object.entries(identities)) {
  const source = readFileSync(path.join(rnRoot, file), 'utf8');
  assert.equal(createHash('sha256').update(source).digest('hex'), expected, file);
  if (!file.includes('ReactFabric-')) continue;
  // The call is no longer behind `null != eventTarget &&`.
  assert.match(
    source,
    /if \(_enableNativeEventTargetEventDispatching\)\s*reactPrivateInterface\.dispatchNativeEvent\(\s*eventTarget,/,
    `${file}: dispatches with a null target`
  );
  assert.doesNotMatch(source, /__RNQNX_INPUT_LIFECYCLE__/, `${file}: no QNX patch left`);
}

// Execute the installed dispatcher body after stripping Flow/modules. Responder
// and DOM dependencies are controlled doubles here; the native probe exercises
// the real bundled React responder and Pressability separately.
const presetRequire = createRequire(require.resolve('babel-preset-expo'));
const babel = presetRequire('@babel/core');
const source = readFileSync(
  path.join(rnRoot, 'src/private/renderer/events/dispatchNativeEvent.js'),
  'utf8'
);
// RN 0.89 sources use Flow `as ?T` casts, which the Flow-strip plugin cannot
// parse. The cast is type-only, so remove it before the transform.
const castStripped = source.replace(/(\w+) as \??[A-Za-z_][A-Za-z0-9_.<>]*/g, '$1');
const transformed = babel.transformSync(castStripped, {
  babelrc: false,
  configFile: false,
  plugins: [
    presetRequire.resolve('@babel/plugin-transform-flow-strip-types'),
    presetRequire.resolve('@babel/plugin-transform-modules-commonjs'),
  ],
});
assert.ok(transformed?.code);
/** @type {{default?: (target: unknown, type: string, payload: unknown) => void}} */
const exported = {};
/** @type {unknown[][]} */
const calls = [];
/** @type {Error | undefined} */
let pendingError;
let rethrows = 0;
vm.runInNewContext(transformed.code, {
  exports: exported,
  require: () => ({
    customBubblingEventTypes: {},
    customDirectEventTypes: {},
    processResponderEvent: (/** @type {unknown[]} */ ...args) => calls.push(args),
    rethrowCaughtError: () => {
      rethrows += 1;
      if (pendingError) throw pendingError;
    },
    dispatchTrustedEvent: () => assert.fail('null cancellation reached DOM dispatch'),
  }),
});
assert.ok(exported.default);
const payload = { changedTouches: [{ identifier: 0, target: 4 }], touches: [] };
exported.default(null, 'topTouchCancel', payload);
assert.deepEqual(calls, [['topTouchCancel', null, payload]]);
assert.equal(rethrows, 1);
pendingError = new Error('null-cancel responder callback failed');
assert.throws(() => exported.default?.(null, 'topTouchCancel', payload), pendingError);
assert.equal(rethrows, 2, 'the null-target early return must execute finally');

const host = readFileSync('vnext/src/runtime/QtReactHost.cpp', 'utf8');
assert.doesNotMatch(host, /__RNQNX_INPUT_LIFECYCLE__/, 'the upstream fix needs no host global');
console.log(
  'Pressable cancellation: upstream null-target dispatch in dev/prod and null-target error propagation passed'
);
