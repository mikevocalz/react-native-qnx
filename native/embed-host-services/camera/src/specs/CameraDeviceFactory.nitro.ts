// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { TargetCameraPosition } from '../types/CameraPosition';
import type { CameraDevice } from './CameraDevice.nitro';

/** The cameras the host had when {@linkcode CameraFactory.createDeviceFactory} resolved. */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class CameraDeviceFactory extends HybridObject {
  /** Empty when the host lends no camera. */
  readonly cameraDevices: CameraDevice[];
  getCameraForId(id: string): CameraDevice | undefined;
  /** Undefined when the camera cannot face that way. `external` is always undefined. */
  getDefaultCamera(position: TargetCameraPosition): CameraDevice | undefined;
}

export * from '#nitro/CameraDeviceFactory';
