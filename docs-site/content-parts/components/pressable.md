## Props

`Pressable` has no QNX override: `packages/react-native-qnx/Libraries/Components` contains only Button, KeyboardAvoidingView, RefreshControl, ScrollView, StatusBar, Switch and TextInput. The component is React Native's own (RN 0.88.2 per the evidence receipt). It builds a `Pressability` config (`Pressable.js:283-345` upstream) and attaches responder handlers to a `View`. React decides press, long press and cancel in JavaScript from the four Fabric touch events, using `setTimeout` for delays (`Pressability.js:464-478`). Host tests install the timers module (`installTimers()` in every fixture in `tests/cpp/QtReactHostHostTest.cpp`).

What the native touch path delivers: Fabric `onTouchStart`, `onTouchMove`, `onTouchEnd` and `onTouchCancel`, nothing else. `QtTouchDispatcher::emitTouchEvent` (`vnext/src/fabric/QtTouchDispatcher.cpp:227-247`) and the mouse branch (lines 280-360) call only those four emitter methods. It handles `QMouseEvent` press, move and release, `QTouchEvent` begin, update and end, and, with the input lifecycle on, `TouchCancel`, `WindowDeactivate` and `UngrabMouse` as cancel (lines 251-278). No hover, pointer enter or pointer leave event is emitted: the host test `mouseCaptureCancellationDoesNotCreateHoverTouches` sends a button-less `MouseMove` and expects `dispatchedCount() == 0` (`tests/cpp/QtReactHostHostTest.cpp:1117-1127`, lifecycle on). Hit testing uses item geometry only (`deepestItemAt`, `hitTest`, lines 141-225). The one other path is a `click` event for accessible views that subscribe to it (`ShadowViewMutationAdapter.cpp:1038-1050`).

| Prop                                 | Status            | Trace                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| ------------------------------------ | ----------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onPressIn`, `onPressOut`, `onPress` | supported         | `tests/cpp/QtPressableProbe.cpp:120-127` presses and releases a mouse button and expects the order `in`, `out`, `press`. Also touch cancel (lines 129-144), window deactivation (147-155), unmount and remount (162-181). Fixture: `apps/rn-playground/pressable-probe.js`.                                                                                                                                                                                                                                                                                                                                                                        |
| `disabled`                           | supported         | The probe's second `Pressable` is disabled and produces no events (`QtPressableProbe.cpp:159`).                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                    |
| `onLongPress`, `delayLongPress`      | JS-only, untested | Pure JS timer in `Pressability.js:471-478`. The probe holds a press only long enough to pass the 130 ms minimum press duration (`Pressability.js:264`) and never reaches the long-press delay. No other test sets either prop.                                                                                                                                                                                                                                                                                                                                                                                                                     |
| `hitSlop`                            | partly effective  | Pressable passes it both to `Pressability` and to the `View` props. Native code does not read it for views: the only reader under `vnext/` is `ExpoImageItem` (`QtExpoImageBridge.cpp:158`, `ExpoImageItem.cpp:283`). Because `QtTouchDispatcher::hitTest` uses item geometry, a press cannot start outside the view's box. `Pressability` still adds `hitSlop` to the region it uses to decide whether a moving touch is inside (`Pressability.js:840-860`). That region comes from `measure` on the shadow tree (`Pressability.js:800-808`, C++ `dom::measure` at `UIManagerBinding.cpp:649-675`), which does not involve Qt. No test covers it. |
| `pressRetentionOffset`               | JS-only, untested | Forwarded as `pressRectOffset` (`Pressable.js:292`) and applied at `Pressability.js:861-867`. Same measure dependency as `hitSlop`. No test.                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                       |
| `android_ripple`                     | no effect         | `useAndroidRippleForView.js:57` builds the ripple only when `Platform.OS === 'android'`. The QNX `Platform.OS` is `qnx` (`packages/react-native-qnx/Libraries/Utilities/Platform.js:32`).                                                                                                                                                                                                                                                                                                                                                                                                                                                          |
| `onHoverIn`, `onHoverOut`            | not delivered     | `Pressability` wires hover through `onPointerEnter` and `onPointerLeave` behind a feature flag (`Pressability.js:559-580`). The dispatcher emits neither. No evidence found that the flag is on.                                                                                                                                                                                                                                                                                                                                                                                                                                                   |
| `style`, `children`                  | supported         | Renders as a `View`.                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                               |

## Events

| Event                                | Status                      | Note                                                                                                        |
| ------------------------------------ | --------------------------- | ----------------------------------------------------------------------------------------------------------- |
| `onPress`, `onPressIn`, `onPressOut` | supported                   | Probe log: `RNQNX_PRESSABLE_OK tap cancel deactivate disabled unmount remount callbacks=11`.                |
| Touch cancel                         | supported with lifecycle on | Delivered on `QEvent::TouchCancel`, window deactivation and mouse ungrab (`QtTouchDispatcher.cpp:251-278`). |
| `onLongPress`                        | not tested                  | See table.                                                                                                  |
| `onHoverIn`, `onHoverOut`            | not delivered               | No pointer enter or leave event exists in the native path.                                                  |

## Platform behavior on QNX

The input lifecycle is behind a default-OFF CMake option. React Native 0.88.2 forwards null-target `topTouchCancel` upstream, which is the remount fix. Before 0.88.2, a press pending during `stopSurface` leaves responder state alive and the next `onPressIn` never runs (receipt `docs/evidence/pressable-qnx-2026-11-07.md`). A claimed responder keeps the gesture for its remainder (`QtTouchDispatcher.cpp:299-302`).

## Unsupported or partial props

- `android_ripple`: no effect, see above.
- `onHoverIn`, `onHoverOut`: never fire.
- `hitSlop` cannot enlarge the area in which a press starts.
- `pointerEvents` on ordinary views: the hit test honors `none`, `box-none` and `box-only` (`deepestItemAt`, `QtTouchDispatcher.cpp`), so a `Pressable` under such a view receives the press. Host-tested in `tests/cpp/QtReactHostHostTest.cpp` (`pointerEvents*`); not run on a device.
- Gesture handler integration: the receipt states it does not implement RNGH or Worklets.

## Minimal example

```tsx
import { useState } from 'react';
import { Pressable, Text } from 'react-native';

export default function Counter() {
  const [n, setN] = useState(0);
  return (
    <Pressable onPress={() => setN(n + 1)} style={{ padding: 12, backgroundColor: '#ddd' }}>
      <Text>Pressed {n} times</Text>
    </Pressable>
  );
}
```

## Known gaps

- Pi 400 evidence uses synthetic Qt and Screen input. The nested-modal fixture verifies press isolation for the covered and disabled controls it exercises. Physical HID delivery remains unverified.
- These Pressable receipts do not test composition with Gesture Handler and Worklets. See their separate audit in `docs/reanimated-gesture-handler-qnx.md`.
- The input lifecycle is default OFF; with it off, no evidence covers cancel and remount recovery.
- Long press, retention offset and `hitSlop` regions have no test on QNX.
- Pi 4 QSTI is untested.
