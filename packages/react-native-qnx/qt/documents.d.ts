import type { ComponentRef } from 'react';
import type { View } from 'react-native';

export interface QtDocument {
  readonly name: string;
  readonly uri: string;
  readonly mimeType: string;
}

export interface QtDropEvents {
  enter(): void;
  leave(): void;
  drop(event: { assets: Array<{ uri: string; fileName: string; type: string }> }): void;
  error(error: Error): void;
}

export interface QtDocumentSources {
  readonly documentSource: {
    /** Accept filters are applied to selected files. Cancel resolves to an empty list. */
    pick(options?: { accept?: string; multiple?: boolean }): Promise<readonly QtDocument[]>;
  };
  readonly dropSource: {
    /** Attach after the target mounts. Detach on disable, replacement or unmount. */
    subscribe(target: ComponentRef<typeof View>, events: QtDropEvents): () => void;
  };
  /** Detach every drop target and cancel unfinished picks. Safe to call repeatedly. */
  dispose(): void;
}

/** One owner per app or screen. Requires a Qt host with document commands enabled. */
export function createQtDocumentSources(): QtDocumentSources;
