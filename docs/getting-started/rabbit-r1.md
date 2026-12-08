# Rabbit R1 on QNX · firmware bring-up

The first milestone is a QNX startup message from a physical R1. This host tool inspects Rabbit's v0.8.293 release and can compare it with a device tree supplied by its owner. No R1 has booted QNX in this investigation. The platform's Pi 400 and VM results apply to their respective targets.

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
