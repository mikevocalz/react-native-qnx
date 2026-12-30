/**
 * BackHandler for QNX.
 *
 * React Native's `BackHandler.js` only re-exports `./BackHandler`, expecting a
 * platform file; without one the import resolves to itself and the export is
 * undefined. QNX desktop targets have no system back gesture or hardware back
 * key, so there the listeners are kept and never called. A host that embeds
 * the app (librnqnx-embed) has a Back control of its own and runs them through
 * `globalThis.__rnqnxHardwareBack`.
 */

'use strict';

function emptyFunction() {}

/** @type {Array<() => boolean | null | undefined | void>} */
const handlers = [];

const BackHandler = {
  exitApp: emptyFunction,
  addEventListener(_eventName, handler) {
    handlers.push(handler);
    return {
      remove() {
        const index = handlers.indexOf(handler);
        if (index !== -1) {
          handlers.splice(index, 1);
        }
      },
    };
  },
};

// A host that mounts the app inside its own window (librnqnx-embed) calls this
// for its Back control. Listeners run newest first; false means none took the
// press and the host backs out of the app itself.
globalThis.__rnqnxHardwareBack = () => {
  for (let index = handlers.length - 1; index >= 0; index -= 1) {
    if (handlers[index]() === true) {
      return true;
    }
  }
  return false;
};

export default BackHandler;
