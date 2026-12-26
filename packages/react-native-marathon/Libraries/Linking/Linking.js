/**
 * `Linking` for Marathon.
 *
 * The runtime's LinkingManager module (vnext/src/runtime/QnxLinkingModule.cpp)
 * supplies the launch URL and emits a `url` event for each URL the running
 * app is handed: through QtReactHost::deliverURL, or by a second launch of the
 * same app that forwards its URL over the one-instance socket. `canOpenURL`
 * resolves false and `openURL` / `openSettings` reject with code
 * `E_LINKING_UNSUPPORTED`. The shell has a D-Bus route for `marathon://` URLs
 * only and no http handler of its own, so there is no general contract to
 * bridge for opening other apps; see docs/marathon/SHELL_CONTRACTS.md
 * (Marathon-Shell source read 2026-11-20).
 *
 * On a runtime without the module this keeps the earlier answers: no launch
 * URL, no events, and Marathon-specific rejections.
 */
'use strict';

const EventEmitter = require('react-native/Libraries/vendor/emitter/EventEmitter').default;
const NativeEventEmitter =
  require('react-native/Libraries/EventEmitter/NativeEventEmitter').default;
const TurboModuleRegistry = require('react-native/Libraries/TurboModule/TurboModuleRegistry');

const NativeLinking = TurboModuleRegistry.get('LinkingManager');
const emitter = NativeLinking ? new NativeEventEmitter(NativeLinking) : new EventEmitter();

function unsupported(message) {
  const error = new Error(message);
  error.code = 'E_LINKING_UNSUPPORTED';
  return Promise.reject(error);
}

const Linking = {
  addEventListener(type, listener) {
    return emitter.addListener(type, listener);
  },
  /** Test hook for runtimes without the module: deliver a `url` event. */
  _emitURL(url) {
    if (!NativeLinking) emitter.emit('url', { url });
  },
  getInitialURL() {
    return NativeLinking ? NativeLinking.getInitialURL() : Promise.resolve(null);
  },
  canOpenURL(url) {
    return NativeLinking ? NativeLinking.canOpenURL(url) : Promise.resolve(false);
  },
  openURL(url) {
    return NativeLinking
      ? NativeLinking.openURL(url)
      : unsupported(`Linking.openURL is not available on Marathon (${url}).`);
  },
  openSettings() {
    return NativeLinking
      ? NativeLinking.openSettings()
      : unsupported('Linking.openSettings is not available on Marathon.');
  },
  sendIntent() {
    return Promise.reject(new Error('Linking.sendIntent is Android only.'));
  },
};

module.exports = Linking;
module.exports.default = Linking;
