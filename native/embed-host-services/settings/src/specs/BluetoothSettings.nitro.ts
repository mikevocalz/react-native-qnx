// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { BluetoothSnapshot } from '../types/BluetoothSnapshot';
import type { SettingsSubscription } from '../types/SettingsSubscription';

/**
 * The host's Bluetooth radio. Scanning only: the host has no pairing call.
 * Constructing it throws when the host shares no Bluetooth settings.
 */
@Apple({
  language: 'c++',
  implementation: {
    className: 'HybridBluetoothSettings',
    include: '"HybridBluetoothSettings.hpp"',
  },
})
@Android({
  language: 'c++',
  implementation: {
    className: 'HybridBluetoothSettings',
    include: '"HybridBluetoothSettings.hpp"',
  },
})
export declare class BluetoothSettings extends HybridObject {
  constructor();

  /** @throws when the host's answer cannot be read. */
  getSnapshot(): BluetoothSnapshot;
  /**
   * Starts a scan; results arrive in {@linkcode BluetoothSnapshot.devices}.
   * @throws `bluetooth/radio-off`, `bluetooth/busy`
   */
  startScan(): void;
  /** Gives the radio back. The last results stay in the snapshot. */
  releaseScan(): void;
  /** Calls `onChanged` with a new snapshot whenever the host reports a change. */
  addOnChangedListener(onChanged: (snapshot: BluetoothSnapshot) => void): SettingsSubscription;
}

export * from '#nitro/BluetoothSettings';
