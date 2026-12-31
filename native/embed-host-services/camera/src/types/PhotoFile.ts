// SPDX-License-Identifier: MIT
import type { CameraOrientation } from './CameraOrientation';
import type { PhotoContainerFormat } from './PhotoContainerFormat';

/** What {@linkcode CameraPhotoOutput.capturePhotoToFile} resolves with once the photo is stored. */
export interface PhotoFile {
  /** A URL an `<Image>` loads the stored photo from. */
  filePath: string;
  width: number;
  height: number;
  orientation: CameraOrientation;
  isMirrored: boolean;
  /** Unix time of the capture, in seconds. */
  timestamp: number;
  isRawPhoto: boolean;
  containerFormat: PhotoContainerFormat;
}
