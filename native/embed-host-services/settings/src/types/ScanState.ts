// SPDX-License-Identifier: MIT
/**
 * Where a radio scan stands, in {@linkcode WifiSnapshot.scan} and
 * {@linkcode BluetoothSnapshot.scan}. `idle` before the first scan; `failed`
 * when the radio gave no answer in time.
 */
export type ScanState = 'idle' | 'scanning' | 'results' | 'failed';
