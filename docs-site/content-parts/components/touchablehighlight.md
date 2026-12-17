## Props

`TouchableHighlight` has no QNX override. `docs/component-support.json` records host `supported`, backed by `tests/js/qnx-touchables-sectionlist-render.test.mjs`, which mounts it through the QNX public entry with upstream `Pressability` and drives the responder props with synthetic touches. Its feedback does not use native animation: `_showUnderlay` calls `setState` with `extraStyles` (`TouchableHighlight.js:183-190`) and the child gets `opacity: activeOpacity ?? 0.85` and the underlay `backgroundColor: underlayColor ?? 'black'` (lines 172-181). That is an ordinary React re-render, so the change reaches Qt as a normal Fabric prop update on a `View`, the same path other style updates use. The test checks the underlay color and child opacity while pressed and that both clear afterwards; it does not check pixels.

Native touch path: only Fabric `onTouchStart`, `onTouchMove`, `onTouchEnd` and `onTouchCancel` reach React (`vnext/src/fabric/QtTouchDispatcher.cpp:227-247,280-360`). There is no hover or pointer enter and leave event, and hit testing uses item geometry (lines 141-225), so a press cannot start outside the view's box. Long-press and delay timing, `hitSlop` and `pressRetentionOffset` regions are computed in JavaScript by `Pressability` (`Pressability.js:464-478,800-867`) using `setTimeout` and a shadow-tree `measure`. The native press test is the `Pressable` probe (`tests/cpp/QtPressableProbe.cpp`), which covers press in, out, press, cancel, deactivation, disabled, unmount and remount, not long press or regions. `tests/js/qnx-touchables-sectionlist-render.test.mjs` covers this component's long press and release outside the press rect in JavaScript.

| Prop                                                | Status      | Trace                                                                                                                                                                                                                                                                                     |
| --------------------------------------------------- | ----------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onPress`, `onPressIn`, `onPressOut`, `onLongPress` | host-tested | `Pressability` and the touch path above. The test checks the order `onShowUnderlay`, `onPressIn`, `onHideUnderlay`, `onPressOut`, `onPress`, no `onPress` after release outside the press rect, and `onLongPress` after `delayLongPress` with no `onPress`.                               |
| `underlayColor`                                     | host-tested | Applied as underlay `backgroundColor` through `setState` (`TouchableHighlight.js:176-179`); `black` when unset. Set while pressed and removed after.                                                                                                                                      |
| `activeOpacity`                                     | host-tested | Applied as child opacity through `setState` (line 173); `0.85` when unset. Restored after the press.                                                                                                                                                                                      |
| `onShowUnderlay`, `onHideUnderlay`                  | host-tested | Called from `_showUnderlay` and `_hideUnderlay` (lines 183-205), which run inside the press callbacks. The press handler skips the immediate show and hide when `Platform.isTV` is true (line 140); QNX `Platform.isTV` is `false` (`Platform.js:45-47`), so the show and hide path runs. |
| `delayPressOut`                                     | untested    | JS timer (`TouchableHighlight.js:140-144`).                                                                                                                                                                                                                                               |
| `hitSlop`, `delayLongPress`                         | partial     | JS regions and timers; cannot enlarge the starting area.                                                                                                                                                                                                                                  |
| `disabled`, `style`, `children`                     | host-tested | `disabled` refuses the responder and sets `accessibilityState.disabled` and `focusable: false`. The pressed state keeps the supplied `style` and the child's style.                                                                                                                       |

## Events

| Event                              | Status      | Note                                               |
| ---------------------------------- | ----------- | -------------------------------------------------- |
| Press lifecycle                    | inherited   | Depends on the same touch dispatch as `Pressable`. |
| `onShowUnderlay`, `onHideUnderlay` | host-tested | JS callbacks, no native involvement.               |

## Platform behavior on QNX

Touches are produced by `QtTouchDispatcher` and consumed by React Native's JS responder system. The highlight needs no native animation backend. The press, underlay and disabled behavior is covered by `tests/js/qnx-touchables-sectionlist-render.test.mjs` in the JavaScript test renderer, not on a device.

## Unsupported or partial props

- `hasTVPreferredFocus`, `nextFocus*`: not read by any file under `vnext/`.
- `aria-disabled` is ignored, as in upstream React Native 0.88.1: only `disabled` and `accessibilityState.disabled` block presses (`TouchableHighlight.js:108-111`).
- No prop was found to be unsupported by native code. `delayPressOut` and `hitSlop` have no test.

## Minimal example

```tsx
import { Text, TouchableHighlight } from 'react-native';

export default function Example() {
  return (
    <TouchableHighlight
      underlayColor="#99a"
      onPress={() => console.log('tap')}
      style={{ padding: 12 }}
    >
      <Text>Tap me</Text>
    </TouchableHighlight>
  );
}
```

## Known gaps

- The November 24 Pi 400 probe logged presses and underlay callbacks under injected pointer input. Host coverage is the JavaScript test renderer ([host component receipt](https://github.com/mikevocalz/react-native-qnx/blob/main/docs/evidence/host-components-2026-12-17/README.md)). Stock Pi 4 QSTI and physical HID runs remain unverified.
- Prefer `Pressable`, which has host support and a scoped Pi 400 receipt (`docs/evidence/pressable-qnx-2026-11-07.md`).
- The underlay callbacks do not verify the pixels of the pressed state.
