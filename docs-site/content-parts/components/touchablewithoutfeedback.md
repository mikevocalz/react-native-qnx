## Props

`TouchableWithoutFeedback` has no QNX override (`docs/component-support.json` host `supported`, backed by `tests/js/qnx-touchables-sectionlist-render.test.mjs`, which mounts it through the QNX public entry with upstream `Pressability`). It attaches `Pressability` handlers to its single child by cloning it (`TouchableWithoutFeedback.js:171-211` upstream) and draws nothing. No `setState`, native animation or Qt property is involved.

Native touch path: only Fabric `onTouchStart`, `onTouchMove`, `onTouchEnd` and `onTouchCancel` reach React (`vnext/src/fabric/QtTouchDispatcher.cpp:227-247,280-360`). There is no hover or pointer enter and leave event, and hit testing uses item geometry (lines 141-225), so a press cannot start outside the view's box. Long-press and delay timing, `hitSlop` and `pressRetentionOffset` regions are computed in JavaScript by `Pressability` (`Pressability.js:464-478,800-867`) using `setTimeout` and a shadow-tree `measure`. The native press test is the `Pressable` probe (`tests/cpp/QtPressableProbe.cpp`), which covers press in, out, press, cancel, deactivation, disabled, unmount and remount, not long press or regions. `tests/js/qnx-touchables-sectionlist-render.test.mjs` covers this component's long press in JavaScript.

| Prop                                                | Status      | Trace                                                                                                                                                                                                                                                                                                                                                                                                            |
| --------------------------------------------------- | ----------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `onPress`, `onPressIn`, `onPressOut`, `onLongPress` | host-tested | `Pressability` and the touch path above. The test checks `onPressIn`, `onPressOut`, `onPress` in order, and `onLongPress` after `delayLongPress` with no `onPress`.                                                                                                                                                                                                                                              |
| `disabled`                                          | host-tested | Handled in `Pressability`. `disabled` refuses the responder and sets `accessibilityState.disabled` and `focusable: false`. The fallback to `aria-disabled` and `accessibilityState.disabled` runs only when `disabled` is `null` (`TouchableWithoutFeedback.js:188-191` upstream), so with `disabled` unset `accessibilityState.disabled` does not block presses. Upstream React Native 0.88.2 behaves the same. |
| `delayPressIn`, `delayPressOut`, `delayLongPress`   | JS-only     | `setTimeout` in `Pressability.js:464-478,790`. `delayLongPress` is host-tested; `delayPressIn` and `delayPressOut` are not.                                                                                                                                                                                                                                                                                      |
| `hitSlop`, `pressRetentionOffset`                   | partial     | The child gets `hitSlop` in its View props, which native code ignores for views. `Pressability` uses it for the JS retention region only.                                                                                                                                                                                                                                                                        |
| `children`                                          | host-tested | One child that accepts responder props; React Native enforces this. The test checks that the child receives the responder props and `testID` with no wrapper `View`, and keeps its own style.                                                                                                                                                                                                                    |

## Events

| Event           | Status    | Note                          |
| --------------- | --------- | ----------------------------- |
| Press lifecycle | inherited | Same dispatch as `Pressable`. |

## Platform behavior on QNX

The child must be a host `View`-like element that mounts as a Qt item for hit testing to find it. The dispatcher walks the item tree and maps the item to a tag with a registered emitter (`QtTouchDispatcher.cpp:195-224`). `pointerEvents` on an ordinary `View` is not read by the dispatcher (only SVG elements and `ExpoImageItem` read it), so No evidence found that `pointerEvents="none"` prevents a press.

## Unsupported or partial props

- None is unsupported by a native reader, because none is read natively except through the touch events.
- `hitSlop` cannot enlarge the starting area.
- `accessibilityState.disabled` without `disabled` does not block presses (upstream behavior, see the `disabled` row).

## Minimal example

```tsx
import { Text, TouchableWithoutFeedback, View } from 'react-native';

export default function Example() {
  return (
    <TouchableWithoutFeedback onPress={() => console.log('tap')}>
      <View style={{ padding: 12 }}>
        <Text>Tap target, no feedback</Text>
      </View>
    </TouchableWithoutFeedback>
  );
}
```

## Known gaps

- The November 24 Pi 400 probe logged press-in, press-out and press under injected pointer input. Host coverage is the JavaScript test renderer ([host component receipt](https://github.com/mikevocalz/react-native-qnx/blob/main/docs/evidence/host-components-2026-12-17/README.md)). Stock Pi 4 QSTI and physical HID results remain unverified.
- The keyboard-dismiss use case (wrapping a screen to dismiss a keyboard) has no meaning on QNX, because the QNX image has no software keyboard (see `KeyboardAvoidingView`).
- Use `Pressable` if you need documented behavior.
