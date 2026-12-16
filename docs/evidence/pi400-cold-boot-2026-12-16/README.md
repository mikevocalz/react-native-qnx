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
| Board files written on 2026-12-15 before the last boot (`find /data /var /etc -newermt`)                               | `/data/var/tmp/pi400-drm.log` (07:40, board clock: "Another copy of process is detected"), `drm-manual*.log` (07:44, 07:46) and `/data/var/dumper/drm-rpi4.core` (07:40). Each is overwritten, not appended, and none names a cycle or a boot.      |
| Mac DHCP server (`/var/db/dhcpd_leases`)                                                                               | One current lease for 192.168.2.2; renewals overwrite it, so it holds no history of boots.                                                                                                                                                          |
| Mac unified log (link up/down on `en13`, the board's port under `bridge100`)                                           | `log show` returns no entries from this session, so link drops could not be read. Link events would show power cuts but not graphics or app readiness, which the qualifier requires per cycle.                                                      |
| `~/.zsh_history`                                                                                                       | No command mentioning a power cycle, `BootTime` or `pidin info`.                                                                                                                                                                                    |

One BootTime since December 15 means one boot. Twenty consecutive supervised power cycles with logs are not provable from what exists (searched again on 2026-12-16 at 19:30 UTC with the rows above).

## The capture script

[`scripts/pi400-cold-boot-capture.mjs`](../../../scripts/pi400-cold-boot-capture.mjs) runs on the Mac from the repository root. The owner starts it once. With `--plug shelly:<ip>` or `--plug kasa:<ip>` it switches the board's smart plug itself; without `--plug` it asks a person to pull and restore the power cable. For every cycle it:

1. cuts power (plug off, or asks for the cable), requires SSH to drop, waits 10 s (`--off-seconds`), restores power (plug on, or asks) and waits for SSH, up to 300 s;
2. reads `pidin info` and requires a new `BootTime`, so an app relaunch or a missed cycle cannot count;
3. records the board clock, the full `slog2info` boot log, `pidin` processes and the `io-hid` and Screen nodes;
4. checks the stock desktop: `drm-rpi4`, `screen`, a window manager and `demolauncher` running, and no `org.rnqnx.*` process before the launch;
5. hashes `/system/etc/startup/full_startup.sh`, `rnqnx-desktop.sh` and `post_startup.sh` and fails the cycle if any differs from the first reading (a boot hook);
6. takes a Screen capture and requires a drawn frame;
7. launches the app by hand over SSH with `run-chrome-app.sh`, checks one process and a drawn frame, then stops it with SIGTERM.

It never reboots, edits a boot file or starts anything at boot. After 20 consecutive passing cycles it writes `capture.json` and runs `node scripts/qualify-qnx-evidence.mjs <capture.json> --match-checkout --require-complete`. [`tests/js/pi400-cold-boot-capture.test.mjs`](../../../tests/js/pi400-cold-boot-capture.test.mjs) checks that the document it writes passes the qualifier with 20 cycles and fails with 19 or with a repeated boot identity.

[`scripts/lib/power-plug.mjs`](../../../scripts/lib/power-plug.mjs) drives the plug. A Shelly that reports `gen` 2 or later at `/shelly` gets `/rpc/Switch.Set?id=0&on=false|true` and a `Switch.GetStatus` readback; otherwise it gets the Gen1 `/relay/0?turn=off|on` and must answer with the matching `ison`. A Kasa plug is switched with the python-kasa `kasa` CLI when it is installed, otherwise with `set_relay_state` over the plug's XOR-encoded protocol on TCP 9999, and must return `err_code` 0. Before the first cycle the script switches the plug on (a no-op on a running board) to prove the address. [`tests/js/power-plug.test.mjs`](../../../tests/js/power-plug.test.mjs) checks both Shelly generations and the Kasa TCP path against local mock servers; no real plug was used. Each cycle's `boot.log` records the plug receipts with timestamps.

## Check-only run

`node scripts/pi400-cold-boot-capture.mjs --check-only` runs one cycle's checks on the current boot without a power cycle. It does not count toward the gate. On 2026-12-16 at 16:48 UTC it passed ([boot.log](check-only/boot.log), [check-only.json](check-only/check-only.json)):

- desktop state `{"display":["drm-rpi4","screen"],"windowManager":["rnqnx-winmgr"],"launcher":["demolauncher"],"appsAtBoot":[],"stockDesktop":true}`;
- boot-file hashes in [baseline.txt](check-only/baseline.txt) and the log;
- [desktop frame](check-only/desktop.png), 640x480 with 1910 sampled colours, and [app frame](check-only/app.png) after the by-hand launch;
- `org.rnqnx.showcase` running once after the launch, stopped afterwards;
- [slog2info](check-only/slog2info.txt) from the current boot.

## Remaining step

Plug the Pi 400's power supply into a Shelly or Kasa smart plug on the same network as the Mac, then run one of these once on the Mac (replace the address with the plug's):

```sh
cd ~/react-native-qnx && git checkout main && git pull --ff-only && node scripts/pi400-cold-boot-capture.mjs --plug shelly:192.168.2.50
cd ~/react-native-qnx && git checkout main && git pull --ff-only && node scripts/pi400-cold-boot-capture.mjs --plug kasa:192.168.2.50
```

Without a smart plug, run it without `--plug` and pull and restore the power cable each time it asks (20 times when every cycle passes):

```sh
cd ~/react-native-qnx && git checkout main && git pull --ff-only && node scripts/pi400-cold-boot-capture.mjs
```

Commit the folder it prints (`artifacts/qualification/cold-boot-<time>/`) under `docs/evidence/` and change the gate only if the qualifier exits 0.
