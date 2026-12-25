# Bounded native runtime trace

`RNQNX_ENABLE_FRAME_TRACE` defaults OFF. When enabled, a native caller can create
an explicit `RuntimeTrace` session and pass it to the trace-enabled `QtReactHost`
constructor. The existing constructor records nothing, and a build with the flag
OFF has none of this code. No public JavaScript API, Nitro binding, environment
variable, global active recorder or scheduling change is added.

```cpp
auto trace = std::make_shared<rnqnx::runtime::RuntimeTrace>(16384);
{
  rnqnx::runtime::QtReactHost host(adapter, trace);
  // Run the owned application workload and stop native producers here.
}
// Host teardown and completion-queue closure have finished.
auto snapshot = trace->freeze();
rnqnx::runtime::RuntimeTrace::writeJson(snapshot, output);         // schema 2
rnqnx::runtime::RuntimeTrace::writeChromeTrace(snapshot, output);  // Perfetto
```

`RuntimeTraceOutput.h` adds `writeTrace(snapshot, format, stream)`, which sends
either format to any `std::ostream`, and `exportTraceFile(snapshot, format, path)`.

## Opting in from the playground

A trace-enabled playground (and every consumer app built on it) accepts two
options. Either one creates a 16,384-record session; without them nothing is
recorded and no file is written.

| Option                          | Writes                                                                                         |
| ------------------------------- | ---------------------------------------------------------------------------------------------- |
| `--trace-json /new/file.json`   | This project's schema 2 JSON (below).                                                          |
| `--trace-chrome /new/file.json` | [Chrome Trace Event Format][trace-event] JSON for [Perfetto][perfetto] and `chrome://tracing`. |

Both may be given; one frozen snapshot is written to each. Combine them with the
existing `--screenshot` path for a bounded one-shot workload. The runner
destroys its host before freezing and exporting. `exportTraceFile` creates a new
file with owner read/write permissions (`O_CREAT | O_EXCL`, mode 0600), so it
never replaces an existing file or follows a symbolic link, and it removes a
partly written file. Each success prints
`RNQNX_TRACE_EXPORTED records=N dropped=N format=native|chrome`; a failure prints
`RNQNX_TRACE_EXPORT_FAILED format=...` and the application exits 1. Use the
existing external owned-process watchdog for unattended target trials.

To look at a trace, open <https://ui.perfetto.dev>, choose "Open trace file" and
pick the `--trace-chrome` file. Perfetto parses it in the browser. `chrome://tracing`
in a Chromium browser loads the same file.

## Recorder

Storage is preallocated for 1 through 65,536 events. A session retains its first
N records and counts later drops. Thread identities are session-local ordinals
of `std::thread::id`, with 64 fixed registration slots. A reused OS thread ID
can reuse its ordinal. A registration overflow also increments the drop count.
Session IDs are process-local; correlate artifacts using their candidate and
process provenance, not this number alone. Numeric surface generations come
from the shared session counter, so separate hosts or restarted surfaces do not
reuse a generation within a session.

Any thread may record: the GUI thread, the JavaScript thread when
`Options::jsThread` is on, Qt's scene-graph render thread and native workers.
One mutex protects the shared state and is held only while records are copied;
it is never held across application callbacks, JavaScript or Qt work. Recording
allocates no event storage and writes no files or console messages. Export and
snapshot copying happen after the workload. No trace overhead budget has been
measured, so this recorder is not a timing baseline for optimization yet.

Events contain no source URL, module name, exception message, user text,
coordinates, object address or arbitrary application payload. A frozen session
ignores subsequent records. Freeze does not stop a producer or cancel its work;
the caller must quiesce the workload first.

## Stages

| Stage           | Kind    | Source and meaning                                                                                                                     |
| --------------- | ------- | -------------------------------------------------------------------------------------------------------------------------------------- |
| `host.evaluate` | span    | `QtReactHost::evaluate`.                                                                                                               |
| `surface.start` | span    | Surface start; carries the surface generation.                                                                                         |
| `surface.stop`  | span    | Surface stop.                                                                                                                          |
| `queue.admit`   | instant | A native worker's closure accepted by the runtime task queue.                                                                          |
| `queue.execute` | span    | That closure running; excludes later RuntimeScheduler checkpoint work.                                                                 |
| `queue.close`   | span    | Task-queue closure at teardown.                                                                                                        |
| `fabric.commit` | span    | React Native's `TransactionTelemetry` commit time for the mounted transaction (shadow-tree commit, on the commit thread).              |
| `fabric.layout` | span    | Its Yoga layout, inside the commit. `count` is `getAffectedLayoutNodesCount()`.                                                        |
| `fabric.diff`   | span    | Its mutation diff, measured inside `MountingCoordinator::pullTransaction` on the mounting thread.                                      |
| `fabric.mount`  | span    | Applying the transaction's mutations to Qt Quick items. `count` is the number of mutations. Shares the correlation of the three above. |
| `frame.swap`    | instant | `QQuickWindow::frameSwapped`: Qt queued a frame for presenting, recorded on the thread that emits it.                                  |

End means that the native boundary returned or unwound; it does not assert
success, completed mounting or presentation. Zero surface/generation means
unavailable or not applicable. Unknown-surface stop requests therefore have
generation zero.

The three `fabric.*` telemetry spans are React Native's own measurements
(`react/renderer/telemetry/TransactionTelemetry.h`), taken with `TelemetryClock`,
which is `std::chrono::steady_clock` (`react/utils/Telemetry.h`), the recorder's
clock. They are copied into the session when the transaction mounts, so their
`sequence` follows mount order while their timestamps are React Native's. An
unset point (`kTelemetryUndefinedTimePoint`), a point before the session began
or an end before its begin is skipped and not counted as a drop. A telemetry
pair is stored whole or not at all; a full session counts both as drops. A
transaction that a mounting override delegate (Reanimated's layout animations)
creates without a commit carries zero-length telemetry, which is recorded as it
is. Frame swaps are recorded for the window that holds the root item when the
host is constructed, until the host is destroyed.

## Native schema 2

`writeJson` records each event's stage, begin/end/instant phase, correlation,
numeric surface/generation, sequence, thread, `recordedAtNs`, `unwinding`,
`count` and `source` (`recorder` or `telemetry`). Schema 1 had no `count`,
`source` or `fabric.*`/`frame.swap` stages. The clock is
`std::chrono::steady_clock`, relative to session creation. Recorder timestamps
are taken after acquiring the recorder lock and include lock wait.

## Chrome Trace Event export

`writeChromeTrace` writes the [Trace Event Format][trace-event] JSON object form:
`traceEvents` plus `otherData` (producer, schema 2, session, drop count, clock).
`ts` and `dur` are microseconds with nanosecond decimals, written without the
caller's locale. Every event is in process 1.

- A matched Begin/End pair becomes one complete (`"ph":"X"`) event whose
  `args` come from the End record (so `count` is present). Recorder spans are
  paired on their own thread; a Begin with no End (cut off by `freeze`) stays a
  `"B"` event and nothing is invented to close it.
- Recorder records keep their thread ordinal as `tid`, named `rnqnx thread N`.
- Telemetry spans go on tracks from `tid` 1000, named
  `Fabric telemetry (React Native)`. A viewer needs complete events on one track
  to nest; a diff can overlap a commit from another thread, so a span that would
  not nest moves to the next telemetry track (`... 2`, `... 3`).
- `frame.swap` and `queue.admit` are thread-scoped instants (`"ph":"i"`).
- Events are written in time order, a parent before a child that starts at the
  same time.

## Limits

This recorder aligns no Qt, QNX kernel, hardware-input or compositor clock and
has no input or display-presentation markers. A frame swap is not a photon. It
cannot establish input-to-photon latency or a scheduling improvement. Any
dropped record invalidates a timing analysis; missing stages and unmatched
intervals must remain missing. The separate `RNQNX_ENABLE_TIMING_PROBE` measures
frame intervals with its own lock-free recorder (see `docs/nitro/API_CONTRACTS.md`).
No Hermes heap measurement is recorded.

## Tests

Standalone correctness checks need only C++20 and threads:

```sh
cmake -S tests/native/runtime-trace -B build/trace-host \
  -DRNQNX_ENABLE_FRAME_TRACE=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build/trace-host --parallel 2
ctest --test-dir build/trace-host --output-on-failure
```

The tests check capacity, invalid capacity, first-record retention, concurrent
sequence/time ordering, distinct live worker identities, concurrent drops,
65-live-thread registration overflow, freeze, paired and unwound spans, session
IDs, export failure, privacy, locale-independent numbers and parsed JSON. They
also check telemetry spans (nesting, skipped unset/reversed/pre-session points,
whole-pair drops, counts on End), two threads recording telemetry and mount
spans at once, the Chrome export's exact events, tracks and ordering, and the
file export (mode 0600, no replacement, no symbolic link followed, missing
directory). Two CMake scripts parse the native and the Chrome output as JSON;
the Chrome script checks every event's required fields.
`.github/workflows/runtime-trace.yml` runs them with GCC and Clang under
ASan/UBSan and with Clang under ThreadSanitizer. CTest supplies an external
15-second bound. Worker joins themselves are not a deadline mechanism.

The root full host tests also include a trace-only integration case for actual
Hermes evaluation, two hosts sharing a session and surface ID, native worker
admission/execution, stop and completion closure, and its Chrome export.
Building this standalone test does not execute that integration case.

For QNX cross-compilation, use the existing licensed SDP environment and pass
`-DCMAKE_TOOLCHAIN_FILE=/absolute/repository/cmake/toolchains/qnx-8.0.cmake`,
`-DRNQNX_ENABLE_FRAME_TRACE=ON` and `-DBUILD_TESTING=OFF` to the standalone project.
Deploy and run `bin/rnqnx_runtime_trace_test` with the authorized external target
supervisor. That native test is separate from a trace-enabled real application.
Disabling the flag removes this library, its hooks and the playground options.

[trace-event]: https://docs.google.com/document/d/1CvAClvFfyA5R-PhYUmn5OOQtYMH4h6I0nSsKchNAySU
[perfetto]: https://perfetto.dev/docs/
