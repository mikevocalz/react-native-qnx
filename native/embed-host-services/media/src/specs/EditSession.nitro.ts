// SPDX-License-Identifier: MIT
import { Android, Apple, type HybridObject } from 'react-native-nitro-modules';
import type { EditRecipe } from '../types/EditRecipe';
import type { ExportOptions } from '../types/ExportOptions';
import type { ExportResult } from '../types/ExportResult';
import type { PreviewFile } from '../types/PreviewFile';
import type { PreviewImage } from './PreviewImage.nitro';

/**
 * One photo opened for editing by {@linkcode PhotoEditor.openSession}. It
 * holds the decoded photo until `dispose()` is called or it is collected.
 *
 * Rejections start with `editor/preview-failed`, `editor/save-failed` or
 * `storage/full`.
 */
@Apple({ language: 'c++', allowMultipleImplementations: true })
@Android({ language: 'c++', allowMultipleImplementations: true })
export declare class EditSession extends HybridObject {
  readonly sourceAssetId: string;
  readonly sourceWidthPx: number;
  readonly sourceHeightPx: number;

  /** Renders the recipe at a size whose longer side is at most `maxEdgePx`. */
  renderPreview(recipe: EditRecipe, maxEdgePx: number): Promise<PreviewImage>;
  /**
   * The same preview behind a URL an `<Image>` can show. Each call replaces
   * the session's previous preview and returns a new URL.
   */
  renderPreviewToFile(recipe: EditRecipe, maxEdgePx: number): Promise<PreviewFile>;
  /** Stores the edited photo as a new photo. The original is kept. */
  exportCopy(recipe: EditRecipe, options: ExportOptions): Promise<ExportResult>;
}

export * from '#nitro/EditSession';
