# Pi 400 touch, pointer and keyboard on the v1 candidate, December 16

**Board:** Pi 400, custom BCM2711 QNX 8.0.0 image (`QNX qnxpi 8.0.0 2026/06/05-16:21:14EDT RaspberryPi400 aarch64le`), stock QNX desktop with `rnqnx-winmgr` ([ADR-0023](../../adr/0023-pi400-stands-in-for-device-parity.md)). Not a stock Pi 4 QSTI. HDMI mode 640x480@60.

**Candidate:** `org.rnqnx.showcase` (`apps/component-gallery`) built from this branch with the QNX SDP 8.0.5 toolchain and the public-source Qt 6.12.0 runtime at `/data/qt612-qual`. Hashes on the board ([identity.txt](board/identity.txt)): executable `fe6491070d3949c99647d47ba38dbb2da4bb6a039bc9dde39fd675b30b1ea7e3`, bytecode `6ab7687139beacbe12aaa32fca88cf6b978561058046e28bf535d7fe59f20bcb`, Hermes `e6f0e07ee4104e81034404c55699f78b98e6218b417fd722120ee0b59abbac17`, component probe bytecode `4c6029fed47394bc1f395f7fdf1d44faf775a51d24e270cb196fcc7e26c7be15` (unchanged `apps/rn-playground/component-device-probe.js`).

## How touch was injected

The Pi 400 has no touchscreen. Touch contacts entered the QNX input stack at Screen's input-provider layer, which is where a touchscreen driver delivers them. Two routes were used:

1. **Stock QNX `mtouch` service** (`/system/bin/mtouch` from the image) started by hand with its `inject` driver (`/system/lib/libmtouch-inject.so.1`, preloaded with `libm` and `libregex`, which it does not link) and `display = 2` ([config and start log](board/mtouch-inject-setup.txt)). A script written to `/dev/touch/generators/0.txt` (`down X Y`, `move X Y`, `up X Y`, `wait MS`) becomes contacts that `mtouch` hands to Screen exactly as it does for a HID touchscreen. It was stopped afterwards; nothing was added at boot.
2. **`tools/qnx-input/rnqnx-inject`** touch commands (`tdown`, `tmove`, `tup`, `tap`, `tpress`, `tdrag`, `pinch`): a `SCREEN_EVENT_MTOUCH_TOUCH` device made by `screen_create_device_type` with the properties `mtouch` sets (display, `MAXIMUM_TOUCH_ID`, vendor, product), and contact events with the property set `mtouch` injects (no event device, no flags). Each contact is printed on stdout ([gallery](gallery/inject.txt), [probe](probe/inject.txt)).

Both reach Qt's QNX plugin as `SCREEN_EVENT_MTOUCH_*` and become `QTouchEvent`s on the `touchscreen-2` device. The receipts log each layer for every step ([gallery](gallery/input-layers.log), [probe](probe/probe-and-input.log)):

- `qt.qpa.screen.events: Qt touch ... t= QEvent::TouchBegin/TouchUpdate/TouchEnd` from `qqnxscreeneventhandler.cpp`;
- `rnqnx.input: touch start/move/end id=N tag=T page=X,Y active=K` from `QtTouchDispatcher`, the React target tag;
- the app's own state in the frames and `RNQNX_COMPONENT_PROBE` callbacks from React.

Over the gallery run the dispatcher logged 18 touch starts and 18 ends, the probe run 15 and 15, no cancels, and no mouse touch started from a touch: Qt's synthesized mouse copies are skipped.

## What the candidate fixes

Three defects showed up on the board and are fixed in this branch:

- A default app build sent no pointer or touch input to React: the host installed `QtTouchDispatcher` only with `RNQNX_ENABLE_INPUT_LIFECYCLE`, which `project build-native` never set. The host now always installs it and app builds use the lifecycle mode.
- One touch reached React twice: as a touch, and as the mouse press Qt synthesizes when no item accepts the touch. The dispatcher skips synthesized mouse events (`QtReactHostHostTest::synthesizedMouseFromTouchIsNotDispatchedTwice`, failing before the fix).
- A quick touch swipe did not scroll a ScrollView. Qt Quick holds touch updates until the next frame, and on this board a frame waits about 206 ms for its swap, so all moves and the release reached the Flickable together (its log showed updates only at `sincePress` 0, 206, 413 and 621 ms; the mouse got one every 31 ms). The host sets `QML_NO_TOUCH_COMPRESSION=1` unless the app sets it; the same 160 px swipe then scrolls the page ([before](desktop/f0.png), [after](desktop/f1.png)), as a mouse drag already did.

The window manager's dock and switcher took only pointer events. `rnqnx-winmgr` now treats a contact on them as a click; the board's manager was swapped with `swap-winmgr.sh` and a dock tap minimised and restored the app ([w0](desktop/w0.png), [w1](desktop/w1.png), [w2](desktop/w2.png)).

## Gallery run

Fresh launch, then [the sequence](gallery/inject.txt) in one script ([contact sheet](gallery/contact-sheet.png)):

| Step       | Input                                                                  | Result                                                        |
| ---------- | ---------------------------------------------------------------------- | ------------------------------------------------------------- |
| 02         | touch tap on the Controls tab (QML `TapHandler`)                       | Controls tab selected                                         |
| 03, 04     | two touch taps on the press counter (`Pressable`)                      | `Press count: 1`, then `2`; one start and one end each        |
| 05         | touch tap on the `Switch`                                              | `Switch ON`                                                   |
| 06, 07     | touch tap on the `TextInput`, then keyboard `End` and `type " TOUCH"`  | focus, `QNX input sample TOUCH` and the observed value update |
| 08, 09     | touch drag up then down on the Controls `ScrollView`                   | the page scrolls down and back                                |
| 10, 11     | touch tap on Documents, touch drag on the `FlatList`                   | about four 58 px rows move per 220 px drag                    |
| 13         | two-finger pinch                                                       | two contacts active at once (`active=2`)                      |
| 14, 15     | touch tap on the drawer button, then keyboard Escape                   | drawer opens and closes                                       |
| 17, 18, 19 | stock `mtouch` generator: tab tap, counter tap, 150 px drag            | Controls selected, `Press count: 3`, page scrolls             |
| 20 to 24   | mouse click on the tab, counter and switch, then wheel 4 down and 4 up | same results with the mouse; `Press count: 4`                 |
| 25         | mouse click on the field, keyboard `End`, `type " KEY"`                | `QNX input sample TOUCH KEY`                                  |
| 26 to 28   | mouse click on Documents and a row, then a touch tap on another row    | `Selected: document-0001`, then `document-0002`               |

A touch tap at y=200 in step 12 landed on row 0004 while it was clipped under the list header and selected nothing; step 28 on a fully visible row selected it.

After the run, by touch on the Components tab: six drags scrolled to the expo-image card ([m0](desktop/m0.png)), a tap on `contain` changed the image fit ([m1](desktop/m1.png)), drags reached the Modal card ([m2](desktop/m2.png)), a tap opened the modal ([m3](desktop/m3.png)) and a tap on `Close modal` closed it with the page state kept ([m4](desktop/m4.png)). Alt+Tab opened the switcher ([m5](desktop/m5.png)); the title bar minimise button minimised the window by touch ([t0](desktop/t0.png)).

## Component probe run

The same executable with `--bundle device-probe.hbc` ([log](probe/probe-and-input.log), frames in [probe/](probe/)). Positions are the probe's layout plus the 44 px title bar.

| Component                                                      | Touch input                      | Probe callback                                                            |
| -------------------------------------------------------------- | -------------------------------- | ------------------------------------------------------------------------- |
| Button                                                         | tap (58, 118)                    | `Button onPress`; a mouse click later gave another                        |
| TouchableOpacity                                               | tap (208, 118), then hold 900 ms | `onPressIn`, `onPressOut`, `onPress`; `onLongPress` 476 ms after press-in |
| TouchableHighlight                                             | tap (406, 118)                   | `onShowUnderlay`, `onPressIn`, `onHideUnderlay`, `onPressOut`, `onPress`  |
| TouchableWithoutFeedback                                       | tap (107, 165)                   | `onPressIn`, `onPressOut`, `onPress`                                      |
| RefreshControl                                                 | drag (480, 150) to (480, 380)    | `RefreshControl onRefresh`                                                |
| VirtualizedList                                                | page tab tap, two drags          | `onScroll` y=6642 to 7104, rows r150 to r169 viewable                     |
| SectionList                                                    | page tab tap, drag               | `onScroll` y=14 to 252, viewable s0-3 to s0-12                            |
| VirtualizedSectionList                                         | page tab tap, drag               | `onScroll` y=14 to 252, viewable s0-4 to s0-12                            |
| ImageBackground, KeyboardAvoidingView, SafeAreaView, StatusBar | render                           | `onLoad`, child layout, `onLayout w=616 h=19`, `currentHeight=0`          |

## Every component on this candidate

| Component                                                              | Rendered               | Pointer        | Keyboard        | Touch                |
| ---------------------------------------------------------------------- | ---------------------- | -------------- | --------------- | -------------------- |
| View, Text                                                             | gallery cards          | via Pressable  | n/a             | via Pressable        |
| Image                                                                  | expo-image URL card    | —              | —               | `contain` chip tap   |
| ScrollView                                                             | Controls page          | wheel          | —               | drag                 |
| TextInput                                                              | Controls field         | click to focus | `End`, typing   | tap to focus         |
| Pressable                                                              | press counter          | click          | —               | tap                  |
| FlatList                                                               | Documents              | click a row    | —               | drag, tap a row      |
| VirtualizedList, SectionList, VirtualizedSectionList                   | probe pages            | —              | —               | drag                 |
| Button, TouchableOpacity, TouchableHighlight, TouchableWithoutFeedback | probe                  | click (Button) | —               | tap, long press      |
| ImageBackground, KeyboardAvoidingView, SafeAreaView, StatusBar         | probe                  | —              | —               | — (no input surface) |
| ActivityIndicator                                                      | Controls page spinner  | —              | —               | —                    |
| RefreshControl                                                         | probe                  | —              | —               | pull                 |
| Modal                                                                  | gallery Modal card     | —              | Escape (drawer) | open and close       |
| Switch                                                                 | Controls               | click          | —               | tap                  |
| QtVideo, QtAudio                                                       | not in this executable | —              | —               | —                    |

QtVideo and QtAudio need `RNQNX_ENABLE_QT_VIDEO` and the Qt Multimedia add-on, which this gallery build does not enable; their Pi 400 dispositions stay on their earlier media receipts. Their transport controls are QML items under the same window and dispatcher.

## Limits

- No physical touchscreen was attached. Contacts entered through Screen's input-provider interface, below Qt and above any hardware driver; the HID decoding of a real panel (`libmtouch-hid`) was not exercised.
- The board ran at 640x480 because of its HDMI cable and EDID; positions are in that mode.
