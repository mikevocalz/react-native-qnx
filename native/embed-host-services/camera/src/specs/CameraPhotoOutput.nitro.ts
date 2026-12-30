// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CapturePhotoCallbacks } from '../types/CapturePhotoCallbacks';
import type { CapturePhotoSettings } from '../types/CapturePhotoSettings';
import type { PhotoFile } from '../types/PhotoFile';

/**
 * Takes photos with the session it is connected to. The host takes the shot
 * and stores it in its photo library.
 */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class CameraPhotoOutput extends HybridObject {
  /**
   * Resolves once the photo is stored. Rejects with a message that starts
   * with a stable code: `session/disposed` when no running session holds the
   * output, `device/busy`, `r1/timeout`, `r1/sensor`, `r1/quarantined`,
   * `r1/storage-full`, `storage/full`, `storage/write-failed` or
   * `capture/failed`.
   */
  capturePhotoToFile(
    settings: CapturePhotoSettings,
    callbacks: CapturePhotoCallbacks
  ): Promise<PhotoFile>;
}

export * from '#nitro/CameraPhotoOutput';
