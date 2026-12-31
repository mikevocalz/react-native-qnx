// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { CameraPosition } from '../types/CameraPosition';

/** One way the host's camera can face. */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class CameraDevice extends HybridObject {
  /** `front` or `back`. */
  readonly id: string;
  readonly position: CameraPosition;
}

export * from '#nitro/CameraDevice';
