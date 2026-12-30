// SPDX-License-Identifier: MIT
/** Whether the R1 camera can take a photo now. */
export type R1CameraState =
  'ready' | 'busy' | 'too-hot' | 'too-cold' | 'quarantined' | 'disabled' | 'unavailable';

/** Which way the R1 camera faces. `parked` is its rest position. */
export type R1CameraFacing = 'front' | 'back' | 'parked' | 'unknown';

/** Why the last capture failed. */
export type R1CaptureFailure =
  | 'invalid'
  | 'busy'
  | 'sensor'
  | 'receiver'
  | 'reset'
  | 'queue'
  | 'irq'
  | 'timeout'
  | 'sync'
  | 'quarantined'
  | 'disabled';

/** The camera's state, from {@linkcode R1CameraStatus.getSnapshot}. */
export interface R1CameraStatusSnapshot {
  state: R1CameraState;
  facing: R1CameraFacing;
  /** Board temperature in milli-degrees C. Absent when the host has no reading. */
  boardTemperatureMilliC?: number;
  /** Absent when the last capture succeeded, or failed while storing the photo. */
  lastFailure?: R1CaptureFailure;
  /** Counts up each time the camera channel is rebuilt. */
  channelGeneration: number;
}
