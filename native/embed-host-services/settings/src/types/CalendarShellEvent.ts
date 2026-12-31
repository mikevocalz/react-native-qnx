// SPDX-License-Identifier: MIT
/**
 * An event saved by the shell's own Calendar page, in
 * {@linkcode CalendarStoreSnapshot.shellEvents}.
 */
export interface CalendarShellEvent {
  /** The day, as `YYYY-MM-DD`. */
  date: string;
  title: string;
}
