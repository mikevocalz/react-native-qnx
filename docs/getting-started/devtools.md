# Debug JavaScript with React Native DevTools

The development client can make its JavaScript debuggable with
[React Native DevTools](https://reactnative.dev/docs/react-native-devtools),
the debugger the official platforms use: breakpoints, stepping, the console,
`Runtime.evaluate`, the Memory and Performance panels, and reload from
DevTools. It is the same stack as iOS and Android: React Native 0.88.2's
`jsinspector-modern` (`HostTarget`, `InstanceTarget`, `RuntimeTarget`, the
`InspectorPackagerConnection`) and Hermes's CDP agent through
`HermesRuntimeTargetDelegate`, connected to Metro's inspector proxy at
`/inspector/device` over Qt WebSockets.

Status: experimental, off by default, host builds only (Linux and macOS).
What was tested is listed under [Evidence](#evidence). It was not run with
Hermes and a real app, not run on QNX and not run on the Pi 400.

## Build it in

Three things must be true, and configure stops with a message when one is not:

- The development client is on: `-DRNQNX_ENABLE_WEBSOCKETS=ON
-DRNQNX_ENABLE_DEV_SUPPORT=ON`. A release build never contains the
  inspector, and Qt WebSockets is already a requirement of the development
  client, so the inspector adds no Qt module.
- React Native compiles its debugger: `CMAKE_BUILD_TYPE=Debug`, or React
  Native's own `-DREACT_NATIVE_DEBUG_OPTIMIZED=ON` for an optimised build.
  React Native's `jsinspector-modern` and `hermes/inspector-modern`
  CMakeLists define `REACT_NATIVE_DEBUGGER_ENABLED` and
  `HERMES_ENABLE_DEBUGGER` only then; without them every CDP domain is a stub,
  so such a build is rejected rather than shipped.
- A host build of Hermes and the renderer modules
  (`-DRNQNX_BUILD_HERMES=ON -DRNQNX_FETCH_REACT_NATIVE_DEPS=ON`).
  `CMAKE_SYSTEM_NAME` QNX is rejected until a board run proves the Hermes CDP
  build and the inspector thread there.

Then add:

```bash
# Linux; linux-host-renderer is a Debug build with Hermes and the renderer.
cmake --preset linux-host-renderer \
  -DRNQNX_ENABLE_WEBSOCKETS=ON -DRNQNX_ENABLE_DEV_SUPPORT=ON -DRNQNX_ENABLE_INSPECTOR=ON
# macOS
cmake --preset macos-host-tests -DRNQNX_BUILD_HERMES=ON -DRNQNX_FETCH_REACT_NATIVE_DEPS=ON \
  -DRNQNX_ENABLE_WEBSOCKETS=ON -DRNQNX_ENABLE_DEV_SUPPORT=ON -DRNQNX_ENABLE_INSPECTOR=ON
```

`RNQNX_ENABLE_INSPECTOR` builds `rnqnx_inspector` into the development client
and the `qnx_inspector_host_test` host test.

## Turn it on when you run

Building it in opens nothing. The app connects to the inspector proxy only when
asked, with `--inspector` or `RNQNX_INSPECTOR=1`, and only together with a dev
server:

```bash
./build/bin/rnqnx_playground_host --dev-server http://127.0.0.1:8081 --inspector
```

`--inspector` without `--dev-server` exits with
`RNQNX_INSPECTOR_ERROR --inspector needs --dev-server`. On start the app prints
`RNQNX_INSPECTOR_DEVICE <id>`, the id Metro knows it by.

In the terminal of `npx expo start` or `rnqnx start` press `j`. Metro's `/open-debugger` opens
React Native DevTools for the app; `POST /open-debugger?device=<id>` does the
same for one device. The page is titled `<app id> (<host name>)`.

## What works and what does not

| Feature                                      | State                                                                                                                                                       |
| -------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Page listed by Metro, DevTools opens         | Implemented; checked against `@react-native/dev-middleware` 0.88.2 without a runtime (see Evidence)                                                         |
| Reload from DevTools                         | Implemented: `Page.reload` reaches `onReload`, and the playground reloads as for `r` (that wiring is syntax-checked only)                                   |
| Breakpoints, stepping, console, evaluate     | Wired to Hermes's CDP agent (`HermesRuntimeTargetDelegate`); not yet run with Hermes                                                                        |
| "Paused in debugger" banner                  | Shown in the development client's banner. With JavaScript on the GUI thread (the default) the window cannot draw while paused, so the banner is not seen    |
| Memory (heap snapshots), Performance         | Hermes domains are wired; the sampling profiler is registered on the JavaScript thread, and a Hermes without it logs `Hermes sampling profiler unavailable` |
| Sources and source maps                      | Fetched by Metro's proxy (`nativeSourceCodeFetching` is false); `Network.loadNetworkResource` answers with a CDP error                                      |
| Network panel, screenshots, emulated media   | Not implemented by this host; DevTools gets an error or an empty result                                                                                     |
| Element inspector (`toggleElementInspector`) | Not implemented (no-op, as before)                                                                                                                          |
| QNX, Pi 400, Marathon                        | Not built; configure rejects QNX                                                                                                                            |

## How it works

- `QnxInspector` (`vnext/include/react-native-qnx/runtime/QnxInspector.h`) is
  the HostTarget: one debuggable page per window, kept across reloads, as
  `RCTHost` does on iOS and `ReactHostImpl` on Android. It registers the page
  with `getInspectorInstance().addPage` and owns the
  `InspectorPackagerConnection` to
  `<server>/inspector/device?name=&app=&device=&profiling=false`, the URL
  `RCTInspectorDevServerHelper.mm` and `DevServerHelper.kt` build. The device
  id is a SHA-256 of `qnx-<app id>-<machine id>-fusebox`, the same recipe.
- `QnxInspectorRuntime` registers one React host's Hermes runtime (an
  InstanceTarget and a RuntimeTarget with `HermesRuntimeTargetDelegate`). It
  is created right after the host and before the bundle runs, and does not
  return until the inspector's console and debugger hooks are in the runtime,
  which is what React Native's `ReactInstance` guarantees by buffering
  JavaScript until its inspector setup is done.
- Threads. The Metro socket, the reconnect timers and every target call run on
  one thread the inspector owns (`rnqnx-inspector`), never on the GUI or
  JavaScript thread, so messages keep arriving while Hermes is paused at a
  breakpoint. CDP work for the runtime goes through the host's task queue to
  the thread that owns the runtime; while paused, Hermes runs it through its
  debugger interrupt.
- Teardown. The registration ends when `QnxInspectorRuntime` is destroyed or,
  failing that, in the host's teardown hook while Hermes is still alive: the
  targets are unregistered on the inspector thread first, then the Hermes
  delegate is released on the JavaScript thread, the order
  `ReactInstance::unregisterFromInspector` and `HermesJSRuntime` use. Nothing
  reaches the runtime after the host is gone. Destroying `QnxInspector` removes
  the page; Metro and any open DevTools see it go.
- Metro not running is not an error: the connection retries with React
  Native's own back-off, 2 s doubling to 120 s.

## Security

Anyone who can reach Metro's inspector proxy can run JavaScript in the app.
This is the same trust as the development client itself: never enable it in a
shipped build (configure prevents it outside the development client), and
never expose Metro beyond a lab network. The connection is plain `ws://`
unless the dev server is `https://`.

## Evidence

On 2026-12-24, on a Linux host with Qt 6.4 (below the 6.12 floor, so in a
scratch copy, never in the repository build):

- `qnx_inspector_host_test` built against React Native 0.88.2's real
  `jsinspector-modern` (Debug, so with the debugger compiled in) and passed,
  also under AddressSanitizer with leak detection and UndefinedBehaviorSanitizer.
  It covers the device URL and id, getPages, connect and disconnect,
  `ReactNativeApplication.enable`, `Page.reload`,
  `Overlay.setPausedInDebuggerMessage`, errors for unimplemented methods,
  malformed proxy input, reconnecting after the proxy drops the socket,
  teardown with a session open, and the WebSocket adapter on its own.
- A scratch program ran `QnxInspector` against React Native 0.88.2's real
  inspector proxy (`@react-native/dev-middleware`): the page appeared in
  `/json/list` with `nativePageReloads`, a frontend connection through
  `/inspector/debug` received `ReactNativeApplication.metadataUpdated`,
  `Page.reload` reached the app, and the page left the list on teardown.
- Not built: anything that links Hermes (`QnxInspectorRuntime`, the playground
  with `--inspector`). Those files were syntax-checked with g++ 13 and
  clang 18 against Hermes at the audited commit. Qt WebSockets 6.4 has no
  `QWebSocket::errorOccurred` (added in 6.5), so the scratch copy of the
  adapter used the 6.4 signal.

## Reference

- [React Native DevTools](https://reactnative.dev/docs/react-native-devtools)
- `ReactCommon/jsinspector-modern/HostTarget.h`, `InstanceTarget.h`,
  `RuntimeTarget.h`, `InspectorPackagerConnection.h` and
  `ReactCommon/hermes/inspector-modern/chrome/HermesRuntimeTargetDelegate.h`
  in the installed `react-native` 0.88.2 package
- [Development workflow](dev-workflow.md)
