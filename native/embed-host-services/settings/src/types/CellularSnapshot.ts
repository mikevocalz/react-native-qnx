// SPDX-License-Identifier: MIT
/** Whether the modem is on a network. */
export type CellularRegistration =
  'off' | 'starting' | 'no-sim' | 'searching' | 'registered' | 'denied' | 'paused' | 'failed';

/** The modem's state, from {@linkcode CellularStatus.getSnapshot}. */
export interface CellularSnapshot {
  isModemPresent: boolean;
  registration: CellularRegistration;
  /** 0 to 4 bars. */
  signalLevel: number;
  /** Absent when the modem has not named its operator. */
  operatorName?: string;
}
