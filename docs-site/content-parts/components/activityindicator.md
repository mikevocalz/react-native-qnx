## Props

`ActivityIndicator` is React Native 0.88.1's own `Libraries/Components/ActivityIndicator/ActivityIndicator.js`. Because `Platform.OS` is `'qnx'`, it renders the Fabric host component `ActivityIndicatorView` inside a centering View. The host registers the descriptor (`vnext/src/runtime/QtReactHost.cpp:397-402`). The shipped runner registers the QML source for it (`vnext/probes/playground/main.cpp:234-269` and `:637-639`; `tests/cpp/QtReactHostHostTest.cpp:110` carries a copy). `applyActivityIndicator` (`vnext/src/fabric/ShadowViewMutationAdapter.cpp:572-596`) copies four props to the item through `QtQuickMountingLayer::updateActivityIndicator` (`vnext/src/fabric/QtQuickMountingLayer.cpp:653-672`).

| Prop                                                                 | Type      | Status              | Traced finding                                                                                                                                                                                                                                                                               |
| -------------------------------------------------------------------- | --------- | ------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `animating`                                                          | boolean   | supported           | Set as QML `animating`; it drives `NumberAnimation on rotation` (`running: root.animating`, `main.cpp:260-265`).                                                                                                                                                                             |
| `hidesWhenStopped`                                                   | boolean   | supported           | Set as QML `hidesWhenStopped`; the item is `visible: animating                                                                                                                                                                                                                               |     | !hidesWhenStopped` (`main.cpp:242`). |
| `color`                                                              | color     | supported           | Set only when `isColorMeaningful` (`ShadowViewMutationAdapter.cpp:586`). The JS default is `null` off iOS (`ActivityIndicator.js:114`), so an unset color keeps the QML default `#999999` (`main.cpp:238`).                                                                                  |
| `size` `'small'` or `'large'`                                        | string    | supported           | JS sets the style to 20 by 20 or 36 by 36 (`ActivityIndicator.js:181-188`) and sends `size`. The adapter writes `large` or `small` to a QML `size` property that the QML never reads; the visible size comes from layout, and the spinner draws at 0.8 of the smaller side (`main.cpp:246`). |
| `size` number                                                        | number    | supported by layout | `ActivityIndicator.js:136-137` sets `width` and `height` to the number and sends no `size`, so the native prop defaults to `Small` (`FBReactNativeSpec/Props.h:55`). The spinner then scales with the Yoga box. No test mounts a numeric size.                                               |
| `style` and layout props                                             | ViewStyle | supported           | Yoga, then `updateStyle` (opacity, background, border).                                                                                                                                                                                                                                      |
| `accessibilityLabel`, `accessibilityRole`, other accessibility props | various   | partial             | `updateStyle` writes them as dynamic QML properties on the item (`QtQuickMountingLayer.cpp:459-482`). The Qt Accessible bridge runs only for items whose component name is `View` (`QtQuickMountingLayer.cpp:221, 484`), so the indicator is not exposed to it.                              |
| `testID`                                                             | string    | No evidence found   | Files traced: `ShadowViewMutationAdapter.cpp`, `QtQuickMountingLayer.cpp`, `QtViewAccessibility.cpp`, and a grep of `vnext/src` for `testID`. Only the expo-image bridge reads it.                                                                                                           |

## Events

`ActivityIndicator` has no events. The adapter connects no emitter for `ActivityIndicatorView`.

## Platform behavior on QNX

The spinner is a QML `Item` with a circular track and a rotating arm, both drawn in the indicator color, one turn per second (`main.cpp:234-269`).

The host test `activityIndicatorMounts` (`tests/cpp/QtReactHostHostTest.cpp:1988-2024`) mounts `RNQnxActivityIndicator` (`apps/rn-playground/index.js:272-283`, `size: 'large'`, `color: '#00aa66'`) and checks a 36 by 36 item with `animating` true, `hidesWhenStopped` true, `size` `large` and `color` `#00aa66`. It is the only automated check. No Pi 400 or Pi 4 QSTI receipt names this component, so both device columns read unverified.

## Minimal example

```tsx
import React from 'react';
import { ActivityIndicator, View } from 'react-native';

export default function Loading() {
  return (
    <View style={{ flex: 1, alignItems: 'center', justifyContent: 'center' }}>
      <ActivityIndicator animating size="large" color="#00aa66" hidesWhenStopped />
    </View>
  );
}
```

## Known gaps

- The Pi 400 gallery shows the spinner at two different angles. This does not measure animation speed or smoothness or verify `hidesWhenStopped` on the board.
- The QML `size` property is dead. Only layout size changes the look.
- Numeric `size` is traced from code, not tested.
