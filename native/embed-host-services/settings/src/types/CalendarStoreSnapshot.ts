// SPDX-License-Identifier: MIT
import type { CalendarImport } from './CalendarImport';
import type { CalendarShellEvent } from './CalendarShellEvent';

/** What the host keeps for the calendar app, from {@linkcode CalendarStore.getSnapshot}. */
export interface CalendarStoreSnapshot {
  /**
   * The text the app last saved with {@linkcode CalendarStore.update}; an
   * empty string before its first save.
   */
  document: string;
  /** False while the store is unavailable and a saved document clears on restart. */
  isStoragePersistent: boolean;
  /**
   * Events saved by the shell's own Calendar page, for the app to copy into
   * its document once.
   */
  shellEvents: CalendarShellEvent[];
  /**
   * iCalendar files the shell received for the app, oldest first, at most
   * 4. Each stays until {@linkcode CalendarStore.takeImport} drops it.
   */
  imports: CalendarImport[];
  /** True when {@linkcode CalendarStore.scanCode} can open the shell's code scanner. */
  canScanCodes: boolean;
}
