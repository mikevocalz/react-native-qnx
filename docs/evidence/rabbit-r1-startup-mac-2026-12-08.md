# Rabbit R1 startup cross-build, December 8, 2026

This slice implements an experimental single-core `startup-rabbit-r1` bootstrap.
It links against the locally installed QNX startup library and assembles an IFS.
It has not run on an R1. The separate QEMU control uses QNX's own
`startup-qemu-virt`, not the R1 bootstrap.

Implementation DRI: Codex. Independent QNX/BSP reviewer: unassigned; review and
physical target acceptance remain pending. PR #247 stays draft.

## Architecture and source inspection

All changes are confined to `tools/rabbit-r1` and its documentation. The existing
QNX Screen probe, Qt Quick/Fabric renderer, Pi deployment, JavaScript platform
and Marathon configuration are unchanged. The startup build is opt-in through
`R1_BUILD_STARTUP=1`; the default command compiles the freestanding helpers.

The source contract was inspected in the installed Raspberry Pi BSP archive:
`src/hardware/startup/boards/common.mk`, `boards/bcm2711/main.c`,
`boards/bcm2711/init_asinfo.c`, `boards/bcm2711/board_smp.c`, and the startup
library's public headers, AArch64 entry code, GICv3, generic timer, FDT mapping,
RAM initialization and 32-bit 8250 support. These are interface references;
no Pi hardware initialization was copied into the R1 entry point. The BSP
`sys/startup.h` differs from the installed SDP header only in unsigned suffixes
on constants; the inspected startup header layout is unchanged.

The installed QNX QEMU image definitions select `aarch64le,raw` and a QEMU-only
image address of `0x40080000`. The first ELF control attempt produced no serial
output within 25 seconds. Using the SDK's raw format reached the kernel and
printed the post-kernel marker within the 15-second capture. The QEMU address
has no qualification as an R1 address.

Official interface references:
[QNX startup structure](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.building/topic/startup/startup_source_struct.html),
[hardware initialization](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.building/topic/startup/startup_hw_init.html),
and [mkifs relocation and image attributes](https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/m/mkifs.html).

## Implemented behavior

The entry accepts `-B ram_start,ram_bytes,uart_base` and `-v`. The loader contract
requires readable live FDT bytes in `x0`, an already configured UART in its normal
register bank, usable architectural counters and firmware-parked secondary CPUs.
RAM and load addresses must be qualified from that device's handoff. There is
no default RAM allocation or inference from the stock Android kernel address.

The parser rejects overflow, unaligned or empty RAM, invalid UART candidates,
malformed fields and duplicate contracts. The entry rejects unresolved FDT
reservations, incompatible hardware descriptions, an IFS destination outside
the supplied RAM, nonvirtual images, a counter frequency other than the matched
13 MHz description and a nonadvancing virtual counter. A bad physical FDT pointer
can still fault before C-level checks; the readable mapping is a loader obligation.

Only the reservation-free RAM subrange is added to QNX's allocator. The FDT,
original image and destination image are protected. The board uses the SDK hypervisor setup with hosting disabled to normalize
execution to EL1, then initializes one CPU, the MMU, the matched GICv3 distributor/redistributor range, virtual timer,
cache/CPU/hardware metadata and system-private data before returning to the
startup library for kernel handoff. No secondary CPU is released. UART output
uses bounded 32-bit polling without changing clocks, pads or baud; an inherited
DLAB/enhanced register bank stops the entry before transmit writes.

The bootstrap is a fully resolved ELF64 little-endian AArch64 ET_REL file, as
expected by `mkifs`. An initial ordinary executable was rejected by `mkifs`;
the build now checks the bootstrap type, absence of dynamic segments and
unresolved symbols before assembly.

The actual SDK lacks ARM64 `uname`, so the recipe includes `ksh` and `pidin`.
The IFS checker extracts and verifies the post-kernel script marker and checks
included ELF library dependencies before atomically publishing a new output.
A final verification run exposed a segmentation fault in this SDK's full
`dumpifs -x` extraction. Selective `-f` extraction of the IFS payload succeeded.
The checker now extracts only the listed payload entries and leaves bootstrap
inspection to the earlier ELF/link gates; it still fails if payload extraction
or dependency inspection fails. The final one-command build and IFS failure
tests were rerun with this path.

One later clean build also encountered `cc1 caught signal 11` while compiling
the unchanged serial helper. The command failed without publishing artifacts;
an unchanged rerun passed. This is retained as build-host/tool instability,
not a source diagnostic or a silent retry in the build command. The final
successful build record identifies implementation commit `412022a3`.

A configured candidate requires both numeric `R1_IMAGE_ADDRESS` and
`R1_STARTUP_CONTRACT`; absent these, the output is explicitly assembly-only and
named `minimal.unqualified.ifs` by the Mac wrapper. Neither form is an Android
boot image or a firmware-qualified transport artifact. No flashing is attempted.

## Executed checks

| Lane                       | Command or check                                                                                                                                                                                         | Result                                                                                                                                                                            |
| -------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Mac host                   | `make -C tools/rabbit-r1/startup test OUT=../../../build/rabbit-r1/asan CPPFLAGS=-I/opt/homebrew/include CFLAGS=-fsanitize=address,undefined LDFLAGS='-L/opt/homebrew/lib -fsanitize=address,undefined'` | 20 memory DTB cases, 25 platform DTB cases, 20 boot-contract cases and UART fixture passed. Repository C code instrumented; Homebrew libfdt itself is not sanitizer-instrumented. |
| Licensed QNX cross-build   | `R1_BUILD_STARTUP=1 bash tools/rabbit-r1/build-on-mac.sh`                                                                                                                                                | Helpers compiled, bootstrap linked, ELF/symbol checks passed, `mkifs` and `dumpifs` passed.                                                                                       |
| Licensed IFS failures      | `bash tools/rabbit-r1/tests/test_ifs.sh /path/to/startup-rabbit-r1` inside the sourced SDK                                                                                                               | All 7 checks passed: assembly, overwrite refusal, incomplete/injected contract rejection, missing marker, missing pidin and missing dependency rejection.                         |
| Dependency graph           | `pnpm install --frozen-lockfile --ignore-scripts` and `pnpm validate:dependencies`                                                                                                                       | Passed with pnpm 12.26.0 and Node 26.13.0. No manifest or lockfile change.                                                                                                        |
| Documentation              | `pnpm validate:docs`                                                                                                                                                                                     | Passed with this receipt included: 24 components and 11 release gates.                                                                                                            |
| QNX/QEMU control           | QNX `startup-qemu-virt`, same IFS payload/script, raw image, QEMU `virt,gic-version=3,highmem=off`, Cortex-A53, TCG, 512 MiB, one CPU                                                                    | Kernel reached; `R1-QNX: IFS script entered` observed. QEMU terminated by the test's own watchdog. No R1 hardware or R1 bootstrap runtime claim.                                  |
| Physical R1                | Not run                                                                                                                                                                                                  | Requires the R1 for live handoff/FDT, UART routing and first serial capture.                                                                                                      |
| Pi/QNX Screen and Marathon | Not run                                                                                                                                                                                                  | No shared runtime, renderer, bundle or deployment behavior changed.                                                                                                               |

The lockfile SHA-256 is
`88f1738f0a9245abdab89220361c794e3aee600494aa14214eca35a77937a07d`.
Build directories retain compiler output, source revision/dirty status, BSP
archive hash, startup-library/header hashes, bootstrap map, ELF headers, IFS
contents and local objects. These are private local artifacts; licensed source
archives, libraries and IFS binaries are not committed or redistributed.

### Reproduce the QEMU packaging control

Inside the sourced SDK environment, beside a copy of `r1-minimal.build`:

```sh
sed -e 's/startup-rabbit-r1/startup-qemu-virt/' \
  -e 's/aarch64le,elf/aarch64le,raw/' r1-minimal.build > qemu-control.build
mkifs -nn -l '[image=0x40080000]' qemu-control.build qemu-control.raw
```

Copy that local licensed image to the Mac. The bounded capture used:

```python
import subprocess
p = subprocess.Popen([
    "qemu-system-aarch64", "-machine", "virt,gic-version=3,highmem=off",
    "-cpu", "cortex-a53", "-accel", "tcg", "-m", "512", "-smp", "1",
    "-nographic", "-monitor", "none", "-kernel", "qemu-control.raw",
], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
try:
    output, _ = p.communicate(timeout=15)
except subprocess.TimeoutExpired:
    p.terminate()
    output, _ = p.communicate(timeout=10)
assert b"R1-QNX: IFS script entered" in output
```

## Skills and decisions

| Skill                                | Read evidence                                                  | Applied decision                                                                                                                                                             |
| ------------------------------------ | -------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Repository `qnx-native-api`          | `.agents/skills/qnx-native-api/SKILL.md` at PR base `7f959fd2` | Inspected installed native interfaces before implementation; kept this freestanding C startup separate from RN/JSI APIs. No Nitro module or generated binding is introduced. |
| Repository `qnx-platform-validation` | `.agents/skills/qnx-platform-validation/SKILL.md`              | Separate host, cross-build, QEMU control and physical R1 evidence; test rejection and publication failure paths.                                                             |

No upstream skill installation or Nitro migration is claimed for this slice.

## Remaining physical gate and rollback

The next work needs an R1: capture a known-good stock boot over the observable
serial path; establish execution level, FDT delivery, live RAM/reservations,
watchdog state and the firmware's accepted image/entry protocol. Use those facts
to configure a candidate and its loader transport, then capture the early marker
and the kernel marker. The current stock tree has unresolved reservations and
is intentionally insufficient to authorize RAM. A bundled shell is not an
interactive console: an R1-qualified serial resource manager is still required.

No timing, memory, input or display performance budget has been measured on R1.
No vendor support, licensing expansion or firmware compatibility is implied.
There are no renderer/scheduler changes. Licensed outputs remain local. Revert
this slice to remove the optional bootstrap and preserve the earlier helper
build. The next slice is the physically observed handoff/serial qualification.
