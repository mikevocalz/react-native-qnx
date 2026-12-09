## Props

`TouchableOpacity` has no QNX override. It is React Native's component, built on `Pressability` with an `Animated.View` (`TouchableOpacity.js:168-173,232`). No file under `tests/` renders `TouchableOpacity` directly. `Button` renders it, and `buttonMounts` only checks that the mount succeeds (`tests/cpp/QtReactHostHostTest.cpp:2088-2116`).

Native touch path: only Fabric `onTouchStart`, `onTouchMove`, `onTouchEnd` and `onTouchCancel` reach React (`vnext/src/fabric/QtTouchDispatcher.cpp:227-247,280-360`). There is no hover or pointer enter and leave event, and hit testing uses item geometry (lines 141-225), so a press cannot start outside the view's box. Long-press and delay timing, `hitSlop` and `pressRetentionOffset` regions are computed in JavaScript by `Pressability` (`Pressability.js:464-478,800-867`) using `setTimeout` and a shadow-tree `measure`. The only press test is the `Pressable` probe (`tests/cpp/QtPressableProbe.cpp`), which covers press in, out, press, cancel, deactivation, disabled, unmount and remount, not long press or regions.

| Prop                                                             | Status            | Trace                                                                                                                                                                                                                                                                                                                                                                                                                                |
| ---------------------------------------------------------------- | ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ |
| `onPress`, `onPressIn`, `onPressOut`                             | inherited         | Same `Pressability` and touch path as `Pressable`; no direct test.                                                                                                                                                                                                                                                                                                                                                                   |
| `activeOpacity`                                                  | untested          | The press animates opacity to `activeOpacity ?? 0.2` with `Animated.timing`, `useNativeDriver: true` (`TouchableOpacity.js:168-177`). The NativeAnimated backend is created at `vnext/src/runtime/QtReactHost.cpp:1082`. The test `nativeAnimatedOpacity` checks an initial animated opacity of 0.5 on the Qt item (`QtReactHostHostTest.cpp:2573-2574`). No test presses a `TouchableOpacity` and reads the item opacity afterward. |
| `onLongPress`, `delayLongPress`, `delayPressIn`, `delayPressOut` | JS-only, untested | `Pressability` timers, see above.                                                                                                                                                                                                                                                                                                                                                                                                    |
| `hitSlop`                                                        | partial           | Enlarges only the JS retention region, not where a press can start.                                                                                                                                                                                                                                                                                                                                                                  |
| `disabled`                                                       | inherited         | Handled by `Pressability`; no direct test.                                                                                                                                                                                                                                                                                                                                                                                           |
| `style`, `children`                                              | supported         | Renders an `Animated.View`, which adds a hierarchy level.                                                                                                                                                                                                                                                                                                                                                                            |
| `hasTVPreferredFocus`, `nextFocus*`                              | not read          | No file under `vnext/` references them.                                                                                                                                                                                                                                                                                                                                                                                              |

## Events

| Event                                | Status    | Note                                                                                                 |
| ------------------------------------ | --------- | ---------------------------------------------------------------------------------------------------- |
| `onPress`, `onPressIn`, `onPressOut` | inherited | Evidence is the `Pressable` receipt `docs/evidence/pressable-qnx-2026-11-07.md`, not this component. |

## Platform behavior on QNX

React's JS responder logic decides when a press starts and ends. The dimming animation runs through NativeAnimated. If the backend were not connected, the opacity change would not reach the Qt item; No evidence found for that case, and the backend is created unconditionally at the line above.

## Unsupported or partial props

- Direct component coverage: none; props are exercised only indirectly via `Pressable`.
- `hasTVPreferredFocus`, `nextFocus*`: not read.
- `hitSlop`: cannot enlarge the starting area.

## Minimal example

```tsx
import { Text, TouchableOpacity } from 'react-native';

export default function Example() {
  return (
    <TouchableOpacity
      activeOpacity={0.6}
      onPress={() => console.log('tap')}
      style={{ padding: 12, backgroundColor: '#ccd' }}
    >
      <Text>Tap me</Text>
    </TouchableOpacity>
  );
}
```

## Known gaps

- The November 24 Pi 400 probe logged press-in, press-out and press, and an injected hold triggered long press. The opacity change was not measured.
- The Pi 400 probe covers this component directly. Broader responder cancellation coverage comes from the Pressable fixture.
- Physical HID is unverified.
- Pi 4 QSTI is untested.
