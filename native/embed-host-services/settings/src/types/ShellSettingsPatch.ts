// SPDX-License-Identifier: MIT
import type { ClockFormat, LockDelay } from './ShellSettingsSnapshot';

/**
 * The settings {@linkcode ShellSettings.update} changes. A member left out
 * keeps its value.
 */
export interface ShellSettingsPatch {
  clockFormat?: ClockFormat;
  /** 0 (dimmest) to 5. */
  brightnessStep?: number;
  /** 0 to 100; 0 mutes. */
  volumePercent?: number;
  isWheelReversed?: boolean;
  lockDelay?: LockDelay;
}
