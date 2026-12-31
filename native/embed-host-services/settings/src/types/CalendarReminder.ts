// SPDX-License-Identifier: MIT
/**
 * A reminder the host raises at a set time, handed over in
 * {@linkcode CalendarStorePatch.reminders}.
 */
export interface CalendarReminder {
  /** When to raise it, in Unix milliseconds. Must be a finite number. */
  atMs: number;
  /** At most 200 characters. */
  title: string;
  /** At most 200 characters. */
  detail: string;
}
