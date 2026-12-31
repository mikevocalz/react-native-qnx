// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { EditSession } from './EditSession.nitro';

/** Opens stored photos for editing. */
@Apple({
  language: 'c++',
  implementation: { className: 'HybridPhotoEditor', include: '"HybridPhotoEditor.hpp"' },
})
@Android({
  language: 'c++',
  implementation: { className: 'HybridPhotoEditor', include: '"HybridPhotoEditor.hpp"' },
})
export declare class PhotoEditor extends HybridObject {
  constructor();

  /**
   * Decodes the photo and resolves with a session ready to render. Rejects
   * with `editor/file-missing` when there is no such photo and
   * `editor/open-failed` when it cannot be decoded or the host cannot decode.
   */
  openSession(assetId: string): Promise<EditSession>;
}

export * from '#nitro/PhotoEditor';
