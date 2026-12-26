import assert from 'node:assert/strict';
import fs from 'node:fs';
import Module, { createRequire } from 'node:module';
import path from 'node:path';

const require = createRequire(import.meta.url);
/** @type {any} */
const globals = globalThis;
/** @type {any} */
const ModuleInternals = Module;
const marathon = require('../../packages/react-native-marathon');
const libraries = marathon.OVERRIDES_ROOT;

// Libraries that import React Native internals get small stand-ins, because
// those files are Flow source that plain Node cannot load.
const FakeView = (/** @type {unknown} */ props) => props;
class FakeEmitter {
  /** @type {Map<string, Set<(event: unknown) => void>>} */
  listeners = new Map();
  /** @param {string} type @param {(event: unknown) => void} listener */
  addListener(type, listener) {
    const set = this.listeners.get(type) ?? new Set();
    set.add(listener);
    this.listeners.set(type, set);
    return { remove: () => set.delete(listener) };
  }
  /** @param {string} type @param {unknown} event */
  emit(type, event) {
    for (const listener of this.listeners.get(type) ?? []) listener(event);
  }
}
const deviceEvents = new FakeEmitter();
/** @type {Map<string, any>} */
const fakeTurboModules = new Map();
// Stands in for React Native's NativeEventEmitter: counts listeners on the
// native module and listens on the device event emitter, as the real one does.
class FakeNativeEmitter {
  /** @param {any} module */
  constructor(module) {
    this.module = module;
  }
  /** @param {string} type @param {(event: unknown) => void} listener */
  addListener(type, listener) {
    this.module.addListener(type);
    const subscription = deviceEvents.addListener(type, listener);
    return {
      remove: () => {
        subscription.remove();
        this.module.removeListeners(1);
      },
    };
  }
}
const originalLoad = ModuleInternals._load;
ModuleInternals._load = function (/** @type {string} */ request, /** @type {unknown[]} */ ...rest) {
  if (request === 'react-native/Libraries/Components/View/View') return { default: FakeView };
  if (request === 'react-native/Libraries/EventEmitter/RCTDeviceEventEmitter') {
    return { default: deviceEvents };
  }
  if (request === 'react-native/Libraries/vendor/emitter/EventEmitter') {
    return { default: FakeEmitter };
  }
  if (request === 'react-native/Libraries/TurboModule/TurboModuleRegistry') {
    return { get: (/** @type {string} */ name) => fakeTurboModules.get(name) ?? null };
  }
  if (request === 'react-native/Libraries/EventEmitter/NativeEventEmitter') {
    return { default: FakeNativeEmitter };
  }
  return originalLoad.call(this, request, ...rest);
};

/** @param {string} relative */
function fresh(relative) {
  const file = path.join(libraries, relative);
  delete require.cache[require.resolve(file)];
  return require(file);
}

/** @param {() => void} body @returns {string[]} warnings */
function captureWarnings(body) {
  const original = console.warn;
  /** @type {string[]} */
  const warnings = [];
  console.warn = (/** @type {unknown} */ message) => warnings.push(String(message));
  try {
    body();
  } finally {
    console.warn = original;
  }
  return warnings;
}

// ---- StatusBar: records requests, applies nothing, says so once in dev.
globals.__DEV__ = true;
{
  const StatusBar = fresh('Components/StatusBar/StatusBar.js');
  assert.equal(StatusBar.default, StatusBar);
  assert.equal(StatusBar.currentHeight, 0);
  assert.deepEqual(StatusBar.getRequestedState(), {
    hidden: false,
    barStyle: 'default',
    backgroundColor: 'black',
    translucent: false,
    networkActivityIndicatorVisible: false,
  });
  const warnings = captureWarnings(() => {
    StatusBar.setHidden(true);
    StatusBar.setHidden(false);
    StatusBar.setBarStyle('light-content');
  });
  assert.equal(warnings.length, 2, 'one warning per setter, not per call');
  assert.match(warnings[0], /StatusBar\.setHidden .*not applied.*Marathon shell/);
  assert.equal(StatusBar.getRequestedState().barStyle, 'light-content');
  assert.equal(StatusBar.getRequestedState().hidden, false);

  const first = StatusBar.pushStackEntry({ hidden: true });
  const second = StatusBar.pushStackEntry({ barStyle: 'dark-content' });
  assert.equal(StatusBar.getRequestedState().hidden, true);
  assert.equal(StatusBar.getRequestedState().barStyle, 'dark-content');
  const replaced = StatusBar.replaceStackEntry(second, { barStyle: 'default' });
  assert.equal(StatusBar.getRequestedState().barStyle, 'default');
  StatusBar.popStackEntry(replaced);
  StatusBar.popStackEntry(first);
  assert.equal(StatusBar.getRequestedState().hidden, false, 'popped entries stop applying');
  assert.equal(StatusBar.getRequestedState().barStyle, 'light-content');

  globals.__DEV__ = false;
  const quiet = fresh('Components/StatusBar/StatusBar.js');
  assert.deepEqual(
    captureWarnings(() => quiet.setHidden(true)),
    [],
    'no warnings in production'
  );
  globals.__DEV__ = true;

  // Mounted component pushes on mount, replaces on update, pops on unmount.
  const React = require('react');
  /** @type {any} */
  const TestRenderer = require('react-test-renderer');
  globals.IS_REACT_ACT_ENVIRONMENT = true;
  const Fresh = fresh('Components/StatusBar/StatusBar.js');
  /** @type {any} */
  let tree;
  TestRenderer.act(() => {
    tree = TestRenderer.create(React.createElement(Fresh, { hidden: true }));
  });
  assert.equal(tree.toJSON(), null, 'renders nothing');
  assert.equal(Fresh.getRequestedState().hidden, true);
  TestRenderer.act(() => tree.update(React.createElement(Fresh, { hidden: false })));
  assert.equal(Fresh.getRequestedState().hidden, false);
  TestRenderer.act(() => tree.update(React.createElement(Fresh, { barStyle: 'dark-content' })));
  assert.equal(Fresh.getRequestedState().barStyle, 'dark-content');
  TestRenderer.act(() => tree.unmount());
  assert.equal(Fresh.getRequestedState().barStyle, 'default');
}

// ---- KeyboardAvoidingView: React Native's own, not a stub. The layout it
// produces from host keyboard events is checked in
// marathon-keyboard-avoiding-view.test.mjs.
{
  const source = fs.readFileSync(
    path.join(libraries, 'Components/Keyboard/KeyboardAvoidingView.js'),
    'utf8'
  );
  assert.match(
    source,
    /module\.exports = require\('react-native\/Libraries\/Components\/Keyboard\/KeyboardAvoidingView'\);/
  );
  assert.doesNotMatch(source, /createElement\(View/);
}

// ---- Linking: Marathon wording, no QNX wording.
{
  const Linking = fresh('Linking/Linking.js');
  assert.equal(Linking.default, Linking);
  assert.equal(await Linking.getInitialURL(), null);
  assert.equal(await Linking.canOpenURL('https://example.com'), false);
  await assert.rejects(Linking.openURL('https://example.com'), (error) => {
    assert.ok(error instanceof Error);
    assert.match(error.message, /Marathon/);
    assert.doesNotMatch(error.message, /QNX/);
    return true;
  });
  await assert.rejects(Linking.openSettings(), /Marathon/);
  await assert.rejects(Linking.sendIntent(), /Android only/);
  /** @type {string[]} */
  const seen = [];
  const subscription = Linking.addEventListener('url', (/** @type {{url: string}} */ event) =>
    seen.push(event.url)
  );
  Linking._emitURL('marathon://a');
  subscription.remove();
  Linking._emitURL('marathon://b');
  assert.deepEqual(seen, ['marathon://a']);
}

// ---- Linking with the runtime's LinkingManager module.
{
  /** @type {string[]} */
  const calls = [];
  fakeTurboModules.set('LinkingManager', {
    getInitialURL: () => Promise.resolve('photos://asset/7'),
    canOpenURL: () => Promise.resolve(false),
    openURL: () =>
      Promise.reject(Object.assign(new Error('no'), { code: 'E_LINKING_UNSUPPORTED' })),
    openSettings: () => Promise.reject(new Error('no')),
    addListener: (/** @type {string} */ type) => calls.push(`add:${type}`),
    removeListeners: (/** @type {number} */ count) => calls.push(`remove:${count}`),
  });
  try {
    const Linking = fresh('Linking/Linking.js');
    assert.equal(await Linking.getInitialURL(), 'photos://asset/7');
    await assert.rejects(Linking.openURL('https://example.com'), { code: 'E_LINKING_UNSUPPORTED' });
    /** @type {string[]} */
    const seen = [];
    const subscription = Linking.addEventListener('url', (/** @type {{url: string}} */ event) =>
      seen.push(event.url)
    );
    deviceEvents.emit('url', { url: 'photos://asset/8' });
    subscription.remove();
    deviceEvents.emit('url', { url: 'photos://asset/9' });
    assert.deepEqual(seen, ['photos://asset/8']);
    assert.deepEqual(calls, ['add:url', 'remove:1']);
  } finally {
    fakeTurboModules.delete('LinkingManager');
  }
}

// ---- BackHandler: newest listener first, stops at the first handled event.
{
  const BackHandler = fresh('Utilities/BackHandler.js');
  assert.equal(BackHandler.default, BackHandler);
  assert.equal(BackHandler._emitBackPress(), false, 'no listener means not handled');
  /** @type {string[]} */
  const calls = [];
  const a = BackHandler.addEventListener('hardwareBackPress', () => {
    calls.push('a');
    return true;
  });
  const b = BackHandler.addEventListener('hardwareBackPress', () => {
    calls.push('b');
    return false;
  });
  assert.equal(BackHandler._emitBackPress(), true);
  assert.deepEqual(calls, ['b', 'a']);
  b.remove();
  a.remove();
  assert.equal(BackHandler._emitBackPress(), false);
  assert.equal(
    captureWarnings(() => {
      BackHandler.exitApp();
      BackHandler.exitApp();
    }).length,
    1,
    'exitApp without a host function warns once'
  );
}

// ---- BackHandler bridge: the host emits `hardwareBackPress` when the shell's
// XF86Back reaches the window, and exitApp calls the host's exit function.
{
  deviceEvents.listeners.clear();
  const BackHandler = fresh('Utilities/BackHandler.js');
  /** @type {string[]} */
  const calls = [];
  const lower = BackHandler.addEventListener('hardwareBackPress', () => {
    calls.push('lower');
    return true;
  });
  const upper = BackHandler.addEventListener('hardwareBackPress', () => {
    calls.push('upper');
    return false;
  });
  deviceEvents.emit('hardwareBackPress', undefined);
  assert.deepEqual(calls, ['upper', 'lower'], 'device event runs newest first, stops at handled');
  upper.remove();
  deviceEvents.emit('hardwareBackPress', undefined);
  assert.deepEqual(calls, ['upper', 'lower', 'lower']);
  lower.remove();
  calls.length = 0;
  deviceEvents.emit('hardwareBackPress', undefined);
  assert.deepEqual(calls, [], 'no listener: nothing runs and nothing throws');
  assert.equal(deviceEvents.listeners.get('hardwareBackPress')?.size, 1, 'one subscription');

  let exits = 0;
  globals.__rnqnxMarathonExitApp = () => {
    exits += 1;
  };
  assert.equal(captureWarnings(() => BackHandler.exitApp()).length, 0);
  assert.equal(exits, 1, 'exitApp calls the host exit function');
  delete globals.__rnqnxMarathonExitApp;
}

ModuleInternals._load = originalLoad;
console.log('marathon-overrides.test.mjs passed');
