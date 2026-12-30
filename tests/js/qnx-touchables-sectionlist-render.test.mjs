// @ts-nocheck: test harness around untyped Babel and react-test-renderer.
// Host test: drives TouchableHighlight, TouchableWithoutFeedback and
// VirtualizedSectionList through the real public entry (PublicAPI.js), the real
// upstream react-native@0.88.1 modules behind it (Pressability included) and the
// real @react-native/virtualized-lists package. Only native leaves are replaced
// by host elements, as in qnx-public-entry-render.test.mjs. Touches and scroll
// events are synthetic nativeEvent payloads handed to the props the components
// put on their host elements. This is host evidence of component behavior; it
// is not QNX VM or Pi evidence.
import assert from 'node:assert/strict';
import { existsSync, readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import vm from 'node:vm';

const root = process.cwd();
const require = createRequire(import.meta.url);
const React = require('react');
const { act, create } = require('react-test-renderer');
globalThis.IS_REACT_ACT_ENVIRONMENT = true;
globalThis.__DEV__ = true; // Metro defines this global for every bundle.

const rnRoot = path.dirname(require.resolve('react-native/package.json'));
const presetRequire = createRequire(require.resolve('babel-preset-expo'));
const babel = presetRequire('@babel/core');
const overridesRoot = path.join(root, 'packages/react-native-qnx/Libraries');
const publicApiPath = path.join(overridesRoot, 'ReactNative/PublicAPI.js');
const h = React.createElement;

// Same filter as qnx-public-entry-render.test.mjs: drop only the deep-import
// warning that @react-native/babel-preset compiles into react-native/Libraries.
const warn = console.warn;
console.warn = (message, ...rest) => {
  if (typeof message !== 'string' || !message.startsWith('Deep imports from'))
    warn(message, ...rest);
};

const host = (name) => {
  const Component = React.forwardRef((props, ref) => h(name, { ...props, ref }));
  Component.displayName = name;
  return Component;
};
const flatten = (style) =>
  Array.isArray(style)
    ? Object.assign({}, ...style.map(flatten))
    : style && typeof style === 'object'
      ? { ...style }
      : {};
// isTV is false as in packages/react-native-qnx/Libraries/Utilities/Platform.js;
// TouchableHighlight reads it to decide when the underlay shows.
const Platform = {
  OS: 'qnx',
  isTV: false,
  select: (spec) => ('qnx' in spec ? spec.qnx : spec.default),
  constants: {},
};
const StyleSheet = {
  create: (styles) => styles,
  flatten,
  compose: (a, b) => (a != null && b != null ? [a, b] : a != null ? a : b),
  hairlineWidth: 1,
  absoluteFill: { position: 'absolute', left: 0, right: 0, top: 0, bottom: 0 },
  absoluteFillObject: { position: 'absolute', left: 0, right: 0, top: 0, bottom: 0 },
};
const nativeLeaves = {
  'Components/View/View': { default: host('View') },
  'Text/Text': { default: host('Text') },
  'Image/Image': { default: host('Image') },
  // Upstream ScrollView exposes a Context that VirtualizedList consumes.
  'Components/ScrollView/ScrollView': {
    default: Object.assign(host('ScrollView'), { Context: React.createContext(null) }),
  },
  'Utilities/Platform': { default: Platform },
  'StyleSheet/StyleSheet': { default: StyleSheet },
  'ReactNative/I18nManager': { default: { isRTL: false, getConstants: () => ({ isRTL: false }) } },
  // Pressability imports these native modules. UIManager.measure is only used
  // when the responder is a numeric tag; here the responder is a host instance
  // with its own measure(). SoundManager is only called on android.
  'ReactNative/UIManager': {
    default: {
      measure: () => {
        throw new Error('UIManager.measure is not expected: responder is a host instance');
      },
    },
  },
  // The real ReactNativeFeatureFlags JS runs; its native module is absent here
  // (TurboModuleRegistry.get returns null), so every flag takes its JS default.
  // Pressability reads shouldPressibilityUseW3CPointerEventsForHover (false).
  '../src/private/featureflags/specs/NativeReactNativeFeatureFlags': { default: null },
  'Components/Sound/SoundManager': {
    default: {
      playTouchSound: () => {
        throw new Error('SoundManager is android-only');
      },
    },
  },
};

const cache = new Map();
const compiled = new Map();
function compile(file) {
  if (file === publicApiPath) return readFileSync(file, 'utf8'); // plain CommonJS
  if (!compiled.has(file)) {
    const out = babel.transformSync(readFileSync(file, 'utf8'), {
      filename: file,
      babelrc: false,
      configFile: false,
      presets: [presetRequire.resolve('@react-native/babel-preset')],
    });
    compiled.set(file, out.code);
  }
  return compiled.get(file);
}
function resolveRequest(request, fromFile) {
  if (request === 'react-native') return publicApiPath;
  const prefix = 'react-native/Libraries/';
  if (request.startsWith(prefix)) {
    const relative = request.slice(prefix.length);
    // The QNX resolver substitutes an override when one exists at this path.
    const override = path.join(overridesRoot, `${relative}.js`);
    return existsSync(override) ? override : path.join(rnRoot, 'Libraries', `${relative}.js`);
  }
  if (request.startsWith('.')) {
    const base = path.resolve(path.dirname(fromFile), request);
    const file =
      base.endsWith('.js') && existsSync(base)
        ? base
        : existsSync(`${base}.js`)
          ? `${base}.js`
          : path.join(base, 'index.js');
    // Same substitution as the QNX resolver, for files under react-native/Libraries.
    const libraries = path.join(rnRoot, 'Libraries') + path.sep;
    if (!file.startsWith(libraries)) return file;
    const override = path.join(overridesRoot, file.slice(libraries.length));
    return existsSync(override) ? override : file;
  }
  return null;
}
function load(file) {
  if (cache.has(file)) return cache.get(file).exports;
  const module = { exports: {} };
  cache.set(file, module);
  const localRequire = (request) => {
    // virtualized-lists reads three JS feature flags. All default to false in
    // react-native@0.89.1 (src/private/featureflags/ReactNativeFeatureFlagsBase.js).
    if (request === 'react-native/react-private-interface') {
      return {
        ReactNativeFeatureFlags: {
          deferFlatListFocusChangeRenderUpdate: () => false,
          fixCrossOrientationNestedListViewability: () => false,
          fixVirtualizeListCollapseWindowSize: () => false,
        },
      };
    }
    const resolved = resolveRequest(request, file);
    if (resolved) {
      const libraries = resolved.startsWith(overridesRoot)
        ? overridesRoot
        : path.join(rnRoot, 'Libraries');
      const key = path.relative(libraries, resolved).replace(/\.js$/, '');
      if (nativeLeaves[key]) return { __esModule: true, ...nativeLeaves[key] };
      return load(resolved);
    }
    // @react-native/virtualized-lists ships Flow sources; everything else
    // (react, invariant, memoize-one, ...) is plain CommonJS.
    const external = createRequire(file).resolve(request);
    return external.includes(`${path.sep}@react-native${path.sep}virtualized-lists${path.sep}`)
      ? load(external)
      : createRequire(file)(request);
  };
  const wrapper = vm.runInThisContext(
    `(function (exports, require, module, __filename, __dirname) {${compile(file)}\n})`,
    { filename: file }
  );
  wrapper(module.exports, localRequire, module, file, path.dirname(file));
  return module.exports;
}

const api = load(publicApiPath);
const backing = (name) =>
  load(resolveRequest(`react-native/Libraries/${name}`, publicApiPath)).default;

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));
// VirtualizedList renders in batches: a render schedules the next window
// update on a timer (updateCellsBatchingPeriod, 50 ms by default). Each pass
// lets React commit, then lets the timer run.
const settle = async (passes = 3) => {
  for (let pass = 0; pass < passes; pass++) await act(async () => sleep(60));
};
const findAll = (renderer, type) => renderer.root.findAll((node) => node.type === type);
const texts = (renderer) =>
  findAll(renderer, 'Text').map((node) => [node.props.children].flat().join(''));

// Host instances. Pressability measures the responder through
// event.currentTarget.measure(); VirtualizedList scrolls through the host
// ScrollView ref's scrollTo(). Both are native methods, so each host element
// gets a node with those methods that records the calls.
const scrollToCalls = [];
const measureCalls = [];
const RECT = { x: 0, y: 0, width: 100, height: 40, pageX: 10, pageY: 20 };
function createNodeMock(element) {
  const node = { type: element.type, testID: element.props.testID };
  node.measure = (callback) => {
    measureCalls.push(node.testID ?? node.type);
    callback(RECT.x, RECT.y, RECT.width, RECT.height, RECT.pageX, RECT.pageY);
  };
  if (element.type === 'ScrollView') node.scrollTo = (params) => scrollToCalls.push(params);
  return node;
}
function render(element) {
  let renderer;
  act(() => {
    renderer = create(element, { createNodeMock });
  });
  return renderer;
}

// A touch the way the React Native responder system hands it to a host
// element's responder props: GestureResponderEvent with nativeEvent touches.
let clock = 1000;
function touchEvent(target, { pageX = 50, pageY = 40, released = false } = {}) {
  clock += 16;
  const touch = {
    identifier: 1,
    locationX: pageX - RECT.pageX,
    locationY: pageY - RECT.pageY,
    pageX,
    pageY,
    target: 1,
    timestamp: clock,
  };
  return {
    nativeEvent: { ...touch, touches: released ? [] : [touch], changedTouches: [touch] },
    currentTarget: target,
    target,
    timeStamp: clock,
    persist() {},
    stopPropagation() {},
  };
}
// One press: grant, then release, as the responder system calls them.
function press(hostNode, target, release = true) {
  act(() => {
    assert.equal(hostNode.props.onStartShouldSetResponder(), true, 'touchable claims responder');
    hostNode.props.onResponderGrant(touchEvent(target));
  });
  if (release) act(() => hostNode.props.onResponderRelease(touchEvent(target, { released: true })));
}

// 0. Each component is the default export of the upstream module the QNX
// resolver picks (no QNX override exists for any of the three).
for (const [name, modulePath] of Object.entries({
  TouchableHighlight: 'Components/Touchable/TouchableHighlight',
  TouchableWithoutFeedback: 'Components/Touchable/TouchableWithoutFeedback',
  VirtualizedSectionList: 'Lists/VirtualizedSectionList',
})) {
  assert.ok(api[name], `${name} is exported by the public entry`);
  assert.equal(api[name], backing(modulePath), `${name} is the backing module's default export`);
  assert.ok(
    !existsSync(path.join(overridesRoot, `${modulePath}.js`)),
    `${name} has no QNX override`
  );
}

// 1. TouchableHighlight.
{
  const events = [];
  const record = (name) => () => events.push(name);
  const handlers = {
    onPressIn: record('pressIn'),
    onPressOut: record('pressOut'),
    onPress: record('press'),
    onShowUnderlay: record('showUnderlay'),
    onHideUnderlay: record('hideUnderlay'),
  };
  const renderer = render(
    h(
      api.TouchableHighlight,
      {
        ...handlers,
        testID: 'th',
        underlayColor: '#123456',
        activeOpacity: 0.4,
        style: { padding: 4 },
      },
      h(api.View, { testID: 'th-child', style: { height: 40 } })
    )
  );
  const outer = () => renderer.root.find((n) => n.type === 'View' && n.props.testID === 'th');
  const child = () => renderer.root.find((n) => n.type === 'View' && n.props.testID === 'th-child');
  const target = outer().instance;
  assert.equal(target.testID, 'th', 'host View instance comes from createNodeMock');

  // Idle: no underlay color, child at full opacity.
  assert.equal(flatten(outer().props.style).backgroundColor, undefined);
  assert.equal(flatten(outer().props.style).padding, 4);
  assert.equal(flatten(child().props.style).opacity, undefined);
  assert.equal(outer().props.accessible, true);
  assert.equal(outer().props.focusable, true);

  // Pressed: underlay color on the host View, activeOpacity on the child.
  press(outer(), target, false);
  assert.deepEqual(events, ['showUnderlay', 'pressIn']);
  assert.equal(flatten(outer().props.style).backgroundColor, '#123456', 'underlay while pressed');
  assert.equal(flatten(outer().props.style).padding, 4, 'own style kept while pressed');
  assert.equal(flatten(child().props.style).opacity, 0.4, 'activeOpacity while pressed');
  assert.equal(flatten(child().props.style).height, 40, 'child style kept while pressed');
  // Pressability measures the responder on grant and again on activation.
  assert.deepEqual(measureCalls, ['th', 'th'], 'press-in measures the responder region');

  // Release: press-out, press, and the underlay comes off after delayPressOut (0).
  act(() => outer().props.onResponderRelease(touchEvent(target, { released: true })));
  assert.deepEqual(events, [
    'showUnderlay',
    'pressIn',
    'hideUnderlay',
    'pressOut',
    'showUnderlay',
    'press',
  ]);
  await act(async () => sleep(10));
  assert.deepEqual(events.slice(6), ['hideUnderlay'], 'underlay hidden after the press');
  assert.equal(flatten(outer().props.style).backgroundColor, undefined, 'underlay removed');
  assert.equal(flatten(child().props.style).opacity, undefined, 'opacity restored');

  // Dragging out of the press rect (measured rect plus the default retention
  // offsets) ends the press without onPress.
  events.length = 0;
  press(outer(), target, false);
  act(() => outer().props.onResponderMove(touchEvent(target, { pageX: 400, pageY: 400 })));
  act(() => outer().props.onResponderRelease(touchEvent(target, { released: true })));
  await act(async () => sleep(10));
  assert.deepEqual(events, ['showUnderlay', 'pressIn', 'hideUnderlay', 'pressOut']);
}

// 1b. TouchableHighlight long press: onLongPress after delayLongPress, and the
// release that follows does not also fire onPress.
{
  const events = [];
  const record = (name) => () => events.push(name);
  const renderer = render(
    h(
      api.TouchableHighlight,
      {
        testID: 'th-long',
        delayLongPress: 30,
        onPressIn: record('pressIn'),
        onPressOut: record('pressOut'),
        onPress: record('press'),
        onLongPress: record('longPress'),
      },
      h(api.View, null)
    )
  );
  const outer = () => renderer.root.find((n) => n.type === 'View' && n.props.testID === 'th-long');
  const target = outer().instance;
  press(outer(), target, false);
  await act(async () => sleep(10));
  assert.deepEqual(events, ['pressIn'], 'no long press before delayLongPress');
  // Without underlayColor the underlay is black, and activeOpacity defaults to 0.85.
  assert.equal(flatten(outer().props.style).backgroundColor, 'black');
  assert.equal(flatten(outer().props.children[0].props.style).opacity, 0.85);
  await act(async () => sleep(60));
  assert.deepEqual(events, ['pressIn', 'longPress']);
  act(() => outer().props.onResponderRelease(touchEvent(target, { released: true })));
  assert.deepEqual(events, ['pressIn', 'longPress', 'pressOut'], 'long press suppresses onPress');
  assert.equal(flatten(outer().props.style).backgroundColor, undefined, 'underlay removed');
}

// 1c. TouchableHighlight disabled: the responder is refused, so no press starts;
// an accessibility click does not press either.
{
  const events = [];
  const renderer = render(
    h(
      api.TouchableHighlight,
      {
        testID: 'th-off',
        disabled: true,
        onPress: () => events.push('press'),
        onPressIn: () => events.push('pressIn'),
      },
      h(api.View, null)
    )
  );
  const outer = renderer.root.find((n) => n.type === 'View' && n.props.testID === 'th-off');
  assert.equal(outer.props.onStartShouldSetResponder(), false, 'disabled refuses the responder');
  assert.equal(outer.props.accessibilityState?.disabled, true);
  assert.equal(outer.props.focusable, false);
  const click = touchEvent(outer.instance, { released: true });
  act(() => outer.props.onClick(click));
  assert.deepEqual(events, []);
  assert.equal(flatten(outer.props.style).backgroundColor, undefined, 'no underlay');
}

// 2. TouchableWithoutFeedback.
{
  const events = [];
  const record = (name) => () => events.push(name);
  const renderer = render(
    h(
      api.TouchableWithoutFeedback,
      {
        testID: 'twf',
        onPressIn: record('pressIn'),
        onPressOut: record('pressOut'),
        onPress: record('press'),
      },
      h(api.View, { style: { height: 40 }, nativeID: 'kept' }, h(api.Text, null, 'tap'))
    )
  );
  // No wrapper: the root host element is the child View, carrying the
  // responder props and the passthrough testID.
  const json = renderer.toJSON();
  assert.equal(json.type, 'View');
  assert.equal(json.props.testID, 'twf');
  assert.equal(json.props.nativeID, undefined, 'nativeID comes from the touchable props');
  assert.equal(flatten(json.props.style).height, 40, 'child style kept');
  for (const prop of [
    'onStartShouldSetResponder',
    'onResponderGrant',
    'onResponderMove',
    'onResponderRelease',
    'onResponderTerminate',
    'onResponderTerminationRequest',
    'onClick',
  ]) {
    assert.equal(typeof json.props[prop], 'function', `child View has ${prop}`);
  }
  assert.equal(findAll(renderer, 'View').length, 1, 'exactly one View: no wrapper');
  assert.deepEqual(texts(renderer), ['tap']);

  const node = renderer.root.find((n) => n.type === 'View');
  const target = node.instance;
  press(node, target);
  assert.deepEqual(events, ['pressIn', 'pressOut', 'press']);

  // Long press.
  events.length = 0;
  const long = render(
    h(
      api.TouchableWithoutFeedback,
      {
        delayLongPress: 30,
        onPressIn: record('pressIn'),
        onPressOut: record('pressOut'),
        onPress: record('press'),
        onLongPress: record('longPress'),
      },
      h(api.View, null)
    )
  );
  const longNode = long.root.find((n) => n.type === 'View');
  press(longNode, longNode.instance, false);
  await act(async () => sleep(80));
  act(() => longNode.props.onResponderRelease(touchEvent(longNode.instance, { released: true })));
  assert.deepEqual(events, ['pressIn', 'longPress', 'pressOut']);

  // Disabled.
  events.length = 0;
  const off = render(
    h(
      api.TouchableWithoutFeedback,
      { disabled: true, onPress: record('press'), onPressIn: record('pressIn') },
      h(api.View, null)
    )
  );
  const offNode = off.root.find((n) => n.type === 'View');
  assert.equal(offNode.props.onStartShouldSetResponder(), false, 'disabled refuses the responder');
  assert.equal(offNode.props.accessibilityState?.disabled, true);
  assert.equal(offNode.props.focusable, false);
  act(() => offNode.props.onClick(touchEvent(offNode.instance, { released: true })));
  assert.deepEqual(events, []);
}

// 3. VirtualizedSectionList: 12 sections of 25 rows, fixed layout. The flat
// index the list uses has a header and a footer cell around each section.
{
  const SECTIONS = 12;
  const ROWS = 25;
  const HEADER = 30;
  const ROW = 50;
  const FOOTER = 0;
  const sections = Array.from({ length: SECTIONS }, (_, s) => ({
    key: `s${s}`,
    title: `Section ${s}`,
    data: Array.from({ length: ROWS }, (_, r) => ({ id: `r${s}-${r}` })),
  }));
  const cellLengths = [];
  for (let s = 0; s < SECTIONS; s++) {
    cellLengths.push(HEADER, ...Array(ROWS).fill(ROW), FOOTER);
  }
  const cellOffsets = cellLengths.map((_, i) => cellLengths.slice(0, i).reduce((a, b) => a + b, 0));
  const contentHeight = cellLengths.reduce((a, b) => a + b, 0);
  const getItemLayout = (_data, index) => ({
    length: cellLengths[index],
    offset: cellOffsets[index],
    index,
  });
  const viewable = [];
  const listRef = React.createRef();
  const renderList = (extra) =>
    render(
      h(api.VirtualizedSectionList, {
        ref: listRef,
        sections,
        getItemCount: (items) => items.length,
        getItem: (items, index) => items[index],
        keyExtractor: (item) => item.id,
        getItemLayout,
        initialNumToRender: 10,
        windowSize: 3,
        maxToRenderPerBatch: 1000,
        viewabilityConfig: { itemVisiblePercentThreshold: 50 },
        onViewableItemsChanged: ({ viewableItems, changed }) =>
          viewable.push({
            viewable: viewableItems.map((t) => `${t.section.key}:${t.index ?? 'header'}`),
            changed: changed.map((t) => `${t.section.key}:${t.index ?? 'header'}:${t.isViewable}`),
          }),
        renderItem: ({ item }) => h(api.Text, null, item.id),
        renderSectionHeader: ({ section }) => h(api.Text, null, `header ${section.key}`),
        ...extra,
      })
    );
  const renderer = renderList({ stickySectionHeadersEnabled: true });
  const scrollView = () => findAll(renderer, 'ScrollView')[0];

  // Initial window: initialNumToRender cells (header + 9 rows), nothing else.
  assert.deepEqual(texts(renderer), [
    'header s0',
    ...Array.from({ length: 9 }, (_, r) => `r0-${r}`),
  ]);
  assert.deepEqual(scrollView().props.stickyHeaderIndices, [0], 'sticky header: rendered cell 0');
  assert.deepEqual(viewable, [], 'no viewability before layout');

  // Layout and content size, as the host ScrollView reports them.
  const VIEWPORT = 600;
  await act(async () => {
    scrollView().props.onLayout({
      nativeEvent: { layout: { x: 0, y: 0, width: 400, height: VIEWPORT } },
    });
    scrollView().props.onContentSizeChange(400, contentHeight);
  });
  await settle();
  // windowSize 3 renders one viewport above and below: offsets 0..1200.
  const atTop = texts(renderer);
  assert.equal(atTop[0], 'header s0');
  assert.ok(atTop.includes('r0-20'), 'window filled to cover the next viewport');
  assert.ok(!atTop.includes('header s3'), `window stays bounded, got ${atTop.length} cells`);
  // Viewable at offset 0, 600 tall, 50% threshold: header (0-30) and rows
  // 0..10 (row 11 spans 580-630, 40% visible).
  assert.deepEqual(viewable.at(-1).viewable, [
    's0:header',
    ...Array.from({ length: 11 }, (_, r) => `s0:${r}`),
  ]);

  // Scroll to the start of section 5 (offset 5 * 1280).
  const sectionLength = HEADER + ROWS * ROW + FOOTER;
  const offset = 5 * sectionLength;
  viewable.length = 0;
  await act(async () => {
    scrollView().props.onScroll({
      timeStamp: 5000,
      nativeEvent: {
        contentOffset: { x: 0, y: offset },
        contentSize: { width: 400, height: contentHeight },
        layoutMeasurement: { width: 400, height: VIEWPORT },
        zoomScale: 1,
      },
    });
  });
  await settle();
  const scrolled = texts(renderer);
  assert.ok(scrolled.includes('header s5'), 'section 5 header mounted');
  assert.ok(scrolled.includes('r5-10'), 'section 5 rows mounted');
  assert.ok(!scrolled.includes('r0-20'), 'rows far above the window unmounted');
  assert.ok(!scrolled.includes('r8-0'), 'rows far below the window not mounted');
  // Two callbacks. The scroll event is evaluated against the cells rendered at
  // that moment (section 0 only), so first everything in section 0 leaves; once
  // the window moves, section 5's header and rows 0..10 enter.
  const s0 = ['s0:header', ...Array.from({ length: 11 }, (_, r) => `s0:${r}`)];
  const s5 = ['s5:header', ...Array.from({ length: 11 }, (_, r) => `s5:${r}`)];
  assert.deepEqual(viewable, [
    { viewable: [], changed: s0.map((key) => `${key}:false`) },
    { viewable: s5, changed: s5.map((key) => `${key}:true`) },
  ]);

  // Upstream keeps two regions mounted outside the window: the first
  // initialNumToRender cells, and the last header above the window (s4) so it
  // can stay pinned.
  assert.ok(scrolled.includes('r0-8') && !scrolled.includes('r0-9'), 'initial cells kept');
  assert.ok(scrolled.includes('header s4') && !scrolled.includes('r4-0'), 's4 header kept');

  // Sticky headers: the ScrollView gets the positions, among its children
  // (cells and spacer Views), of the header cells.
  const children = [scrollView().props.children].flat(Infinity).filter(Boolean);
  const headerKeys = children
    .map((child, position) => [String(child.key), position])
    .filter(([key]) => key.endsWith(':header'));
  assert.deepEqual(
    headerKeys.map(([key]) => key),
    ['s0:header', 's4:header', 's5:header']
  );
  assert.deepEqual(
    scrollView().props.stickyHeaderIndices,
    headerKeys.map(([, position]) => position)
  );

  // scrollToLocation counts itemIndex as the data row, as upstream does: flat
  // index = itemIndex + 1 (the header cell) + 27 per earlier section, so
  // itemIndex 4 is row 4 and the header itself is not addressable. With sticky
  // headers it subtracts the header length so the pinned header does not cover
  // the target.
  scrollToCalls.length = 0;
  act(() => listRef.current.scrollToLocation({ sectionIndex: 3, itemIndex: 4, animated: false }));
  const headerOffset = 3 * sectionLength;
  const targetOffset = headerOffset + HEADER + 4 * ROW;
  assert.deepEqual(scrollToCalls, [{ animated: false, y: targetOffset - HEADER }]);
  scrollToCalls.length = 0;
  act(() => listRef.current.scrollToLocation({ sectionIndex: 3, itemIndex: 0, animated: false }));
  assert.deepEqual(scrollToCalls, [{ animated: false, y: headerOffset }], 'itemIndex 0: row 0');

  // Without sticky headers: no stickyHeaderIndices, and no header subtraction.
  const plain = renderList({ ref: listRef });
  const plainScroll = findAll(plain, 'ScrollView')[0];
  assert.equal(plainScroll.props.stickyHeaderIndices?.length ?? 0, 0);
  scrollToCalls.length = 0;
  act(() => listRef.current.scrollToLocation({ sectionIndex: 3, itemIndex: 4, animated: true }));
  assert.deepEqual(scrollToCalls, [{ animated: true, y: targetOffset }]);
}

console.log(
  'TouchableHighlight, TouchableWithoutFeedback and VirtualizedSectionList behave through the public entry (host test renderer only)'
);
