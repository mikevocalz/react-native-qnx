'use strict';

const React = require('react');
const UIManager = require('react-native/Libraries/ReactNative/UIManager').default;
const NativeRive = require('./RiveNativeComponent').default;

function RiveView({
  source,
  animation,
  stateMachine,
  inputs = {},
  trigger,
  onReady,
  onError,
  ...props
}) {
  if (typeof source !== 'string' || !/^[a-zA-Z0-9_-]{1,120}\.riv$/.test(source)) {
    throw new TypeError('RiveView requires a bundled .riv filename.');
  }
  if (animation && stateMachine) throw new TypeError('Select one Rive animation or state machine.');
  if (props.children != null) throw new TypeError('RiveView cannot contain children.');
  if (
    !inputs ||
    typeof inputs !== 'object' ||
    Array.isArray(inputs) ||
    Object.values(inputs).some((value) => typeof value !== 'boolean' && !Number.isFinite(value))
  ) {
    throw new TypeError('Rive inputs must be named booleans or finite numbers.');
  }
  if (
    trigger != null &&
    (typeof trigger.name !== 'string' ||
      !trigger.name ||
      !Number.isInteger(trigger.sequence) ||
      trigger.sequence < 0 ||
      trigger.sequence > 2147483647)
  ) {
    throw new TypeError('Rive triggers need a name and nonnegative int32 sequence.');
  }
  if (!UIManager.hasViewManagerConfig('QnxRiveView')) {
    throw new Error('Build the host with RNQNX_ENABLE_RIVE=ON to use RiveView.');
  }
  return React.createElement(NativeRive, {
    ...props,
    source,
    animation,
    stateMachine,
    triggerName: trigger?.name,
    triggerSequence: trigger?.sequence,
    inputsJson: JSON.stringify(inputs),
    collapsable: false,
    onRiveReady: onReady && ((event) => onReady(event.nativeEvent)),
    onRiveError: onError && ((event) => onError(event.nativeEvent)),
  });
}
module.exports = { RiveView };
