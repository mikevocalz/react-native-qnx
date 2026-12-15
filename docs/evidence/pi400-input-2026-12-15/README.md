# Pi 400 input and deployment, December 15, 2026

The gallery counter reached 3 with React Native pointer input enabled. With the option off, the same bundle's counter stayed at zero even though the native Switch toggled. The native pan in the blocked-JavaScript suite still exceeded 500 ms under default frame pacing.

The board ran QNX 8.0.0 aarch64le, custom BCM2711 image and Qt Quick on QNX Screen. The display probe reported 640×480 at 60 Hz. All input below came from `rnqnx-inject5` through Screen. Physical keys, touchscreen contacts, IME input and supervised power cycles are outside this run.

## Compare the Controls tab

The source was `987efee8e86489ea68823bba1e6296148d588b2a`, with React Native 0.88.1, Expo 58.1.1, Hermes compiler 260318099.0.5 and Nitro Core 1.0.0-nightly.141.gd8c0fd3b1c0d. Metro bundled `apps/component-gallery` for QNX. Compiling it with `hermesc -O -emit-binary` gave SHA-256 `4fac9ec6a630557994b3647c452e377c3fcfa9f275e51d48e2810018f7ea71c8`. Use the gallery consumer with ExpoImage linked. The generic Playground host could not load that module.

The [December 8 gallery](../pi400-v1-qualification-2026-12-08/README.md) had `RNQNX_ENABLE_INPUT_LIFECYCLE=OFF`. Its executable hash was `ff69788a0c4c2f405724a9b75817c02d5a65caaeb851e68ffce6d168ca3ced47`. The initial run supplied the new bundle in a temporary directory. The image loader reported a missing icon there. The second run included the local asset at `assets/assets/icon.png` and no longer logged that error. The press counter failed in both runs.

1. Select [Controls](controls.png) and click the switch at (53, 312). The thumb moves right, the track changes color and the separate label reads [Switch ON](switch-on.png).
2. Click the same spot again. The thumb moves left and the label returns to [Switch OFF](switch-off.png). In [ControlsScreen.js](../../../apps/component-gallery/screens/ControlsScreen.js), the label and controlled value read the same Zustand selector. The switch updates it through `onValueChange`.
3. Focus the editable field, move to the end and type `RNQNX15`. The [field and observed value](observed-input.png) both show the suffix after the update settles.
4. Click the center of the press counter at (91, 366). With input disabled the count stays at zero, including on a fresh launch before focusing the field. The native host installs `QtTouchDispatcher` only inside the input-lifecycle guard in [main.cpp](../../../vnext/probes/playground/main.cpp).

## Repeat with input dispatch enabled

The CLI change at `40baead019df5fb2c9264c7f13aac128f8123e27` adds `--input-lifecycle` to native QNX builds. The Linux `project build-native --project apps/component-gallery --platform qnx --window-chrome --input-lifecycle --dry-run` plan included both CMake flags and the matching Linux host compiler. The actual Release build used CMake directly in an isolated copy of the December build cache. After refreshing sources, the commands were

```sh
cmake -S . -B /build/app-qnx-gallery -DRNQNX_ENABLE_INPUT_LIFECYCLE=ON -DRNQNX_INPUT_TEST_HERMESC="$hermes"
cmake --build /build/app-qnx-gallery --target rnqnx_consumer_app --parallel 2
```

The compiler SHA-256 was `779ca1886d05cb2f6cda2e90d6ec5dfb0f69563a1734c9404c955009876a6f50`. On the board, the new executable measured `549f384bb35ae736ae17ea5429d6a98d0c037fead480752cd67ffac2d364e0d8`, Hermes measured `e6f0e07ee4104e81034404c55699f78b98e6218b417fd722120ee0b59abbac17` and the bundle retained the hash above. These were different native builds, so this comparison covers the working configuration. It does not isolate every build variable.

1. On [Controls](input-on-initial.png), click (91, 366) twice, then the Switch. The first click showed [1](input-on-press.png). The second and the Switch click showed [2 and ON](input-on-two.png). Toggle back, focus the field and type `PROOF`. Both [text values](input-on-text.png) update.
2. Send `move 333 272 wheel 5`. The content moves up 80 pixels. Click (91, 285) to reach [3](input-on-scrolled.png).
3. Open [Documents](input-doc-start.png). Send 10 and then 279 wheel ticks over the rows. Select [Document 0500](doc-selected.png). Return to [Controls](input-revisit.png) and then [Documents](doc-revisit.png). The typed value, counter and selected ID survive. The list returns to the top.
4. In Components, scroll to the [bundled PNG](gallery-bundled.png), then the Modal card. The [open overlay](gallery-modal-open.png) shows count 3. Close it to return to the [same card](gallery-modal-closed.png). The remote image also logged a 640×427 size. The gallery logged Yoga position warnings for left and bottom and a QML deprecation warning. The build emitted a compiler warning in QtWindowServices.cpp.

## Check component callbacks

The [probe](../../../apps/rn-playground/component-device-probe.js) ran in the same input-enabled consumer, supplied via the launcher's `--bundle` option. From `apps/rn-playground`, use `metro build component-device-probe.js --config metro.config.js --platform qnx --dev false --out <output.js>` and compile as above. The local and device bytecode SHA-256 was `4c6029fed47394bc1f395f7fdf1d44faf775a51d24e270cb196fcc7e26c7be15`.

The [device log](component-probe.txt) includes all 95 probe lines. Add the title bar's 44 pixels to the reported y positions for Screen injection.

- Compare [before](probe-before.png) and [after](probe-after.png). Button, TouchableOpacity, TouchableHighlight and TouchableWithoutFeedback each delivered one press. Holding Opacity for 880 ms logged a long press 504 ms after press-in. Highlight logged two show/hide pairs and one press.
- Two downward drags from (480, 160) to (480, 350) produced one RefreshControl callback. The first pull leaves refreshing true.
- ImageBackground logged a load and displayed its child. KeyboardAvoidingView laid out its child. SafeAreaView reported 616×19. StatusBar calls returned with height 0. No keyboard avoidance or system status bar was shown.
- VirtualizedList jumped to index 150. [Seven wheel ticks](probe-vlist.png) advanced the rows. Another 67 reached the end. The log records one onEndReached, then visible rows 291–299. [VirtualizedSectionList](probe-vsection.png) scrolled to y=2100 and reported items across two sections.
- [SectionList](probe-section-settled.png) scrolled with the wheel. The jump to section 6 called onScrollToIndexFailed. The original fixture deliberately supplies no item layout. A temporary copy replaced only `getItemLayout={undefined}` with the snippet below. Its bytecode SHA-256 was `eba851f5652f8dbd855231239f57c2cd42e00b3f90763a4ea8a5025dddf377c0`. The [second log](section-layout.txt) shows the jump to y=6816. [Section 6](probe-section-layout.png) remained [pinned after five wheel ticks](probe-header.png) at y=7316.

```jsx
getItemLayout={(_, index) => {
  const section = Math.floor(index / 27);
  const slot = index % 27;
  const length = slot === 0 ? 36 : slot === 26 ? 0 : 44;
  const offset = section * (36 + 25 * 44) + (slot === 0 ? 0 : 36 + (slot - 1) * 44);
  return { length, offset, index };
}}
```

## Deploy and run Expo Router

The Release consumer used the QNX SDP 8 toolchain and public-source Qt 6.12.0 in an isolated copy of the December build cache. CMake reconfigured and relinked the consumer with pointer input enabled. Its executable, Hermes library and freshly compiled bytecode matched the [December hashes](../pi400-v1-qualification-2026-12-08/README.md). The Mac and Linux build hosts were separate. The Mac invoked the CLI's `planProjectDeployment`, `deployProjectPayload` and `launchDeployedProject` with a private app directory and the guarded template launcher. All three hashes matched on the board after transfer.

Open [Home](router-launched.png), open the drawer and select Notes. Increment Visits and enter [QNX15](router-input.png). [Review](router-review.png) shows the same note and one visit. Reset the draft and return to [the empty form](router-reset.png). The close control ended the process. This verifies the standalone payload and launch path. Clean-machine creation, the combined `project run` command and a downloaded QNX development runner with Fast Refresh still need separate evidence.

## Check Fast Refresh with a local development client

On the Mac, `project start --project apps/expo-router-example` served the route modules over the board link. The installed development client was `rnqnx-devclient-3` (SHA-256 `f175b0e90a3d70f52295a205892fff73f10ecca4a37dc7e92cb0eb3eb8b2e09b`). Its embedded name is QNX Components, and it warned about a missing linking scheme. This was an existing local client. A published QNX runner archive was unavailable.

Enter [KEEP15](refresh-before.png) in Notes and change the heading in `app/notes/index.js` from `Your draft` to [Pi refresh check](refresh-after.png). [Restore the original source](refresh-restored.png). The text stayed in place through both saves, and the device log had one initial bundle load. Visits stayed at zero when clicked in this older development client. The separate standalone app above incremented Visits.

## Check responsiveness with JavaScript blocked

The [results](js-thread.txt) retain the test names, failures and timing lines from the board. The staged `qt_react_host_js_thread_qnx_test` had SHA-256 `ddabad4b98b4586e54276a8a6284e1ebfa842d781bd67821a8033138382284d8`, with 23 bytecode fixtures. The block was 5 seconds and the response limit stayed at 500 ms.

| Configuration                                          | Full-suite result                                                                                       |
| ------------------------------------------------------ | ------------------------------------------------------------------------------------------------------- |
| Normal environment, trials 1–4                         | 10/11 in each run. The pan exceeded the limit.                                                          |
| Threaded and basic render loops with Qt timing enabled | Both failed the same pan assertion. Qt reported swaps up to 206 ms and GUI sync waits up to 205 ms.     |
| `QSG_NO_VSYNC=1` for the test process only             | 11/11 with timing enabled and 11/11 on each of three repeats. The repeat pans took 194, 196 and 194 ms. |
| Default restored, trial 8                              | 10/11. The pan failed again.                                                                            |

The isolated pan test also passed once on the default OpenGL path and failed once on the software path. Full-suite runs reproduced the problem. The environment override changes frame pacing and needs further testing before use in an app. No system or launcher setting changed. The QEMU software-rendered VM passed all 11 tests separately.

## Verify installed assets

The installed `QNX Components` desktop entry used the configured short name and its 128 px icon. All ten [installed PNG hashes](tile-icons.sha256) matched the new gallery descriptor. Two desktop captures were pixel-identical. The title occupied one line, roughly 71 by 8 pixels at this resolution. The capture does not establish a maximum label width, font family, font size or overflow behavior. No tile definitions changed and the launcher kept its original PID.

[Runtime verification](qt-closure.txt) ran on a copy of the installed `/data/qt612-qual` tree with `python3 -I scripts/qt-public/verify-closure.py <copy> --runpath-prefix /data/qt612-public/`. All 188 checksums matched that installation's inventory. Its manifest SHA-256 was `5bbdef27acb11f9a77fcd0f43f794d2ee2826e677dfd7870c3b4986df5ec90a6` and the QNX platform plugin was `d90131bae3adac47dc4b74046f020a314029aaa08c401797c249e1cc7be5435d`. A separate December build inventory differed in eight binaries and the manifest. A read-only copy of the November 22 build with the software-grab patch matched the installed SHA256SUMS file byte for byte and all 188 entries verified against the build output.

The [seven build stages](qt-stages.tsv) and plugin were recovered from the matching build. The original archive and three CVE diffs matched both local source bundles. For each bundle, 35 recipe files matched its Git revision. The original staging recipe at `61d0f25786039aef16a31cb7ca94bc6c03c7b6d1` predates the change that preserves compiler-read source notices.

The host restaged the same build with [stage-runtime.py](../../../scripts/qt-public/stage-runtime.py) and the base, imageformats and SVG audits. It produced 13 additional notice files. Only the attribution list, manifest, needed report and checksum file changed among existing files. Every library, plugin and symlink matched. The installed directory was left as found. The revised source bundle at `1b3b8ce56e63b80cf8a8c7021b5969c1d6e51189` had SHA-256 `8d1257da70d8583e6a6a2dae87ac0f5c3ac9af6066eaaddff594099fcc85e1dc`. The [provisional manifest](qt-provisional.json.txt) covers the restaged tree. The generator verified the source hashes, patch stamp, stages, build plugin and closure. It records 202 regular files including SHA256SUMS and leaves releaseEligible false.

For the [replacement check](library-replacement.txt), a temporary copy of the guarded launcher prepended a private directory to LD_LIBRARY_PATH and enabled DL_DEBUG=libs for one process. The loader chose a byte-identical copy of libQt6Svg.so.6 there and the installed QNX plugin. The [probe](repl-control.png) still logged a button press. This verifies path precedence only. The source offer needs owner review, and independent reproduction and publication remain open.

After closing the test windows, the original input, graphics, Screen, window manager and desktop launcher processes retained their PIDs. No boot hook, launcher tile or global setting changed. [Checksums](SHA256SUMS) cover the attached files.
