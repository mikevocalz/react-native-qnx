## Props

On QNX, React Native's `SafeAreaView` is a `View` with top padding for the window title bar. The [QNX override](https://github.com/mikevocalz/react-native-qnx/blob/main/packages/react-native-qnx/Libraries/Components/SafeAreaView/SafeAreaView.js) subscribes to inset changes and appends the current top padding to the supplied style. Other props follow the [View](/docs/reference/components/view) path. It does not reach the iOS native safe-area component.

| Prop                                                      | Status      | Traced finding                                                                                                                                                                                                              |
| --------------------------------------------------------- | ----------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `style` (layout, background, border, opacity, transforms) | supported   | Same path as View.                                                                                                                                                                                                          |
| `children`                                                | supported   | Mounted as View children.                                                                                                                                                                                                   |
| `testID`, accessibility props, other View props           | as View     | Same path as View. The Qt Accessible bridge keys on the component name `View` (`QtQuickMountingLayer.cpp:221`), and a `SafeAreaView` is created as `View`, so it is eligible when the opt-in accessibility bridge is built. |
| edges or inset-mode props                                 | unsupported | React Native's `SafeAreaView` has none.                                                                                                                                                                                     |

## Events

`SafeAreaView` defines no events of its own.

## Platform behavior on QNX

It adds the host-published top title-bar inset when one is exposed. The host test `safeAreaViewMounts` (`tests/cpp/QtReactHostHostTest.cpp:2226-2256`) mounts `RNQnxSafeAreaView` and checks that it mounts without failures as one child item. It does not measure geometry. Section 8 of `tests/js/qnx-public-entry-render.test.mjs` checks that a published inset change re-pads a mounted `SafeAreaView` without a remount, and that a removed inset pads nothing; `tests/js/qnx-title-bar-inset.test.mjs` covers the inset value itself.

System display insets and title-bar padding are separate. The QNX shim for `react-native-safe-area-context` also reads the host title-bar inset and applies it by edge and mode. Side and bottom system display insets are zero. The host publishes only the space the content must clear, so a bar already consumed by the surface layout is not applied a second time.

## Unsupported or partial props

The title-bar inset is the only inset a QNX window has: QNX Screen reports no notch, status bar or gesture area, so there is no system safe area to read beyond it. The QNX title-bar inset is window chrome, not display overscan or a bezel mask.

## Minimal example

```tsx
import React from 'react';
import { SafeAreaView, Text } from 'react-native';

export default function App() {
  return (
    <SafeAreaView style={{ flex: 1, backgroundColor: '#101820' }}>
      <Text style={{ color: 'white' }}>Content clears the QNX window chrome</Text>
    </SafeAreaView>
  );
}
```

## Known gaps

- The November 24 Pi 400 trial measured zero extra padding when the title bar consumed the inset and 44 px when the host exposed it. Displays with overscan are not compensated.
- The C++ host test checks that the node mounts, not geometry or styling. The padding checks run in the JavaScript test renderer ([host component receipt](https://github.com/mikevocalz/react-native-qnx/blob/main/docs/evidence/host-components-2026-12-17/README.md)).
- Stock Pi 4 QSTI remains untested.
