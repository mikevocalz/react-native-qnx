// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';

/**
 * Edited pixels from {@linkcode EditSession.renderPreview}. The pixels stay
 * native until {@linkcode PreviewImage.toArrayBuffer} is called.
 */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class PreviewImage extends HybridObject {
  readonly width: number;
  readonly height: number;
  /** The pixels as `width * height` RGBA quadruplets, rows top to bottom. Not a copy. */
  toArrayBuffer(): ArrayBuffer;
}

export * from '#nitro/PreviewImage';
