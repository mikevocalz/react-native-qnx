// Type-level contract tests for the hand-written declaration files that ship in
// packages/. Each `Expect<...>` fails `pnpm typecheck` when a public .d.ts and
// the spec or native component it fronts drift apart. Nothing here runs.
import type { HybridObject } from 'nitro-core';
import type { ComponentProps } from 'react';
import type { NativeSyntheticEvent } from 'react-native';

import type * as Runtime from '../../packages/qnx-nitro-runtime';
import type * as WindowApi from '../../packages/qnx-nitro-runtime/window';
import type { PlatformInfo as PlatformInfoSpec } from '../../packages/qnx-nitro-runtime/specs/PlatformInfo.nitro';
import type * as DocumentsSpec from '../../packages/qnx-nitro-runtime/specs/QnxDocuments.nitro';
import type * as WindowsSpec from '../../packages/qnx-nitro-runtime/specs/QnxWindows.nitro';
import type * as WindowSpec from '../../packages/qnx-nitro-runtime/specs/window/Window.nitro';
import type * as WindowSnapshotSpec from '../../packages/qnx-nitro-runtime/specs/window/WindowSnapshot';
import type * as Qt from '../../packages/react-native-qnx/qt';
import type * as Documents from '../../packages/react-native-qnx/qt/documents';
import type NativeSvgDocument from '../../packages/react-native-qnx/qt/QtSvgDocumentNativeComponent';
import type NativeVideo from '../../packages/react-native-qnx/qt/QtVideoNativeComponent';
import type NativeRive from '../../packages/react-native-qnx/qt/RiveNativeComponent';
import type * as Adaptive from '../../packages/react-native-qnx/adaptive';

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

type Expect<T extends true> = T;
/** Exact type identity, the form used by type-challenges and expect-type. */
type Equal<A, B> =
  (<T>() => T extends A ? 1 : 2) extends <T>() => T extends B ? 1 : 2 ? true : false;
type Extends<A, B> = [A] extends [B] ? true : false;
/** Mutual assignability: ignores `readonly`, which a public view may add to a spec's fields. */
type Same<A, B> = [A] extends [B] ? ([B] extends [A] ? true : false) : false;
/** Drops `readonly`, which a public view may add to a spec's mutable fields. */
type Mutable<T> = { -readonly [K in keyof T]: T[K] };
/** A Nitro spec class as JavaScript sees an instance: its members without HybridObject's. */
type Instance<T> = Mutable<Omit<T, keyof HybridObject>>;
/** Each prop present and set: compares prop types without their optionality. */
type Defined<T> = { [K in keyof T]-?: NonNullable<T[K]> };
/** The argument a callback prop receives. */
type Handler<T> = NonNullable<T> extends (event: infer E) => unknown ? E : never;
/** The payload a codegen DirectEventHandler prop delivers as `event.nativeEvent`. */
type NativeEvent<H> =
  Handler<H> extends NativeSyntheticEvent<unknown> & { nativeEvent: infer E } ? E : never;

// ---------------------------------------------------------------------------
// @rn-qnx/qnx-nitro-runtime: index.d.ts and window.d.ts against specs/
// ---------------------------------------------------------------------------

// PlatformInfo: same members as the portable spec; `platform` narrows the
// spec's `string` to the value the QNX class returns.
export type PlatformInfoKeys = Expect<
  Equal<keyof Runtime.QnxPlatformInfo, keyof Instance<PlatformInfoSpec>>
>;
export type PlatformInfoNarrows = Expect<
  Extends<Mutable<Runtime.QnxPlatformInfo>, Instance<PlatformInfoSpec>>
>;
export type PlatformIsQnx = Expect<Equal<Runtime.QnxPlatformInfo['platform'], 'qnx'>>;

// QnxDocuments: index.d.ts re-declares the Nitro class one to one.
export type DocumentsKeys = Expect<
  Equal<keyof Runtime.QnxDocuments, keyof Instance<DocumentsSpec.QnxDocuments>>
>;
export type DocumentsMatchSpec = Expect<
  Same<Runtime.QnxDocuments, Instance<DocumentsSpec.QnxDocuments>>
>;
export type DocumentFileMatchesSpec = Expect<
  Equal<Mutable<Runtime.QnxDocumentFile>, DocumentsSpec.QnxDocumentFile>
>;

// Window (window.d.ts is generated from specs/window; pinned here as well).
export type WindowSnapshotMatchesSpec = Expect<
  Equal<WindowApi.WindowSnapshot, WindowSnapshotSpec.WindowSnapshot>
>;
export type WindowMatchesSpec = Expect<
  Equal<
    Instance<Omit<WindowApi.Window, 'addSnapshotListener' | 'addCloseGuard'>>,
    Instance<Omit<WindowSpec.Window, 'addSnapshotListener' | 'addCloseGuard'>>
  >
>;
// The spec re-declares HybridObject's dispose(); the public interface keeps it.
export type WindowDispose = Expect<
  Equal<WindowApi.Window['dispose'], WindowSpec.Window['dispose']>
>;
export type WindowSubscriptionMatchesSpec = Expect<
  Equal<WindowApi.WindowSubscription, Instance<WindowSpec.WindowSubscription>>
>;
export type WindowListenersMatchSpec = Expect<
  Equal<
    Parameters<WindowApi.Window['addSnapshotListener']>,
    Parameters<WindowSpec.Window['addSnapshotListener']>
  >
>;
export type RuntimeReexportsWindow = Expect<Equal<Runtime.Window, WindowApi.Window>>;

// QnxWindows: index.js adapts the flat native class, so pin the field types
// and every member the adapter forwards.
type WindowsNative = Instance<WindowsSpec.QnxWindows>;
type StateData = WindowsSpec.WindowStateData;
type State = Runtime.WindowState;
export type RectMatchesSpec = Expect<Equal<Runtime.Rect, WindowsSpec.Rect>>;
export type StateFields = Expect<
  Equal<
    [
      State['sequence'],
      State['title'],
      State['size']['width'],
      State['size']['height'],
      State['position']['x'],
      State['position']['y'],
      State['focused'],
      State['visible'],
      State['maximized'],
    ],
    [
      StateData['sequence'],
      StateData['title'],
      StateData['width'],
      StateData['height'],
      StateData['x'],
      StateData['y'],
      StateData['focused'],
      StateData['visible'],
      StateData['maximized'],
    ]
  >
>;
export type ControlsLayoutCrossesAsString = Expect<
  Extends<State['controlsLayout'], StateData['controlsLayout']>
>;
export type CapabilitiesCrossAsStrings = Expect<
  Extends<Runtime.QnxWindows['capabilities'][number], WindowsNative['capabilities'][number]>
>;
export type InsetFields = Expect<
  Equal<
    Omit<Runtime.TitleBarInset, 'overlay'>,
    Pick<WindowsSpec.TitleBarInsetData, 'top' | 'right' | 'bottom' | 'left'>
  >
>;
export type ForwardedMembers = Expect<
  Equal<Exclude<keyof Runtime.QnxWindows, keyof WindowsNative>, never>
>;
export type ForwardedSignatures = Expect<
  Equal<
    [
      Parameters<Runtime.QnxWindows['setTitle']>,
      Parameters<Runtime.QnxWindows['setBounds']>,
      ReturnType<Runtime.QnxWindows['setBounds']>,
      ReturnType<Runtime.QnxWindows['minimize']>,
      ReturnType<Runtime.QnxWindows['close']>,
    ],
    [
      Parameters<WindowsNative['setTitle']>,
      Parameters<WindowsNative['setBounds']>,
      ReturnType<WindowsNative['setBounds']>,
      ReturnType<WindowsNative['minimize']>,
      ReturnType<WindowsNative['close']>,
    ]
  >
>;
export type WindowsErrorCodes = Expect<
  Equal<
    Runtime.WindowsErrorCode,
    'WINDOWS_UNAVAILABLE' | 'WINDOW_ACTION_UNSUPPORTED' | 'INVALID_ARGUMENT' | 'WINDOWS_DISPOSED'
  >
>;

// ---------------------------------------------------------------------------
// @rn-qnx/react-native-qnx/qt: public props against the Fabric specs
// ---------------------------------------------------------------------------

type SvgNative = ComponentProps<typeof NativeSvgDocument>;
type VideoNative = ComponentProps<typeof NativeVideo>;
type RiveNative = ComponentProps<typeof NativeRive>;

// QtSvgDocument passes its props straight through.
export type SvgPropsPassThrough = Expect<
  Extends<
    Defined<
      Pick<Qt.QtSvgDocumentProps, 'xml' | 'resizeMode' | 'onDocumentLoad' | 'onDocumentError'>
    >,
    Defined<Pick<SvgNative, 'xml' | 'resizeMode' | 'onDocumentLoad' | 'onDocumentError'>>
  >
>;
export type SvgLoadEvent = Expect<
  Equal<Mutable<Qt.SvgDocumentLoad>, Mutable<NativeEvent<SvgNative['onDocumentLoad']>>>
>;

// QtVideo: value props pass through; callbacks receive `event.nativeEvent`.
type VideoValueProps =
  | 'paused'
  | 'muted'
  | 'volume'
  | 'rate'
  | 'repeat'
  | 'resizeMode'
  | 'poster'
  | 'audioDevice'
  | 'controls'
  | 'fullscreen';
export type VideoValuePropsPassThrough = Expect<
  Extends<
    Defined<Pick<Qt.QtVideoProps, VideoValueProps>>,
    Defined<Pick<VideoNative, VideoValueProps>>
  >
>;
// `source` may also be `{ uri }`; QtVideo sends the URI string.
export type VideoSourceIsAUri = Expect<
  Same<Extract<NonNullable<Qt.QtVideoProps['source']>, string>, NonNullable<VideoNative['source']>>
>;
export type VideoEvents = Expect<
  Equal<
    [
      Handler<Qt.QtVideoProps['onLoad']>,
      Handler<Qt.QtVideoProps['onProgress']>,
      Handler<Qt.QtVideoProps['onError']>,
      Handler<Qt.QtVideoProps['onBuffer']>,
      Handler<Qt.QtVideoProps['onSeek']>,
      Handler<Qt.QtVideoProps['onFullscreen']>,
    ],
    [
      Mutable<NativeEvent<VideoNative['onVideoLoad']>>,
      Mutable<NativeEvent<VideoNative['onVideoProgress']>>,
      Mutable<NativeEvent<VideoNative['onVideoError']>>,
      Mutable<NativeEvent<VideoNative['onVideoBuffer']>>,
      Mutable<NativeEvent<VideoNative['onVideoSeek']>>,
      Mutable<NativeEvent<VideoNative['onVideoFullscreen']>>,
    ]
  >
>;

// RiveView: value props pass through; events receive `event.nativeEvent`.
type RiveValueProps = 'source' | 'artboard' | 'animation' | 'stateMachine' | 'paused';
export type RiveValuePropsPassThrough = Expect<
  Extends<
    Defined<Pick<Qt.RiveViewProps, RiveValueProps>>,
    Defined<Pick<RiveNative, RiveValueProps>>
  >
>;
export type RiveEvents = Expect<
  Equal<
    [Handler<Qt.RiveViewProps['onReady']>, Handler<Qt.RiveViewProps['onError']>],
    [
      Mutable<NativeEvent<RiveNative['onRiveReady']>>,
      Mutable<NativeEvent<RiveNative['onRiveError']>>,
    ]
  >
>;
export type RiveTriggerFitsNative = Expect<
  Extends<
    [
      NonNullable<Qt.RiveViewProps['trigger']>['name'],
      NonNullable<Qt.RiveViewProps['trigger']>['sequence'],
    ],
    [NonNullable<RiveNative['triggerName']>, NonNullable<RiveNative['triggerSequence']>]
  >
>;

// Documents: the public file shape and every native error code.
export type QtDocumentMatchesNative = Expect<
  Equal<Mutable<Documents.QtDocument>, DocumentsSpec.QnxDocumentFile>
>;
export type DocumentErrorCodes = Expect<
  Equal<
    Documents.QtDocumentErrorCode,
    | 'DOCUMENTS_UNAVAILABLE'
    | 'DOCUMENTS_DISPOSED'
    | 'DOCUMENTS_EXHAUSTED'
    | 'DOCUMENT_PICK_FAILED'
    | 'DROP_TARGET_FAILED'
    | 'INVALID_ARGUMENT'
  >
>;

// ---------------------------------------------------------------------------
// Optional inputs accept `undefined` for apps built with
// exactOptionalPropertyTypes; the implementations treat it as absent.
// ---------------------------------------------------------------------------

export const optionalVideoProps: Qt.QtVideoProps = { paused: undefined, onLoad: undefined };
export const optionalRiveProps: Qt.RiveViewProps = { source: 'a.riv', trigger: undefined };
export const optionalGrid: Adaptive.GridLayoutOptions = { width: 320, gap: undefined };
export const optionalClose: Runtime.CloseOptions = { force: undefined };
// `colors` is spread over the defaults, so a key set to undefined would erase one.
// @ts-expect-error A color override must be a string, not undefined.
export const partialColors: NonNullable<Adaptive.AdaptiveShellProps['colors']> = {
  background: undefined,
};
