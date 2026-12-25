# Public-source Qt 6.12.0 for QNX aarch64le

These scripts rebuild the Qt runtime recorded in
[the Pi 400 receipt](../../docs/evidence/pi400-public-qt-2026-11-12-b51b49c.md).
They run in a Linux x86_64 container with QNX SDP 8.0.5 available (the
`qnx805-build` container used on 2026-11-12, user `qnxbuild`). That container
reports `uname -m` = `x86_64`: Colima runs it under Rosetta. Earlier text here
called it aarch64; the QNX SDP host tools in `qnx800/host/linux/x86_64` run only
on x86_64 Linux, so the container has to be x86_64 whatever the VM is. The QNX
SDP is licensed separately and is not part of this repository.

### Clean container, work directory on the T9 (2026-11-22)

[`distribution-2026-11-22`](../../docs/evidence/distribution-2026-11-22/README.md)
rebuilt everything in a new container, not in `qnx805-build`:

- `ubuntu:24.04` with `--platform linux/amd64`, `--privileged`, the SDP bound
  read-only at `/work` (the build writes nothing there) and the external volume
  at `/t9`. The packages are the manual installs of `qnx805-build` (the list is
  in the receipt's `build/apt-packages.txt`) and CMake 3.31.9 from the tarball
  that container holds. Node is not needed to build Qt.
- A virtiofs mount (Colima's `/Volumes/...` mount) refuses to create a file whose
  owner-read bit is off: `open(O_CREAT, 0200)` fails with `EACCES`. libstdc++'s
  `std::filesystem::copy` creates its destination that way, so Qt's `syncqt`
  stops during the host-tools configure with `Unable to remove file ... error:
(13)Permission denied`. The sources and build trees therefore live in a
  sparse ext4 image file on the T9, loop-mounted at `/build`
  (`mount -o loop`), which has normal Linux semantics while every byte still
  lands on the T9. The archive and the staged outputs stay on the T9 itself.
- `single-pass-build.sh` runs the stages and writes `stages.tsv` (start, end,
  wall seconds, exit code, size of the work directory) and `disk-samples.tsv`
  (one row a minute).
- `guarded-run.sh` stops only the build it started. On Linux it tracks that
  build with pidfds. When `pidfd_open` fails, as it does with `ENOSYS` under
  the `qemu-x86_64` 7.0 user-mode emulator that runs the x86_64 container on
  the aarch64 Colima VM (`rosetta: false`), the guard puts the build in its own
  cgroup v2 leaf instead. It freezes the cgroup before sending
  `SIGTERM` and uses `cgroup.kill` for `SIGKILL`. That needs a writable
  `/sys/fs/cgroup`, which a `--privileged` container running as root has. With
  neither pidfds nor a writable cgroup the guard refuses to start the build.

### Strict final-pass qualification

For the **final** distribution qualification (not a partial/recovery build), run
`REQUIRE_CLEAN=1 ./single-pass-build.sh` with fresh source, build and logging
paths. The guard refuses pre-existing extracted source, SVG source, any of the
four Qt build trees, or previous stage/disk timing tables. Downloaded archives
and CVE patches are allowed. It checks before creating logs or launching work,
never deletes prior evidence, and fails closed on dangling symlinks. Existing
`stage-attempts.tsv` and `attempt-*` entries are also rejected for a final pass.

Run `bash tests/scripts/qt-public-clean-tree.test.sh` from the repository root
(or from any current directory) to exercise pristine and stale-state controls.
This is a **preflight only**: a passing result does not prove a successful
one-pass Qt build, SPDX review, publication, independent reproduction or gate
completion. Keep `distribution` pending until those are recorded.

## Layout

[`layout.sh`](layout.sh) sets every path; override with environment
variables.

| Variable          | Default                           | Holds                                                              |
| ----------------- | --------------------------------- | ------------------------------------------------------------------ |
| `QT_PUBLIC_ROOT`  | `/work/qt-6.12.0-public`          | `download/` (archive, `cve-patches/`), `src/`, `runtime/`, `logs/` |
| `QT_PUBLIC_BUILD` | `/home/qnxbuild/qt-6.12.0-public` | `host-build/`, `qnx-build/`, `qnx-stage/`                          |
| `QNX_SDP`         | `/work/qnx800`                    | `qnxsdp-env.sh`                                                    |
| `GUARD_PATH`      | `/work`                           | Mount whose free space `guarded-run.sh` watches                    |

`/work` was the host's `~/qnx-pi400-8.0.5` mounted into the container. Put
the downloads in place first:

- `$QT_PUBLIC_ROOT/download/qt-everywhere-src-6.12.0.tar.xz` from
  `https://download.qt.io/official_releases/qt/6.12/6.12.0/single/`
  (SHA-256 `98ff4f44bac6ec3e1e62ee2a4316ae0e3d15badb015d753cc0268a20db52f165`).
- `$QT_PUBLIC_ROOT/download/cve-patches/` with
  `CVE-2026-116337-qtbase-6.12-0001.diff`, `...-0002.diff` and
  `CVE-2026-105924-qtbase-6.12.diff` from
  `https://download.qt.io/official_releases/qt/6.12/`.

## Order

Run from this directory inside the container:

```sh
source ./layout.sh                  # exports the paths used below
./extract-source.sh                 # checks the archive hash, extracts 3 submodules
./apply-cve-patches.sh              # checks patch hashes, applies src/ hunks once
./apply-qnx-patches.sh              # applies patches/*.patch to qtbase once
MIN_KB=4194304 ./guarded-run.sh ./configure-host.sh "$QT_PUBLIC_ROOT/logs/host-build.log"
MIN_KB=4194304 JOBS=4 ./guarded-run.sh ./configure-qnx.sh "$QT_PUBLIC_ROOT/logs/qnx-build.log"
source "$QNX_SDP/qnxsdp-env.sh"
python3 -I spdx-audit.py "$QT_PUBLIC_BUILD/qnx-build" "$QT_PUBLIC_SRC" \
  "$QT_PUBLIC_ROOT/runtime-spdx-audit.json" Core Network Gui OpenGL Qml QmlMeta \
  QmlModels QmlWorkerScript Quick QuickShapes QQnxIntegrationPlugin qmlplugin \
  modelsplugin workerscriptplugin qtquick2plugin qmlshapesplugin
./build-imageformats-qnx.sh         # qtimageformats: WebP, TIFF, TGA, ICNS, WBMP plugins
python3 -I spdx-audit.py "${IMAGEFORMATS_BUILD:-$QT_PUBLIC_BUILD/imageformats-qnx}" \
  "${IMAGEFORMATS_SRC:-$QT_PUBLIC_ROOT/src}/qt-everywhere-src-6.12.0" \
  "$QT_PUBLIC_ROOT/imageformats-spdx-audit.json" \
  QWebpPlugin QTiffPlugin QTgaPlugin QICNSPlugin QWbmpPlugin
python3 -I stage-runtime.py "$QT_PUBLIC_ROOT/runtime" \
  "$QT_PUBLIC_ROOT/runtime-spdx-audit.json" "$QT_PUBLIC_ROOT/imageformats-spdx-audit.json"
```

[`single-pass-build.sh`](single-pass-build.sh) runs everything from
`extract-source.sh` to `build-imageformats-qnx.sh` in one go, timed, and
[`audit-and-stage.sh`](audit-and-stage.sh) runs the three SPDX audits and the
staging after it. `ONLY="qnx svg imageformats"` (any of `extract cve qnxpatch
host qnx svg imageformats`) runs part of the list. `build-svg-qnx.sh` extracts
qtsvg into `$QT_PUBLIC_ROOT/src-svg`, not into `src`: with a `qtsvg` directory
beside `qtbase`, running `configure-qnx.sh` again stops with `Failed to find the
host tool "Qt6::svgtoqml"`.

Each invocation uses a unique `attempt-XXXXXXXX/` directory under
`STAGE_LOG_DIR`. Stage output and guarded build logs remain in that directory;
`stage-attempts.tsv` records their paths. `stages.tsv` retains its seven-column
format and both it and `disk-samples.tsv` remain append-only. Older receipt rows
have no new log-path index. The sampler uses a Bash timer rather than an external
sleep process, so sampler shutdown cannot leave an hour-long sleep behind.
Run `node tests/js/qnx-pr217-regressions.test.mjs` for the host control-flow
checks; these do not establish QNX ELF or runtime acceptance.

`stage-runtime.py` writes `manifest.json` and
`needed.json`; the receipt's `SHA256SUMS` was then written with
`shasum -a 256` over every staged file.

Inspect `licenses/THIRD_PARTY_ATTRIBUTIONS.txt` after staging: it must contain
the bundled libwebp and libtiff component notices and license texts from the
image-format audit. A qtbase-only audit does not cover those plugin binaries, so
`stage-runtime.py` exits without publishing when `libqwebp.so` or `libqtiff.so`
is staged and the supplied audits name no webp or tiff component.

### Staging failures and recovery

Staging builds a candidate in a sibling temporary directory. Missing inputs,
invalid audit JSON, dependency-check failures and failed promotion preserve the
previous output. An output symlink, source/build directory or ancestor is
rejected. Copies must remain within the public source/build trees and the
candidate output. A per-output `.NAME.stage-lock` directory prevents concurrent
staging; it does not lock native app builds.

Publication uses two directory renames. A process or power interruption between
them can leave the output path absent. This is not a crash-atomic directory
exchange. The lock's `transaction.json` records the PID and exact destination,
candidate, previous-runtime and work paths before copying begins. Never remove a
lock merely because another staging attempt reports it.

To recover an interrupted run on the same build host:

1. Read `transaction.json` and confirm the recorded process has exited. If its
   identity is uncertain, stop and inspect it; do not signal another build.
2. Check that `work` is a real sibling directory named `.NAME.stage-*`, and that
   `previous` and `candidate` are exactly its `previous` and `candidate`
   children. Refuse symlinks or paths outside that directory.
3. If the destination is absent and `previous` exists, rename `previous` back
   to the recorded destination. Verify the restored manifest and hashes.
   If both exist, retain both and inspect them before discarding either.
4. Once the intended output is verified, remove only the recorded temporary
   work directory and this output's lock, then rerun staging. If the journal
   was never written, inspect the lock and any candidate directory before
   cleanup. Do not guess a previous-runtime path from another run.

The host regression command is
`node tests/js/qnx-public-runtime-staging.test.mjs`. It uses synthetic public
build files and a fake `readelf`, including process termination between the
renames and recovery of the previous runtime. It does not cross-build Qt,
verify target libraries or establish QNX device compatibility. A power-loss
test and filesystem durability guarantee remain outside this receipt.

Qt is compiled at `-O2` ([ADR-0017](../../docs/adr/0017-qt-qnx-optimization-level.md)).
`configure-qnx.sh` no longer passes `-optimize-size`, sets
`FEATURE_optimize_size` and `FEATURE_optimize_full` off, and exits after
configure unless `CMAKE_C_FLAGS_RELEASE` and `CMAKE_CXX_FLAGS_RELEASE` contain
`-O2`. The 2026-11-12 runtime in the receipt predates this and was compiled
with no `-O` level. QtCore and QtGui still compile at `-O3`: Qt applies
`qt_internal_add_optimize_full_flags()` to those two modules whenever
`optimize_size` is off. The first `-O2` build is in
[the -O2 receipt](../../docs/evidence/pi400-public-qt-o2-2026-11-12-a79e16a.md).

To rebuild an existing `qnx-build` tree in place, apply the patches to the
existing source first (each patch script refuses to run twice), move
`qnx-build/CMakeCache.txt` aside and run `configure-qnx.sh` again. The
2026-11-12 `-O2` rebuild did this; the tree went from 897 MB at `-O0` to
355 MB, so no second tree is needed. Write the runtime tarball with
`tar --no-xattrs --no-mac-metadata` on macOS, or it carries
`LIBARCHIVE.xattr` headers that QNX `tar` warns about.

## Image format plugins

qtbase builds three image plugins for this target: `libqjpeg.so`,
`libqgif.so` (`configure-qnx.sh`) and `libqico.so` (not built here). PNG and
BMP are inside QtGui. WebP, TIFF, TGA, ICNS and WBMP live in the separate
`qtimageformats` module, so a runtime built only from `qtbase`,
`qtshadertools` and `qtdeclarative` has no WebP decoder, and an `expo-image`
view cannot show a WebP (animated or still).

[`build-imageformats-qnx.sh`](build-imageformats-qnx.sh) extracts
`qtimageformats` from the same archive (hash-checked) and builds it against the
existing QNX qtbase with `qt-configure-module`, in its own build tree
(`IMAGEFORMATS_BUILD`, default `$QT_PUBLIC_BUILD/imageformats-qnx`). It uses the
bundled libwebp and libtiff (`-DFEATURE_system_webp=OFF
-DFEATURE_system_tiff=OFF`; the board has neither), skips JasPer and MNG, and
stops unless the Release flags contain `-O2` (ADR-0017). Targets: `QWebpPlugin`,
`QTiffPlugin`, `QTgaPlugin`, `QICNSPlugin`, `QWbmpPlugin`. With `JOBS=2` the
201 build steps took about 4 minutes in `qnx805-build`.

`stage-runtime.py` copies the five plugins into the staged runtime's
`plugins/imageformats/` beside `libqjpeg.so` and `libqgif.so`, adds the
`qtimageformats` license texts, and accepts a second SPDX audit file for the
`imageformats-qnx` tree. Both the builder and stager take the extraction parent
from `IMAGEFORMATS_SRC` (default `$QT_PUBLIC_ROOT/src`); the stager reads this
module's licenses and attribution files from its
`qt-everywhere-src-6.12.0/qtimageformats` child. An app carries the plugins in its own
`plugins/imageformats/` and launches with
`QT_PLUGIN_PATH=<app>/plugins:<runtime>/plugins` (the release launchers do
this); nothing else in the repository copies plugins into an app directory.
The result on the Pi 400, from a probe that decodes an animated GIF and an
animated WebP, is in
[the image formats receipt](../../docs/evidence/pi-image-formats-2026-11-13.md).

## Software scene graph patch

[`patches/qtbase-qnx-software-grab.patch`](patches/qtbase-qnx-software-grab.patch)
makes the qnx plugin usable with `QT_QUICK_BACKEND=software` on a machine
without a GPU. It is not in `apply-qnx-patches.sh`: the 2026-11-20 QEMU VM runs
applied it by hand after the two patches below, on a tree that already had
them (`git apply --check -p1` passed there), and it was not run through the
script. It does two things:

- `QQnxRasterBackingStore::toImage()` returns a copy of the current render
  buffer. Without it the base class returns a null image, so `grabWindow()` and
  the host's `--screenshot` produce nothing in software mode.
- `QQnxIntegration::createEglDisplay()` warns and continues, instead of
  calling `qFatal`, when no EGL display exists and `QT_QUICK_BACKEND` is
  `software` or `softwarecontext`.

Receipt: [QEMU VM captures](../../docs/evidence/qnx-vm-2026-11-20/README.md).
This patch has not run on the Pi 400.
Whether the script should apply it is an open owner decision:
[proposal](../../docs/evidence/distribution-2026-11-21/proposals/software-grab-decision.md).

## QNX platform plugin patch

[`patches/qtbase-qnx-offscreen-surface.patch`](patches/qtbase-qnx-offscreen-surface.patch)
targets the black window Qt Quick's OpenGL path shows under
`fullscreen-winmgr` on the Pi 400. Unpatched, the window stays black there, while the same app renders with
`QT_QUICK_BACKEND=software`, renders with OpenGL when no window manager runs,
and `grabWindow()` returns the right pixels.

The cause: for every OpenGL-rendered `QQuickWindow`, Qt Quick asks for a
`QOffscreenSurface` (`QSGRhiSupport::maybeCreateOffscreenSurface`, then
`QRhiGles2InitParams::newFallbackSurface`). The stock qnx plugin does not
implement `createPlatformOffscreenSurface()`, so `QOffscreenSurface::create()`
falls back to a hidden `QWindow`. That hidden window still becomes a top-level
libscreen application window (1x1, created right after the real one), and
`fullscreen-winmgr` manages it like any other app window. With
`QT_LOGGING_RULES="qt.qpa.*=true"` the unpatched run logs
`QWindow(..., name="QOffscreenSurface")` being created and added to the
screen, followed by two `SCREEN_PROPERTY_VISIBLE` (51) events on the real
window; the software backend creates no such window.

The patch implements `createPlatformOffscreenSurface()` with `QEGLPbuffer`,
as eglfs does: a surfaceless context when `EGL_KHR_surfaceless_context` is
available (Mesa on the Pi has it), otherwise a pbuffer. No screen window is
created. `QQnxGLContext::eglSurfaceForPlatformSurface()` returns the pbuffer
for offscreen surfaces instead of casting them to `QQnxEglWindow`. The patched
run logs `createPlatformOffscreenSurface ... valid = true` and no
`QOffscreenSurface` window.

To rebuild only the plugin, apply the patch and build the
`QQnxIntegrationPlugin` target; `libqqnx.so` is the only changed file. When
deploying it beside the stock runtime, point both `QT_QPA_PLATFORM_PLUGIN_PATH`
and `QT_PLUGIN_PATH` at the new plugin tree: with `QT_PLUGIN_PATH` still on the
stock `plugins/`, Qt loaded the stock `platforms/libqqnx.so` even though
`QT_QPA_PLATFORM_PLUGIN_PATH` named the patched one.

## Resizing a window under a window manager

[`patches/qtbase-qnx-resize-swap.patch`](patches/qtbase-qnx-resize-swap.patch)
applies after the offscreen-surface patch and fixes two faults that showed
when an app resized its own window under `rnqnx-winmgr`
(`tools/qnx-winmgr`):

1. **A lost frame at the start of every resize.** Each resize gesture logged
   `QEGLPlatformContext: eglSwapBuffers failed: 300d` (`EGL_BAD_SURFACE`), with
   the threaded and the basic render loop alike: six failed swaps in six
   corner drags on the Pi 400. `QEGLPlatformContext::swapBuffers()` looks the
   surface up again through `eglSurfaceForPlatformSurface()`, and the qnx
   plugin applies a resize requested since `makeCurrent()` there: it releases
   the context, destroys the bound surface and creates a new one that is not
   current, then swaps it. The patched `QQnxGLContext::swapBuffers()` swaps
   the surface `makeCurrent()` bound and leaves the resize to the next
   `makeCurrent()`.
2. **A stretched frame while resizing.** `setGeometry()` wrote the new
   `SCREEN_PROPERTY_SIZE` and `SOURCE_SIZE` straight away, while the buffers
   kept the old size until the next frame, so Screen scaled the last frame
   to the new size. The patched `QQnxEglWindow` leaves the Screen window size
   alone until buffers of the new size exist and sets it just before the swap
   that posts the first frame drawn into them, so the size and the pixels
   arrive in one post.
3. **A shifted frame on a left or top edge resize.** Such a resize moves the
   window and changes its size. With only the size deferred, `setGeometry()`
   still wrote `SCREEN_PROPERTY_POSITION` at once, so for one frame the old
   pixels showed at the new place and the right (or bottom) edge jumped by the
   drag distance. On the Pi 400, `rnqnx-winmgr -v` logged the window's edges
   at each property change of a left edge drag: the right edge read 1960 and
   2000 between frames instead of 1920. The patch defers the position with
   the size and writes both just before that swap. A pure move, with no size
   change, is applied at once; a move made while a resized frame is still
   unposted waits for that frame. After the patch the right edge stayed at
   1599 for every change in a 10-step left edge drag, and the bottom edge at
   939 in a top edge drag.

After the patch the same six drags logged no failed swap, and a screenshot
taken during a slow drag showed the title bar and content drawn at the
window's size.

Rebuilding the plugin recompiles every source in `platforms/qnx`, because
the patch adds a member to `QQnxWindow`; mixing old and new objects breaks
the class layout.

## FORTIFY in qsimd.cpp

[`patches/qtbase-qnx-qsimd-fortify.patch`](patches/qtbase-qnx-qsimd-fortify.patch)
applies after the resize patch. Upstream `qtbase/src/corelib/global/qsimd.cpp`
starts with `#undef _FORTIFY_SOURCE`, because on x86 its functions with
`target()` attributes cannot inline the `always_inline` stdio wrappers. The
undef also applied on QNX AArch64, so the unchecked `printf` it prints the CPU
features with was the one plain `printf` import in `libQt6Core.so.6.12.0`, and
`check-qnx-binary-hardening.sh --require-fortify` failed on it. The patch keeps
the undef everywhere but AArch64. With qcc 12.2 for `aarch64le` the file
compiles at `-O2 -D_FORTIFY_SOURCE=2` and imports `__printf_chk`.

## On the board

### Optional no-GPU capture plugin

The owner selected option C on 2026-11-22. `QNX_SOFTWARE_GRAB=1` adds
`qtbase-qnx-software-grab.patch` to the two default QNX patches. Unset or `0`
keeps the default patch set; any other value fails. The opt-in permits software
rendering without an EGL display and software `grabWindow()` capture. Set
`QT_QUICK_BACKEND=software` when running that variant without a GPU.

Use a separate pristine source/build root for each variant. The patch script
refuses a second invocation, including an attempt to change variants in place.
For final qualification, export the choice before the complete build:

```sh
export QNX_SOFTWARE_GRAB=1
REQUIRE_CLEAN=1 ./single-pass-build.sh
./audit-and-stage.sh
./make-source-bundle.sh /path/to/new-source-output
```

Keep the same value for the source bundle. Its `SOURCE-MANIFEST.json` records
`rnQnxPatches.softwareGrab` and the selected patch list; when the source tree
contains `.qnx-patches-applied`, a mismatch is refused before packaging.
The runtime package manifest must copy that applied patch list into
`patchesApplied`, record `softwareGrab`, and identify the built plugin by hash.
Each variant needs its own runtime/source manifests, notices, hashes and target
receipt. A successful VM run of the opt-in variant does not qualify the default
GPU plugin or establish physical-board behavior. No newly built plugin is
qualified by this configuration change.

`public-qt-env.sh` and the `run-public-*.sh` launchers expect the runtime at
`/data/home/qnxuser/qt612-public` and the proof directory at
`/data/home/qnxuser/qt612-public-proofs`. They do not touch boot files.

## QtSvg for SVG images

`build-svg-qnx.sh` builds qtsvg (`libQt6Svg.so`, `plugins/imageformats/libqsvg.so`)
against the QNX qtbase with `qt-configure-module`, after `configure-qnx.sh`:

```sh
./build-svg-qnx.sh        # output in $QT_PUBLIC_BUILD/svg-qnx
python3 stage-runtime.py  # stages both files when the build exists
```

Qt Quick and `QImageReader` find the plugin through `QT_PLUGIN_PATH`.

## Source bundle

`make-source-bundle.sh <out-dir>` packs the applied qtbase diffs, `scripts/qt-public/`
and `SOURCE-MANIFEST.json` (archive URL and hashes, diff and recipe hashes, repository commit)
into `rnqnx-qt612-source-bundle.tar.gz`. `WITH_ARCHIVE=1` adds the Qt archive. It runs on the host
and needs `QT_PUBLIC_ROOT` to hold `download/`. See the
[written source offer](../../docs/distribution/source-offer.md).

## Closure check and RPATH

QNX's linker writes `-rpath` as `DT_RPATH`, and the loader searches `DT_RPATH`
before `LD_LIBRARY_PATH`. A build that keeps the default therefore puts the
build directory into every Qt library, plugin and app, and a user's replacement
Qt library is ignored while that directory exists. The loader does not expand
`$ORIGIN` either
([QNX VM probe](../../docs/evidence/distribution-2026-11-21/vm/rpath-probe.txt)).

**The build now writes the right search path itself** (2026-11-22,
[receipt](../../docs/evidence/distribution-2026-11-22/README.md)). Three
settings, all in the scripts here:

- `CMAKE_BUILD_WITH_INSTALL_RPATH=ON` in `configure-qnx.sh`, `build-svg-qnx.sh`,
  `build-imageformats-qnx.sh` and `build-app-qnx.sh`: the linked file gets the
  install path `/data/qt612-public/lib` (Qt's `INSTALL_RPATH`) and not the
  build directory. This also removed the 22 empty entries libQt6Core carried.
- `-Wl,--enable-new-dtags` in `qt612-public-qnx-aarch64le.cmake` and
  `qnx-app-qt-public.toolchain.cmake`: QNX's `ld` then writes `DT_RUNPATH`,
  which is searched after `LD_LIBRARY_PATH`. Qt's own `enable_new_dtags` feature
  cannot be switched on here, because `QT_FEATURE_elf` is OFF on QNX (forcing it
  fails the configure).
- `FEATURE_rpath` and `QT_DISABLE_RPATH` are not needed. They only govern the
  install rpath Qt adds, not the one CMake writes for the build tree.

[`dump-dynsec.sh`](dump-dynsec.sh) prints the hash and search path of every
library and plugin straight from the build trees. After staging, check the result and
write the `SHA256SUMS`:

```sh
python3 -I normalize-rpath.py "$QT_PUBLIC_ROOT/runtime" --runpath /data/qt612-public/lib --check
python3 -I verify-closure.py "$QT_PUBLIC_ROOT/runtime" --runpath-prefix /data/qt612-public/ \
  --json "$QT_PUBLIC_ROOT/runtime-closure.json"
```

`normalize-rpath.py --check` now reports `0 file(s) would change`. Without
`--check` it still rewrites a `DT_RPATH` (or a `DT_RUNPATH` with an absolute or
empty entry) into a `DT_RUNPATH` holding the given absolute path, in place and
never growing a string; that is for a runtime built from the 2026-11-12 libraries
or older scripts.
`verify-closure.py` reads the ELF dynamic section itself (no SDK needed) and fails on
a missing or unlisted file, a hash mismatch, an unresolved `libQt6*` dependency, any
`DT_RPATH`, a build-host `DT_RUNPATH`, a QNX system library in the runtime, or missing
license texts. Every payload file and relative library link must appear in
`manifest.json`. The generated `needed.json`, manifest and checksum list are
outside the payload. Checksums cover all regular files except the checksum list
itself. Only staged ELF files and links to them can satisfy Qt dependencies.
The final package check also verifies target architecture and the saved
dependency inventory.

## Linking an app against this Qt

[`build-app-qnx.sh`](build-app-qnx.sh) configures and builds the playground app
(`rnqnx_playground_qnx`) with `qnx-app-qt-public.toolchain.cmake`, which adds
`$QT_PUBLIC_BUILD/qnx-build/qtbase` and `svg-qnx` to the package search path. The
variables it needs (checkout, Hermes build tree, third-party sources) are listed
at the top of the script. The app takes `DT_RUNPATH` `/data/qt612-public/lib`
from `CMAKE_INSTALL_RPATH` and needs `libhermesvmlean.so` beside it (or on
`LD_LIBRARY_PATH`). React Native builds its own sources with `-Werror`; at `-O2`
the script demotes the GCC 12 `maybe-uninitialized` family, the list the
2026-11-19 PR 149 build used.

The script configures with `FETCHCONTENT_FULLY_DISCONNECTED=ON`, so React
Native's C++ third-party sources must already sit in `$RN_DEPS_DIR`, one
`rnqnx_<name>-src` directory each for boost, boost_config, double_conversion,
fast_float, fmt, folly and glog. [`fetch-rn-deps.sh`](fetch-rn-deps.sh) makes
that directory. It reads every archive URL and SHA-256 from the
`FetchContent_Declare` blocks in
[`ReactNativeThirdParty.cmake`](../../cmake/dependencies/ReactNativeThirdParty.cmake),
so the versions and hashes are written in one place. It downloads each archive,
stops with exit 1 on the first hash mismatch, and extracts the rest the way
FetchContent does, dropping the archive's single top-level directory. It
refuses an `rnqnx_<name>-src` that already exists. It needs `curl`, `tar` and
`sha256sum` or `shasum`, and no SDP:

```sh
export RN_DEPS_DIR=/work/rn-deps
./fetch-rn-deps.sh                 # or ./fetch-rn-deps.sh <dir>
./fetch-rn-deps.sh --list          # print name, hash and URL; download nothing
```

Each archive prints `<sha256>  rnqnx_<name>  ok` once its hash matches.
`tests/scripts/fetch-rn-deps.test.sh` checks the parser against the CMake file
and the hash and extraction steps against local archives, without the network.

When invoking the recipe from an extracted source bundle, set `APP_SRC` to the
application checkout containing `vnext/cmake/qnx-aarch64le.toolchain.cmake`.
The script passes its absolute path through `RNQNX_APP_TOOLCHAIN_PATH`, including
CMake `try_compile` projects. The source bundle does not contain that checkout.
The Qt and application wrappers also refresh existing cached linker flags,
preserving unrelated flags and making `--enable-new-dtags` the last dtags choice.
Inspect rebuilt ELF dynamic sections and runtime closure before staging; cache
configuration tests alone cannot verify the linked binaries.
