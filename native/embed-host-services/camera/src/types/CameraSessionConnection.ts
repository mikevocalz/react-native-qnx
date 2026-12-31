// SPDX-License-Identifier: MIT
import type { CameraDevice } from '../specs/CameraDevice.nitro';
import type { CameraOutputConfiguration } from './CameraOutputConfiguration';
import type { TargetCameraPosition } from './CameraPosition';
import type { FPSConstraint } from './Constraint';

export type CameraDeviceOrPosition = CameraDevice | TargetCameraPosition;

/** One camera and the outputs it feeds, for {@linkcode CameraSession.configure}. */
export interface CameraSessionConnection {
  input: CameraDeviceOrPosition;
  outputs: CameraOutputConfiguration[];
  constraints: FPSConstraint[];
}
