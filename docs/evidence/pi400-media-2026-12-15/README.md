# Pi 400 media checks, December 15, 2026

The [Qt test log](host.txt) records three runs on macOS arm64 using Qt 6.12.0
with FFmpeg, offscreen software rendering and required playback. Each run
passed nine checks including setup and teardown, with zero skips. The
Homebrew installation only shipped the Darwin backend. A separate public Qt
6.12.0 installation with the FFmpeg plugin provided the playback results.
The audio-only test is muted. See [the reproduction commands](../../getting-started/media.md#tests).

## Physical Pi 400, QNX 8, Qt 6.12.0, FFmpeg 8.0

The existing standalone player probe ran with the November add-on. Its
14-file inventory, including the probe, matched [the original hashes](../media/SHA256SUMS.txt).
The input files came from the current [gallery assets](../../../apps/component-gallery/assets/media/LICENSE.md).
Each video run stops after about five seconds of the eight-second clip.

| Probe input                          | Result                                                                         |
| ------------------------------------ | ------------------------------------------------------------------------------ |
| [Bundled H.264/AAC](currentclip.txt) | 126 frames at 480 × 270. The player reached 5,201 ms and detected both tracks. |
| [Same file over HTTP](http.txt)      | 114 frames, 4,690 ms and both tracks over the direct Mac connection.           |
| [PCM tone](currenttone.txt)          | 3,000 ms, audio-only, end of media.                                            |
| [Missing file](missing.txt)          | Open error, zero frames, no progress.                                          |

The sound service was stopped. Starting it for this session exposed the
default, hardware and plug routes on a single BCM2711 PWM output. The probe
opened the default route. No USB audio device or HDMI audio driver was
present. The driver opening does not confirm audibility. No boot file changed.

## Gallery with rebuilt media libraries

The final executable and gallery sources correspond to `097f69d421c5add533431bcbb7e733cd4407ffc5`.
The build reused the December 7 Qt core, SDP 8.0.5 and dependency cache in
private copies. The asset checks and generated descriptor used the current
gallery. Only the bundle hash changed in that descriptor.

1. Configure the QNX consumer with window chrome, input lifecycle and Qt
   video enabled. Use the matching host hermesc and set `Qt6Multimedia_DIR`
   to the Qt Multimedia build tree's `lib/cmake/Qt6Multimedia`.
2. Build Concurrent and the standalone Qt Multimedia targets described in
   [the media build](../../../scripts/qt-media/README.md). The initial link
   used the verified existing add-on. Relink the gallery with the new
   libraries, rebuild the QML resource and copy the resulting executable.
   The earlier FFmpeg cache had a 656-byte `libswscale/yuv2rgb.o` missing
   definitions. The loader refused the plugin. Rebuilding that object from
   FFmpeg 8.0 and relinking libswscale fixed it. The new staging check
   [rejects that defective build](rejected-symbols.txt) before copying.
3. Deploy the [13 runtime files](runtime-sha256.txt) in a separate directory
   and check their SHA-256 hashes. Inspect the [process map and driver log](device.txt).
   The libraries and plugins resolved inside the staged add-on. The app ran
   with `/data/qt612-qual` as Qt core. The CLI payload and launch helpers
   deployed the new executable, matching lean Hermes, bytecode and [five static assets](asset-sha256.txt).
   These were separate cross-build and deployment steps. A fresh end-to-end
   `project run` on a clean SDK host remains untested.
4. Use injected Screen clicks and wheel events to enter Media and exercise
   these controls in the guarded single gallery window. Hardware keyboard,
   touch, listening and power cycling were outside this run.

| Action                                | Observation                                                                                        |
| ------------------------------------- | -------------------------------------------------------------------------------------------------- |
| Pause inline and seek to five seconds | [Controls visible at 1.7 s](inline.png), then [frame 120 at 5.000 s with mute on](fullscreen.png). |
| Adjust volume and leave fullscreen    | [The same position in the inline player](return.png). The title bar remains accessible.            |
| Resume and play the tone              | [Video ended, WAV playing at 40%](audio.png), then [WAV ended on the PWM output](end.png).         |
| Select a bad URL then the Mac URL     | [Open failure](bad-url.png) followed by [HTTP video with controls](stream.png).                    |

The [pause](paused.png) and [volume increase](raised.png) captures used the
preceding binary `62ee74c1412d7d0d70c9069386efd7885ccbd8ecf1b6438e81051ef06cbd589c`
with the same bytecode. The final binary reserves 40 pixels for inline
controls because the decoded picture covered them on that build. The old
floating desktop rail covers some controls at 640 × 480. These screenshots
predate any change to that rail. The application and local HTTP server were
stopped. No autostart, launcher tile or global Qt installation changed.

The unrelated default-pacing pan exceeded 500 ms in two isolated trials,
two after a resize and one full JS-thread suite. The bound stayed at 500 ms.
See [earlier timing measurements](../pi400-input-2026-12-15/README.md).
