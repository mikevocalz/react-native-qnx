# Host component tests after the v1.0.0 tag, December 17

This receipt backs the host-status changes in
[component-support.json](../../component-support.json) made on `main` after the
`v1.0.0` tag (`edb95151`). The code changes below are not in that tag. It is
host evidence only: nothing here ran on the Pi 400, the QNX VM or a stock Pi 4.
The Pi 400 column of each row keeps its own receipts.

## What changed in the code

- `Modal` `onShow`: `QtModalBridge` takes a second callback and runs it once,
  the first time the modal item enters a window. `ShadowViewMutationAdapter`
  passes `ModalHostViewEventEmitter::onShow`. Before, no code sent `onShow`.
- `Modal` `onDismiss`: a QNX copy of React Native 0.88.1's
  `Libraries/Modal/Modal.js` calls `onDismiss` from `componentDidUpdate` after the
  commit that sets `visible` to false. Upstream calls it only on iOS.
- `RefreshControl`: draws an `ActivityIndicator` row while `refreshing` is true,
  and the QNX `ScrollView` mounts the control above its content. Before, the
  control drew nothing.
- The host-renderer workflow sets `RNQNX_QT_VIDEO_REQUIRE_PLAYBACK=1`, so the
  QtVideo test fails instead of skipping when Qt Multimedia cannot play.

## Tests

| Row                        | Test                                                                                                                                                                           | What it checks                                                                                                                                                                                                                                                  |
| -------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------ | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `TouchableHighlight`       | `tests/js/qnx-touchables-sectionlist-render.test.mjs`                                                                                                                          | Press order `onShowUnderlay`, `onPressIn`, `onHideUnderlay`, `onPressOut`, `onPress`; underlay colour and child `activeOpacity` while pressed and cleared after; release outside the press rect does not press; `onLongPress`; `disabled` refuses the responder |
| `TouchableWithoutFeedback` | same file                                                                                                                                                                      | Responder props on the single child with no wrapper; `onPressIn`, `onPressOut`, `onPress`; `onLongPress` without `onPress`; `disabled` refuses the responder                                                                                                    |
| `VirtualizedSectionList`   | same file                                                                                                                                                                      | 12 sections of 25 rows: initial window, window and `onViewableItemsChanged` after layout and scroll events, `stickyHeaderIndices` at the header positions, `scrollToLocation` reaching `scrollTo`                                                               |
| `Modal`                    | `tests/native/qt-native-ui/ModalQuickTest.cpp` (`showRunsOnceWhenTheModalEntersTheWindow`), `tests/cpp/QtReactHostHostTest.cpp` (`modalMounts`), `tests/js/qnx-modal.test.mjs` | `onShow` once on entering the window and not again on reparenting; the playground bundle's `onShow` ran once in Hermes; `onDismiss` after the native modal is gone, once per hide, never when mounted hidden, not on other platforms                            |
| `RefreshControl`           | `tests/js/pull-to-refresh.test.mjs`                                                                                                                                            | Control mounted as the first child of the content view; spinner only while refreshing; `tintColor` over `colors`, `size`, `title`, `titleColor`, `progressViewOffset`, `progressBackgroundColor`                                                                |
| `SafeAreaView`             | `tests/js/qnx-public-entry-render.test.mjs` (section 8)                                                                                                                        | A published title-bar inset change re-pads a mounted view without a remount, and a removed inset pads nothing                                                                                                                                                   |
| `QtVideo`, `QtAudio`       | `tests/native/qt-video/VideoItemTest.cpp`                                                                                                                                      | `controlBarClicks`: mute, volume, fullscreen and play/pause targets under mouse clicks; `playsAudioOnlyToTheEnd`: a 0.5 s 440 Hz WAV (`tone.wav`) loads with no picture size and reaches its end; the existing load, seek, end and error cases                  |

Red-green checks: with the `onShow` call removed from `QtModalBridge::enter`,
`showRunsOnceWhenTheModalEntersTheWindow` failed (14 passed, 1 failed); with the
QNX `onDismiss` branch disabled, `qnx-modal.test.mjs` failed on the first
`onDismiss` assertion. Both passed again after restoring the code.

## Local run (maintainer's Mac)

macOS 27.0 arm64, Homebrew Qt 6.12.0, AppleClang 21, Node 26.13.0, pnpm 12.26.0,
full host renderer configured with `RNQNX_ENABLE_INPUT_LIFECYCLE=ON` and
`RNQNX_ENABLE_QT_VIDEO=ON`.

- `ctest` in that build: 27 of 27 passed, including `qt_react_host_host_test`
  (65 cases, `modalMounts` among them) and `rnqnx_qt_video_test`.
- `rnqnx_modal_quick_test` (standalone `tests/native/qt-native-ui` build): 15
  passed.
- `rnqnx_qt_video_test`: `controlBarClicks` passed. The three playback cases
  skipped, because Homebrew Qt's Multimedia backend does not report status
  under the offscreen platform; they run on Linux below.
- `node tests/js/qnx-touchables-sectionlist-render.test.mjs`,
  `node tests/js/qnx-modal.test.mjs`, `node tests/js/pull-to-refresh.test.mjs`
  and `node tests/js/qnx-public-entry-render.test.mjs`: passed.

## Hosted run

[host-renderer run 50067768176](https://github.com/mikevocalz/react-native-qnx/actions/runs/50067768176)
on PR 271 (Ubuntu 24.04, FFmpeg backend, `RNQNX_QT_VIDEO_REQUIRE_PLAYBACK=1`),
read from each leg's uploaded `LastTest.log`:

| Leg                          | `VideoItemTest`               | `ModalQuickTest` | `qt_react_host_host_test`         |
| ---------------------------- | ----------------------------- | ---------------- | --------------------------------- |
| Qt 6.11.1, ON (FFmpeg 7.1.3) | 8 passed, 0 failed, 0 skipped | 15 passed        | 65 passed, `modalMounts` included |
| Qt 6.12.1, ON (FFmpeg 9.0.2) | 8 passed, 0 failed, 0 skipped | 15 passed        | 65 passed, `modalMounts` included |

The Qt 6.11.1 OFF leg, which builds neither QtVideo nor the Qt native UI
tests, also passed.

`playsAudioOnlyToTheEnd` logged `No audio device detected`: the runner has no
sound card, so the test proves that the WAV decodes and reaches its end event,
not that sound reaches a speaker. Audio output on hardware is covered only by
the Pi 400 [media receipt](../media-2026-11-13.md), where a WAV played to its
end on the 3.5 mm jack and audibility was not confirmed by ear.
