# Pi 400 v1 qualification run, 2026-12-08

**Target: physical Pi 400, custom BCM2711 QNX image, Qt 6.12.0 public-source
runtime at `/data/qt612-qual`.** This is device evidence for the v1 gates it
covers; it does not by itself close a gate — `docs/releases/v1-readiness.json`
records gate status.

## Candidate

- Source: `main` at `1c7b76ee` (merge of PR #245) plus the build fix in
  `cmake/RnqnxReactQt.cmake` on branch `qual/v1-pi400-2026-12` (commit
  `5cb30812`), which removes a bogus `-isystem` injection from Qt's
  `GLESv2::GLESv2`/`EGL::EGL` imported targets. The fix only changes compile
  flags; it does not change generated code.
- Toolchain: QNX SDP 8.0.5 `q++` (`gcc_ntoaarch64le`), container `qnx805-build`
  under Colima on ARM64 (qemu-user x86-64 emulation).
- Versions: React Native 0.88.1, Expo SDK 58.1.1, Hermes
  `260318099.0.5` (`hermes-v260318099.0.5`), Nitro
  `1.0.0-nightly.141.gd8c0fd3b1c0d`, Qt 6.12.0.

## Deployed packages (sha256, verified on the board)

Playground (`org.rnqnx.playground`, deploy dir
`/data/home/qnxuser/qual-20261207/playground`):

- binary `10493301c8116af989ede2351493440def3c9172897c898af7638ba0306c6d5c`
- `app.bundle.js` `17b52c00774777fe4c5d3a1302ed59d5d23a93b440108ab50ff62990209400e2`
- `libhermesvm.so` `d34b389e2c705a96a721815e4af024bc82291ad6ff03c808288bbf08fafeffcc`

Expo Router example (`org.rnqnx.routerexample`, `qual-20261207/expo`):

- binary `f580e2883135409d0ae54ebe40d7b41429bd5ce3e323b95ee37ca4dcc851da97`
- `app.bundle.js` `78e2ce121ce6e8e2f0c4e88b84184efeec3326c5487bbc843e66e609a82f6b82`
- `libhermesvmlean.so` `e6f0e07ee4104e81034404c55699f78b98e6218b417fd722120ee0b59abbac17`

Perf/acceptance bundles (`qual-20261207/bundles`):

- `hello-world.hbc` `c183624e06c4bcf68a4364978befb4cca3b4d7cebfd71516a7593ebd087aba56`
- `list-1000.hbc` `1e3528d88041ad6e7a9d3cd63bb74caab733a42cb935f23668b98757db1f2387`
- `drawer-drag.hbc` `4908ed9cd236436990b68935e4fb6fb86e45629ca98b15a4da53772d92533878`
- `idle-drawer-device.hbc` `2b600488438bd23eb6b087ba2d050ea07d7414d8596bb0adb69ba7b700c046ec`
- `offline-assets.hbc` `ab648864947fa96d5d741498b46b14572046e8625681051bbfdb7989831dd5a4`

## ADR-0025 performance ceilings — all six PASS

10 runs per workload, `run.sh playground org.rnqnx.playground --bundle <hbc>
--timing-json <out>`; raw JSON and run logs under `perf/`. Metrics follow
`scripts/validate-budgets.mjs`: frame intervals are gaps between
`QQuickWindow::frameSwapped` instants inside the posted-input window; a swap
is not a display presentation.

| Metric                                        | Ceiling    | Measured (10 runs)                | Verdict |
| --------------------------------------------- | ---------- | --------------------------------- | ------- |
| hello-world startup→first frame               | 1255 ms    | 437.2–695.6 ms, median 596.9      | PASS    |
| hello-world peak RSS                          | 178356 KiB | 136232–136468 KiB                 | PASS    |
| list-1000 startup→first frame                 | 1262 ms    | 666.4–742.0 ms, median 685.4      | PASS    |
| list-1000 frame interval p95 (per-run median) | 71 ms      | per-run 50.0–66.7 ms, median 66.6 | PASS    |
| list-1000 frame interval max (per-run median) | 114 ms     | per-run median 66.7 ms            | PASS    |
| list-1000 peak RSS                            | 212592 KiB | 155512–157120 KiB                 | PASS    |

Notes:

- Two of the ten list-1000 runs recorded a single frame gap of 116.3 ms and
  116.6 ms inside the wheel window (runs 1 and 8). The check rule compares
  the median per-run metric, so the gate passes; the outliers are recorded
  here as single-swap hitches, not a trend — the other eight runs maxed at
  66.7–83.3 ms.
- `drawer-drag-physical` (`perfqd-drawer-drag-physical/`): 10 runs, all
  `inputKind=observed-pointer` with 103 pointer events each, first frame
  644.7–719.8 ms, peak RSS 138108–138364 KiB, zero dropped frames. ADR-0025
  sets no ceiling for physical drawer drag; the drawer-open state was
  verified by screenshot during the drag.
- All 30 timed runs plus the drawer runs exited rc=0 and logged
  `RNQNX_WORKLETS_SHUTDOWN_OK`.

## Acceptance tests on the Pi 400

Artifacts under `acceptance/` (BMP captures are 1024x768 RGBX screenshots;
`*.log` are the app run logs).

- **Expo Notes type → review → reset: PASS.** Entered `QUAL-NOTE-7X2K`
  (`expo-typed.bmp`), navigated to Review (`expo-review.bmp`),
  verified the exact text region by glyph IoU 0.95 against the reference
  render, cleared the draft and confirmed the empty state was pixel-identical
  to the pre-typing capture. `expo-run.log` records the app session. The original Notes description said
  physical keyboard, while the environment notes describe key injection. The
  retained artifacts do not distinguish those paths for Notes, so this result
  qualifies the app flow, not physical HID input.
- **Drawer idle/wake (Worklets frame counters): PASS.**
  `idle-drawer-device.hbc` logs `IDLESTATS` lines (`idle1.log`): with the
  drawer closed and idle, `requested`/`delivered` stayed at 1 across 19
  samples; opening the drawer jumped them to 9 and they froze again; closing
  jumped them to 17. No frame requests are generated while idle.
- **Offline assets: PASS.** With Metro stopped, the packaged app painted the
  bundled PNG (`offline-marker.png`, 36x36 exact) and used the packaged
  Source Sans 3 face — glyph advance 117 px vs 130 px fallback. Captures:
  `offline-sans.png`, `offline-fallback2.png` (kept in the scratch volume,
  not duplicated here).
- **Lifecycle: PASS.** Five consecutive relaunches of `org.rnqnx.playground`
  all reached ALIVE with clean `RNQNX_WORKLETS_SHUTDOWN_OK` shutdowns; no
  crashes, hangs or stale-callback errors in the run logs.
- **Fabric resize and insets: PASS.** Two layers of evidence. (a) Window
  resizes to 640x480 and 900x600 rendered correctly with the 44 px title-bar
  inset (`qtresizefix-check.png`, `qtresizefix-check2.png`;
  `RNQNX_WINDOW_CHROME ... inset=44` in the logs). (b) The ADR-0021
  JS-thread suite ran on the physical board: **all 11 tests passed**,
  including `resizeDeliversFinalLayoutOnGuiThread`,
  `resizeDeliversFinalLayoutOnJsThread` and
  `resizeAndWindowSizeDoNotWaitForJavaScript` (`js-thread/js-thread-pi2.log`,
  `js-thread/shots/`). The test binary is
  `qt_react_host_js_thread_qnx_test` sha256
  `ddabad4b98b4586e54276a8a6284e1ebfa842d781bd67821a8033138382284d8`, run
  with `RNQNX_JS_THREAD_SCRIPTS` pointing at the 23 hermesc fixtures.
- **Nested modals: Escape and pointer isolation passed.** Tab traversal and
  wheel scrolling were not demonstrated. A dedicated fixture
  (`apps/performance-lab/nested-modal.js`, bundle `nested-modal.hbc` sha256
  `ffb04476c5a5ad1f8a7d946cc8aa5b2db8e3cdcb6371037ac580256158c328aa`)
  stacks two transparent RN `Modal`s over a counting background and logs
  every press/focus/close event. Driven on device with `rnqnx-inject5`:
  - Pointer: open outer → open inner both logged; a click on the covered
    outer modal's button coordinates produced **no** press event (input did
    not leak through the top modal); the disabled control produced no event.
  - Keyboard: `esc` closed only the inner modal (`inner onRequestClose`),
    the outer modal remained visible pixel-for-pixel
    (`inner-closed-outer-open.bmp` vs `inner-open.bmp` layout restored);
    a second `esc` closed the outer modal; the background button then
    accepted input again.
  - Focus: clicking the inner `TextInput` logged `focus inner-field`.
  - **Gap 1 — Tab traversal:** 8×`tab` and 3×`tab`+SHIFT on the outer modal
    and 6×`tab`/2×SHIFT+TAB on the inner modal produced no RN `onFocus`/
    `onBlur` events on any focusable. Pointer focus works; keyboard
    traversal inside RN `Modal` is unproven on device (Qt-level
    `ModalQuickTest` passes on host). Suspected root cause: the production
    `TextInput.qml` embedded in `vnext/src/views/qt/QtTextInputQml.cpp`
    never sets `activeFocusOnTab`, so its `FocusScope`/`TextInput` items
    are not Qt focus-chain tab stops; the earlier opt-in Tab test on the physical board
    (`docs/evidence/text-input-focus-qnx-2026-11-07.md`) used a dedicated
    probe with `activeFocusOnTab: true`, not the shipping component.
    Recorded as an open device gap and a likely real defect, not an
    inject-tool artifact — the QNX platform plugin maps KEYCODE_TAB to
    `Qt::Key_Tab` correctly (`qqnxkeytranslator.h`).
  - **Gap 2 — wheel:** injected wheel events produced no `onScroll` callback
    and zero pixel change in either modal's `ScrollView`
    (`modal/wheel-noop.txt`; before/after captures byte-identical). Likely
    an `rnqnx-inject5`/Screen wheel-delivery limitation rather than an app
    bug; recorded UNVERIFIED.
  - Minor: `TextInput.qml:86` logs a QML deprecation warning
    ("Parameter \"event\" is not declared") on focus; and
    `UIManagerBinding.cpp:150` logs a dropped `topBlur` event during modal
    teardown. Non-fatal, recorded for follow-up.
    Logs: `modal/nested-modal-run1.log`, `modal/nested-modal-run2.log`;
    captures `modal/outer-open.bmp`, `modal/inner-open.bmp`,
    `modal/inner-closed-outer-open.bmp`.
- **Media players (Video/Audio cards): resolved as already-qualified.** Qt
  Multimedia is not in the base Qt 6.12 build, but the documented add-on
  path (`scripts/qt-media/build-qtmultimedia.sh`,
  `docs/getting-started/media.md`) is already built on the board at
  `/data/home/qnxuser/qt612-media` and was exercised on 2026-11-13 —
  H.264+AAC playback through the gallery's QtVideo card plus the
  `rnqnx_media_probe` binary; see `docs/evidence/media-2026-11-13.md`.
  No new run was needed; the gallery build here was configured without
  `RNQNX_ENABLE_QT_VIDEO`, matching the shipped default.

## Environment notes

- The board's HDMI output produced no signal to the attached TV during this
  window (hardware suspected; the desktop composites and VNC serves the
  framebuffer correctly). The session used SSH, `rnqnx-inject5` pointer/key injection and `screenshot`
  captures. The nested-modal probe explicitly used injected input. The missing
  HDMI output did not block framebuffer capture. The Pi side is documented in the session
  history; `vncserv --display=1` was added to `full_startup.sh` for remote
  viewing.
- The component-gallery consumer (`org.rnqnx.showcase`, sha256
  `ff69788a0c4c2f405724a9b75817c02d5a65caaeb851e68ffce6d168ca3ced47`)
  cross-built cleanly after the `5cb30812` include-path fix and runs on the
  board from `qual-20261207/showcase` (window chrome `inset=44`,
  RemoteImageCard first paint ~624–738 ms). Its build also produced the
  ADR-0021 JS-thread test binary used above.
- **QNX VM lane: PASS.** `scripts/validate-qnx-vm.sh --stage
/Volumes/QNX/qual-scratch/vm-stage` against the running QEMU VM
  (qnxvm 8.0.0, TCG, software render): 5 component captures rendered at
  1280x800 with distinct PNGs and app exit 0, and the JS-thread suite passed
  11/11 (`vm/result.json`, `vm/js-thread-stdout.txt`, `vm/*.png`). Guest
  file hashes are in `vm/guest-sha256.txt`; the staged app binary is the
  same `ff69788a` build deployed to the Pi.
