# ADR-0027: Device access safety

## Status

Proposed, 2026-12-21. This record lists what the runtime touches on the device
today and the rules for adding access; it changes no code. No QNX security
policy, `secpolgenerate` run or denied-operation test exists yet. It answers
row E2 of the [hardening coverage](../v1/hardening-coverage.md) in part: the
runner's security type and policy are still open.

## Context

AGENTS.md says "Do not bypass permission or app isolation boundaries for
feature parity" and makes Marathon's permissions and sandbox first-class: "no
assumed shell singleton access, root access, direct unrestricted D-Bus, or
implicit network permission". QNX has no app permission prompt; what a process
may open is set by its user, the file modes on `/dev` nodes and, where a
security policy is installed, its type and abilities
([QNX security policies](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/security_policies.html),
[procmgr_ability](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.lib_ref/topic/p/procmgr_ability.html)).

What the app process reaches today, from a search of `native/`, `vnext/` and
`packages/` on 2026-12-21:

| Resource                             | How the app reaches it                                                                                                                                                                                                                                                                                                                | Who can trigger it                                    |
| ------------------------------------ | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------- |
| Display (`/dev/screen`)              | Through Qt's QNX QPA plugin. Window chrome reads and flushes the app's own Screen window (`native/window-chrome/WindowHost.cpp:45`, `:63`). The Milestone 0 probe opens an application context (`native/platform/qnx/screen/QnxScreenSurface.cpp`).                                                                                   | the host, not JavaScript                              |
| GPU (`/dev/drm/card0`, `renderD128`) | Mesa opens both when Qt initialises EGL. On the Pi 400 compat stack they are `root:root 0660`, so the boot script must grant the app user access ([GPU node access](../getting-started/raspberry-pi-400.md#gpu-node-access), checked by `scripts/pi-preflight.sh`)                                                                    | the host                                              |
| Touch, pointer, keyboard             | Only as Screen events delivered to the app's window through Qt (`QtTouchDispatcher`). The app opens no `/dev/io-hid`, `mtouch` or input device node                                                                                                                                                                                   | the user                                              |
| Audio                                | Qt Multimedia's default or named output for `QtVideo` (`native/qt/video/QnxVideo.qml`); `io-snd` is started at boot by a root-only install script, not by the app (`tools/qnx-audio/install-audio-boot.sh`)                                                                                                                           | JavaScript chooses a source and an output device name |
| Camera, microphone, location         | Not used. No code opens them                                                                                                                                                                                                                                                                                                          | nobody                                                |
| Picked and dropped files             | `QtDocuments` opens a Qt Quick `FileDialog` or accepts a drop and returns name, URI and MIME type only; it never reads contents (`vnext/src/documents/QtDocuments.h`). Default-OFF (`RNQNX_ENABLE_QT_DOCUMENTS`); at most 64 drop targets                                                                                             | the user, after JavaScript opens the picker           |
| Local files by path                  | `Image`/expo-image `file://`, `qrc:`, base64 `data:` and absolute paths (`vnext/src/views/qt/image/QtImageFetcher.cpp:103-141`), up to 16 MiB; `QtVideo` sources, relative ones resolved next to the executable (`native/qt/video/QtVideoItem.cpp:72`)                                                                                | JavaScript: any path the process user can read        |
| Cache and fonts                      | Image disk cache under `QStandardPaths::CacheLocation`, falling back to the temp directory (`vnext/src/views/qt/image/ImageDiskCache.cpp:48`); system font directories read for font lookup (`vnext/src/fabric/QtQuickMountingLayer.cpp:34`)                                                                                          | the host                                              |
| Network                              | `QNetworkAccessManager` for `http`/`https` images, rejecting user info in the URL (`QtImageFetcher.cpp:148-154`); `QWebSocket` for the WebSocket module, rejecting credentials and fragments (`vnext/src/runtime/QtWebSocketTransport.cpp:43-53`); Metro dev support (`vnext/src/runtime/QnxDevSupport.cpp`, development builds only) | JavaScript, to any host the network allows            |

Tools that need more than the app are separate binaries run by an operator,
never by the app: `rnqnx-winmgr` opens a window-manager and input-provider
Screen context (`tools/qnx-winmgr/rnqnx-winmgr.c:1491`), `rnqnx-inject` an
input-provider context for test input (`tools/qnx-input/rnqnx-inject.c:301`),
and the boot install scripts run as root on the board.

## Decision

Decided:

1. **The app runs unprivileged.** It runs as an ordinary user (`qnxuser` by
   default in the deploy tooling); no repository code assumes root, requests a
   `procmgr` ability or changes its user. A step that needs root belongs in a
   separately documented install or boot script, not in the app.
2. **No direct device nodes from the app.** Display, input, GPU and audio are
   reached through Qt (QPA, Qt Quick, Qt Multimedia) and the system services
   behind it. New native code does not open `/dev` nodes, resource managers or
   `io-hid` directly from the app process. A future `/dev/rnqnx`-style control
   path follows [Plan 07](../platform-modernization/07-qnx-ipc.md): a bounded,
   versioned contract with caller checks and denied-operation tests (row E4).
3. **Input only through the app's own window.** The app never creates a
   window-manager or input-provider Screen context; those stay in operator
   tools.
4. **User-chosen files are metadata until the app asks.** The documents API
   returns names and URIs and reads nothing; it stays default-OFF.
5. **Every input from JavaScript is bounded and rejected loudly.** URL schemes,
   credentials in URLs, byte sizes and target counts are checked as the image,
   WebSocket and documents code does today, and a refused request is an error,
   never invented success (CONTRIBUTING).
6. **Marathon is held to its shell's rules.** On Marathon, privileged services
   go through the shell's permissioned D-Bus API with the app's identity; the
   Linux host implements none of them yet
   ([Marathon architecture](../marathon/ARCHITECTURE.md)).
7. **New access needs a record.** A change that reaches a new device class
   (camera, microphone, location, sensors, GPIO), a new privileged service or
   a wider file scope updates this record with the resource, the trigger, the
   failure path when access is denied and a denied-access test, behind a
   default-OFF switch.

Open (not decided here):

- A QNX security policy for the runner: its type, the abilities it needs and a
  non-root, policy-enforced target run (row E2).
- Whether image and video sources should be confined to app-owned directories.
  Today a script can ask for any absolute path the process user can read; the
  limits are the 16 MiB size cap and decoding as an image.
- Network policy. The app may reach any host the network allows; there is no
  allow-list or cleartext-HTTP restriction. Marathon forbids implicit network
  permission, so a Marathon network permission is needed before shipping there.
- The GPU node grant on the Pi 400 is done by editing the boot script; a stock
  image needs its own documented path.

## Consequences

- The v1.0.0 behaviour is unchanged; this record only makes it reviewable.
- Reviewers can check a native change against one table: what it opens, who
  triggers it and what happens when access is refused.
- Features that need direct hardware (camera, GPIO, raw input) cannot land as
  a quick module; they need a service boundary and a record first.

## Alternatives considered

- **Run the app as root to avoid device-node permissions.** Rejected: it
  bypasses the isolation AGENTS.md requires, and the GPU grant is the only
  access that needed changing.
- **Let the app open input devices directly for lower latency.** Rejected: it
  would bypass Screen's routing to the focused window, and the touch run showed
  Screen delivers contacts to Qt correctly
  ([touch receipt](../evidence/pi400-touch-2026-12-16/README.md)).
- **Read picked file contents in native code.** Rejected for now: the documents
  API gives JavaScript the URI and leaves reading to an explicit later API.

## Related files

- `native/window-chrome/WindowHost.cpp`
- `native/platform/qnx/screen/QnxScreenSurface.cpp`
- `native/qt/video/QtVideoItem.cpp`
- `native/qt/video/QnxVideo.qml`
- `vnext/include/react-native-qnx/views/image/QtImageFetcher.h`
- `vnext/src/views/qt/image/QtImageFetcher.cpp`
- `vnext/src/views/qt/image/ImageDiskCache.cpp`
- `vnext/src/runtime/QtWebSocketTransport.cpp`
- `vnext/src/runtime/QnxDevSupport.cpp`
- `vnext/src/documents/QtDocuments.h`
- `tools/qnx-winmgr/rnqnx-winmgr.c`
- `tools/qnx-input/rnqnx-inject.c`
- `tools/qnx-audio/install-audio-boot.sh`
- `scripts/pi-preflight.sh`
- `docs/v1/hardening-coverage.md`

## Notes

Next step: run the playground under a generated QNX security policy as
`qnxuser`, record the abilities it needed, and add one denied-access test (a
refused `/dev/drm` node or an unreadable image path) with its error message.
The status moves to Accepted when the owner records acceptance.
