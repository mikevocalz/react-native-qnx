// @ts-nocheck
import assert from 'node:assert/strict';
import Module, { createRequire } from 'node:module';

const require = createRequire(import.meta.url);
const load = Module._load;
const path = require.resolve('../../packages/react-native-qnx/qt/RiveView.js');
let enabled = false;
try {
  Module._load = function (name, parent, ...rest) {
    if (parent?.filename === path) {
      if (name === './RiveNativeComponent') return { default: 'QnxRiveView' };
      if (name.endsWith('/UIManager')) {
        return { default: { hasViewManagerConfig: (key) => enabled && key === 'QnxRiveView' } };
      }
    }
    return load.call(this, name, parent, ...rest);
  };
  const { RiveView } = require(path);
  const source = 'toggle.riv';
  assert.throws(() => RiveView({ source }), /RNQNX_ENABLE_RIVE/);
  enabled = true;
  for (const value of ['../toggle.riv', 'https://demo/test.riv', '', 'wrong.svg', null]) {
    assert.throws(() => RiveView({ source: value }), /filename/);
  }
  assert.throws(() => RiveView({ source, stateMachine: 'A', animation: 'B' }), /Select one/);
  for (const inputs of [[], null, { x: NaN }, { x: Infinity }, { x: 'false' }]) {
    assert.throws(() => RiveView({ source, inputs }), /finite/);
  }
  assert.throws(() => RiveView({ source, trigger: { name: 'go', sequence: -1 } }), /sequence/);
  assert.equal(RiveView({ source, trigger: { name: 'go', sequence: 5 } }).props.triggerSequence, 5);
  const inputs = { Hover: true, amount: 0.5 };
  let ready, error;
  const view = RiveView({
    source,
    inputs,
    paused: true,
    onReady: (e) => (ready = e),
    onError: (e) => (error = e),
  });
  assert.equal(view.type, 'QnxRiveView');
  assert.equal(view.props.paused, true);
  assert.equal(view.props.collapsable, false);
  assert.deepEqual(JSON.parse(view.props.inputsJson), inputs);
  view.props.onRiveReady({ nativeEvent: { scene: 'Example' } });
  view.props.onRiveError({ nativeEvent: { message: 'Rejected' } });
  assert.equal(ready.scene, 'Example');
  assert.equal(error.message, 'Rejected');
  console.log('RiveView prop validation, events and opt-in guard passed.');
} finally {
  Module._load = load;
  delete require.cache[path];
}
