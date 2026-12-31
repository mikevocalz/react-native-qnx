# Rabbit R1 on QNX · firmware bring-up

> **React Native apps on the R1.** The R1 now runs QNX with Marathon's shell, and the shell mounts
> React Native apps in its own process through `librnqnx-embed.so`. On 2026-12-30 a Settings app
> opened and scrolled by touch and a Camera app saved a photo
> ([PR #384](https://github.com/mikevocalz/react-native-qnx/pull/384)). To build an app for it,
> follow [Marathon on the Rabbit R1](https://mikevocalz.github.io/react-native-qnx/docs/how-to/marathon-rabbit-r1).
> The firmware notes below are the original bring-up investigation and are kept as a record.

The first milestone is a QNX startup message from a physical R1. This host tool inspects Rabbit's v0.8.293 release and can compare it with a device tree supplied by its owner. No R1 has booted QNX in this investigation. The platform's Pi 400 and VM results apply to their respective targets.

## Marathon integration

The [R1 migration proposal](https://github.com/mikevocalz/Marathon-Shell/pull/112)
would move production board startup into Marathon after the inspection and
startup fixtures agree. Keep using the tools below for this investigation.
See the [Marathon device roadmap](https://github.com/mikevocalz/Marathon-Shell/pull/120) for the host preview and the separate QNX project.
A preview or a matching firmware digest cannot establish a physical boot.

## Reproduce the stock measurement

Download the ZIP from [Rabbit's v0.8.293 release](https://github.com/rabbit-hmi-oss/firmware/releases/tag/v0.8.293). The inspected archive has SHA-256 `f6c28b221a91055ec5e44ab0ac0ee59c7e6b52fac12ad08f2bb23c8f0551c6c0`. Use Python 3 with `fdtget` and `fdtoverlay` on PATH (Device Tree Compiler tools, tested with 1.7.2).

```sh
python3 tools/rabbit-r1/inspect.py rabbit_OS_v0.8.293.zip > r1-stock.json
diff -u tools/rabbit-r1/stock-v0.8.293.json r1-stock.json
```

The inspector checks the size and SHA-256 of both images it consumes. It locates the DT table using the size fields in the Android v2 boot header, unwraps one base FDT, unwraps the overlay from the separate Android DT table in `dtbo.img`, and applies it with `fdtoverlay`. ZIP members stay local. Only selected properties are printed. In the JSON, `reg`, interrupt and reservation cells use hexadecimal, clock rates and display dimensions use decimal, and an empty string denotes a present boolean property.

## Findings from this release

| Component           | Observed in stock firmware                                                                                                                                                               | Implication for QNX startup                                                                                                                             |
| ------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Image layout        | 2,048-byte pages. The DT table begins at byte 24,805,376. The package's scatter file assigns 32 MiB each to `boot_a` and `boot_b`.                                                       | The packaged image provides a reference for the firmware layout. Entry state and delivery of the live FDT still require verification.                   |
| DRAM                | The single static memory range begins at `0x40000000` and spans 512 MiB. Six reserved-memory children describe allocation requirements. The static FDT header reservation list is empty. | Rabbit specifies 4 GB. Verify all live memory banks and reservations before assigning RAM to QNX. An allocation window can extend beyond a static bank. |
| Console             | The chosen Linux arguments select `ttyS0,921600n1`. The first serial node is named `serial@11020000`, but its actual `reg` base is **`0x11002000`**. The second base is `0x11003000`.    | Use register properties for driver research. Pin routing, active clocks, Linux port numbering and a physically observable console are still unverified. |
| Interrupts and time | GICv3 distributor at `0x0c000000`, redistributor at `0x0c100000`, ARM architectural timer at 13 MHz, PSCI 1.0 using SMC.                                                                 | Initial candidates for the startup interrupt and timer implementation. Compare the timer frequency and interrupt routing on hardware.                   |
| Touch and camera    | `/touch` declares 480 × 640 touch coordinates. The merged tree also contains `goodix,gt1151` at I²C address `0x14` and `relmon,ms35774` camera motor control.                            | The touch coordinate range alone cannot establish panel orientation, scanout, or a working QNX Screen driver.                                           |

The [community Android board configuration](https://github.com/techyminati/android_device_rabbit_r1/blob/a012580bc5fe1781d7718d0567ce8fea753d9595/BoardConfig.mk) supplies a second reference for the image format. Its prebuilt DT table and overlay have different digests from this stock release. Use the matched stock pair above. Register and driver behavior can be traced in [Rabbit's published MT6765 kernel](https://github.com/rabbit-hmi-oss/android_kernel_rabbit_mt6765/tree/8167c8c1087f057d2ef302fc93b47554291687ec). Hardware capacity comes from [Rabbit's specifications](https://www.rabbit.tech/support/article/what-is-rabbit-r1).

### Stock kernel driver selection

The v0.8.293 boot image contains a gzip-compressed ARM64 kernel with an embedded Linux configuration (the gzip payload between `IKCFG_ST` and `IKCFG_ED`). The configuration selects `ili9883_boe_mipi_hd`, the MediaTek GT1151 touchscreen, MS35774 stepper motor, and MT6577-family serial driver. The selected [panel driver](https://github.com/rabbit-hmi-oss/android_kernel_rabbit_mt6765/blob/8167c8c1087f057d2ef302fc93b47554291687ec/drivers/misc/mediatek/lcm/ili9883_boe_mipi_hd/ili9883_boe_mipi_hd.c#L242-L280) sets a 480 × 640 active frame, two MIPI DSI lanes and sync-pulse video mode. These give the display work a concrete starting point. The built kernel's generic LCM width and height settings and the device tree's chosen panel-name hint disagree with the selected driver. Live panel identification, orientation and first scanout remain hardware tests.

## Compare with an R1

If an already authorized Android debugging session exposes the live flattened tree, the following reads it into a local file. Record the device's software build separately. File availability and permission depend on the installed OS. A stock retail device may lack this interface. A tree from a LineageOS R1 is evidence for that installed build.

```sh
adb shell getprop ro.build.display.id
adb exec-out cat /sys/firmware/fdt > r1-live.dtb &&
  python3 tools/rabbit-r1/inspect.py rabbit_OS_v0.8.293.zip --live-dtb r1-live.dtb > r1-comparison.json
```

Compare `stock_tree` with `supplied_tree`, especially `memory`, `header_reservations`, `reserved_nodes` and `console_arguments`. The tool accepts an MT6765 tree; the caller establishes its device provenance. Keep the full live blob local because bootloaders can add device-specific data. If access is denied, record that result. Developer mode is unnecessary for the offline inspection.

## First target milestone

1. Establish a way to observe early output and capture a known-good stock boot through that path.
2. Verify the firmware handoff, execution state, RAM banks, firmware reservations and FDT location on that R1. Use those observations to select a RAM range for a minimal QNX startup image.
3. Build with the QNX SDP, then capture an identifiable startup message, shell and `pidin` output on the R1. Track screen, touch, scroll wheel, side button and React Native Hello World as subsequent tests.

The inspector performs local file reads and uses a temporary directory for the combined tree. It has no device-write, packaging, or flashing commands. Firmware, licensed QNX software and device captures are excluded from the repository.

## Pre-device startup work

The stand-alone C helpers under `tools/rabbit-r1/startup` use the original DTB bytes. They can be compiled independently of the Qt or React Native runtime. An opt-in single-core QNX startup and IFS now cross-build on the Mac; see the [December 8 receipt](../evidence/rabbit-r1-startup-mac-2026-12-08.md). Physical handoff and serial qualification remain open. The callable surface is in `board.h`. The experimental board entry requires a qualified loader contract, live FDT and already configured UART. It links the installed QNX startup and libfdt libraries.

| Helper            | Verified off device                                                                                                                                                                                                                                                 | R1 qualification still required                                                                                                                                                           |
| ----------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| `r1_check_span`   | Checks full FDT structure, memory banks, both reservation mechanisms, cell widths, range boundaries and integer overflow. A size-only reservation returns `unplaced-reservation`. The stock tree produces that result for a 4 KiB test at the stock kernel address. | Actual firmware handoff tree, running firmware allocations, image and FDT locations. Even `clear-relative-to-tree` describes only the supplied tree.                                      |
| `r1_write_marker` | A bounded poll emits `R1-QNX: startup entered` through a caller-supplied UART mapping. Rabbit's serial driver selects 32-bit MMIO with four-byte register spacing. Host and ARM64 emulated register fixtures cover ready and stalled transmitters.                  | Correct mapped device address, memory attributes, UART register bank, enabled clocks, pad routing and physically received bytes.                                                          |
| `r1_sample_timer` | Reads the ARM64 counter frequency and virtual count. A QEMU user-mode test observed an advancing counter.                                                                                                                                                           | Counter access at the actual handoff exception level, the R1's frequency and interrupt delivery. The stock description reports 13 MHz; QEMU's reported rate is specific to that emulator. |

The memory checker supports up to 16 one- or two-cell RAM banks under the root and identity-mapped reservations. It rejects unsupported confinement properties and translated reservation buses. Its host CLI returns zero for a span clear relative to the tree, one for a rejected span or tree, and two for invocation or file errors. Install a C compiler, libfdt development headers and library, Python 3, and `dtc`. These commands run from the repository root:

```sh
make -C tools/rabbit-r1/startup test
build/rabbit-r1/startup/r1-check-span r1-live.dtb 0x40080000 4096
```

The address above reproduces a stock observation. It comes from the Android v2 header and has no qualification as a QNX load address. The stock inspector now also decodes the embedded gzip Linux ARM64 Image, its text offset and image size, and its selected kernel drivers.

With the licensed QNX AArch64 compiler activated, build the objects using `make -C tools/rabbit-r1/startup target-objects CPPFLAGS=-I/path/to/libfdt-headers`. The target BSP must link a target-compatible libfdt. Host validation used libfdt 1.7.2; AArch64 compile and emulation here used a Linux ABI.

#### Build on the existing Mac SDK host

From the PR checkout, run `bash tools/rabbit-r1/build-on-mac.sh`. It starts the existing Colima profile and SDK container as needed, then builds as `qnxbuild` when that account exists, or as the container’s configured default user otherwise. Set `QNX_SDK_USER` to select an existing account explicitly. It resolves that account’s home directory and does not create users or change the container configuration. It stages only the helper sources in a temporary directory, so the checkout can live outside the SDK bind mount. Each run creates its own `build/rabbit-r1/sdk.*` directory with a transcript, repository revision and working-tree status. Successful builds also save the helper objects and their ELF headers.

The transcript lists installed AArch64 boot components and candidates in the SDP's BSP directory. Set `R1_BSP_ROOT` to an additional extracted BSP directory **inside the container** to inspect its startup sources. If the compiler reports a missing or incompatible libfdt header, set `R1_FDT_INCLUDE` to the container directory containing a compatible target header set and rerun. A successful compile still leaves the startup executable, BSP linkage and first hardware boot to qualify.

#### Mac QNX compiler receipt, December 7, 2026

On the owner's Mac, the existing `qnx805-build` container had no `qnxbuild`
account. The original command stopped before compilation. The wrapper now
prefers that account when present and otherwise uses the configured container
user; this container selected `root`. No accounts or container settings changed.

With that fix, `bash tools/rabbit-r1/build-on-mac.sh` passed using the installed
QNX GCC 12.2.0 `gcc_ntoaarch64le` variant, default SDP libfdt headers,
`-std=c11 -Wall -Wextra -Werror -O2 -ffreestanding`, and the QNX/AArch64
preprocessor check. Memory, serial and timer each passed ELF64, little-endian,
relocatable AArch64 checks. The local transcript and objects were retained in
`build/rabbit-r1/sdk.aPnVuwfF`; licensed SDK material is not committed.

The scanned SDP roots contained `startup-armv8_fm`, `startup-qemu-virt` and a
Raspberry Pi BCM2711 BSP archive. A separate SDK search found `libstartup.a`
and `sys/startup.h`, but no `startup-rabbit-r1`. The helpers have not been linked
into a board startup. No IFS build or physical R1 run was performed. This
receipt qualifies helper compilation only; firmware handoff and first serial
output remain open.

### Build the experimental board startup

```sh
R1_BUILD_STARTUP=1 bash tools/rabbit-r1/build-on-mac.sh
```

This opt-in build extracts only the installed BSP's public startup headers into
container scratch space, links a fully resolved AArch64 bootstrap, and builds
`minimal.unqualified.ifs` with the licensed SDP. It checks the bootstrap ELF
header and symbols, IFS payload, compiled script marker and library dependencies.
The archive and linked library/header hashes are retained in the build record.
If several BSP archives are installed, set `R1_STARTUP_HEADERS` to the desired
extracted `startup/lib/public` directory inside the container.

The default output has no qualified R1 load address or RAM/UART contract. Do not
load it onto an R1. The board entry accepts `-B start,size,uart` only after those
values have been established from that device. It expects the live FDT in `x0`,
parked secondary CPUs, and an inherited, usable UART. It rejects unresolved
reservations and mismatched GIC/timer/UART descriptions. To configure a candidate,
set both `R1_IMAGE_ADDRESS` and `R1_STARTUP_CONTRACT` to the measured values;
the Mac wrapper passes these to the IFS builder and names its output `minimal.ifs`.
A firmware-compatible loader/transport remains a separate device qualification.

### Minimal QNX image recipe

`tools/rabbit-r1/r1-minimal.build` names the experimental `startup-rabbit-r1` board bootstrap, starts the QNX kernel and requests a second marker from its IFS startup script. It includes `ksh` and `pidin`. The installed ARM64 SDK has no `uname` binary. An interactive session requires an R1 serial resource manager and a console device. With a sourced QNX SDP and a built R1 startup, assemble and inspect the candidate locally:

```sh
mkdir -p build/rabbit-r1
bash tools/rabbit-r1/build-ifs.sh /path/to/startup-rabbit-r1 build/rabbit-r1/minimal.ifs
```

The helper checks the IFS contents, script marker and library dependencies with `dumpifs` and `readelf` before publishing the local output. The experimental board executable now links, but its procnto handoff, inherited MediaTek state and firmware-compatible loader still require device qualification. The ELF IFS produced by this recipe would still need a verified handoff from firmware. The stock kernel payload is a gzip Linux ARM64 Image. [QNX bootstrap format](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.building/topic/buildfiles/nto_bootstrap.html)

### Physical controls and app acceptance

The OCH1970 wheel uses I²C address `0x0d`. Rabbit's Linux driver delivers an Up or Down key press followed by a release per reported step. The existing QNX Screen input tool already supports the corresponding up/down pairs. With PySide6-Essentials 6.12.1 installed (the version the `rabbit-r1` workflow pins), `python3 tools/rabbit-r1/tests/test_wheel.py` exercises the production Qt tab bar at 480 × 640 and 640 × 480. Each press moves focus once, each release leaves focus in place, and neither event selects the tab. Physical direction and the side button's push-to-talk semantics require a device capture. [Wheel driver](https://github.com/rabbit-hmi-oss/android_kernel_rabbit_mt6765/blob/8167c8c1087f057d2ef302fc93b47554291687ec/drivers/input/touchscreen/och1970.c#L362-L410) · [UART driver](https://github.com/rabbit-hmi-oss/android_kernel_rabbit_mt6765/blob/8167c8c1087f057d2ef302fc93b47554291687ec/drivers/tty/serial/8250/8250_mtk.c#L616-L620)

The existing performance-lab Hello World and 1,000-row list both built as production QNX Metro bundles and compiled with the workspace Hermes compiler. Use the existing [performance-lab build commands](../../apps/performance-lab/README.md). To qualify the R1, launch both on QNX Screen and record focus, visible scrolling and input-to-frame timing on hardware.

#### Linux host renders

The repository's Linux x86-64 runner from commit `9e7c7f92a7d5987f5f771d1c73f815117d61e0ec` rendered both bundles offscreen with Qt 6.11.1. The runner archive SHA-256 was `f329ce678359b154fa79bbab98fb24d06e40ab2863fcbfa7c17969efa1fcc34e`. Each invocation used `--bundle`, `--window-size` and `--screenshot`; the renderer reported the exact requested dimensions. These are Linux host captures of the R1-sized viewport.

| Workload       | Portrait                                                        | Landscape                                                       |
| -------------- | --------------------------------------------------------------- | --------------------------------------------------------------- |
| Hello World    | [480 × 640](../evidence/rabbit-r1-host/hello-world-480x640.png) | [640 × 480](../evidence/rabbit-r1-host/hello-world-640x480.png) |
| 1,000-row list | [480 × 640](../evidence/rabbit-r1-host/list-1000-480x640.png)   | [640 × 480](../evidence/rabbit-r1-host/list-1000-640x480.png)   |
