// SPDX-License-Identifier: MIT
/**
 * A listener registered with an `addOnChangedListener` method, such as
 * {@linkcode ShellSettings.addOnChangedListener}.
 */
export interface SettingsSubscription {
  /** Stops the listener. Calling it again does nothing. */
  remove: () => void;
}
