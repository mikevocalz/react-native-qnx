// SPDX-License-Identifier: MIT
import type { TargetPhotoContainerFormat } from './PhotoContainerFormat';
import type { QualityPrioritization } from './QualityPrioritization';
import type { Size } from './Size';

/**
 * What {@linkcode CameraFactory.createPhotoOutput} is asked for. Every field
 * is a preference: the host's camera stores JPEG at its own size and quality,
 * and {@linkcode PhotoFile} reports what was stored.
 */
export interface PhotoOutputOptions {
  targetResolution: Size;
  containerFormat: TargetPhotoContainerFormat;
  /** 0..1 */
  quality: number;
  qualityPrioritization: QualityPrioritization;
  previewImageTargetSize?: Size;
}
