// SPDX-License-Identifier: MIT
import type { MediaAsset } from './MediaAsset';

/** One page of {@linkcode MediaLibrary.queryAssets}. */
export interface MediaPage {
  assets: MediaAsset[];
  /** Pass as {@linkcode MediaQuery.after} for the next page. Absent on the last page. */
  next?: string;
  /** How many assets match the query across all pages. */
  totalCount: number;
}
