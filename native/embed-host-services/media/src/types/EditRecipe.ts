// SPDX-License-Identifier: MIT
/** A colour preset of an {@linkcode EditRecipe}. */
export type EditFilter = 'none' | 'mono' | 'warm' | 'cool' | 'vivid';

/** A rectangle in 0..1 of the source photo, before rotation. */
export interface CropRect {
  x: number;
  y: number;
  width: number;
  height: number;
}

/**
 * The edits {@linkcode EditSession.renderPreview} and
 * {@linkcode EditSession.exportCopy} apply, in this order: crop, rotation,
 * flip, exposure, contrast, warmth, filter.
 */
export interface EditRecipe {
  /** Clockwise quarter turns, 0..3. */
  rotationQuarterTurns: number;
  /** Mirrors left to right, after rotation. */
  flipped: boolean;
  crop?: CropRect;
  /** -1..1 */
  exposure: number;
  /** -1..1 */
  contrast: number;
  /** -1..1 */
  warmth: number;
  filter: EditFilter;
}
