# App identity on the Pi 400, December 16

**Board:** Pi 400, custom BCM2711 QNX 8.0.0 image (`QNX qnxpi 8.0.0 2026/06/05-16:21:14EDT RaspberryPi400 aarch64le`), stock QNX desktop with `rnqnx-winmgr` and the stock `demolauncher` ([ADR-0023](../../adr/0023-pi400-stands-in-for-device-parity.md)). Not a stock Pi 4 QSTI. HDMI mode 640x480@60 (`rnqnx-display-mode`); the launcher window stays 1920x1080 and Screen scales it.

This receipt follows Parts A and B of the [launcher tile procedure](../../releases/app-identity-launcher-tile-procedure.md). Part B (adding tiles, restarting `demolauncher`, reverting) ran as part of the v1 gate work assigned for this board. `drm-rpi4`, `screen` and the window manager were not restarted, and nothing under `/system/etc/startup` changed.

## The launcher's label box, read from Screen

`demolauncher` makes each tile from Screen child windows of its 1920x1080 root window. `/dev/screen/demolauncher-<pid>/win-*` gives every window's buffer size and destination rectangle ([calibration list](board/calibration-windows.txt), [tile grid list](board/tile-grid-windows.txt)). Pixel readings from the 640x480 capture were not used for widths: Screen scales the frame 3x horizontally, so a 1 px reading there is 3 px in the launcher.

- A tile from `project desktop-entry` (`Width=120`, `BackgroundWidth=150`, `BackgroundHeight=140`) is a 225x210 plate and a 180x180 icon window: the launcher scales its 1280-wide layout by 1.5.
- Each label is one child window exactly as wide as its text, 33 px tall, centred on the plate. It never wraps and never elides.
- The binary lists `/system/share/fonts/DejaVuSansCondensed*.ttf` first, and those files are not on this image ([font paths](board/demolauncher-font-paths.txt), [listing](board/launcher-binary-and-font.txt)). It loads `/system/share/fonts/Onest-VariableFont_wght.ttf`.

Four calibration tiles (`iiiiiiiiii`, `MMMM`, `Notes`, `WWWWW`) were added next to the stock `Terminal`, `Readme` and the `QNX Components` tile ([frame](frames/launcher-calibration.png)). Label window widths:

| Label            | Window | Onest 26 px, whole-pixel advances | Kerned layout |
| ---------------- | -----: | --------------------------------: | ------------: |
| `Terminal`       |    102 |                               102 |         100.5 |
| `Readme`         |     96 |                                98 |         98.02 |
| `iiiiiiiiii`     |     50 |                                60 |         56.88 |
| `MMMM`           |     88 |                                88 |            89 |
| `Notes`          |     71 |                                72 |         73.12 |
| `WWWWW`          |    130 |                               130 |        127.73 |
| `QNX Components` |    214 |                               214 |         216.8 |

The launcher adds up hinted FreeType advances with no kerning. The sum of design advances rounded to whole pixels was at or above every window width and equal for four; the hinter narrowed `i` from 5.69 to 5 px. A kerned layout came out narrower than the device for `Terminal` and `WWWWW`, so it could pass a label that spills over. The QNX profile in `packages/react-native-qnx-cli/src/app-identity.mjs` therefore measures Onest at 26 px with `--whole-pixel-advances` against a 225 px box with 2 px kept free, one line. [`LabelFitTest`](measure/label-fit-test.txt) holds these widths as device checks.

## Tile grid: maximum-length and short names

The longest prefix of `Field Notes Professional Edition` that prepare-native accepts is `Field Notes Profe` (211 of 223 px). One more glyph is refused with the measured overflow ([CLI run](measure/cli-qnx-boundary.txt)):

```
Tile label "Field Notes Profes" (expo.extra.rnqnx.shortName) is 1.0 px too wide for the QNX desktop launcher (demolauncher): it measures 224.0 px in Onest at 26 px, and the label box is 225 px wide on one line with 2 px kept free. Set expo.extra.rnqnx.shortName to a shorter label, for example "Field Notes". expo.name stays the window title.
```

Tiles for `Field Notes Profe` and `Notes` were added with the block `project desktop-entry` writes ([desktop.conf](board/desktop.conf.tile-grid.txt), [entries](board/tile-grid-desktop-entries.txt)) and `demolauncher` was restarted ([frame](frames/launcher-tile-grid.png)). From [the window list](board/tile-grid-windows.txt):

| Tile                | Plate   | Icon    | Label window |
| ------------------- | ------- | ------- | ------------ |
| `Field Notes Profe` | 225x210 | 180x180 | 206x33       |
| `Notes`             | 225x210 | 180x180 | 71x33        |
| `QNX Components`    | 225x210 | 180x180 | 214x33       |
| `Terminal`          | 225x210 | 180x180 | 102x33       |

Every plate and icon is the same size; only the label window width follows the text. The maximum-length label draws 206 px, under the 211 px measured on the host. The same CLI run measured CJK (`学習ノート管理`, 176 px), emoji (`Notes 📝`, 109 px) and Hebrew (`פתקים ורשימות`, 169 px) on one line, with their fallback code points listed; the launcher's Onest has no glyphs for them, so their device rendering depends on FreeType fallback and is not claimed here.

The calibration and grid tiles were then removed: `desktop.conf` was copied back from the saved original, the temporary `.desktop` files were deleted, `demolauncher` was restarted, and `cmp` confirmed the restored file matches the copy taken before the run.

## The custom icon in every location

The candidate is `org.rnqnx.showcase` (`apps/component-gallery`) built from this branch: executable `fe6491070d3949c99647d47ba38dbb2da4bb6a039bc9dde39fd675b30b1ea7e3`, bytecode `6ab7687139beacbe12aaa32fca88cf6b978561058046e28bf535d7fe59f20bcb`, deployed to `/data/home/qnxuser/rnqnx-gallery-1216-vd` and launched by hand through the tile's guarded launcher ([hashes](board/tile-icon-candidate.txt), [descriptor](identity/native-app.json)). Its icon is `apps/component-gallery/assets/icon.png`, set as `expo.icon`.

| Location                         | Receipt                                                                                                                                                                                                                                             |
| -------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `QGuiApplication::setWindowIcon` | The host reads the icon back after setting it: `RNQNX_APP_ICON window icon sizes 16,24,32,48,64,96,128,192,256,512` ([log](board/window-icon-readback.txt)), the ten sizes in `native-app.json`.                                                    |
| Title bar                        | [frame](frames/app-title-bar-and-dock.png): the 22 px icon left of `QNX Components`.                                                                                                                                                                |
| Dock                             | Same frame: the `QNX Components` entry with the app's icon.                                                                                                                                                                                         |
| Task switcher (Alt+Tab)          | [frame](frames/task-switcher.png): the app's tile in the `rnqnx-winmgr` switcher.                                                                                                                                                                   |
| Launcher tile                    | [frame](frames/launcher-tile-candidate.png) with the app minimised. The tile's `Icon=` file has SHA-256 `11e53a2303de24e74910a2d224bcc6be9d1e665f41368126ee8d18adc0ed8624`, equal to `icon.sizes[128].sha256` in the candidate's `native-app.json`. |

The launcher after the calibration and grid tiles were removed is in [launcher-restored.png](frames/launcher-restored.png).

## Not covered here

- Marathon: no Marathon device exists for this project. Its manifest icon and the source-derived label box are covered on the host ([host and VM receipt](../app-identity-host-vm-2026-11-21/README.md), `docs/getting-started/app-identity.md`).
- CJK, emoji and Hebrew labels were measured on the host with fallback fonts; the launcher's own fallback rendering of them was not captured.
