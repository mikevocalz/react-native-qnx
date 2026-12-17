## Props

The Qt Quick scroll item has no native pull view, so the QNX `RefreshControl` (`packages/react-native-qnx/Libraries/Components/RefreshControl/RefreshControl.js`) is a JavaScript component. While `refreshing === true` it renders a `View` row (`paddingVertical: 12`, centered, `accessibilityRole: 'progressbar'`, `accessibilityLabel` set to `title` or `'Refreshing'`) holding an `ActivityIndicator` and an optional `title`. Otherwise it renders `null` and takes no space. `refreshing: false` is its only default. The pull is detected by the QNX `ScrollView` (`packages/react-native-qnx/Libraries/Components/ScrollView/ScrollView.js`, a copy of React Native 0.88.1's file with each edit marked `QNX`) from the `refreshControl` element's props. A vertical `ScrollView` also mounts the element as the first child of its content container, above the rows (`ScrollView.js:721-727`).

| Prop                      | Type     | Status    | Traced finding                                                                                                                                                         |
| ------------------------- | -------- | --------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onRefresh`               | function | supported | Called once per pull, as soon as one finger has gone down at the top of a vertical `ScrollView` and travelled 72 points downward (`PullToRefresh.js`). Host test only. |
| `refreshing`              | boolean  | read      | While `true`, a pull does nothing, so the app controls when the next refresh may start, and the control draws its spinner row.                                         |
| `enabled`                 | boolean  | read      | `false` disables the pull.                                                                                                                                             |
| `tintColor`, `colors`     | color    | supported | Spinner color: `tintColor` first, then `colors[0]`, else the `ActivityIndicator` default.                                                                              |
| `size`                    | string   | supported | `'large'` draws the large spinner; any other value draws the small one.                                                                                                |
| `title`, `titleColor`     | string   | supported | `title` is drawn under the spinner in `titleColor` and becomes the row's `accessibilityLabel`.                                                                         |
| `progressBackgroundColor` | color    | supported | Fills the spinner row.                                                                                                                                                 |
| `progressViewOffset`      | number   | supported | Applied as the row's `marginTop`.                                                                                                                                      |

## Events

| Event       | Status                        | Note                                                                                                                                                                                                                   |
| ----------- | ----------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onRefresh` | host-tested and Pi 400 scoped | Fires from `onTouchStart`, `onTouchMove` and `onScroll` events the host already delivers, through `tests/js/pull-to-refresh.test.mjs`. The November 24 Pi 400 rerun also exercised the callback with an injected drag. |

## Platform behavior on QNX

React Native 0.88.1's `ScrollView.js:1922-1960` mounts a `refreshControl` only when `Platform.OS` is `'ios'` (a child of the native scroll view) or `'android'` (a wrapping swipe layout). `Platform.OS` is `'qnx'`, so the element was dropped and `onRefresh` had no path to run. That, and a `RefreshControl` that did nothing, is why a drag and five wheel notches at the top fired no `onRefresh` on the Pi 400 (2026-11-24).

The Qt Quick scroll item stops at its bounds (`boundsBehavior: Flickable.StopAtBounds` in the QML the playground registers), so a drag at the top moves nothing and sends no scroll event. The host does send touch events with the finger's page position. The QNX `ScrollView` records the vertical offset from `onScroll`, arms a pull when a single finger goes down at offset 0 or less, disarms it if the content scrolls, and calls the control's `onRefresh` once the finger has moved 72 points down. It fires at the threshold, not on release, because the scroll item may take over the touch and end it with a cancel. `FlatList`, `SectionList` and `VirtualizedList` build their `RefreshControl` and pass it down, so their `onRefresh` works the same way. `VirtualizedList` still asserts that `refreshing` is a boolean when `onRefresh` is set.

Mouse wheel and keyboard do not start a refresh: the scroll item reports nothing at the top for either.

## Unsupported or partial props

- The spinner row appears only while `refreshing` is `true`. Nothing follows the finger during the pull.
- Vertical `ScrollView` only. A `horizontal` `ScrollView` neither refreshes nor mounts the control.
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

On QNX a 72 point downward pull at the top also calls `reload`. The control shows a spinner only while `refreshing` is `true`, so the `Button` stays as a way to refresh with a mouse or keyboard, which cannot start a pull.

## Known gaps

- The host test drives the JavaScript touch handler. In the Pi 400 rerun, a 140 px injected drag fired one callback in each of two runs. A 40 px drag and wheel notches did not. Physical touch and QNX VM coverage are not established.
- No native overscroll or spring-back. The spinner row is covered by `tests/js/pull-to-refresh.test.mjs` only; no Pi 400 run has shown it ([host component receipt](https://github.com/mikevocalz/react-native-qnx/blob/main/docs/evidence/host-components-2026-12-17/README.md)).
