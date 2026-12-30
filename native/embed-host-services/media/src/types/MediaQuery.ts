// SPDX-License-Identifier: MIT
import type { MediaKind } from './MediaAsset';

/** The order {@linkcode MediaLibrary.queryAssets} returns assets in. */
export type MediaSort = 'newest' | 'oldest';

/** Which assets {@linkcode MediaLibrary.queryAssets} returns. */
export interface MediaQuery {
  kinds: MediaKind[];
  /** An id from {@linkcode MediaLibrary.getAlbums}. Absent means every album. */
  albumId?: string;
  onlyFavorites: boolean;
  /** True lists the trash, false lists everything outside it. */
  inTrash: boolean;
  sort: MediaSort;
  /** The most assets in one page. */
  limit: number;
  /** {@linkcode MediaPage.next} of the previous page. */
  after?: string;
}
