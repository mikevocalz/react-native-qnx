import type { ComponentRef } from 'react';
import type { View } from 'react-native';

export interface QtDocument {
  readonly name: string;
  readonly uri: string;
  readonly mimeType: string;
}

/**
 * `error.code` on failures: DOCUMENTS_UNAVAILABLE (host built without
 * RNQNX_ENABLE_QT_DOCUMENTS, or Marathon), DOCUMENTS_DISPOSED,
 * DOCUMENT_PICK_FAILED (for example a second picker while one is open),
 * DROP_TARGET_FAILED (no mounted view, or 64 targets attached),
 * DOCUMENTS_EXHAUSTED (the runtime used every native request id,
 * QnxDocumentsBackend.cpp) and INVALID_ARGUMENT.
 */
export type QtDocumentErrorCode =
  | 'DOCUMENTS_UNAVAILABLE'
  | 'DOCUMENTS_DISPOSED'
  | 'DOCUMENTS_EXHAUSTED'
  | 'DOCUMENT_PICK_FAILED'
  | 'DROP_TARGET_FAILED'
  | 'INVALID_ARGUMENT';

export interface QtDropEvents {
  enter(): void;
  leave(): void;
  drop(event: { assets: Array<{ uri: string; fileName: string; type: string }> }): void;
  /** Usually carries `code` (QtDocumentErrorCode). The subscription is over after an error. */
  error(error: Error & { code?: QtDocumentErrorCode }): void;
}

export interface QtDocumentSources {
  readonly documentSource: {
    /** Accept filters are applied to selected files. Cancel resolves to an empty list. */
    pick(options?: {
      accept?: string | undefined;
      multiple?: boolean | undefined;
    }): Promise<readonly QtDocument[]>;
  };
  readonly dropSource: {
    /** Attach after the target mounts. Detach on disable, replacement or unmount. */
    subscribe(target: ComponentRef<typeof View>, events: QtDropEvents): () => void;
  };
  /** Detach every drop target and cancel unfinished picks. Safe to call repeatedly. */
  dispose(): void;
}

/**
 * One owner per app or screen. Backed by the QnxDocuments Nitro v1 class, so
 * it works with JavaScript on the Qt GUI thread or on its own thread. In a
 * host built without RNQNX_ENABLE_QT_DOCUMENTS, picks reject and
 * subscriptions report an error with code DOCUMENTS_UNAVAILABLE.
 */
export function createQtDocumentSources(): QtDocumentSources;
