# Worklets on QNX

Stage 2 of the [v2 plan](v2/README.md). The workspace pins
`react-native-worklets` 0.15.0. Its compatibility table includes React Native
0.87 through 0.89. The UI Worklet Runtime runs on a dedicated thread of the Qt
host. The upstream C++ is compiled from the installed npm package; nothing from
it is vendored. The bootstrap exception is recorded in
[ADR-0020](adr/0020-worklets-reanimated-gesture-handler-bootstrap.md).

## QNX Hermes selection

Worklets evaluates serialized function source on its secondary runtime, even
when the app bundle is bytecode. Its opt-in flag therefore selects the real
`libhermesvm.so` compiler VM from `RNQNX_HERMES_QNX_DIR`. Build `hermesvm jsi`
in that exact Hermes tree. Ordinary release apps without Worklets retain
`libhermesvmlean.so`; development clients also select the compiler VM.
A missing full VM stops configuration. Do not rename or alias a full VM as
the lean library. The importer regression tests release/development/Worklets
selection and rejects missing full artifacts; it does not prove target ABI.

## Enable

```sh
cmake ... -DRNQNX_ENABLE_WORKLETS=ON \
  -DRNQNX_WORKLETS_SOURCE_DIR=<app>/node_modules/react-native-worklets
```

The switch defaults to OFF and the CMake step rejects any version outside
0.15.x. `babel-preset-expo` adds the `react-native-worklets/plugin` Babel plugin
by itself when the package is installed, so an app needs no Babel change.

## Departure from the Expo SDK 59 version set

`bundledNativeModules.json` in `expo@59.0.7` pins `react-native-worklets`
0.14.1 and `react-native-reanimated` 4.8.1. This workspace uses 0.15.0 and
4.9.0, so it is one minor ahead of the SDK 59 set on both packages. The
CMake gates in `cmake/RnqnxWorklets.cmake` and `cmake/RnqnxReanimated.cmake`
accept only 0.15.x and 4.9.x, and the Worklets target defines
`WORKLETS_STABLE_API_TARGET="0.14.0"`, the API level upstream builds Worklets
0.15 and Reanimated 4.9 against. An Expo app that installs the SDK 59 versions
fails those gates.

`expo install --check` and `expo-doctor` report the two packages as
mismatched with SDK 59. Treat that report as expected for an app on this
branch. No test here runs React Native 0.89.1 (the SDK 59 pin) with Worklets
0.15 and Reanimated 4.9 together.

## Linked Linux host validation, November 17

The opt-in host fixture now links Worklets, Reanimated and Gesture Handler into
the real Qt/Hermes/Fabric application and imports their installed JavaScript
packages through Metro. It passes a three-frame UI-worklet roundtrip, exact
rendered timing and pan movement, repeated host creation, unmount, and destruction
with a confirmed pending library frame callback. A second test rejects a real
bundle without the Worklets native bootstrap and checks that an unrelated error
cannot satisfy that negative control.

The host and QNX playground targets also link enabled runtime extensions so
their existing bootstrap code is compiled. All three feature defaults remain
OFF. The [Linux receipt](evidence/pr149-linked-host-2026-11-17/README.md) records
the commands, images, sanitizer scope and independent review. This is Qt 6.11.1
software-rendering evidence on Linux; it does not qualify the QNX binary,
physical-device lifecycle, presentation timing or busy-JS behavior.

The runnable playground also rejects fatal native-bootstrap reports that Metro
catches internally, even when bundle evaluation returns normally. Reported soft
errors, handled exceptions and warnings preserve their existing behavior. The
[playground error receipt](evidence/pr149-playground-errors-2026-11-16/README.md)
records a real missing-module false positive before the fix and the corrected
fatal/nonfatal controls.

## Threads

| Thread                        | Runs                                                                                          |
| ----------------------------- | --------------------------------------------------------------------------------------------- |
| Qt GUI thread = RN JS thread  | React, Hermes RN runtime, module calls, Qt item changes, `afterAnimating` signal              |
| `rnqnx-ui-worklet` (new)      | UI Worklet Runtime, every worklet passed to `scheduleOnUI`, `requestAnimationFrame` callbacks |
| Qt render thread (if present) | Scene graph rendering only; no worklet or React code runs there                               |

The host still runs React Native on the thread that owns Qt, so the UI-worklet
thread is the third thread, not a replacement for the JS thread. The seams
between them:

- UI to JS: `QtTaskQueueCallInvoker` posts to the host's `QtRuntimeTaskQueue`.
  This was chosen when the host's runtime executor ran the callback inline on
  the caller, which would have executed JavaScript on the UI-worklet thread.
  The executor now posts a call from any thread other than the owner to the
  owner thread; the UI-worklet seam still goes through the task queue.
- JS to UI: `QtUiThread::post`, one queued call per batch (`QtUIScheduler`).
- Frames: `QtFrameBridge` marks the window dirty on a request and delivers one
  batch per `QQuickWindow::afterAnimating` on the GUI thread, then runs the
  callbacks on the UI thread with a `steady_clock` millisecond timestamp. No
  timer is involved. A window that is hidden or not exposed produces no frames,
  and therefore no callbacks. One window is followed.
- Qt items are only changed on the GUI thread. A commit made from the UI thread
  (Reanimated does this) mounts through `QtSchedulerDelegate`'s owner poster.

## Teardown

`QtReactHost::addTeardownHook` runs the platform's shutdown while Hermes is
alive: stop frames, mark the RN runtime dead, invalidate the proxy, join the UI
thread. Jobs queued but not started are discarded. The UI runtime object itself
lives until the RN runtime releases its handle during host destruction.

## Patches to upstream

One line of `AsyncQueueImpl.cpp` is replaced in a generated copy
(`pthread_setname_np(name)` is the Apple form; QNX takes the thread first).
CMake fails the configure step if the line changes. Nothing else is modified.

## Committed frame-probe continuation, November 13

The gallery frame probe now keeps its recursive callback inside the UI
worklet. A second `worklet` directive on that callback made Babel serialize
its own uninitialized binding and snapshot the mutable counters. The regression
executes the actual transformed entry and completes 30 callbacks; restoring
the old callback makes the test fail.

On the physical Pi 400, the updated bundle with the existing experimental
native binary completed twice: 30 callbacks in 465 ms (largest callback gap
18 ms), then 30 in 472 ms (17 ms). Both reported `ui-worklet`; React Native
reported `gui`. These are callback intervals, without presentation timing.
The busy-JS subtest reported 0 of 40 jobs in its busy window; `scheduleOnUI`
batches through JS microtasks, so this run does not establish execution of
accepted UI jobs while JS is blocked. The source build used Worklets 0.13.1.

[Raw output and screenshot](evidence/worklets-frame-2026-11-13/device-before-flush.txt)
record the separate native/bundle hashes. This result does not qualify the
pending Reanimated native flush change or the complete integration branch.

## Earlier startup probes (Pi 400, 2026-11-13)

Build: QNX SDP 8.0.5, full Hermes, `-O1`, Worklets 0.13.0 (the device runs predate the bump to 0.13.1; the C++ is the same
line and has not been rerun). A startup probe in a
local copy of the gallery (not committed) logged from the app's stderr:

- A worklet passed to `scheduleOnUI` reported its thread as `ui-worklet`; the
  JS runtime reported `gui`.
- A 20-callback `requestAnimationFrame` chain ran from Qt Quick
  `afterAnimating`: 20 frames in 480 ms with the window visible (about 41 fps,
  not tuned), 61 of 63 signalled frames delivered.
- Teardown: a never-ending frame loop, 500 queued UI jobs and 2000 queued
  UI-to-JS posts, then exit through `--screenshot`. Five of five runs exited
  with status 0 and logged `RNQNX_WORKLETS_SHUTDOWN_OK`.
- A worklet that throws (calling `scheduleOnRN` with a locally defined function)
  reaches the host's fatal-error path and terminates the process, as a fatal
  JS error does.

Not measured: frame pacing against the display, behavior while JS is busy.

## Limits

- Bundle Mode is not supported and reports so when used.
- Source unpackers need a Hermes that compiles source. The lean Hermes used for
  release builds rejects source, so a release build needs the bytecode unpacker
  path (Babel plugin `hermesBytecode: true`) proved on the target; this change
  proves the source-unpacker path on full Hermes only.
- `toggleSlowAnimationsOnUIRuntime` is a no-op that returns false.
- JavaScript load blocks the GUI thread on this host, so while JS is busy the
  screen cannot repaint and frame callbacks do not fire. The current busy-JS probe has not established the queued-work case on the
  device. See [Reanimated and Gesture Handler](reanimated-gesture-handler-qnx.md).
- Networking inside worklet runtimes (Bundle Mode only) is not provided.

## Drawer idle and wake

Worklets 0.15.0 schedules a native frame when a callback or finalizer needs one.
Reanimated 4.9.0 requests mapper passes when inputs change. QNX uses these
published implementations directly. Its native scheduler preserves the
Worklets FIFO and defers jobs queued during inline execution to a later Qt
turn. Worklets drains UI microtasks at its task checkpoint without waking the
display.

For consumers using Worklets 0.13.1 or Reanimated 4.7.1, the QNX Metro package
still selects the version-specific on-demand implementations based on the
[Worklets scheduler](https://github.com/react-native-linux/react-native-linux/pull/678)
and [mapper scheduler](https://github.com/react-native-linux/react-native-linux/pull/702)
changes. Their MIT notices ship beside the source.

Run `node tests/js/worklets-idle-wake.test.mjs` for the deterministic queue test.
The linked `rnqnx_worklets_integration_host_test` also opens the shipped
`JsDrawer` with a Qt pointer tap, checks its rendered color and the position of
a Reanimated marker, then records native frame requests, delivered Worklets
batches and Qt swaps while it is open. After 200 ms to settle, all counters
must stay fixed for a further 500 ms. A second tap must close the drawer,
move the marker, deliver fresh work and allow the window to settle again.
The host test uses the offscreen software backend. Physical presentation and
Pi 400 performance budgets use the separate device timing probe.
