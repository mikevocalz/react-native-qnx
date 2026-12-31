// SPDX-License-Identifier: MIT
/** A position a caller can ask for. */
export type TargetCameraPosition = 'front' | 'back' | 'external';
/** The position a {@linkcode CameraDevice} reports. */
export type CameraPosition = TargetCameraPosition | 'unspecified';
