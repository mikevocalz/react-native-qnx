// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { SettingsSubscription } from '../types/SettingsSubscription';
import type { WifiSnapshot } from '../types/WifiSnapshot';

/**
 * The host's Wi-Fi radio: scanning and joining a network. Constructing it
 * throws when the host shares no Wi-Fi settings.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridWifiSettings', include: '"HybridWifiSettings.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridWifiSettings', include: '"HybridWifiSettings.hpp"' },
})
export declare class WifiSettings extends HybridObject {
  constructor();

  /** @throws when the host's answer cannot be read. */
  getSnapshot(): WifiSnapshot;
  /**
   * Starts a scan; results arrive in {@linkcode WifiSnapshot.networks}.
   * @throws `wifi/radio-off`, `wifi/busy`
   */
  startScan(): void;
  /** Gives the radio back. The last results stay in the snapshot. */
  releaseScan(): void;
  /**
   * Joins a network of the current scan. Progress arrives as
   * {@linkcode WifiSnapshot.join}. The passphrase is handed to the host and
   * not kept; pass an empty string for an open network.
   * @throws `wifi/radio-off`, `wifi/busy`, `wifi/network-missing` for an id
   *   that is not in the current scan.
   */
  join(networkId: number, passphrase: string): void;
  /** Stops a join that is still running. */
  cancelJoin(): void;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: WifiSnapshot) => void): SettingsSubscription;
}

export * from '#nitro/WifiSettings';
