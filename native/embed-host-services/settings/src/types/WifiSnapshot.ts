// SPDX-License-Identifier: MIT
import type { ScanState } from './ScanState';
import type { WifiNetwork } from './WifiNetwork';

/** How the last {@linkcode WifiSettings.join} went. */
export type WifiJoinState = 'idle' | 'joining' | 'joined' | 'wrong-passphrase' | 'failed';

/** The Wi-Fi radio's state, from {@linkcode WifiSettings.getSnapshot}. */
export interface WifiSnapshot {
  isRadioOn: boolean;
  scan: ScanState;
  /** The last scan's results; they stay after the scan is released. */
  networks: WifiNetwork[];
  /** The network in use. Absent when not connected. */
  connectedName?: string;
  join: WifiJoinState;
}
