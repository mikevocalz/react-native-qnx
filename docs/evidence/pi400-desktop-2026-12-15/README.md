# Pi 400 gallery and desktop taskbar, December 15, 2026

## Running gallery

The desktop tile starts the updated build. Its icon hash matches the generated
128-pixel icon. The launcher and system desktop files are unchanged. The
user-owned tile script forwards all arguments to the new guarded launcher,
and its original script was backed up. These first captures show the floating rail before the swap.

The executable and JS sources correspond to `15e50821`. The cached QNX SDP
8.0.5 build recompiled the window host, gallery and native tab adapter. The
[media build](../pi400-media-2026-12-15/README.md) supplied the same Qt and
FFmpeg files. Metro rebuilt the QNX bundle and Hermes compiled it separately.
The regenerated descriptor changed only its bundle hash. The board verified
[all three hashes](gallery-sha256.txt) before installation.

- The initial native tab adapter sent `left` and `bottom` as Yoga positions.
  It now sends a distinct Fabric prop, `tabBarEdge`. Rebuild the app and
  bundle together. The public navigation option stays `tabBarPosition`.
  The [640 × 424 app run](resized.txt) and the normal tile launch had no
  Yoga position errors. The smaller window was requested explicitly.
- A Screen click on the desktop tile opened [QNX Components](actual-tile.png)
  with a visible title bar. From the drawer, open Media and scroll down.
  The [video](actual-media.png) advanced, and the [three-second tone](actual-audio.png)
  reported playback on the PWM route. Listening was outside the test.
- Minimize from the title bar, select the tile again and observe [the same
  page with both players ended](actual-restore.png). The [process log](restore.txt)
  shows one gallery process with the same PID and launch path. Closing the
  window left the original manager, launcher and input service running.
  No boot scripts changed.

## Taskbar preflight

The [preview](preview.png) is the actual 640 × 56 drawing buffer rendered
on the Pi by an offline harness. It supplies simulated window records,
pointer events and Screen calls. Notes and Music are example titles.
[Offline assertions](offline.txt)
cover drawing, hit boundaries, minimize, restore, raise, app grouping,
pagination and repeated geometry events. The standalone geometry test
checked every width from 122 to 1920 with 1 to 64 apps.

```sh
sh tools/qnx-winmgr/build.sh
qcc -Vgcc_ntoaarch64le -O2 -Wall -Wextra -Werror -o taskbar-test tools/qnx-winmgr/taskbar-test.c
node tests/js/qnx-winmgr-appkey.test.mjs
```

[Preflight on the Pi](preflight.txt) verified the manager hash, ran the
geometry executable, checked the mouse node and found one manager and one
launcher. The initial run used `--check`. The Qt window tests
ran on macOS with ASan and UBSan, 19 of 19 passed including 1× and 2×
maximize and restore. The six Qt native UI test executables also passed.

## Live taskbar and launcher identity

With the desktop owner's approval, the swap script installed the verified
manager and restarted the launcher. [Process IDs and checksums](live.txt)
show the same Screen, DRM and HID processes throughout the swap. The previous
manager is saved for `swap-winmgr.sh --undo`. No reboot or startup change.

1. A tile click started PID 56598566 without a size override. The title bar and
   app occupy 640 × 424. The [playing video](bar-media.png) has a visible
   control strip above the 56-pixel taskbar.
2. Clicking the active button [minimized the gallery](bar-mini.png). Opening
   the stock Terminal created a second button. Selecting QNX Components
   [returned to Media](bar-back.png). Terminal stayed at its login prompt.
3. Dragging the lower right corner reduced the gallery to 488 × 343.
   Dragging the title moved it to [88, 39](bar-drag.png). [Maximizing](bar-max.png) filled
   the work area. Only the maximize glyph differed from the original frame.
   Restoring reproduced the smaller frame hash exactly. The test Terminal
   was closed without signing in.
4. After maximizing, the last row scrolled fully into view. Screen clicks
   increased [tone volume from 50% to 60% and started playback](bar-audio.png).
   Minimizing and selecting the tile [restored the ended player](bar-tile-restore.png)
   with the same PID and volume. Closing the gallery left one manager, one
   launcher and no test app. Input was injected. Audibility was not verified.

### Tile measurements

On the 640 × 480 [launcher capture](bar-mini.png), the Terminal, Readme and
QNX Components plates have 85-pixel horizontal spacing. Their configured
backgrounds are 150 × 140 with 120 × 120 icons. Approximate outer plate
bounds in display pixels, including the antialiased edge, are x = 290–364,
375–449 and 460–534 at y = 158–249. The QNX Components label occupies about
71 × 10 pixels on one line. Its name agrees with the descriptor and desktop
entry. The generated and installed 128-pixel icons have identical SHA-256.
The same mark is visible on the tile, title bar and taskbar.

The launcher usage and desktop file do not identify the effective font or
maximum text width. Visible ink is insufficient to set an overflow threshold.
Maximum-length, overflow elision and the Marathon launcher remain unverified.
The live run used one instance per app. Pagination and duplicate grouping
were tested in the offline harness only.

Running the blocked-JavaScript pan probe again after the swap still failed
the 500 ms limit on both installed Qt runtimes at default pacing. The desktop
geometry result does not establish scrolling performance.
