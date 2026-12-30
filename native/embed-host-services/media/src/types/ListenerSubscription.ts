// SPDX-License-Identifier: MIT
/**
 * A listener registered with an `addOn...Listener` method, such as
 * {@linkcode MediaLibrary.addOnChangedListener}.
 */
export interface ListenerSubscription {
  /** Stops the listener. Calling it again does nothing. */
  remove: () => void;
}
