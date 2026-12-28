import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

// Inspected RN 0.89.1 standard config/event sources. A dependency change needs
// renewed API inspection, rather than silently assuming these event semantics.
for (const [file, sha256] of [
  [
    'Libraries/NativeComponent/BaseViewConfig.android.js',
    'c9fd9d3b6965eb0c5c40e68a4a841b3360a6e7058f3a89411443549888e7e6fa',
  ],
  [
    'ReactCommon/react/renderer/components/view/BaseViewEventEmitter.cpp',
    'a6a1dc73dd856d92fb6582e41e7bbdb69ba0bb8aaef2dfe0baae67c07abaf6f1',
  ],
]) {
  assert.equal(
    createHash('sha256')
      .update(readFileSync(`node_modules/react-native/${file}`))
      .digest('hex'),
    sha256
  );
}

const source = readFileSync(
  'packages/react-native-qnx/Libraries/NativeComponent/BaseViewConfig.js',
  'utf8'
);
const styles = { opacity: true, color: { process: (/** @type {unknown} */ value) => value } };
const context = vm.createContext({
  module: { exports: {} },
  /** @param {string} specifier */
  require(specifier) {
    assert.equal(specifier, 'react-native/Libraries/Components/View/ReactNativeStyleAttributes');
    return { default: styles };
  },
});
vm.runInContext(source, context);
const config = context.module.exports;
for (const prop of [
  'accessible',
  'accessibilityLabel',
  'accessibilityHint',
  'accessibilityRole',
  'accessibilityState',
  'accessibilityActions',
  'onAccessibilityAction',
  'accessibilityValue',
  'role',
  'accessibilityElementsHidden',
  'importantForAccessibility',
  'accessibilityLiveRegion',
  'onClick',
  'onClickCapture',
]) {
  assert.equal(config.validAttributes[prop], true, `Fabric must admit ${prop}`);
}
assert.equal(
  config.directEventTypes.topAccessibilityAction.registrationName,
  'onAccessibilityAction'
);
assert.equal(config.bubblingEventTypes.topClick.phasedRegistrationNames.bubbled, 'onClick');
assert.equal(config.bubblingEventTypes.topClick.phasedRegistrationNames.captured, 'onClickCapture');
assert.equal(config.validAttributes.style, styles);
assert.equal(config.validAttributes.onResponderGrant, true);
assert.equal(config.directEventTypes.topLayout.registrationName, 'onLayout');
assert.equal(config.directEventTypes.topAccessibilityTap, undefined);
// Core RN expects the structured values unchanged, rather than a bespoke diff
// or serializer. Native adapters still gate interpretation/delivery separately.
const props = {
  accessible: true,
  onClick: () => {},
  accessibilityLabel: 'Synthetic label',
  accessibilityHint: 'Synthetic hint',
  accessibilityRole: 'button',
  accessibilityState: { disabled: true, selected: true, checked: 'mixed' },
  accessibilityActions: [{ name: 'activate', label: 'Synthetic activation' }],
  accessibilityValue: { min: 0, max: 10, now: 4 },
  role: 'slider',
  importantForAccessibility: 'no-hide-descendants',
  accessibilityLiveRegion: 'polite',
};
const admitted = Object.fromEntries(
  Object.entries(props).filter(([name]) => config.validAttributes[name] === true)
);
assert.deepEqual(admitted, props);
assert.equal(admitted.accessibilityState, props.accessibilityState);
assert.equal(admitted.accessibilityActions, props.accessibilityActions);
assert.equal(admitted.accessibilityValue, props.accessibilityValue);
console.log('BaseViewConfig admits standard accessibility props and direct action events.');
