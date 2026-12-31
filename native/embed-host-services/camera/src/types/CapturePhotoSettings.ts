// SPDX-License-Identifier: MIT
import type { FlashMode } from './FlashMode';

/** Per-shot settings of {@linkcode CameraPhotoOutput.capturePhotoToFile}. */
export interface CapturePhotoSettings {
  /** The host's camera has no flash: `on` rejects with `capture/failed`. */
  flashMode?: FlashMode;
}
