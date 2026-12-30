# Reanimated 4 and Gesture Handler 3 on QNX

Stage 3 of the [v2 plan](v2/README.md), on top of [Worklets](worklets-qnx.md).
The runner and its apps pin Reanimated 4.9.0, Worklets 0.15.0 and Gesture
Handler 3.5.1. Reanimated 4.9.x and Worklets 0.15.x list React Native 0.87
through 0.89 in their published compatibility tables. Use the QNX pins for
both sides of the native build. Expo 59.0.7's bundled module table selects
4.8.1, 0.14.1 and ~3.5.1 respectively
([why the workspace is ahead](worklets-qnx.md#departure-from-the-expo-sdk-59-version-set)).
Upstream C++ is compiled from the installed packages and is
not vendored ([ADR-0020](adr/0020-worklets-reanimated-gesture-handler-bootstrap.md)).

## Enable

```sh
cmake ... -DRNQNX_ENABLE_WORKLETS=ON  -DRNQNX_WORKLETS_SOURCE_DIR=<node_modules>/react-native-worklets \
          -DRNQNX_ENABLE_REANIMATED=ON -DRNQNX_REANIMATED_SOURCE_DIR=<node_modules>/react-native-reanimated \
          -DRNQNX_ENABLE_GESTURE_HANDLER=ON -DRNQNX_GESTURE_HANDLER_SOURCE_DIR=<node_modules>/react-native-gesture-handler
```

All three default to OFF. Each reads its package version and fails the
configure step outside the supported range. The Fabric codegen the libraries'
headers need is generated into the build directory by
`scripts/fabric-codegen.mjs`, using the repository's pinned React Native
codegen (0.89.1).

## Linked Linux host validation, November 17

The real-package host fixture passes `withTiming` moving a mounted Fabric view
by 60 pixels and a Gesture Handler pan moving another by 40 pixels through Qt
pointer input and its UI-worklet callback. The checks require both exact scene
origins and the expected painted pixels. Two fresh hosts repeat the complete
flow, including unmount; a third is destroyed with a confirmed pending library
frame callback. Worklets native-bootstrap failure has a separate negative
control.

See the [Linux receipt](evidence/pr149-linked-host-2026-11-17/README.md) for the
linked build, images, tests and limits. This closes a host application-linkage
gap and exercises the implemented timing/pan path. It does not qualify the
remaining recognizers, layout/scroll behavior or busy-JS rendering. The Pi 400
runs of 2026-11-19 ([run 1](evidence/pr149-pi400-run1-2026-11-19/README.md),
commit `26bd6aa`; [run 2](evidence/pr149-pi400-run2-2026-11-19/README.md), commit
`240dc08`) add device observations: the Worklets proof on a `ui-worklet` thread,
`withSpring` to its end state, Gesture Handler pan with spring-back, tap, double-tap
and a swipeable list, all from single-pointer injected input on a 1024x768
display. They do not cover pinch, rotation, multi-pointer input, 1920x1080, or a
gesture running while JavaScript is blocked (run 1: `0 of 40 UI worklet jobs ran
inside the busy window`). The earlier device receipts below remain dated
observations of their recorded candidates.

With both SVG and Reanimated enabled, a per-host registry predicate also admits
SVG layout events for native subscribers without a React layout prop. The linked
fixture checks late native registration, removal and re-registration against
painted SVG geometry and exact UI-worklet payloads, including teardown with a
materialized handler and pending library frame. The final actual-parent pair
passes 2/2; see the [native SVG event receipt](validation/pr149-svg-native-interest-2026-11-17.md)
for its original-module control, source comparison and sanitizer scope. This
bounded event path does not establish general public hook or animated SVG prop
conformance.

## Reanimated

`QnxReanimatedModule` is the `ReanimatedModule` TurboModule. Its
`installTurboModule()` builds the upstream `ReanimatedModuleProxy` with these
platform methods:

| Method                                                     | Qt implementation                                                                            |
| ---------------------------------------------------------- | -------------------------------------------------------------------------------------------- |
| `requestRender`                                            | Qt Quick `afterAnimating`, via the Worklets frame bridge                                     |
| `getAnimationTimestamp`                                    | `steady_clock` milliseconds, same clock as frame timestamps                                  |
| `synchronouslyUpdateUIPropsFunction`                       | GUI-thread `schedulerShouldSynchronouslyUpdateViewOnUIThread` into the mounted item          |
| Fabric commit and mount hooks, measure, dispatchCommand    | The upstream implementation over the host's `UIManager`; mounting re-posts to the GUI thread |
| Events for `useAnimatedScrollHandler`, gesture handlers    | `Scheduler::addEventListener`; the handler worklet runs on the UI thread                     |
| Sensors, keyboard, pseudo-selectors, platform CSS backends | Not provided; sensors and keyboard log and return -1                                         |

Two upstream lines are text-patched in generated copies, and the configure step
fails if either changes: the `SynchronouslyUpdateUIPropsFunction` type (defined
only for Android and Apple) and the loop that applies synchronous props (Apple
only). `__APPLE__` and `ANDROID` are not defined.

## Gesture Handler

The recognizers are ours (`vnext/src/gesture/GestureHandlerCore.cpp`), a
registry with no Qt or React dependency and host tests for each rule. The
library's JavaScript and its detector shadow node are upstream's.

| Handler       | Status                                                                                                                                                              |
| ------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Pan           | Min distance, active and fail offsets, velocity, translation, begin/activate/update/end/cancel                                                                      |
| Tap           | Tap count, max duration, max delay between taps, max distance                                                                                                       |
| LongPress     | Min duration deadline, max distance                                                                                                                                 |
| Fling         | Direction mask, minimum velocity                                                                                                                                    |
| Manual        | Driven by `GestureStateManager` through `_setGestureStateSync` and `_setGestureStateAsync`                                                                          |
| Pinch         | Up to two pointers. Activates when the span changes by 8 px; reports `scale`, `focalX`/`focalY` and scale velocity; ends when a pointer lifts                       |
| Rotation      | Up to two pointers. Activates past 5 degrees; reports `rotation` (radians, clockwise positive), `anchorX`/`anchorY` and angular velocity; ends when a pointer lifts |
| Native, Hover | Accepted and fail on the first pointer, with a log line. Not implemented.                                                                                           |

Arbitration: by default the first handler to activate fails every other
begun or active handler that shares a pointer. `simultaneousHandlers` lets two
handlers be active together. `waitFor` and `blocksHandlers` hold a handler at
Began until the other fails or ends. Input is Qt mouse and touch events,
observed by an event filter that never consumes them, so React responders and
`Pressable` keep working beside it.

Detaching, disabling or moving a handler cancels its current contact before
discarding its old attachment. Removing a detector cancels its handlers as one
batch, so a waiting exclusive tap cannot activate while that detector is being
removed. Window deactivation and touch cancellation include arbitrary pointer
IDs and completed taps still waiting for another recognizer. The terminal event
preserves the last coordinates and pointer count. See the
[native cancellation receipt](evidence/pr149-cancellation-2026-11-17/README.md)
for the 24-case registry suite, regression controls and sanitizer scope. The
linked host fixture above exercises pan; it does not establish full recognizer
conformance or target input acceptance.

Not implemented: pointer data callbacks (`onTouchesDown` and friends),
multi-pointer pan averaging, hit-slop, `RNGestureHandlerButton` behavior
(it mounts as a plain container), arbitration with Qt scrolling, and
coordinate spaces for transformed ancestors (the view's `mapFromScene` is
used).

## Thread authority and its cost

React Native JS runs on the Qt GUI thread on this host. Worklets, Reanimated
callbacks and gesture worklets run on the UI-worklet thread. When JavaScript
blocks the GUI thread, the screen cannot repaint, so a drag-and-spring under JS
load pauses on screen and then catches up from UI-thread state. Making that
smooth needs a dedicated JS thread with the GUI thread free to render, which is
the host change [Plan 01](platform-modernization/01-runtime-baseline.md)
describes and this work does not make.

## Continuation (Pi 400, 2026-11-13)

The Advanced tab and Reanimated card now run under the guarded showcase
launcher. Pointer clicks reach its spring/timing controls. Shared x advances
on the UI runtime, but the flush-only candidate updates pixels at a subsequent
React commit rather than each frame. The missing Fabric mount-completion
notification is under test. These observations supersede the earlier statement
that the cards could not be exercised. The corrected candidate paints intermediate timing pixels and completes springs.
Pan moves and returns on release (80,15); single tap increments to 1 and the
following double tap reports separately without increasing that count.
These are bounded device trials; busy-JS rendering and broader conformance
remain unqualified. See the [candidate receipt](validation/pr149-frame-mount-2026-11-13.md)
for hashes, negative controls and outstanding checks.

## Earlier device receipts (Pi 400, 2026-11-13)

Same build and probe as [Worklets](worklets-qnx.md#earlier-startup-probes-pi-400-2026-11-13).

- Reanimated: `makeMutable` with `withSpring(100)` and `withTiming(50)` ran on
  the UI thread; the completion callbacks reached JS with `finished=true` and
  the final values 100 and 50. A mid-animation read from JS returned an
  intermediate value (6.65 to 9.98 at 300 ms), so the UI runtime was advancing
  it.
- Not run on the device: `useAnimatedStyle` applied to a mounted item, the
  Advanced-tab cards, Gesture Handler pan and tap, Legend Motion and Legend
  List. The shared display was in use by other sessions, and injected pointer
  events did not reach this app's window, so no pointer-driven check was
  possible. Treat Gesture Handler and the cards as built and host-tested only.
