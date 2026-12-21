import type { ForwardRefExoticComponent, ReactElement, RefAttributes } from 'react';
import type { NativeSyntheticEvent, ViewProps } from 'react-native';

export interface SvgDocumentLoad {
  readonly width: number;
  readonly height: number;
  readonly viewBoxX: number;
  readonly viewBoxY: number;
  readonly viewBoxWidth: number;
  readonly viewBoxHeight: number;
}

export interface QtSvgDocumentProps extends Omit<ViewProps, 'children'> {
  /** Inline UTF-8 SVG XML in the documented static subset. Empty clears. */
  readonly xml: string;
  readonly resizeMode?: 'contain' | 'cover' | 'stretch' | undefined;
  readonly onDocumentLoad?: ((event: NativeSyntheticEvent<SvgDocumentLoad>) => void) | undefined;
  /** Rejected replacement clears the previous document. */
  readonly onDocumentError?:
    ((event: NativeSyntheticEvent<{ readonly message: string }>) => void) | undefined;
}

/** Experimental v2 component; requires a host built with Qt SVG enabled. */
export function QtSvgDocument(props: QtSvgDocumentProps): ReactElement;

export interface QtVideoHandle {
  seek(seconds: number): void;
  play(): void;
  pause(): void;
}

export interface QtVideoProps extends Omit<ViewProps, 'children'> {
  /** http(s) URL, file:// URL, absolute path, or a path relative to the executable (bundled assets). */
  readonly source?: string | { readonly uri: string } | undefined;
  readonly paused?: boolean | undefined;
  readonly muted?: boolean | undefined;
  /** 0 to 1. */
  readonly volume?: number | undefined;
  /** 0.25 to 4. */
  readonly rate?: number | undefined;
  readonly repeat?: boolean | undefined;
  readonly resizeMode?: 'contain' | 'cover' | 'stretch' | undefined;
  readonly poster?: string | undefined;
  /** Audio output: a device id or part of its name from QMediaDevices. Empty picks a USB device if present, else the default. */
  readonly audioDevice?: string | undefined;
  /** Native control bar: play/pause, seek, time, volume, fullscreen. */
  readonly controls?: boolean | undefined;
  readonly fullscreen?: boolean | undefined;
  readonly onLoad?:
    | ((e: { duration: number; width: number; height: number; audioDevice: string }) => void)
    | undefined;
  readonly onProgress?:
    ((e: { currentTime: number; playableDuration: number }) => void) | undefined;
  readonly onEnd?: (() => void) | undefined;
  readonly onError?: ((e: { message: string; code: number }) => void) | undefined;
  readonly onBuffer?: ((e: { isBuffering: boolean }) => void) | undefined;
  readonly onSeek?: ((e: { currentTime: number; seekTime: number }) => void) | undefined;
  readonly onFullscreen?: ((e: { fullscreen: boolean }) => void) | undefined;
}

/** Requires a host built with RNQNX_ENABLE_QT_VIDEO=ON. */
export const QtVideo: ForwardRefExoticComponent<QtVideoProps & RefAttributes<QtVideoHandle>>;

export interface RiveViewProps extends Omit<ViewProps, 'children' | 'onError'> {
  readonly source: string;
  readonly artboard?: string | undefined;
  readonly animation?: string | undefined;
  readonly stateMachine?: string | undefined;
  readonly paused?: boolean | undefined;
  readonly trigger?: Readonly<{ name: string; sequence: number }> | undefined;
  readonly inputs?: Readonly<Record<string, number | boolean>> | undefined;
  readonly onReady?: ((event: { scene: string }) => void) | undefined;
  readonly onError?: ((event: { message: string }) => void) | undefined;
}
export declare function RiveView(props: RiveViewProps): ReactElement;
