import { HybridObject } from 'nitro-core';

/** One local file the user picked or dropped. Metadata only: nothing was read. */
export interface QnxDocumentFile {
  name: string;
  uri: string;
  mimeType: string;
}

/**
 * Native adapter of the Qt document picker and file drops
 * (docs/qt-community-controls.md). A host built with RNQNX_ENABLE_QT_DOCUMENTS
 * installs it; elsewhere construction throws DOCUMENTS_UNAVAILABLE.
 * `@rn-qnx/react-native-qnx/qt/documents` builds the public API on it.
 * Rejections and throws carry `CODE: reason` messages.
 */
export declare class QnxDocuments extends HybridObject {
  /** Opens the Qt Quick file dialog. Cancel resolves to an empty list. */
  pick(multiple: boolean): Promise<QnxDocumentFile[]>;
  /** Resolves this object's unfinished picks with an empty list. */
  cancelPicks(): void;
  /**
   * Attaches a drop target to the mounted view with this tag. The listener
   * gets (kind, message, names, uris, mimeTypes); kind is enter, leave, drop
   * or error. An error means the attach failed and the target is gone.
   */
  addDropTarget(
    tag: number,
    listener: (
      kind: string,
      message: string,
      names: string[],
      uris: string[],
      mimeTypes: string[]
    ) => void
  ): number;
  /** Detaches a drop target. Unknown or removed ids are ignored. */
  removeDropTarget(id: number): void;
}
