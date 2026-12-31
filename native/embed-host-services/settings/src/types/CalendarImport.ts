// SPDX-License-Identifier: MIT
/** How the shell received a {@linkcode CalendarImport}. */
export type CalendarImportOrigin = 'browser' | 'code';

/**
 * An iCalendar file the shell received for the calendar app, in
 * {@linkcode CalendarStoreSnapshot.imports}. It stays there until the app
 * calls {@linkcode CalendarStore.takeImport}.
 */
export interface CalendarImport {
  /** Names the file to {@linkcode CalendarStore.takeImport}. */
  id: number;
  /** `browser` for a download, `code` for a code the shell's scanner read. */
  origin: CalendarImportOrigin;
  /** The file's name as the shell received it. */
  name: string;
  /** The iCalendar text, at most 1048576 bytes of UTF-8. */
  text: string;
}
