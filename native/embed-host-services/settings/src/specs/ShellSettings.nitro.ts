// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { SettingsSubscription } from '../types/SettingsSubscription';
import type { ShellSettingsPatch } from '../types/ShellSettingsPatch';
import type { ShellSettingsSnapshot } from '../types/ShellSettingsSnapshot';

/**
 * The host shell's own settings: clock, backlight, volume, wheel direction
 * and lock delay. Constructing it throws when the host shares no shell
 * settings.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridShellSettings', include: '"HybridShellSettings.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridShellSettings', include: '"HybridShellSettings.hpp"' },
})
export declare class ShellSettings extends HybridObject {
  constructor();

  /** @throws when the host's answer cannot be read. */
  getSnapshot(): ShellSettingsSnapshot;
  /**
   * Applies and saves the given members, then calls the listeners.
   * @throws `settings/not-saved` when the store refused the write and the old
   *   values still hold, `settings/out-of-range` for a value outside its
   *   documented range.
   */
  update(patch: ShellSettingsPatch): void;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: ShellSettingsSnapshot) => void): SettingsSubscription;
}

export * from '#nitro/ShellSettings';
