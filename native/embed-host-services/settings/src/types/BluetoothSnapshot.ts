// SPDX-License-Identifier: MIT
import type { BluetoothDevice } from './BluetoothDevice';
import type { ScanState } from './ScanState';

/** The Bluetooth radio's state, from {@linkcode BluetoothSettings.getSnapshot}. */
export interface BluetoothSnapshot {
  isRadioOn: boolean;
  scan: ScanState;
  /** The last scan's results; they stay after the scan is released. */
  devices: BluetoothDevice[];
}
