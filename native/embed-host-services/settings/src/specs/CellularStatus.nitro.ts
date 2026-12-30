// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CellularSnapshot } from '../types/CellularSnapshot';
import type { SettingsSubscription } from '../types/SettingsSubscription';

/**
 * The host's modem, read only. Constructing it throws when the host shares
 * no cellular status.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridCellularStatus', include: '"HybridCellularStatus.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridCellularStatus', include: '"HybridCellularStatus.hpp"' },
})
export declare class CellularStatus extends HybridObject {
  constructor();

  /** @throws when the host's answer cannot be read. */
  getSnapshot(): CellularSnapshot;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: CellularSnapshot) => void): SettingsSubscription;
}

export * from '#nitro/CellularStatus';
