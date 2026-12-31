// SPDX-License-Identifier: MIT
import type { CalendarReminder } from './CalendarReminder';

/**
 * What {@linkcode CalendarStore.update} saves. A member left out keeps its
 * value; a patch with neither member saves nothing.
 */
export interface CalendarStorePatch {
  /** The app's whole document, at most 1048576 bytes of UTF-8. */
  document?: string;
  /**
   * Every reminder the host should raise, at most 64. They replace the
   * reminders it held; an empty array clears them.
   */
  reminders?: CalendarReminder[];
}
