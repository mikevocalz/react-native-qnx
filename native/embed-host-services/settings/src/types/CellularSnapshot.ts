// SPDX-License-Identifier: MIT
/**
 * Whether the modem is on a network. `sim-locked`: the SIM asks for a PIN or
 * PUK, which the host never sends.
 */
export type CellularRegistration =
  | 'off'
  | 'starting'
  | 'no-sim'
  | 'sim-locked'
  | 'searching'
  | 'registered'
  | 'denied'
  | 'paused'
  | 'failed';

/** The modem's state, from {@linkcode CellularStatus.getSnapshot}. */
export interface CellularSnapshot {
  isModemPresent: boolean;
  registration: CellularRegistration;
  /** 0 to 4 bars. */
  signalLevel: number;
  /** Absent when the modem has not named its operator. */
  operatorName?: string;
}
