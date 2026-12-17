// @ts-nocheck: test harness around untyped Babel and react-test-renderer.
// Host test for the QNX Modal override (packages/react-native-qnx/Libraries/Modal/Modal.js).
// Upstream React Native calls onDismiss only on iOS, so on qnx it never ran.
// This test loads the real override with host elements for the native modal,
// View and ScrollView, and checks what reaches the native modal and when
// onDismiss runs. onShow is emitted by the host (QtModalBridge); its native
// test is tests/native/qt-native-ui/ModalQuickTest.cpp. Not Pi 400 evidence.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import vm from 'node:vm';

const root = process.cwd();
const require = createRequire(import.meta.url);
const React = require('react');
const { act, create } = require('react-test-renderer');
globalThis.IS_REACT_ACT_ENVIRONMENT = true;
globalThis.__DEV__ = false;
const h = React.createElement;

// The babel preset warns on each deep react-native/Libraries import; the QNX
// override uses them on purpose (the QNX resolver maps them).
const warn = console.warn;
console.warn = (message, ...rest) => {
  if (typeof message !== 'string' || !message.startsWith('Deep imports from'))
    warn(message, ...rest);
};

const presetRequire = createRequire(require.resolve('babel-preset-expo'));
const babel = presetRequire('@babel/core');
const rnRoot = path.dirname(require.resolve('react-native/package.json'));
const modalFile = path.join(root, 'packages/react-native-qnx/Libraries/Modal/Modal.js');

const host = (name) => {
  const Component = React.forwardRef((props, ref) => h(name, { ...props, ref }));
  Component.displayName = name;
  return Component;
};
const platform = { OS: 'qnx' };
const ScrollViewStub = Object.assign(host('ScrollView'), { Context: React.createContext(null) });
const stubs = {
  'Libraries/Modal/RCTModalHostViewNativeComponent': { default: host('RCTModalHostView') },
  'Libraries/Components/ScrollView/ScrollView': { default: ScrollViewStub },
  'Libraries/Components/View/View': { default: host('View') },
  'Libraries/ReactNative/AppContainer': { default: ({ children }) => children },
  'Libraries/ReactNative/I18nManager': { default: { getConstants: () => ({ isRTL: false }) } },
  'Libraries/ReactNative/RootTag': { RootTagContext: React.createContext(1) },
  'Libraries/StyleSheet/StyleSheet': { default: { create: (styles) => styles } },
  'Libraries/Utilities/Platform': { default: platform },
  'Libraries/Lists/VirtualizedListContext': {
    VirtualizedListContextResetter: ({ children }) => children,
  },
};

function load(file) {
  const source = babel.transformSync(readFileSync(file, 'utf8'), {
    filename: file,
    babelrc: false,
    configFile: false,
    presets: [presetRequire.resolve('@react-native/babel-preset')],
  }).code;
  const module = { exports: {} };
  const localRequire = (request) => {
    const prefix = 'react-native/';
    if (request.startsWith(prefix)) {
      const key = request.slice(prefix.length);
      if (!stubs[key]) throw new Error(`Modal imports an unstubbed module: ${request}`);
      return { __esModule: true, ...stubs[key] };
    }
    return createRequire(path.join(rnRoot, 'package.json'))(request);
  };
  vm.runInThisContext(
    `(function (exports, require, module, __filename, __dirname) {${source}\n})`,
    { filename: file }
  )(module.exports, localRequire, module, file, path.dirname(file));
  return module.exports;
}

const Modal = load(modalFile).default;
assert.equal(Modal.displayName, 'Modal');

function mount(props) {
  let renderer;
  act(() => {
    renderer = create(h(Modal, props, h('View', { testID: 'content' })));
  });
  const update = (next) =>
    act(() => renderer.update(h(Modal, next, h('View', { testID: 'content' }))));
  const native = () => renderer.root.findAll((node) => node.type === 'RCTModalHostView');
  return { renderer, update, native };
}

// 1. A visible modal mounts the native host view with the content inside, and
// passes the app's onShow and onRequestClose through to it.
{
  const onShow = () => {};
  const onRequestClose = () => {};
  const { native, renderer } = mount({ visible: true, onShow, onRequestClose });
  assert.equal(native().length, 1);
  assert.equal(native()[0].props.onShow, onShow, 'onShow reaches the native modal');
  assert.equal(native()[0].props.onRequestClose, onRequestClose);
  assert.equal(native()[0].props.visible, true);
  assert.ok(renderer.root.findAll((node) => node.props.testID === 'content').length >= 1);
  act(() => renderer.unmount());
}

// 2. Hiding the modal removes the native view in that commit and then calls
// onDismiss once. Showing and hiding again calls it again.
{
  const events = [];
  let nativeCountAtDismiss = -1;
  let current;
  const onDismiss = () => {
    nativeCountAtDismiss = current.native().length;
    events.push('dismiss');
  };
  current = mount({ visible: true, onDismiss });
  assert.deepEqual(events, [], 'mounting visible does not dismiss');
  current.update({ visible: false, onDismiss });
  assert.deepEqual(events, ['dismiss']);
  assert.equal(nativeCountAtDismiss, 0, 'the native modal is gone when onDismiss runs');
  current.update({ visible: false, onDismiss });
  assert.deepEqual(events, ['dismiss'], 'staying hidden does not dismiss again');
  current.update({ visible: true, onDismiss });
  assert.equal(current.native().length, 1, 'shown again');
  current.update({ visible: false, onDismiss });
  assert.deepEqual(events, ['dismiss', 'dismiss']);
  act(() => current.renderer.unmount());
}

// 3. A modal mounted hidden renders nothing and never dismisses.
{
  const events = [];
  const { native, update, renderer } = mount({
    visible: false,
    onDismiss: () => events.push('dismiss'),
  });
  assert.equal(native().length, 0);
  update({ visible: false, onDismiss: () => events.push('dismiss') });
  assert.deepEqual(events, []);
  act(() => renderer.unmount());
}

// 4. On another platform the override keeps upstream behavior: no onDismiss
// from JavaScript outside iOS.
{
  platform.OS = 'android';
  const events = [];
  const { update, renderer } = mount({ visible: true, onDismiss: () => events.push('dismiss') });
  update({ visible: false, onDismiss: () => events.push('dismiss') });
  assert.deepEqual(events, []);
  act(() => renderer.unmount());
  platform.OS = 'qnx';
}

console.log('qnx-modal: onShow passthrough and qnx onDismiss passed');
