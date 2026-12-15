## Props

`QtVideo` is QNX-only. `packages/react-native-qnx/qt/index.js:42-91` wraps the Fabric component `QnxQtVideo`, declared in `qt/QtVideoNativeComponent.ts` and typed in `qt/index.d.ts`. `vnext/src/fabric/QtVideoBridge.cpp:44-74` forwards each changed prop to `native/qt/video/QtVideoItem.cpp`, which sets properties on `QnxVideo.qml`.

| Prop               | Status    | Traced finding                                                                                                                                                                                                                                                                                  |
| ------------------ | --------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `source`           | supported | String or `{ uri }`, otherwise the wrapper throws (`index.js:66`). Any URL scheme passes through; an absolute path becomes a file URL; other paths resolve against the executable's directory (`QtVideoItem.cpp`, tested by `resolvesSources` in `tests/native/qt-video/VideoItemTest.cpp:38`). |
| `paused`, `repeat` | supported | `paused` calls `applyPaused` (`QnxVideo.qml`); `repeat` sets `loops` to infinite.                                                                                                                                                                                                               |
| `muted`, `volume`  | supported | Bound to `AudioOutput` (`QnxVideo.qml`). `volume` is clamped to 0 to 1 in C++ (`QtVideoItem.cpp`).                                                                                                                                                                                              |
| `rate`             | supported | Clamped to 0.25 to 4 by `qBound` in `QtVideoItem.cpp`, then bound to `playbackRate` (`QnxVideo.qml`). The clamp is in code, not only in the type comment (`index.d.ts:38`). The host test checks both limits.                                                                                   |
| `resizeMode`       | supported | `contain`, `cover`, `stretch`, else the wrapper throws (`index.js:69`). Mapped to `VideoOutput.fillMode` 1, 2, 0 (`QtVideoItem.cpp`). Checked on the host.                                                                                                                                      |
| `poster`           | supported | Resolved like `source` and drawn by an `Image` until the first video frame arrives (`QnxVideo.qml`). Checked on the host.                                                                                                                                                                       |
| `audioDevice`      | supported | Chooses the output (`QnxVideo.qml`); `onLoad` reports it.                                                                                                                                                                                                                                       |
| `controls`         | supported | Shows a 40 px bar: play/pause, elapsed, scrubber, total, volume with mute, fullscreen (`QnxVideo.qml`). The bar's own clicks write `paused`, `muted` and `volume` in QML. Tested on the Pi 400 with injected Screen input.                                                                      |
| `fullscreen`       | partial   | See below.                                                                                                                                                                                                                                                                                      |
| `style`            | supported | Other View props, except `children`.                                                                                                                                                                                                                                                            |

**Fullscreen.** Handle `onFullscreen` by setting `fullscreen` to the requested value. The same player fills the content area of the current window. It follows resizes, keeps the title bar accessible and returns to its inline card when the flag clears. Escape requests exit.

## Events

Handlers receive the payload directly (`index.js:76`). `onLoad` has `duration, width, height, audioDevice`; `onProgress` has `currentTime, playableDuration` every 250 ms while playing (`QnxVideo.qml`); `onEnd` has none; `onError` has `message, code`; `onBuffer` has `isBuffering`; `onSeek` has `currentTime, seekTime`; `onFullscreen` has `fullscreen`. All are connected in `QtVideoBridge.cpp:15-42`. The ref has `seek`, `play`, `pause`. `playsSeeksAndEnds` and `reportsBadSource` cover load, seek, end and error on a host with a working backend, and skip otherwise.

## Platform behavior on QNX

Playback uses Qt Multimedia with the FFmpeg backend, software decode, and frames are drawn in the Qt Quick scene graph. The component exists only if the host is built with `RNQNX_ENABLE_QT_VIDEO=ON` (default OFF in `cmake/RnqnxQtNative.cmake`) and the Qt Multimedia add-on. Without it, rendering throws "QtVideo is unavailable" because the view manager `QnxQtVideo` is missing. On the Pi 400 on 2026-11-13, a 480x270 H.264/AAC clip played, with seek, pause, play, end and a bad-URL error reaching JavaScript. An https clip played after FFmpeg was rebuilt with OpenSSL 3. Source: `docs/evidence/media-2026-11-13.md`. Subtitles, audio-track selection, HLS and DASH playlists and picture-in-picture have no props or code (`docs/getting-started/media.md`). Hardware decode is not used.

## Minimal example

```tsx
import React from 'react';
import { QtVideo } from '@rn-qnx/react-native-qnx/qt';

export default function Player() {
  return (
    <QtVideo
      style={{ width: 480, height: 270 }}
      source="http://192.168.2.1:8765/rnqnx-test-clip.mp4"
      controls
      onLoad={(e) => console.log('loaded', e.duration, e.width, e.height)}
      onError={(e) => console.log('error', e.code, e.message)}
    />
  );
}
```

Build the host with `-DRNQNX_ENABLE_QT_VIDEO=ON`. See [Qt tiers](/docs/reference/qt-tiers).

## Known gaps

- Pi 400 control and fullscreen captures use injected input. Physical touch remains unverified.
- The 2026-11-19 Pi 400 builds had QtVideo off, so they say nothing about it.
- The host test checks rate and volume bounds, poster URL, resize modes, control taps, fullscreen and teardown. It does not measure decoded picture quality.
- `packages/react-native-qnx/video` (`useVideoPlayer`, `VideoView`) has not run on a device and is not aliased in Metro. The upstream `react-native-video` 7 beta cannot load on the pinned Nitro v1.
