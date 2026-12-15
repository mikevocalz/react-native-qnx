# Pi 400 gallery and desktop taskbar, December 15, 2026

## Running gallery

The desktop tile starts the updated build. Its icon hash matches the generated
128-pixel icon. The launcher and system desktop files are unchanged. The
user-owned tile script forwards all arguments to the new guarded launcher,
and its original script was backed up. The existing manager still floats
over the app in these captures.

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

## Taskbar build staged for desktop-owner activation

The [preview](preview.png) is the actual 640 × 56 drawing buffer rendered
on the Pi by an offline harness. It supplies simulated window records,
pointer events and Screen calls. Notes and Music are example titles.
The live desktop was not replaced. [Offline assertions](offline.txt)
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
launcher. The swap script ran with `--check` only. The Qt window tests
ran on macOS with ASan and UBSan, 19 of 19 passed including 1× and 2×
maximize and restore. The six Qt native UI test executables also passed.

After the desktop owner activates the new manager, verify automatic 640 × 424
layout with no size argument, dragging, maximize and restore, switching
between distinct apps, grouping and access to the last row of controls.
The current manager does not advertise the new work area. Legacy clients
may have Screen scale their existing buffers to fit.
