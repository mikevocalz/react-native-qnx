// SPDX-License-Identifier: MIT
/** What {@linkcode EditSession.renderPreviewToFile} resolves with. */
export interface PreviewFile {
  /** A URL an `<Image>` loads the preview from. A new one on every render. */
  uri: string;
}
