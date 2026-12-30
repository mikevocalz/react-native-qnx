// SPDX-License-Identifier: MIT
/** One device of the current scan, in {@linkcode BluetoothSnapshot.devices}. */
export interface BluetoothDevice {
  name: string;
  /** Address type and signal as the host words them. */
  detail: string;
}
