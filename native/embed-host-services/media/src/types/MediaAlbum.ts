// SPDX-License-Identifier: MIT
/** An album, as {@linkcode MediaLibrary.getAlbums} returns it. */
export interface MediaAlbum {
  id: string;
  title: string;
  assetCount: number;
  coverAssetId?: string;
  coverThumbnailUri?: string;
}
