// SPDX-License-Identifier: MIT
/** One network of the current scan, in {@linkcode WifiSnapshot.networks}. */
export interface WifiNetwork {
  /** Names the network to {@linkcode WifiSettings.join}. Valid until the next scan replaces the list. */
  id: number;
  name: string;
  /** Band, security and signal as the host words them. */
  detail: string;
  /** False for a security mode the radio cannot join. */
  isJoinable: boolean;
  isSecured: boolean;
}
