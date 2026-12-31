// SPDX-License-Identifier: MIT
/** How {@linkcode EditSession.exportCopy} stores the edited photo. */
export interface ExportOptions {
  /** JPEG quality, 0..1. */
  quality: number;
  /** Scales the copy down so its longer side is at most this. Absent keeps the edited size. */
  maxEdgePx?: number;
}
