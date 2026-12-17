# Distribution gate: public-source Qt 6.12.0 runtime, 2026-12-16

This receipt records one build of the open-source Qt runtime for QNX SDP 8.0.5
aarch64le, from an empty tree, and everything checked about that build. Each
file named in [SHA256SUMS.txt](SHA256SUMS.txt) is in Git. Running
`shasum -a 256 -c SHA256SUMS.txt` in this folder checks them all. The runtime and
source bundle are binaries and are not in Git; their hashes are below, and the
owner attaches them when the release units are published.

Nothing here ran on the Pi 400. The library replacement check ran on the QNX
QEMU VM, which has no GPU.

## Build identity

| Item                     | Value                                                                                                                                                                                          |
| ------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Recipe                   | `scripts/qt-public/` at `3d53b3a039283e23f533d9224ec28d2f79a3eb20` (main after PR #257; includes the guard fix from PR #258)                                                                   |
| Qt source                | `qt-everywhere-src-6.12.0.tar.xz` from `download.qt.io/official_releases`, SHA-256 `98ff4f44bac6ec3e1e62ee2a4316ae0e3d15badb015d753cc0268a20db52f165`, downloaded fresh for this build         |
| qtbase security diffs    | the three in [source/cve-patches-applied.txt](source/cve-patches-applied.txt), hashes checked by `apply-cve-patches.sh`                                                                        |
| react-native-qnx patches | default variant, `QNX_SOFTWARE_GRAB=0`: `qtbase-qnx-offscreen-surface.patch`, `qtbase-qnx-resize-swap.patch` ([stamp](source/qnx-patches-applied.txt)); the software-grab patch is not applied |
| Toolchain                | QNX SDP 8.0.5 `qcc` 12.2.0 with its activated licence, in container `qnx805-build` (Ubuntu 24.04 x86_64 under Rosetta on the aarch64 colima VM) ([facts](build/container-facts.txt))           |
| Mode                     | `REQUIRE_CLEAN=1 JOBS=4 ./single-pass-build.sh`, then `tools/collect.sh`                                                                                                                       |
| Qt account               | none used; no paid Qt subscription or evaluation file is an input                                                                                                                              |

The SDP is the owner's licensed copy, mounted read-only. The QNX licence files
were never printed, logged or copied into the build tree.

## Single pass from an empty tree

[build/stages.tsv](build/stages.tsv), [build/stage-attempts.tsv](build/stage-attempts.tsv),
[build/disk-samples.tsv](build/disk-samples.tsv). The clean-tree preflight
passed, then every stage exited 0 in one attempt (`attempt-T83b7kRv`).

| Stage                     | Wall time               | Steps         | Log                                                                                |
| ------------------------- | ----------------------- | ------------- | ---------------------------------------------------------------------------------- |
| extract                   | 62 s                    |               | [extract.log](build/extract.log)                                                   |
| CVE diffs, QNX patches    | 3 s, 2 s                | 3 and 2 diffs | [cve-patches.log](build/cve-patches.log), [qnx-patches.log](build/qnx-patches.log) |
| host tools                | 7055 s                  | 2130          | [host-build.log](build/host-build.log)                                             |
| Qt core for QNX aarch64le | 3902 s                  | 1860          | [qnx-build.log](build/qnx-build.log)                                               |
| qtsvg                     | 76 s                    |               | [qtsvg.log](build/qtsvg.log)                                                       |
| qtimageformats            | 59 s                    |               | [qtimageformats.log](build/qtimageformats.log)                                     |
| **Total**                 | **11159 s (3 h 6 min)** |               |                                                                                    |

Started 2026-12-16T17:29:03Z, finished 20:35:05Z. Peak work-directory size was
1,840,544 KiB at 20:34:42Z. Neither build log contains a `FAILED:` line or a
compiler error. The two guarded stages (host tools, Qt core) write their
compiler output to `host-build.log` and `qnx-build.log`; their stage logs
`host-tools.log` and `qnx-core.log` are empty by design. The host-tools stage
took three times as long as in November; the developer-path lane's container
ran on the same VM throughout.

Three earlier starts on the same day do not count. In the first, the build
guard refused to run (fixed in PR #258). In the other two, the VM ran x86_64
code through `qemu-x86_64` 7.0, and `cc1plus` crashed with a segmentation fault
at host-tools steps 10 and 232. The owner switched colima to Rosetta before
this pass. The logs of those starts were not kept.

## Runtime

`audit-and-stage.sh` ran the three SPDX audits and staged the runtime
([runtime/audit-and-stage.out](runtime/audit-and-stage.out),
[build/stage-runtime.log](build/stage-runtime.log)). `collect.sh` then wrote
`SHA256SUMS` over every staged file.

| Item             | Value                                                                                                                                                                                                                     |
| ---------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Entries          | 224: 202 hashed files and 22 library symlinks                                                                                                                                                                             |
| ELF files        | 26, all AArch64: 11 Qt libraries, 10 plugins (QPA, TLS, 8 image formats including SVG), 5 QML plugins                                                                                                                     |
| Tarball          | `rnqnx-qt612-public-runtime-qnx-aarch64le.tar.gz`, 21,974,470 bytes, SHA-256 `0e312e25f43a7fd2a45e28f66709fbd040a4f98af462cca61b537354dd912dce` ([tarball.txt](runtime/tarball.txt)); sorted, owner 0, mtime 0, `gzip -n` |
| QPA plugin       | `plugins/platforms/libqqnx.so`, SHA-256 `4a560e39b9b70a9cb43b84936b81be7d8415f5254d0c0d7b857102638f788974`, equal to the build tree's copy                                                                                |
| Per-file hashes  | [runtime/SHA256SUMS](runtime/SHA256SUMS), [runtime/manifest.json](runtime/manifest.json)                                                                                                                                  |
| Package manifest | [runtime/package-manifest.json](runtime/package-manifest.json) from `generate-package-manifest.py`                                                                                                                        |

`generate-package-manifest.py` recomputed the inventory, ran the closure
verifier again, checked the source bundle against `SOURCE-MANIFEST.json`, the
patch stamp and the stage table, and wrote the manifest. It sets
`releaseEligible: false` in every case. Its reasons cover publication and the
release process: owner review of the source offer, publishing the release units
and the source, an independent reproduction, and target qualification of the
named plugin. None of them is part of this gate's acceptance.

## Closure and search paths

[runtime/verify.txt](runtime/verify.txt) (in the container) and
[runtime/verify-from-artifact.txt](runtime/verify-from-artifact.txt) (on the
macOS host, against the stored tarball unpacked) are identical:

```text
PASS sums (201 listed)
PASS manifest
PASS needed (26 ELF files, system libraries used: 12)
PASS qt-closed
PASS rpath
PASS no-sdp
PASS notices
RESULT PASS
```

- Every `DT_NEEDED` entry resolves to a shipped file or to one of 12 system
  libraries. [checks/system-providers.txt](checks/system-providers.txt) names
  each one's file in the SDP's `target/qnx/aarch64le` tree with its SHA-256 and
  the number of staged files that need it (12 of 12 found). The board image
  supplies these at run time; the runtime ships none of them.
- [runtime/readelf-counts.txt](runtime/readelf-counts.txt): 26 ELF files,
  0 `DT_RPATH`, 26 `DT_RUNPATH`, all exactly `/data/qt612-public/lib`
  ([full dump](runtime/readelf-dynamic.txt)).
- `normalize-rpath.py --check` reports `0 file(s) would change`
  ([normalize-check.txt](runtime/normalize-check.txt)).
- [runtime/needed.json](runtime/needed.json) and
  [runtime/closure.json](runtime/closure.json) list the dependencies of each file.

## Notices

[runtime/licenses/](runtime/licenses/) is the staged notice tree. It has a
directory for each built module (qtbase, qtdeclarative, qtshadertools,
qtimageformats, qtsvg), each with `LICENSES/` texts including
`LGPL-3.0-only.txt`, the bundled third-party LICENSE and COPYING files, and the
license files named by `qt_attribution.json`.
[THIRD_PARTY_ATTRIBUTIONS.txt](runtime/licenses/THIRD_PARTY_ATTRIBUTIONS.txt)
names each bundled component with its copyright line and SPDX id. The QPA
plugin is qtbase code; the base audit includes its target
(`QQnxIntegrationPlugin`).

The audits ([base](runtime/audit-base.json),
[imageformats](runtime/audit-imageformats.json), [svg](runtime/audit-svg.json))
read the compiler dependency files of all 1455, 176 and 27 objects. 2698 Qt
files offer LGPL-3.0-only. Thirteen qtbase files carry other terms: CC0-1.0,
Unicode-3.0 data tables, `FTL OR GPL-2.0-only` (`qgrayraster.c`, used under the
FTL with the FreeType credit in the
[source offer](../../distribution/source-offer.md#freetype-credit)),
`BSD-2-Clause AND Imlib2`, and two with no SPDX line. `stage-runtime.py` keeps
those 13 files verbatim under `licenses/source-notices/` in the runtime. They
are not in Git: they are unmodified files from the pinned archive (one is a
14 MB CLDR table), and `runtime/SHA256SUMS` lists their hashes. The image
format and SVG audits found no file without an LGPL option.

## Source and library replacement

**Corresponding source.** `WITH_ARCHIVE=1 make-source-bundle.sh` packed the Qt
archive, the three diffs, `scripts/qt-public/` at the recipe commit and
`SOURCE-MANIFEST.json` into `rnqnx-qt612-source-bundle.tar.gz`, 443,455,819
bytes, SHA-256 `85836fbd098cda864bc0b759a4df4b3f92a8ad0c02ee8fec91bd324c25894c03`
([bundle.txt](source/bundle.txt),
[SOURCE-MANIFEST.json](source/SOURCE-MANIFEST.json)). The manifest records
`softwareGrab: false` and the two applied patches, and the package-manifest
generator matched all 35 recipe hashes and the 3 diff hashes against the
bundle. The written offer is [docs/distribution/source-offer.md](../../distribution/source-offer.md).

**Library replacement on the QNX VM** ([vm/replacement.log](vm/replacement.log),
script [vm/run-replacement.sh](vm/run-replacement.sh)). A test build of QtCore
changed only `qVersion()` ([vm/user-rebuild.diff](vm/user-rebuild.diff)) and
relinked `libQt6Core` from this build's tree; the source was restored afterwards.
A small probe ([tools/replacement-probe.cpp](tools/replacement-probe.cpp))
linked against the shipped Qt prints `qVersion()` and the file the loader mapped
QtCore from. On the VM the tarball was unpacked at `/data/qt612-public`, and all
201 files matched `SHA256SUMS`.

| Run                                                          | `qVersion()`          | QtCore loaded from                            |
| ------------------------------------------------------------ | --------------------- | --------------------------------------------- |
| as shipped                                                   | `6.12.0`              | `/data/qt612-public/lib/libQt6Core.so.6.12.0` |
| user library first on `LD_LIBRARY_PATH`                      | `6.12.0-user-rebuild` | `/data/v1dist/repl/libQt6Core.so.6`           |
| user library copied over the runtime file                    | `6.12.0-user-rebuild` | `/data/qt612-public/lib/libQt6Core.so.6.12.0` |
| shipped file restored (hash `de075a99…`, as in `SHA256SUMS`) | `6.12.0`              | `/data/qt612-public/lib/libQt6Core.so.6.12.0` |

The probe binary was not rebuilt between runs. This VM image lacks
`libzstd.so.1` and `libeventfd.so.1`, so the SDP's copies sat last on
`LD_LIBRARY_PATH` in every run; they are system libraries and are not in the
runtime. Input hashes: [vm/vm-inputs.sha256](vm/vm-inputs.sha256).

## Evaluation and SDK payloads stay out

[checks/separation.txt](checks/separation.txt), from
[tools/check-separation.py](tools/check-separation.py):

- All 198 payload files (the three generated reports and the attribution file
  excepted) are byte-identical to a file in this build's public source or build
  trees.
- No ELF file equals any of the 22,259 files under the SDP, any file in the QNX
  licence directory, or any hash in the evaluation runtime's manifest. Only the
  evaluation manifest was read; no evaluation file was opened or copied.
- 135 text files are listed as identical text: the FSF GPL-3.0 text, which also
  ships with bison in the SDP's host tools, and the qmldir, qmltypes and licence
  files that the evaluation build produced from the same archive. Each has its
  public origin listed.

`verify-closure.py`'s `no-sdp` check also passes, so no file has a QNX system
library's name.

## Compared with the 2026-11-23 runtime

Of the 188 files listed in
[that receipt](../distribution-one-pass-2026-11-23/runtime/runtime-files.sha256),
178 are identical here, including `libQt6Core`, `Gui`, `Network`, `OpenGL`,
`Svg` and the QPA plugin. Ten differ: six QML and Quick libraries (the same six
that differed between the November 22 and 23 builds), `libqtiff.so`, and the
three reports that record hashes. This build adds the 13 `source-notices` files,
which the stager began writing after November.

## What this does not show

- The runtime has not run on the Pi 400. The staged copy is at
  `/Volumes/QNX/artifacts/qt612-public-runtime-3d53b3a0/runtime/` with its
  tarball beside it; it installs at `/data/qt612-public`.
- The QPA plugin was not loaded on the VM: the default plugin needs EGL, which
  the VM lacks. The replacement check exercises QtCore only.
- The runtime, source bundle and package manifest are not published.

## Files

`build/` holds the stage tables, disk samples, every stage log and the container
facts. `runtime/` holds the verifier outputs, ELF dumps, manifests, audits,
tarball hash and the notice tree. `source/` holds the source manifest, the
bundle hash and the patch stamps. `checks/` holds the separation and provider
results. `vm/` holds the replacement run. `tools/` holds the scripts that
produced them.
