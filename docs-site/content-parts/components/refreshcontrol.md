## Props

`RefreshControl` renders nothing on QNX, and it never needs to: the Qt Quick scroll item has no native pull view. The pull is detected by the QNX `ScrollView` (`packages/react-native-qnx/Libraries/Components/ScrollView/ScrollView.js`, a copy of React Native 0.88.1's file with three marked edits) from the `refreshControl` element's props. `RefreshControl.js` itself is a null-returning function with `refreshing: false` as its only default.

| Prop                                                                                                  | Type     | Status             | Traced finding                                                                                                                                                         |
| ----------------------------------------------------------------------------------------------------- | -------- | ------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onRefresh`                                                                                           | function | supported          | Called once per pull, as soon as one finger has gone down at the top of a vertical `ScrollView` and travelled 72 points downward (`PullToRefresh.js`). Host test only. |
| `refreshing`                                                                                          | boolean  | read               | While `true`, a pull does nothing, so the app controls when the next refresh may start. No spinner is drawn.                                                           |
| `enabled`                                                                                             | boolean  | read               | `false` disables the pull.                                                                                                                                             |
| `colors`, `tintColor`, `title`, `titleColor`, `progressBackgroundColor`, `progressViewOffset`, `size` | various  | accepted-no-effect | There is no indicator to style.                                                                                                                                        |

## Events

| Event       | Status                        | Note                                                                                                                                                                                                                   |
| ----------- | ----------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onRefresh` | host-tested and Pi 400 scoped | Fires from `onTouchStart`, `onTouchMove` and `onScroll` events the host already delivers, through `tests/js/pull-to-refresh.test.mjs`. The November 24 Pi 400 rerun also exercised the callback with an injected drag. |

## Platform behavior on QNX

React Native 0.88.1's `ScrollView.js:1922-1960` mounts a `refreshControl` only when `Platform.OS` is `'ios'` (a child of the native scroll view) or `'android'` (a wrapping swipe layout). `Platform.OS` is `'qnx'`, so the element was dropped and `onRefresh` had no path to run. That, and a `RefreshControl` that did nothing, is why a drag and five wheel notches at the top fired no `onRefresh` on the Pi 400 (2026-11-24).

The Qt Quick scroll item stops at its bounds (`boundsBehavior: Flickable.StopAtBounds` in the QML the playground registers), so a drag at the top moves nothing and sends no scroll event. The host does send touch events with the finger's page position. The QNX `ScrollView` records the vertical offset from `onScroll`, arms a pull when a single finger goes down at offset 0 or less, disarms it if the content scrolls, and calls the control's `onRefresh` once the finger has moved 72 points down. It fires at the threshold, not on release, because the scroll item may take over the touch and end it with a cancel. `FlatList`, `SectionList` and `VirtualizedList` build their `RefreshControl` and pass it down, so their `onRefresh` works the same way. `VirtualizedList` still asserts that `refreshing` is a boolean when `onRefresh` is set.

Mouse wheel and keyboard do not start a refresh: the scroll item reports nothing at the top for either.

## Unsupported or partial props

- No indicator: nothing shows while `refreshing` is `true`, and nothing follows the finger. An app that wants feedback renders its own, for example in the list header.
- Vertical `ScrollView` only. `horizontal` never refreshes.
- Touch only. A mouse drag counts only if the host delivers it as touch events.
- The threshold is fixed at 72 points.

## Minimal example

```tsx
import React, { useCallback, useState } from 'react';
import { Button, FlatList, RefreshControl, Text } from 'react-native';

export default function Feed() {
  const [refreshing, setRefreshing] = useState(false);
  const [items, setItems] = useState(['a', 'b', 'c']);

  const reload = useCallback(() => {
    setRefreshing(true);
    setItems((prev) => [...prev, String(prev.length)]);
    setRefreshing(false);
  }, []);

  return (
    <FlatList
      data={items}
      keyExtractor={(item) => item}
      renderItem={({ item }) => <Text>{item}</Text>}
      ListHeaderComponent={<Button title="Reload" onPress={reload} />}
      refreshControl={<RefreshControl refreshing={refreshing} onRefresh={reload} />}
    />
  );
}
```

On QNX a 72 point downward pull at the top also calls `reload`. The `refreshControl` element draws nothing, so the `Button` stays as a visible way to refresh.

## Known gaps

- The host test drives the JavaScript touch handler. In the Pi 400 rerun, a 140 px injected drag fired one callback in each of two runs. A 40 px drag and wheel notches did not. Physical touch and QNX VM coverage are not established.
- No native overscroll, spring-back or indicator.
