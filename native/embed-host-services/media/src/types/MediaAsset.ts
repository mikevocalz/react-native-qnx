// SPDX-License-Identifier: MIT
/** What a {@linkcode MediaAsset} is. The R1 store holds photos only. */
export type MediaKind = 'photo' | 'video';

/**
 * One stored photo or video, as {@linkcode MediaLibrary.queryAssets} returns it.
 */
export interface MediaAsset {
  /** The store's own id. Ids are never reused. */
  id: string;
  kind: MediaKind;
  widthPx: number;
  heightPx: number;
  /** Unix time the asset was taken. */
  createdAtMs: number;
  /** Present for videos only. */
  durationMs?: number;
  isFavorite: boolean;
  isTrashed: boolean;
  /** When a trashed asset is removed for good. Present only in the trash. */
  trashExpiresAtMs?: number;
  /** A URL an `<Image>` loads the stored thumbnail from. Absent when the host has none. */
  thumbnailUri?: string;
  /** A URL an `<Image>` loads the full asset from. */
  uri: string;
}
