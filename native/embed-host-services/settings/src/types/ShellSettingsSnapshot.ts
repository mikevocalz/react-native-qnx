// SPDX-License-Identifier: MIT
/** How the shell writes the time. */
export type ClockFormat = '12h' | '24h';

/** How long the screen stays on without input before the shell locks. */
export type LockDelay = '15-seconds' | '30-seconds' | '1-minute' | '2-minutes' | 'never';

/** The shell's own settings, from {@linkcode ShellSettings.getSnapshot}. */
export interface ShellSettingsSnapshot {
  clockFormat: ClockFormat;
  /** Backlight step, 0 (dimmest) to 5. Absent on a board without a backlight control. */
  brightnessStep?: number;
  /** 0 to 100; 0 is muted. */
  volumePercent: number;
  isWheelReversed: boolean;
  lockDelay: LockDelay;
  /** False while the store is unavailable and settings clear on restart. */
  isStoragePersistent: boolean;
  /** Absent when the host has no battery reading. */
  batteryMillivolts?: number;
}
