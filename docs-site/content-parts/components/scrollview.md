## Props

`ScrollView` is a QNX copy of React Native 0.89.1's JavaScript component (`packages/react-native-qnx/Libraries/Components/ScrollView/ScrollView.js`; its one functional change is pull-to-refresh: touch detection and mounting the control, see `refreshControl`) over the Fabric `ScrollView` descriptor (`ScrollViewComponentDescriptor`, registered in `vnext/src/runtime/QtReactHost.cpp`). The adapter mounts it as a Qt Quick `Flickable`. The shared Qt host registers the production Flickable in `vnext/src/embed/CoreViewTypes.cpp`.

## Rotary input

For hardware that reports each detent as an Up or Down key pair, configure the Qt host with `-DRNQNX_ENABLE_WHEEL_KEYS=ON` and rebuild. The option defaults to OFF. Use one event source per detent. Mouse wheels already use Qt wheel events.

The first interactive list can claim idle focus. Tap or drag a different list to select it. Each unmodified key press moves the focused ScrollView along its axis by up to 100 logical units or one third of the viewport, whichever is smaller. Auto-repeat and release do not add steps. At the edge the focused list keeps the turn. LegendList uses the same path when backed by this ScrollView. The host must deliver the events to the app window.

## Scroll properties

| Prop                                                                                               | Type     | Status    | Source-backed note                                                                                                                                                                 |
| -------------------------------------------------------------------------------------------------- | -------- | --------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `style`, `contentContainerStyle`                                                                   | style    | supported | Laid out by Yoga; children go into the Flickable's `contentItem`.                                                                                                                  |
| `style.backgroundColor`                                                                            | color    | supported | The QML draws it behind the content (`backgroundColor` property).                                                                                                                  |
| `horizontal`                                                                                       | boolean  | partial   | JavaScript lays children out in a row. Native sets the Flickable axis.                                                                                                             |
| `zoomScale`                                                                                        | number   | partial   | Echoed in scroll events; visible content scale stays 1.                                                                                                                            |
| `onScroll`, `onScrollBeginDrag`, `onScrollEndDrag`, `onMomentumScrollBegin`, `onMomentumScrollEnd` | function | supported | See Events.                                                                                                                                                                        |
| `scrollEnabled`                                                                                    | boolean  | supported | Controls the Flickable’s `interactive` property.                                                                                                                                   |
| `pagingEnabled`                                                                                    | boolean  | ignored   | React Native computes it with `Platform.select` keyed on `ios` and `android`, which returns undefined on `qnx`. Native never reads it either.                                      |
| `snapToInterval`                                                                                   | number   | ignored   | Passed through as a prop; no native reader.                                                                                                                                        |
| `showsVerticalScrollIndicator`, `showsHorizontalScrollIndicator`                                   | boolean  | ignored   | The QML has no scroll bar item at all, so no indicator is drawn for either value.                                                                                                  |
| `contentInset`                                                                                     | insets   | ignored   | No native reader. (`contentInset` in `native/window-chrome` is the title bar height, a different thing.)                                                                           |
| `bounces`                                                                                          | boolean  | ignored   | The QML fixes `boundsBehavior: Flickable.StopAtBounds`.                                                                                                                            |
| `refreshControl`                                                                                   | element  | partial   | Mounted above the rows on a vertical `ScrollView`. Its `onRefresh`, `refreshing` and `enabled` props drive a touch-detected pull.                                                  |
| `stickyHeaderIndices`                                                                              | number[] | supported | Implemented in React Native's `ScrollView.js` with Animated on `onScroll`. Host test `stickyHeaderFollowsEveryScrollChange` pins the header through user and programmatic scrolls. |
| `keyboardDismissMode`, `scrollEventThrottle`, `decelerationRate`                                   | various  | ignored   | No native reader. `scrollEventThrottle` has no effect because every offset change emits `onScroll`.                                                                                |

## Events

| Event                                          | Status    | Source                                                                                                                         |
| ---------------------------------------------- | --------- | ------------------------------------------------------------------------------------------------------------------------------ |
| `onScroll`                                     | supported | Qt `contentXChanged` and `contentYChanged` signals, via `QtScrollBridge`.                                                      |
| `onScrollBeginDrag`                            | supported | `dragStarted`.                                                                                                                 |
| `onScrollEndDrag`                              | supported | `dragEnded`; velocity from `horizontalVelocity` and `verticalVelocity`. `targetContentOffset` is set equal to `contentOffset`. |
| `onMomentumScrollBegin`, `onMomentumScrollEnd` | supported | `flickStarted` and `flickEnded`.                                                                                               |

Each event carries `contentOffset`, `contentSize`, `containerSize` and `zoomScale` (`connectScrollEvents` in `ShadowViewMutationAdapter.cpp`).

## Platform behavior on QNX

Qt's Flickable does not derive its content size from its children. `updateScrollContentSize` recomputes `contentWidth` and `contentHeight` from the children's extents on every insert, remove and child layout change. Mounting redirects children to `contentItem`, since that is what scrolls. The QML adds a `WheelHandler` that scrolls a fixed 100 units per wheel notch and treats the QNX plugin's notch value as 10 rather than 120, per its comment.

Commands: `scrollTo(x, y)` sets `contentX` and `contentY`; `scrollToEnd` sets one axis to `contentSize - viewport`. Both ignore the `animated` flag (the parameter is unnamed or commented out in `QtQuickMountingLayer.cpp`).

Yoga collapsed a ScrollView to zero height in an early host test until the app set `flexShrink: 0` on it (`docs/handoff/TEST_STATUS.md`, "ScrollView scrolls").

## Unsupported or partial props

`ShadowViewMutationAdapter::applyScrollBehavior` forwards the axis and interaction settings to `QtScrollSnap`. Setting `scrollEnabled={false}` disables drag and wheel handling on that view.

- `pagingEnabled`: dropped before it reaches native. `ScrollView.js` (React Native 0.89.1, lines 1902-1915) sets it with `Platform.select` over `ios` and `android` only. The QNX `Platform.select` (`packages/react-native-qnx/Libraries/Utilities/Platform.js:65`) falls back to `native` or `default`, and neither key is given, so the value is `undefined`. `snapToInterval`, `snapToOffsets` and `snapToAlignment` pass through unchanged and are read by the native scroll adapter.
- `showsVerticalScrollIndicator`, `showsHorizontalScrollIndicator`: ignored in both directions. The QML contains no `ScrollBar` or `ScrollIndicator`, so there is no indicator to show or hide.
- `contentInset`: ignored. No `contentInset` reader exists in `vnext/` for ScrollView (the other hits are in `native/window-chrome`, a different quantity).
- `bounces`: ignored; the QML sets `StopAtBounds`.
- `refreshControl`: upstream `ScrollView.js` lines 1922-1965 branch on `Platform.OS === 'ios'` and `'android'`. The QNX copy (`packages/react-native-qnx/Libraries/Components/ScrollView/ScrollView.js`) adds a `qnx` branch for vertical scroll views (lines 721-727) that mounts the element as the first child of the content container, above the rows, where it draws a spinner row while `refreshing` is `true`. It also reads the element's `onRefresh`, `refreshing` and `enabled` props and calls `onRefresh` when a finger pulls 72 points down from the top. A `horizontal` `ScrollView` does not mount the element. Host test only. See [RefreshControl](/docs/reference/components/refreshcontrol).
- `stickyHeaderIndices`: JavaScript. `ScrollView.js` wraps the indexed children in `ScrollViewStickyHeader`, attaches an Animated native event to `onScroll` (lines 1187-1201), and sets `scrollEventThrottle` to 1. The header moves with a `translateY` transform, which `toViewStyle` and `viewStyleFromDynamic` do apply. Every change of `contentY` emits `onScroll`, whether it comes from a drag, `scrollTo`, the `contentOffset` prop or the host, so the header follows all of them. Host test `stickyHeaderFollowsEveryScrollChange` (`tests/cpp/QtReactHostHostTest.cpp`) checks the header sits at the ScrollView's top edge after an initial `contentOffset` of 40, `scrollTo(200)`, a `contentOffset` prop of 300, a host `contentY` of 120 and `scrollTo(0)`. Host evidence only; sticky headers were not inspected on the Pi 400.
- `keyboardDismissMode`: the JavaScript branch is `Platform.OS === 'android'` (line 1385). No effect on `qnx`.
- `animated` on `scrollTo` and `scrollToEnd`: ignored, the offset jumps. The adapter passes a literal `false` (`ShadowViewMutationAdapter.cpp:1312`), and `scrollToEnd` leaves its `animated` parameter unused (`QtQuickMountingLayer.cpp:835-840`).
- `zoomScale` and pinch zoom: reported only.
- `onContentSizeChange`: driven from the layout event of the content container (JavaScript), not native. The FlatList host test confirms it arrives (`__listContentH`).

## Minimal example

```tsx
import React from 'react';
import { ScrollView, Text, View } from 'react-native';

export default function App() {
  return (
    <ScrollView
      style={{ height: 200, flexShrink: 0 }}
      onScroll={(e) => console.log(e.nativeEvent.contentOffset.y)}
      scrollEventThrottle={16}
    >
      {Array.from({ length: 30 }, (_, i) => (
        <View key={i} style={{ height: 40, justifyContent: 'center' }}>
          <Text>Row {i}</Text>
        </View>
      ))}
    </ScrollView>
  );
}
```

## Known gaps

- Host tests drive `contentY` and invoke `dragStarted`, `dragEnded`, `flickStarted` and `flickEnded` directly (`tests/cpp/QtReactHostHostTest.cpp`). Real touch or wheel input into a ScrollView was not part of those tests.
- The Pi 400 gallery scrolled under injected wheel input. In the separate nested-modal fixture, neither modal produced a scroll callback or a visible move from injected wheel input. Physical mouse-wheel, touch and stock Pi 4 QSTI results are not established.
