// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { ListenerSubscription } from '../types/ListenerSubscription';
import type { MediaAlbum } from '../types/MediaAlbum';
import type { MediaChange } from '../types/MediaChange';
import type { MediaPage } from '../types/MediaPage';
import type { MediaQuery } from '../types/MediaQuery';
import type { StorageCapacity } from '../types/StorageCapacity';

/**
 * The host's photo library. Every read and change goes to the host, which
 * stays the only writer of the store.
 *
 * Rejections start with a stable code: `library/unreachable` when the host
 * lends no library, `library/file-missing`, `library/file-corrupt`,
 * `library/delete-failed`, `library/restore-failed`,
 * `library/favorite-failed`, `r1/storage-full` or `library/failed`.
 */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridMediaLibrary', include: '"HybridMediaLibrary.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridMediaLibrary', include: '"HybridMediaLibrary.hpp"' },
})
export declare class MediaLibrary extends HybridObject {
  constructor();

  /**
   * Whether the host can keep a favourite mark. When false, `setFavorite`
   * always rejects with `library/favorite-failed`.
   */
  readonly canFavorite: boolean;

  queryAssets(query: MediaQuery): Promise<MediaPage>;
  /** The host keeps no albums, so this resolves with an empty list. */
  getAlbums(): Promise<MediaAlbum[]>;
  setFavorite(assetIds: string[], isFavorite: boolean): Promise<void>;
  /** Moves to the trash; the photos stay stored until they expire or are deleted. */
  trash(assetIds: string[]): Promise<void>;
  restore(assetIds: string[]): Promise<void>;
  deletePermanently(assetIds: string[]): Promise<void>;
  getCapacity(): Promise<StorageCapacity>;
  /** Calls `onChanged` whenever the host reports that the library changed. */
  addOnChangedListener(onChanged: (change: MediaChange) => void): ListenerSubscription;
}

export * from '#nitro/MediaLibrary';
