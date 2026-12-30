// SPDX-License-Identifier: MIT
import type { CameraPhotoOutput } from '../specs/CameraPhotoOutput.nitro';
import type { MirrorMode } from './MirrorMode';

/** One output of a {@linkcode CameraSessionConnection}. */
export interface CameraOutputConfiguration {
  output: CameraPhotoOutput;
  /** A preference: the host stores photos unmirrored. */
  mirrorMode: MirrorMode;
}
