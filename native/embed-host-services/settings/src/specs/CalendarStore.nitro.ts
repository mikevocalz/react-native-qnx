// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CalendarStorePatch } from '../types/CalendarStorePatch';
import type { CalendarStoreSnapshot } from '../types/CalendarStoreSnapshot';
import type { SettingsSubscription } from '../types/SettingsSubscription';

/**
 * Where the calendar app keeps its document, how it hands its reminders to
 * the host, and the calendar files the shell received for it. Constructing
 * it throws when the host has no calendar store.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridCalendarStore', include: '"HybridCalendarStore.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridCalendarStore', include: '"HybridCalendarStore.hpp"' },
})
export declare class CalendarStore extends HybridObject {
  constructor();

  /** @throws when the host's answer cannot be read. */
  getSnapshot(): CalendarStoreSnapshot;
  /**
   * Saves the document, the reminders or both, then calls the listeners.
   * The host saves both or neither.
   * @throws `settings/not-saved` when the store refused the write and the
   *   old document and reminders still hold, `settings/out-of-range` for a
   *   document over 1048576 bytes, more than 64 reminders, a title or detail
   *   over 200 characters or an `atMs` that is not a finite number. A patch
   *   out of range is refused before the host sees it.
   */
  update(patch: CalendarStorePatch): void;
  /**
   * Opens the shell's code scanner. A calendar it reads arrives in
   * {@linkcode CalendarStoreSnapshot.imports}.
   * @throws `calendar/no-scanner` when the shell has no code scanner
   *   ({@linkcode CalendarStoreSnapshot.canScanCodes} is false).
   */
  scanCode(): void;
  /**
   * Drops one entry of {@linkcode CalendarStoreSnapshot.imports} once the
   * app has read it.
   * @throws `calendar/missing-import` for an id that is not in the imports.
   */
  takeImport(id: number): void;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: CalendarStoreSnapshot) => void): SettingsSubscription;
}

export * from '#nitro/CalendarStore';
