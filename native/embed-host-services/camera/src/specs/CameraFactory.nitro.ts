// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { PermissionStatus } from '../types/PermissionStatus';
import type { PhotoOutputOptions } from '../types/PhotoOutputOptions';
import type { CameraDeviceFactory } from './CameraDeviceFactory.nitro';
import type { CameraPhotoOutput } from './CameraPhotoOutput.nitro';
import type { CameraSession } from './CameraSession.nitro';

/**
 * The part of VisionCamera's `CameraFactory` that the host's camera backs:
 * devices, one photo session, and captures stored by the host. Member names
 * and shapes follow the VisionCamera v5 specs.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridCameraFactory', include: '"HybridCameraFactory.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridCameraFactory', include: '"HybridCameraFactory.hpp"' },
})
export declare class CameraFactory extends HybridObject {
  constructor();

  /** `authorized` when the host lends a camera, `denied` when it lends none. */
  readonly cameraPermissionStatus: PermissionStatus;
  /** The host grants or withholds the camera itself, so this resolves with the current answer. */
  requestCameraPermission(): Promise<boolean>;
  /** False: the host has one camera. */
  readonly supportsMultiCamSessions: boolean;
  /** Rejects with `session/start-failed` when `enableMultiCam` is true. */
  createCameraSession(enableMultiCam: boolean): Promise<CameraSession>;
  createDeviceFactory(): Promise<CameraDeviceFactory>;
  createPhotoOutput(options: PhotoOutputOptions): CameraPhotoOutput;
}

export * from '#nitro/CameraFactory';
