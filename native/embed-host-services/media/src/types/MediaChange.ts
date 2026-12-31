// SPDX-License-Identifier: MIT
/** What happened to the assets of a {@linkcode MediaChange}. `reset` means read everything again. */
export type MediaChangeKind = 'inserted' | 'updated' | 'removed' | 'reset';

/** A change to the library, delivered to {@linkcode MediaLibrary.addOnChangedListener}. */
export interface MediaChange {
  kind: MediaChangeKind;
  /** Empty for `reset`. */
  assetIds: string[];
}
