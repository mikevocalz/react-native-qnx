// @ts-nocheck: a small CommonJS loader around Babel and react-test-renderer.
//
// Loads the KeyboardAvoidingView a Marathon bundle gets, the way the Marathon
// Metro resolver picks it, and drives it with the keyboard events the Marathon
// host emits (native/platform/linux-host/MarathonKeyboard.hpp). React Native's
// own Keyboard.js, KeyboardAvoidingView.js and the Marathon Platform override
// run unmodified after Babel strips Flow and JSX. View, StyleSheet.compose,
// LayoutAnimation, AccessibilityInfo and NativeEventEmitter are stand-ins:
// NativeEventEmitter forwards to one emitter, as RCTDeviceEventEmitter does.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';

const require = createRequire(import.meta.url);
const { createMarathonResolveRequest } = require('../../packages/metro-config-marathon/src');
const marathon = require('../../packages/react-native-marathon');
const qnx = require('../../packages/react-native-qnx');
const React = require('react');
const TestRenderer = require('react-test-renderer');
const { act } = TestRenderer;
globalThis.IS_REACT_ACT_ENVIRONMENT = true;

const presetRequire = createRequire(require.resolve('babel-preset-expo'));
const babel = presetRequire('@babel/core');
// React Native 0.88's Flow (`keyof`, `component`) needs a Flow-aware parser;
// babel-preset-expo 58.0.31 uses flow-parser's Babel plugin for it.
const plugins = [
  [presetRequire.resolve('flow-parser/babel-plugin'), { parseLangTypes: 'flow' }],
  presetRequire.resolve('@babel/plugin-transform-flow-strip-types'),
  [presetRequire.resolve('@babel/plugin-transform-react-jsx'), { runtime: 'classic' }],
  presetRequire.resolve('@babel/plugin-transform-modules-commonjs'),
];

const rnRoot = path.dirname(require.resolve('react-native/package.json'));
const libraries = path.join(rnRoot, 'Libraries') + path.sep;
const resolveRequest = createMarathonResolveRequest(marathon.OVERRIDES_ROOT, qnx.OVERRIDES_ROOT);

// The device event emitter the host's RCTDeviceEventEmitter.emit reaches.
const listeners = new Map();
const deviceEvents = {
  addListener(name, listener) {
    if (!listeners.has(name)) listeners.set(name, new Set());
    listeners.get(name).add(listener);
    return { remove: () => listeners.get(name)?.delete(listener) };
  },
  emit(name, payload) {
    for (const listener of [...(listeners.get(name) ?? [])]) listener(payload);
  },
};
const layoutAnimations = [];
const View = React.forwardRef((props, ref) => React.createElement('View', { ...props, ref }));
const stubs = new Map([
  ['Components/View/View.js', { __esModule: true, default: View }],
  [
    'StyleSheet/StyleSheet.js',
    {
      __esModule: true,
      default: { compose: (a, b) => (a != null && b != null ? [a, b] : (a ?? b)) },
    },
  ],
  [
    'LayoutAnimation/LayoutAnimation.js',
    {
      __esModule: true,
      default: { configureNext: (config) => layoutAnimations.push(config), Types: {} },
    },
  ],
  [
    'Components/AccessibilityInfo/AccessibilityInfo.js',
    { __esModule: true, default: { prefersCrossFadeTransitions: async () => false } },
  ],
  [
    'EventEmitter/NativeEventEmitter.js',
    {
      __esModule: true,
      default: class NativeEventEmitter {
        addListener(name, listener) {
          return deviceEvents.addListener(name, listener);
        }
      },
    },
  ],
  ['Utilities/dismissKeyboard.js', { __esModule: true, default: () => {} }],
  ['Components/Keyboard/NativeKeyboardObserver.js', { __esModule: true, default: null }],
]);

/** What Metro would resolve `request` from `from` to on the marathon platform. */
function resolve(from, request) {
  let candidate;
  if (request.startsWith('.')) candidate = path.resolve(path.dirname(from), request);
  else if (request.startsWith('react-native/')) candidate = path.join(rnRoot, request.slice(13));
  else return null;
  if (!candidate.endsWith('.js')) candidate += '.js';
  const resolution = resolveRequest(
    { originModulePath: from, resolveRequest: () => ({ type: 'sourceFile', filePath: candidate }) },
    request,
    'marathon'
  );
  return resolution.filePath;
}

const cache = new Map();
function load(filename) {
  if (cache.has(filename)) return cache.get(filename).exports;
  const module = { exports: {} };
  cache.set(filename, module);
  const { code } = babel.transformSync(readFileSync(filename, 'utf8'), {
    babelrc: false,
    configFile: false,
    filename,
    plugins,
  });
  const localRequire = (request) => {
    if (request === 'react') return React;
    const target = resolve(filename, request);
    assert.ok(target, `unexpected import ${request} from ${filename}`);
    if (target.startsWith(libraries)) {
      const stub = stubs.get(target.slice(libraries.length).split(path.sep).join('/'));
      if (stub) return stub;
    }
    assert.ok(existsSync(target), `${request} from ${filename} resolved to missing ${target}`);
    return load(target);
  };
  new Function('module', 'exports', 'require', code)(module, module.exports, localRequire);
  return module.exports;
}

// What an app's `import {KeyboardAvoidingView} from 'react-native'` reaches.
const app = path.join(process.cwd(), 'apps/rn-playground/index.js');
const selected = resolve(app, 'react-native/Libraries/Components/Keyboard/KeyboardAvoidingView');
assert.equal(
  selected,
  path.join(marathon.OVERRIDES_ROOT, 'Components/Keyboard/KeyboardAvoidingView.js'),
  'a Marathon bundle takes the Marathon KeyboardAvoidingView, not the QNX stub'
);
const exported = load(selected);
const KeyboardAvoidingView = exported.default ?? exported;
const Keyboard = load(path.join(libraries, 'Components/Keyboard/Keyboard.js')).default;

// The payloads MarathonKeyboard.hpp sends for a 390 x 785 surface with a
// 300 px keyboard at its bottom, and for the keyboard closing again.
const closed = { screenX: 0, screenY: 785, width: 390, height: 0 };
const open = { screenX: 0, screenY: 485, width: 390, height: 300 };
const shown = {
  startCoordinates: closed,
  endCoordinates: open,
  duration: 0,
  easing: 'keyboard',
  isEventFromThisApp: true,
};
const hidden = { ...shown, startCoordinates: open, endCoordinates: closed };

const settle = async () => {
  for (let i = 0; i < 5; i += 1) await act(async () => {});
};

async function mount(props) {
  let renderer;
  await act(async () => {
    renderer = TestRenderer.create(
      React.createElement(
        KeyboardAvoidingView,
        { testID: 'kav', style: { flex: 1 }, ...props },
        React.createElement('Field')
      )
    );
  });
  const outer = () =>
    renderer.root.findAll((node) => node.props.testID === 'kav' && node.type === 'View')[0];
  await act(async () => {
    outer().props.onLayout?.({
      persist() {},
      nativeEvent: { layout: { x: 0, y: 0, width: 390, height: 785 } },
    });
  });
  await settle();
  return { renderer, outer };
}

const flat = (style) =>
  Array.isArray(style) ? Object.assign({}, ...style.map(flat)) : { ...(style ?? {}) };
const keyboard = async (name, payload) => {
  await act(async () => deviceEvents.emit(name, payload));
  await settle();
};

// padding: the view's bottom padding is the covered height.
{
  const { renderer, outer } = await mount({ behavior: 'padding' });
  assert.equal(flat(outer().props.style).paddingBottom ?? 0, 0, 'no padding before the keyboard');
  await keyboard('keyboardWillShow', shown);
  await keyboard('keyboardDidShow', shown);
  assert.equal(Keyboard.isVisible(), true, 'Keyboard.isVisible() after keyboardDidShow');
  assert.deepEqual(Keyboard.metrics(), open, 'Keyboard.metrics() is the endCoordinates');
  assert.equal(flat(outer().props.style).paddingBottom, 300, 'padding: bottom padding is 300');
  await keyboard('keyboardWillHide', hidden);
  await keyboard('keyboardDidHide', hidden);
  assert.equal(Keyboard.isVisible(), false, 'Keyboard.isVisible() after keyboardDidHide');
  assert.equal(flat(outer().props.style).paddingBottom, 0, 'padding: back to 0 when hidden');
  await act(async () => renderer.unmount());
}

// height: the view shrinks by the covered height and stops flexing.
{
  const { renderer, outer } = await mount({ behavior: 'height' });
  await keyboard('keyboardDidShow', shown);
  const style = flat(outer().props.style);
  assert.equal(style.height, 485, 'height: 785 - 300');
  assert.equal(style.flex, 0, 'height: flex is turned off while the keyboard is up');
  await keyboard('keyboardDidHide', hidden);
  assert.equal(flat(outer().props.style).height, undefined, 'height: restored when hidden');
  await act(async () => renderer.unmount());
}

// position: the content container moves up by the covered height.
{
  const { renderer, outer } = await mount({
    behavior: 'position',
    contentContainerStyle: { backgroundColor: 'red' },
  });
  const inner = () =>
    outer().findAll((node) => node.type === 'View' && node.props.testID !== 'kav')[0];
  await keyboard('keyboardDidShow', shown);
  assert.ok(inner(), 'position: content sits in an inner view');
  const style = flat(inner().props.style);
  assert.equal(style.bottom, 300, 'position: inner view bottom is 300');
  assert.equal(style.backgroundColor, 'red', 'position: contentContainerStyle is applied');
  await keyboard('keyboardDidHide', hidden);
  assert.equal(flat(inner().props.style).bottom, 0, 'position: back to 0');
  await act(async () => renderer.unmount());
}

// keyboardVerticalOffset: the keyboard counts as that much higher.
{
  const { renderer, outer } = await mount({ behavior: 'padding', keyboardVerticalOffset: 40 });
  await keyboard('keyboardDidShow', shown);
  assert.equal(flat(outer().props.style).paddingBottom, 340, 'offset: 300 + 40');
  await keyboard('keyboardDidHide', hidden);
  await act(async () => renderer.unmount());
}

// enabled={false}: no adjustment while the keyboard is up.
{
  const { renderer, outer } = await mount({ behavior: 'padding', enabled: false });
  await keyboard('keyboardDidShow', shown);
  assert.equal(flat(outer().props.style).paddingBottom, 0, 'disabled: no padding');
  await keyboard('keyboardDidHide', hidden);
  await act(async () => renderer.unmount());
}

// A keyboard the shell reports without a rectangle (it resized the window
// instead) covers nothing, and the view does not move.
{
  const { renderer, outer } = await mount({ behavior: 'padding' });
  await keyboard('keyboardDidShow', { ...shown, endCoordinates: closed });
  assert.equal(Keyboard.isVisible(), true, 'an unknown rectangle still counts as shown');
  assert.equal(flat(outer().props.style).paddingBottom, 0, 'an unknown rectangle needs no padding');
  await keyboard('keyboardDidHide', hidden);
  await act(async () => renderer.unmount());
}

assert.deepEqual(layoutAnimations, [], 'duration 0 starts no LayoutAnimation');

// The QNX bundle keeps its stub: the resolver change is Marathon only.
const qnxStub = path.join(qnx.OVERRIDES_ROOT, 'Components/Keyboard/KeyboardAvoidingView.js');
assert.match(readFileSync(qnxStub, 'utf8'), /React\.createElement\(View, viewProps, children\)/);

console.log(
  'Marathon KeyboardAvoidingView: padding, height, position, keyboardVerticalOffset and enabled follow host keyboard events'
);
