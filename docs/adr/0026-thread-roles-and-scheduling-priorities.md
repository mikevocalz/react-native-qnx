# ADR-0026: Thread roles and scheduling priorities

## Status

Proposed, 2026-12-21. This record writes down the threads the platform starts
today and the rule that no thread changes its scheduling policy or priority
until a measured QNX trace justifies it. No priority change, trace or device
run is part of this record. It answers row E1 of the
[hardening coverage](../v1/hardening-coverage.md), which asks for an explicit
scheduling map.

## Context

The platform starts several threads, each with one owner, but nothing in the
repository sets a scheduling policy, a priority or a CPU affinity. A search of
every tracked `.c`, `.cpp`, `.h`, `.hpp`, `.sh` and `.mjs` file on 2026-12-21
for `QThread::*Priority`, `setPriority(` on a thread, `sched_*`,
`pthread_setschedparam`, `pthread_attr_setschedpolicy`,
`pthread_attr_setinheritsched`, `ThreadCtl`, `SchedSet`, `setpriority`, `nice`
and `on -p` found none. (`ExpoImageItem::setPriority` is expo-image's load
order, not a thread priority.)

Every thread therefore runs with what it inherits. `QThread::start()` defaults
to `QThread::InheritPriority`
([Qt docs](https://doc.qt.io/qt-6/qthread.html#start)), and QNX gives a new
thread its parent thread's priority by default
([QNX scheduling priority](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.sys_arch/topic/kernel_Scheduling_priority.html)).
The same page sets the unprivileged range at 1 up to one below the `procnto`
limit (63 by default); higher priorities need the `PROCMGR_AID_PRIORITY`
ability, and 0 is the idle thread. The deploy tooling runs the app as
`qnxuser` by default and never assumes root
([build and deploy](../getting-started/build-and-deploy.md)); no repository
code requests that ability.

Threads the repository creates or configures:

| Thread                | Created in                                                                                                                 | Role                                                                                                                                                            | Stack                                                                                             | Default                                                                                                                                                                |
| --------------------- | -------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Qt GUI thread         | the process main thread (`QGuiApplication`)                                                                                | Every `QQuickItem`, mounting, touch dispatch, window chrome. Also Hermes and the React Native scheduler while `Options::jsThread` is off                        | process main stack                                                                                | always                                                                                                                                                                 |
| `rnqnx-js`            | `vnext/src/runtime/QtJsThread.cpp:27`                                                                                      | Hermes, `RuntimeScheduler`, `UIManager`, JS timers ([ADR-0021](0021-javascript-thread-off-the-qt-gui-thread.md))                                                | 8 MiB, `kJsThreadStackBytes` at `QtJsThread.cpp:21`, so deep scripts behave as on the main thread | off: `QtReactHost::Options::jsThread{false}` (`vnext/include/react-native-qnx/runtime/QtReactHost.h:200`)                                                              |
| `rnqnx-ui-worklet`    | `vnext/src/worklets/QtWorkletsPlatform.cpp:32`, class `QtUiThread` (`vnext/src/worklets/QtUiThread.cpp`)                   | The UI Worklet Runtime, `scheduleOnUI` jobs and `requestAnimationFrame` callbacks ([worklets-qnx.md](../worklets-qnx.md)); never touches a Qt Quick item        | QThread default                                                                                   | only when Worklets is enabled                                                                                                                                          |
| Qt global thread pool | `QThreadPool::globalInstance()`                                                                                            | Image file and disk-cache reads (`vnext/src/views/qt/image/QtImageFetcher.cpp:212`) and image decode (`vnext/src/views/qt/image/ExpoImageItem.cpp:505`, `:557`) | QThreadPool default                                                                               | thread count is Qt's default (`QThread::idealThreadCount()`); the repository never calls `setMaxThreadCount` outside tests                                             |
| `nitro-thread` pool   | Nitro core `ThreadPool::shared()` (`nitro-core/native/cpp/src/ThreadPool.cpp:104`, built by `cmake/RnqnxNitroV1.cmake:63`) | Nitro `Promise::async` work                                                                                                                                     | `std::thread` default                                                                             | 3 threads at start, at most 10                                                                                                                                         |
| `ForgeWorker`         | `native/platform/qnx/forge/ForgeWorker.cpp:11`                                                                             | Serial queue for the external Forge adapter                                                                                                                     | `std::thread` default                                                                             | off: the external-checkout adapter is a default-OFF compatibility experiment (AGENTS.md)                                                                               |
| Qt-internal threads   | Qt                                                                                                                         | Scene-graph render loop, `QNetworkAccessManager` I/O, Qt Multimedia playback for `QtVideo`                                                                      | Qt's                                                                                              | Qt chooses; the repository sets no `QSG_RENDER_LOOP`, and which render loop runs on QNX has not been observed ([S3 receipt](../evidence/s3-node-beacon-2026-11-21.md)) |

Admission limits that bound work without touching priority:

- `ImageFetchQueue::kSharedConcurrency = 6`
  (`vnext/include/react-native-qnx/views/image/ImageFetchQueue.h`) caps image
  fetches across the app, ordered by expo-image's `priority` prop (high, normal,
  low; first come first served inside one level).
- `QtImageFetcher::kMaxEncodedBytes` (16 MiB) caps a single encoded image.
- The documents adapter caps drop targets at 64
  (`QtDocuments::kMaxDropTargets`).

Earlier plans already rule out copying scheduler constants:
[runtime baseline](../platform-modernization/01-runtime-baseline.md) ("Do not
copy Linux `SCHED_RR` priorities ... into QNX"),
[frame pacing](../platform-modernization/03-frame-pacing.md) and
[QNX IPC](../platform-modernization/07-qnx-ipc.md) ("Thread priority and
affinity changes require target traces and review").

## Decision

Decided:

1. **One owner per thread role.** Qt Quick items are touched only on the GUI
   thread. Hermes is touched only on its owner (the GUI thread, or `rnqnx-js`
   when `Options::jsThread` is on). Workers never touch a Qt Quick item or a JSI
   value; they hand results back through `QtRuntimeTaskQueue::post` or a queued
   Qt call. This restates the maps in ADR-0021 and
   [worklets-qnx.md](../worklets-qnx.md) as the rule for new threads.
2. **Inherited scheduling is the deliberate default.** No thread sets a policy,
   priority or affinity. A new thread in this repository starts with
   `QThread::InheritPriority` or the `std::thread` default and gets a name
   (`setObjectName` or `pthread_setname_np`) so traces can tell it apart.
3. **Bound work by admission, not by priority.** Background load is limited
   with queue caps (image fetch 6, Nitro pool at most 10) and size caps, as
   today. A new worker pool states its cap.
4. **A JavaScript-hosting thread gets an 8 MiB stack.** Any thread that runs
   Hermes asks for the main thread's stack size, as `QtJsThread` does.
5. **Any future priority change is evidence-gated.** It needs a QNX trace that
   shows the starvation or latency it fixes, a priority inside the
   unprivileged range (so the app needs no `PROCMGR_AID_PRIORITY`), the
   before/after measurement against the
   [Pi 400 budgets](0025-pi400-performance-budgets-proposed.md), a tested
   failure path when the call is refused, and an update to this record. It
   ships behind a default-OFF switch, as AGENTS.md requires.

Open (not decided here):

- Whether any thread needs a priority other than the one it inherits. No
  baseline thread/policy/priority trace from the Pi 400 exists yet.
- Which Qt Quick render loop runs on QNX, and whether its render thread
  competes with `rnqnx-js` or `rnqnx-ui-worklet`.
- Whether the Qt global pool should be capped below `idealThreadCount()` on the
  Pi 400's four cores while decode and Nitro work run together.
- Stack sizes for `rnqnx-ui-worklet` and the Nitro pool, which run worklet and
  native code on default secondary-thread stacks.
- ADR-0021's thread map lists the UI-worklet runtime under the GUI thread,
  while the code and [worklets-qnx.md](../worklets-qnx.md) run it on
  `rnqnx-ui-worklet`. Worklets is refused in JS-thread mode today, so the two
  do not meet; the ADR-0021 table should be corrected when that changes.

## Consequences

- Scheduling behaviour stays the same as v1.0.0: nothing is changed by this
  record.
- Reviewers have one list to check a new thread against: owner, name, stack,
  cap and default.
- A priority change cannot land as a one-line tweak; it needs a trace, a budget
  comparison and an ADR update.
- QNX real-time scheduling still does not make Hermes garbage collection or a
  React commit deterministic; nothing here promises it.

## Alternatives considered

- **Raise the GUI or render thread now.** Rejected: no trace shows starvation,
  the app has no `PROCMGR_AID_PRIORITY`, and a raised GUI thread can starve the
  JS thread that feeds it.
- **Copy Marathon's Linux `SCHED_RR` constants.** Rejected by the runtime
  baseline plan; Linux and QNX priority scales and policies differ.
- **Pin threads to cores.** Rejected until SMP traces exist; the
  [Neutrino reference map](../platform-modernization/NEUTRINO_REFERENCE_MAP.md)
  makes affinity a measured-need item.

## Related files

- `vnext/src/runtime/QtJsThread.cpp`
- `vnext/include/react-native-qnx/runtime/QtReactHost.h`
- `vnext/src/worklets/QtUiThread.cpp`
- `vnext/src/worklets/QtWorkletsPlatform.cpp`
- `vnext/src/views/qt/image/QtImageFetcher.cpp`
- `vnext/src/views/qt/image/ExpoImageItem.cpp`
- `vnext/include/react-native-qnx/views/image/ImageFetchQueue.h`
- `native/platform/qnx/forge/ForgeWorker.cpp`
- `cmake/RnqnxNitroV1.cmake`
- `docs/v1/hardening-coverage.md`

## Notes

Next step: capture a thread/policy/priority listing of the running playground
on the Pi 400 (for example with `pidin` thread output) in the default mode and
with `Options::jsThread` on, and attach it to this record before proposing any
change. The status moves to Accepted when the owner records acceptance.
