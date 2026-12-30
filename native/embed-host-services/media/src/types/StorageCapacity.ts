// SPDX-License-Identifier: MIT
/** Storage figures from {@linkcode MediaLibrary.getCapacity}. */
export interface StorageCapacity {
  totalBytes: number;
  freeBytes: number;
  /** Bytes the library's own files take. */
  libraryBytes: number;
}
