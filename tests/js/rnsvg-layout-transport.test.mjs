// Exercise the pinned codegen, platform event filter, view-config composition
// and React prop serializer. The native Fabric fixture proves the full path;
// this isolates the platform distinction that an always-true helper hides.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import path from 'node:path';
import vm from 'node:vm';

const require = createRequire(import.meta.url);
const presetRequire = createRequire(require.resolve('babel-preset-expo'));
const babel = presetRequire('@babel/core');
const rnRoot = path.dirname(require.resolve('react-native/package.json'));
const svgRoot = path.dirname(require.resolve('react-native-svg/package.json'));

/** @param {string} file @param {Record<string, any>} dependencies @param {string} platform */
function load(file, dependencies = {}, platform = 'qnx') {
  const transformed = babel.transformSync(readFileSync(file, 'utf8'), {
    babelrc: false,
    configFile: false,
    filename: file,
    presets: [require.resolve('babel-preset-expo')],
    caller: { name: 'metro', platform, isDev: false },
  });
  assert.ok(transformed?.code, `${file} must compile with the pinned preset`);
  const module = { exports: /** @type {any} */ ({}) };
  vm.runInNewContext(transformed.code, {
    module,
    exports: module.exports,
    /** @param {string} name */
    require(name) {
      if (name.startsWith('@babel/runtime/')) return presetRequire(name);
      assert.ok(Object.hasOwn(dependencies, name), `${file}: unexpected dependency ${name}`);
      return dependencies[name];
    },
  });
  return module.exports;
}

// Style conversion is unrelated to event admission. Event filtering,
// generated metadata, config composition and serialization use real sources.
const styles = { opacity: true };
const base = load('packages/react-native-qnx/Libraries/NativeComponent/BaseViewConfig.js', {
  'react-native/Libraries/Components/View/ReactNativeStyleAttributes': { default: styles },
});
const platformBase = load(
  path.join(rnRoot, 'Libraries/NativeComponent/PlatformBaseViewConfig.js'),
  {
    './BaseViewConfig': base,
  }
);
const { createViewConfig } = load(path.join(rnRoot, 'Libraries/NativeComponent/ViewConfig.js'), {
  './PlatformBaseViewConfig': platformBase,
});
const payload = load(
  path.join(
    rnRoot,
    'Libraries/ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload.js'
  ),
  {
    '../../StyleSheet/flattenStyle': load(
      path.join(rnRoot, 'Libraries/StyleSheet/flattenStyle.js')
    ),
    '../../Utilities/differ/deepDiffer': load(
      path.join(rnRoot, 'Libraries/Utilities/differ/deepDiffer.js')
    ),
  }
);

for (const platform of ['qnx', 'android', 'ios']) {
  const ignore = load(
    path.join(rnRoot, 'Libraries/NativeComponent/ViewConfigIgnore.js'),
    { '../Utilities/Platform': { OS: platform } },
    platform
  );
  const handlers = { onSvgLayout: true };
  assert.equal(
    ignore.ConditionallyIgnoredEventHandlers(handlers),
    platform === 'ios' ? handlers : undefined,
    `the real upstream helper must retain its ${platform} behavior`
  );
  const generated = load(
    path.join(svgRoot, 'src/fabric/RectNativeComponent.ts'),
    {
      // The preset lowers codegenNativeComponent to NativeComponentRegistry.get.
      'react-native': {
        NativeComponentRegistry: {
          get: (/** @type {string} */ name) => name,
        },
      },
      'react-native/Libraries/NativeComponent/NativeComponentRegistry': {
        get: (/** @type {string} */ name) => name,
      },
      'react-native/Libraries/NativeComponent/ViewConfigIgnore': ignore,
      // react-native 0.89's babel preset splits the react-native import into the
      // public entry plus this internals entry for the codegen helpers.
      'react-native/unstable-internals-do-not-use': {
        ConditionallyIgnoredEventHandlers: ignore.ConditionallyIgnoredEventHandlers,
        colorAttribute: { process: (/** @type {unknown} */ value) => value },
      },
      'react-native/Libraries/Components/View/ReactNativeStyleAttributes': {},
    },
    platform
  ).__INTERNAL_VIEW_CONFIG;
  assert.equal(generated.directEventTypes.topSvgLayout.registrationName, 'onSvgLayout');
  assert.equal(generated.validAttributes.onSvgLayout, platform === 'ios' ? true : undefined);
  if (platform !== 'qnx') continue;

  const config = createViewConfig(generated);
  const attrs = config.validAttributes;
  const listener = () => {};
  assert.equal(payload.create({ x: 10 }, attrs).onSvgLayout, undefined);
  assert.equal(payload.create({ x: 10, onSvgLayout: listener }, attrs).onSvgLayout, true);
  const moved = payload.diff(
    { x: 10, onSvgLayout: listener },
    { x: 20, onSvgLayout: listener },
    attrs
  );
  assert.equal(moved.x, 20);
  assert.equal(
    moved.onSvgLayout,
    undefined,
    'stable listener is omitted from geometry-only updates'
  );
  assert.equal(payload.diff({ x: 20, onSvgLayout: listener }, { x: 20 }, attrs).onSvgLayout, null);
  assert.equal(payload.diff({ x: 20 }, { x: 20, onSvgLayout: listener }, attrs).onSvgLayout, true);
  assert.equal(payload.create({ onLayout: listener }, attrs).onLayout, true);
  assert.equal(config.directEventTypes.topSvgLayout.registrationName, 'onSvgLayout');
  assert.equal(
    base.directEventTypes.topSvgLayout,
    undefined,
    'the base must not invent SVG event metadata'
  );
  assert.equal(
    base.validAttributes.onLoad,
    undefined,
    'unrelated custom event admission is unchanged'
  );
}

console.log(
  'SVG layout transport: real platform filtering, generated metadata and create/diff lifecycle passed'
);
