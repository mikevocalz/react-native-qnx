## Props

`View` is React Native's own component. On QNX the Fabric `View` descriptor is registered in `vnext/src/runtime/QtReactHost.cpp`, and `toViewStyle` in `vnext/src/fabric/ShadowViewMutationAdapter.cpp` converts the resolved `ViewProps` into a `ViewStyle` that `QtQuickMountingLayer::updateStyle` applies to a Qt Quick item.

| Prop                                                                                                                     | Type          | Status    | Source-backed note                                                                                                                     |
| ------------------------------------------------------------------------------------------------------------------------ | ------------- | --------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| Yoga layout props (`flex`, `padding`, `position`, and so on)                                                             | style         | supported | Yoga output is applied as absolute geometry by `updateLayout`.                                                                         |
| `backgroundColor`                                                                                                        | color         | supported | Packed to ARGB and set on the item's `backgroundColor` property.                                                                       |
| `opacity`                                                                                                                | number        | supported | `QQuickItem::setOpacity`.                                                                                                              |
| `borderRadius` and per-corner radii                                                                                      | number        | supported | Uniform radii use `Rectangle.radius`; differing corners use the `Rectangle`'s per-corner radii.                                        |
| `borderWidth`, `borderColor` and the per-edge forms                                                                      | number, color | supported | Uniform borders use `Rectangle.border`. Differing edges are drawn one by one, each with its own width and color (`QtBorderEdgesItem`). |
| `transform`                                                                                                              | array         | partial   | Only translate, scale and rotateZ operations are read.                                                                                 |
| `accessible`, `accessibilityLabel`, `accessibilityRole`, `accessibilityHint`, `accessibilityValue`, `accessibilityState` | various       | partial   | Forwarded as QML dynamic properties. The Qt accessibility bridge is a build option, default OFF.                                       |
| `onLayout`                                                                                                               | function      | supported | Emitted only when the prop is set.                                                                                                     |
| Responder props                                                                                                          | function      | supported | React's responder negotiation runs over the touch events; covered by a host test per `docs/component-support.md`.                      |
| `overflow`                                                                                                               | string        | partial   | `visible` (the default) does not clip; `hidden` and `scroll` clip children to the View's rectangle, not its rounded corners.           |
| `pointerEvents`                                                                                                          | string        | supported | The touch hit test honors `none`, `box-none` and `box-only`. Siblings under a skipped view can take the touch.                         |
| `hitSlop`                                                                                                                | edge insets   | ignored   | Hit testing uses item geometry. Pressability's own `hitSlop` handling is JavaScript.                                                   |
| `shadowColor`, `shadowOffset`, `shadowOpacity`, `shadowRadius`, `elevation`                                              | various       | ignored   | Parsed by React Native's `ViewProps`, never read on this platform.                                                                     |

## Events

| Event                                       | Status    | Note                                                                                                                                    |
| ------------------------------------------- | --------- | --------------------------------------------------------------------------------------------------------------------------------------- |
| `onLayout`                                  | supported | `ViewEventEmitter::onLayout` is called when the layout is applied and `props->onLayout` is set.                                         |
| `onTouchStart`, `onTouchMove`, `onTouchEnd` | partial   | `QtTouchDispatcher` hit-tests the item tree, ordering siblings by `z`. Single pointer from the mouse, multi-pointer from `QTouchEvent`. |
| `onResponderGrant`, `onResponderRelease`    | supported | Same path as the touch events.                                                                                                          |

## Platform behavior on QNX

Yoga is the only layout authority. Each View becomes a Qt Quick item whose position and size come from the Yoga frame, and `translateX` and `translateY` are added on top of that frame. See [threading](/docs/explanation/threading) for where mounting runs.

Clipping follows `overflow`, as in React Native. `toViewStyle` reads `yogaStyle.overflow()` into `ViewStyle::overflow`, and `QtQuickMountingLayer::updateStyle` (`QtQuickMountingLayer.cpp:420-425`) calls `setClip` on items created from the `View` QML type: off for `visible`, on for `hidden` and `scroll`. The View QML used by the playground host (`vnext/probes/playground/main.cpp`, `kViewSource`) starts with `clip: false`. ScrollView, TextInput and Modal items are not View items, so they keep the clip their own QML sets. `tests/cpp/ShadowViewMutationAdapterHostTest.cpp` covers the default, `hidden`, `scroll`, the switch back on Update, the synchronous props path and an unchanged ScrollView clip. The contract between the adapter and the mounting layer is the `ViewStyle` struct in `vnext/include/react-native-qnx/fabric/QtQuickMountingLayer.h:70-107`: opacity, background, border radii, border width and color, translate, scale, rotation, overflow and the accessibility fields. A style prop that is not a field of that struct cannot reach the item.

## Unsupported or partial props

- `overflow`: the clip is the item's rectangle (`QQuickItem::setClip`), so `overflow: 'hidden'` with a `borderRadius` does not round the clipped children. Hit testing is unchanged by the clip: `QtTouchDispatcher` only descends into children whose parent rectangle contains the point, whatever `overflow` says.
- `pointerEvents`: honored for every mounted view whose props are `ViewProps`. The adapter copies `ViewProps::pointerEvents` (the prop and `style.pointerEvents` both land there) to the item as the dynamic property `rnqnxPointerEvents` on create and update, and removes it for `auto` (`applyPointerEvents`, `ShadowViewMutationAdapter.cpp`). `deepestItemAt` (`QtTouchDispatcher.cpp`) reads it: `none` skips the view and everything under it, `box-none` skips the view and the items its QML type creates but not its subviews, `box-only` returns the view without looking at its subviews. A skipped view lets the search continue with the siblings below it. SVG element items keep their own rule (`passesTouchesToChildren`). Host tests: the five `pointerEvents*` cases in `tests/cpp/QtReactHostHostTest.cpp`. No device run covers it. Gesture-handler hit areas (`QtGesturePlatform.cpp`) test one view's rectangle and do not read `pointerEvents`.
- `hitSlop`: ignored by the native hit test, which tests the item rectangle only (`visiblyContains`, `QtTouchDispatcher.cpp:129-135`). `Pressable` and the `Touchable*` components implement `hitSlop` in JavaScript Pressability as a press retention region measured with `UIManager.measure` (`react-native/Libraries/Pressability/Pressability.js:840-870`). That region widens where a move or release still counts as a press. It does not make the press start outside the item rectangle. The only native `hitSlop` reader is `QtExpoImageBridge.cpp:158`, for the separate expo-image view.
- `shadowColor`, `shadowOffset`, `shadowOpacity`, `shadowRadius`: React Native parses them into `BaseViewProps` (`ReactCommon/react/renderer/components/view/BaseViewProps.h:64-67`). A search of `vnext/` and `native/` finds no reader, and the View QML has no `layer.effect` or shadow item. They render nothing.
- `elevation`: same result. No reader in `vnext/` or `native/` (the only `elevation` hits are SVG lighting filters).
- `transform` skew, perspective, `transformOrigin` and arbitrary matrices: the loop in `toViewStyle` handles Translate, Scale and Rotate and ignores every other operation type (`default: break`, line 316).
- Scale uses only the x factor (`style.scale *= op.x.value`, line 310), and `QQuickItem::setScale` takes one factor for both axes. `scaleY` produces an operation with x equal to 1, so it has no effect. `scaleX: -1` sets scale to -1, which flips both axes. `viewTransformApplies` (`tests/cpp/QtReactHostHostTest.cpp:2186`) covers only a uniform `scale: 1.5`. This matters for `inverted` lists (see [FlatList](/docs/reference/components/flatlist)).
- `borderRadius` with `overflow`: children are clipped to the item rectangle, not the rounded shape (`docs/component-support.md`, View props table).
- `borderStyle`: not read. Every border is solid, `dashed` and `dotted` included.
- A border edge with a width but no color draws nothing, where iOS and Android draw it black. The uniform and per-edge paths agree on this.
- Accessibility: with the bridge OFF there is no screen reader output. `updateStyle` can return `MountError::UnsupportedAccessibility` when the bridge is ON and a prop combination cannot be mapped.

## Minimal example

```tsx
import React from 'react';
import { View } from 'react-native';

export default function App() {
  return (
    <View
      style={{
        flex: 1,
        alignItems: 'center',
        justifyContent: 'center',
        backgroundColor: '#202830',
      }}
    >
      <View
        style={{
          width: 120,
          height: 60,
          borderRadius: 8,
          backgroundColor: '#3aa675',
          opacity: 0.9,
        }}
        onLayout={(event) => console.log(event.nativeEvent.layout)}
      />
    </View>
  );
}
```

## Known gaps

- Qt Quick's accessibility engine is not connected unless the bridge is enabled. Pi 400 evidence covers generic View semantic queries and activate delivery with semantic-label updates only. Qt action-list and custom-label parity, the RN disabled state, values and reader output are unqualified (see the notes above).
- Pi 4 QSTI has no run.
- Touch hardware (USB, touchscreen) input is listed as unverified in `docs/component-support.md`.
- Overflow, `hitSlop` and shadows are dropped in the adapter, so a host that registers a different View QML cannot recover them. Whether Yoga uses `overflow` for layout was not traced.
- No test sets any of `overflow`, `hitSlop`, `shadow*` or `elevation` on a View.
