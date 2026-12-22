## Props

`Text` is React Native's Fabric `Paragraph` descriptor (plus the nested `Text` and `RawText` descriptors), registered in `vnext/src/runtime/QtReactHost.cpp`. The adapter maps `Paragraph` to a Qt Quick `Text` item. Measuring uses a QNX `TextLayoutManager` (`vnext/src/text/QtTextLayoutManager.cpp`) built on `QTextLayout`, because React Native's generic C++ manager returns the minimum size and would collapse every Text. Measuring and painting build each fragment's `QFont` with the same function, `makeQFont` (`vnext/include/react-native-qnx/fabric/QtTextFont.h`), from the same conversion of React Native's `TextAttributes` (`TextAttributesFont.h`). The rich-text CSS for mixed styles is written from that description too.

| Prop                                              | Type     | Status    | Source-backed note                                                                                                                                       |
| ------------------------------------------------- | -------- | --------- | -------------------------------------------------------------------------------------------------------------------------------------------------------- |
| children (strings, nested `Text`)                 | node     | supported | Fragments are flattened onto one item (`paragraphTextStyle`).                                                                                            |
| `numberOfLines`                                   | number   | supported | Sets `maximumLineCount`; 1 uses `NoWrap`.                                                                                                                |
| `ellipsizeMode`                                   | string   | supported | `head`, `middle`, `tail`, `clip` map to Qt elide modes, applied only when a line limit is set.                                                           |
| `style.fontSize`                                  | number   | supported | Whole numbers are a pixel size. A fractional size is set in points, rounded to the half point Qt Quick's `Text` keeps, in both measure and paint.        |
| `style.color`                                     | color    | supported | Applied from the first fragment, or per span in rich text (tested for size and color).                                                                   |
| `style.fontFamily`                                | string   | supported | Resolved through `resolveFontFamily` when measuring and when painting; bundled fonts are registered from `assets/fonts` per `docs/component-support.md`. |
| `style.fontWeight`, `style.fontStyle: 'italic'`   | style    | supported | Measured and painted, on a single-style Text and in rich-text spans. Host test only.                                                                     |
| `style.letterSpacing`, `style.textDecorationLine` | style    | supported | Measured and painted as `QFont` letter spacing, underline and strike-out, and written into rich-text spans. Host test only.                              |
| `style.textAlign`                                 | string   | partial   | The first fragment's value sets the item's `horizontalAlignment`. `end` maps to the right edge; `baseWritingDirection` is not read. Host test only.      |
| `style.lineHeight`                                | number   | partial   | The first fragment's value is a fixed line height for the whole paragraph, measured and painted (`Text.FixedHeight`). Host test only.                    |
| `selectable`                                      | boolean  | ignored   | JavaScript picks the plain native text unless a feature flag that is off on QNX is on.                                                                   |
| `allowFontScaling`                                | boolean  | ignored   | Sent to React Native's `TextAttributes`; nothing on this platform reads it.                                                                              |
| `onPress`, `onLongPress`                          | function | partial   | JavaScript Pressability over the touch events. Code path exists; no test presses a Text.                                                                 |
| `onTextLayout`                                    | function | ignored   | Never called: this platform's `TextLayoutManager` has no `measureLines`.                                                                                 |

## Events

`onTextLayout` is never dispatched. `ParagraphShadowNode::layout` in React Native 0.88.1 calls `measureLines` only when `TextLayoutManagerExtended::supportsLineMeasurement()` is true, which is a compile-time check that the manager type has a `measureLines` member (`ReactCommon/react/renderer/components/text/ParagraphShadowNode.cpp:351-361`, `ReactCommon/react/renderer/textlayoutmanager/TextLayoutManagerExtended.h:58-63`). The QNX manager defines only `measure` (`vnext/src/text/QtTextLayoutManager.cpp:39-143`), so the branch that would emit the event compiles to a warning, "onTextLayout is not supported by the current platform". A search of `vnext/` and `native/` finds no `measureLines`.

`onPress` and the other press callbacks are JavaScript. `Text` wraps them in Pressability (`react-native/Libraries/Text/Text.js:150-300`) and passes responder and touch handlers to the native text component. The paragraph's event emitter derives from `ViewEventEmitter`, whose base is `TouchEventEmitter` (`ParagraphEventEmitter.h:17`, `BaseViewEventEmitter.h:22`), and `registerEventEmitter` registers any `TouchEventEmitter` with the dispatcher (`ShadowViewMutationAdapter.cpp:1070-1102`). The hit test returns the deepest item under the point, which for a Text is the Qt Quick `Text` item. So the path from a touch on a Text to the responder events exists by code reading. No host test presses a Text: the Pressable probe (`tests/cpp/QtPressableProbe.cpp`) drives a `Pressable`. Nested `Text` spans have no item of their own (only `Paragraph` is mapped to a QML type), so a touch on a nested span targets the whole paragraph. Per-span `onPress` was not traced further.

## Platform behavior on QNX

Text is measured against the available width with `QTextLayout`, and the Qt item is set to `Text.Wrap` so the painted lines match the measured height (comment in `QtQuickMountingLayer::updateText`). When more than one styled fragment exists, the paragraph is sent as Qt rich text, because a Qt Quick `Text` applies one font and color to the whole item. Plain strings use `PlainText`, so markup characters are never interpreted. Mounting runs on the Qt GUI thread; see [threading](/docs/explanation/threading).

## Unsupported or partial props

The adapter hands the mounting layer a `TextStyle` (`vnext/include/react-native-qnx/fabric/QtQuickMountingLayer.h:95-123`). Its fields are text, rich text, the first fragment's font (`TextFont`: family, size, weight, italic, letter spacing, underline, strike-out), color, mixed-style flag, line limit, elide mode, horizontal alignment and line height. Rich-text spans carry the CSS `textFontCss` writes from the same `TextFont` (`font-size`, `font-weight`, `font-style`, `font-family`, `letter-spacing`, `text-decoration`) plus `color`. Any other text prop is dropped in `paragraphTextStyle`.

- `selectable`: ignored. In `Text.js` the prop selects `NativeSelectableText` only when `enablePreparedTextLayout()` is true, and otherwise renders the ordinary `NativeText`. The flag's default is false (`ReactNativeFeatureFlags.js:386`, `ReactNativeFeatureFlagsDefaults.h:200`), and the QNX flag set (`QtReactHost.cpp:454-465`) overrides only two other flags. `BaseParagraphProps::isSelectable` is not read by the adapter. If the flag were on, the host would also need a `SelectableParagraph` descriptor, which `registeredBuiltinComponentNames` (`QtReactHost.cpp:313-341`) does not list.
- `allowFontScaling`: ignored. `Text.js` sets it on the native props; no QNX source reads `allowFontScaling` (only a router test mentions the name).
- `onTextLayout`: never called, as described under Events.
- Inline attachments (views inside Text): `QtTextLayoutManager.cpp` reports them as zero-sized. The comment states this platform has no attachment support.
- `textAlign` and `lineHeight` are paragraph properties of Qt Quick's `Text`, so a paragraph whose fragments differ uses the first fragment's values. `textAlign: 'end'` is the right edge whatever the writing direction.
- Font family in rich text: Qt's CSS parser cannot read a backslash inside a string (`QCss::Scanner::preprocess` treats the next character as a new escape), so a backslash in a family name is dropped from the span's CSS. Quotes are escaped.
- `textTransform` and `fontVariant` are neither measured nor painted.
- `elide` without `numberOfLines`: `updateText` only sets elide inside the one-line and multi-line branches (`QtQuickMountingLayer.cpp:649-657`).

### Test coverage

`textAttributesMeasureAndPaintAgree` in `tests/cpp/QtReactHostHostTest.cpp` drives `nativeFabricUIManager` with real `Paragraph`, `Text` and `RawText` nodes. It checks that a single-style Text with `fontWeight: 'bold'`, italic, `letterSpacing` and `textDecorationLine` is painted with exactly the `QFont` the layout manager builds from the same attributes, and that the item's own text width is within a pixel of Yoga's measured width. It also checks a fixed `lineHeight` (measured and painted height 40), `textAlign: 'center'`, and that a quoted font family stays inside the rich-text CSS string. The playground test (`metroBundleRendersThroughReact`) checks `textFormat == 1` and the `font-size:20px` and `#ffcc00` declarations of a mixed-style Text. All of this is host evidence; none of it ran on a device.

## Minimal example

```tsx
import React from 'react';
import { Text, View } from 'react-native';

export default function App() {
  return (
    <View style={{ padding: 16, width: 240 }}>
      <Text style={{ fontSize: 18, color: '#222222' }} numberOfLines={2} ellipsizeMode="tail">
        A long line of text that wraps and is cut at two lines with an ellipsis.
        <Text style={{ color: '#cc3300' }}> Nested spans use rich text.</Text>
      </Text>
    </View>
  );
}
```

## Known gaps

- Inline attachments have zero size.
- `selectable`, `allowFontScaling`, `textTransform`, `fontVariant` and `onTextLayout` have no effect. They are verified as dropped in the adapter and the layout manager, not just unfound.
- `textAlign` and `lineHeight` apply per paragraph, from the first fragment.
- Font weight, slant, letter spacing, decoration, alignment and line height are host-tested only; no device receipt covers them.
- Per-span `onPress` on nested Text, and `onPress` on a Text at all, have no recorded test.
- The Pi 400 receipts cover simple text rendering and packaged-font selection with Metro stopped. Wrapping, ellipsis and mixed styling are not separately evidenced on device.
- Pi 4 QSTI has no run.
