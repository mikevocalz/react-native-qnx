# Pi 400 cold boot: log recovery and capture script, December 16

**Board:** Pi 400, custom BCM2711 QNX 8.0.0 image (`QNX qnxpi 8.0.0 2026/06/05-16:21:14EDT RaspberryPi400 aarch64le`), stock QNX desktop ([ADR-0023](../../adr/0023-pi400-stands-in-for-device-parity.md)). Not a stock Pi 4 QSTI.

The `cold-boot` gate stays `pending`. The December 15 power cycles the owner reported cannot be counted: no per-cycle record of them survives on the board or the Mac. This folder records the search and a check-only run of the capture script that collects the 20 cycles.

## What was searched

| Place                                                                                                                  | Result                                                                                                                                                                                                                                              |
| ---------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `pidin info` on the board                                                                                              | One boot: `BootTime:Dec 15 12:50:06 UTC 2026`. The board has run since then.                                                                                                                                                                        |
| `slog2info`                                                                                                            | Holds the current boot only. The buffer is in RAM and starts at that boot.                                                                                                                                                                          |
| `/var/log`, `/data/var/log`                                                                                            | `apk.log` from 2026-11-07 only.                                                                                                                                                                                                                     |
| `/tmp` (`/data/var/tmp`, which persists)                                                                               | No file per boot or cycle. `pi400-currentboot-*.log` carry 1970 timestamps from boots before the clock was set and record no cycle number ([listing](search-board.txt)). `coldboot-*.bmp` from 2026-12-16 16:48 are this run's check-only captures. |
| `/data/home/qnxuser`                                                                                                   | No cold-boot or cycle capture folder.                                                                                                                                                                                                               |
| Mac: `/Volumes/QNX/work/artifacts`, `~/react-native-qnx/artifacts`, `/Volumes/QNX/qual-scratch`, `/Volumes/QNX/clones` | No `capture.json` and no per-cycle log. The December 15 scratch report (`qual-scratch/v1-1215.JnUfWa/RESULTS.md`) says "No human-input or power-cycle result is claimed".                                                                           |
| Claude Code session transcripts since 2026-12-14                                                                       | `BootTime` appears with one value only, `Dec 15 12:50:06 UTC 2026`.                                                                                                                                                                                 |

One BootTime since December 15 means one boot. Twenty consecutive supervised power cycles with logs are not provable from what exists.

## The capture script

[`scripts/pi400-cold-boot-capture.mjs`](../../../scripts/pi400-cold-boot-capture.mjs) runs on the Mac from the repository root. The owner starts it once and power-cycles the board by hand when it asks. For every cycle it:

1. waits for SSH to drop (power off) and come back, up to 300 s;
2. reads `pidin info` and requires a new `BootTime`, so an app relaunch or a missed cycle cannot count;
3. records the board clock, the full `slog2info` boot log, `pidin` processes and the `io-hid` and Screen nodes;
4. checks the stock desktop: `drm-rpi4`, `screen`, a window manager and `demolauncher` running, and no `org.rnqnx.*` process before the launch;
5. hashes `/system/etc/startup/full_startup.sh`, `rnqnx-desktop.sh` and `post_startup.sh` and fails the cycle if any differs from the first reading (a boot hook);
6. takes a Screen capture and requires a drawn frame;
7. launches the app by hand over SSH with `run-chrome-app.sh`, checks one process and a drawn frame, then stops it with SIGTERM.

It never reboots, edits a boot file or starts anything at boot. After 20 consecutive passing cycles it writes `capture.json` and runs `node scripts/qualify-qnx-evidence.mjs <capture.json> --match-checkout --require-complete`. [`tests/js/pi400-cold-boot-capture.test.mjs`](../../../tests/js/pi400-cold-boot-capture.test.mjs) checks that the document it writes passes the qualifier with 20 cycles and fails with 19 or with a repeated boot identity.

## Check-only run

`node scripts/pi400-cold-boot-capture.mjs --check-only` runs one cycle's checks on the current boot without a power cycle. It does not count toward the gate. On 2026-12-16 at 16:48 UTC it passed ([boot.log](check-only/boot.log), [check-only.json](check-only/check-only.json)):

- desktop state `{"display":["drm-rpi4","screen"],"windowManager":["rnqnx-winmgr"],"launcher":["demolauncher"],"appsAtBoot":[],"stockDesktop":true}`;
- boot-file hashes in [baseline.txt](check-only/baseline.txt) and the log;
- [desktop frame](check-only/desktop.png), 640x480 with 1910 sampled colours, and [app frame](check-only/app.png) after the by-hand launch;
- `org.rnqnx.showcase` running once after the launch, stopped afterwards;
- [slog2info](check-only/slog2info.txt) from the current boot.

## Remaining step

Run once on the Mac connected to the board, then pull and restore the Pi 400 power cable each time the script asks (20 times when every cycle passes):

```sh
cd ~/react-native-qnx && git checkout main && git pull --ff-only && node scripts/pi400-cold-boot-capture.mjs
```

Commit the folder it prints (`artifacts/qualification/cold-boot-<time>/`) under `docs/evidence/` and change the gate only if the qualifier exits 0.
