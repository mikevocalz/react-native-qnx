# Packaging and Licensing Boundary

This document records constraints, not legal advice. No QNX, Qt, or npm package
has been produced by the current working tree.

## Project code

Repository-authored code is MIT-licensed. Third-party source and generated
artifacts retain their own notices and obligations; the project license does not
replace them.

## QNX

The QNX Everywhere introduction offers a free, non-commercial QNX SDP 8.0
license through a signed-in myQNX account. Commercial development or shipping
requires a separate license determination with QNX.

QNX SDP tools, sysroots, headers, libraries, target images, BSP payloads,
licenses, and account data are not committed or redistributed here. Public CI
cannot claim a QNX build unless it runs on an authorized private/self-hosted
runner and records only sanitized evidence.

Source: [QNX Everywhere introduction and license acquisition](https://www.qnx.com/developers/docs/qnxeverywhere/introduction.html).

### Supplying the QNX licence to a clean build container

`qcc` and `q++` stop with "You don't have a valid license for this product" in a
container that has the SDP but no activated licence. The licence is a per-user
activation that lives under `~/.qnx/` of the account that ran the QNX
activation (`license/`, `qconfig/` and `qnx_env.ini`). A new container needs
those three items in its `HOME`:

1. Activate the SDP licence once, in a container or host the licensed user
   controls, as the QNX Software Center instructs.
2. Copy `~/.qnx/license/`, `~/.qnx/qconfig/` and `~/.qnx/qnx_env.ini` into a
   directory outside the repository and outside every published artifact, laid
   out as `<home>/.qnx/license/<licence files>` (the licence files sit directly
   in `license/`, not in a second `license/license/` level), and set `HOME` to
   `<home>` for the build.
3. Before a long build, compile one file: `q++ -Vgcc_ntoaarch64le t.cpp -o t`.
   A licence problem shows within a second here and after the host-tools stage
   (about 40 minutes) otherwise.
4. Delete the copy when the build is done.

The files stay out of git, logs, receipts and hashes. A receipt records only
that the licence was supplied from an existing activated container and the
result of the one-file compile. Whether a given licence permits this copy is
the licence holder's decision.

## Qt module posture

ADR-0011 records module terms. The following stay outside the selected
LGPL-compatible core; adding them requires a compatible GPL product decision
or an independently chosen commercial route:

- `Qt Virtual Keyboard` — GPLv3-only open-source; required for on-screen
  keyboard on touchscreen targets.
- `Qt Quick 3D`, `Qt Graphs`, `Qt Lottie Animation`, `Qt Quick Timeline`,
  `Qt Quick 3D Physics`, `Qt Canvas Painter`, `Qt Qml Compiler`, `Qt HTTP Server`,
  `Qt MQTT`, `Qt OPC UA` — all GPLv3-only in the open-source edition.

Check every selected module against the pinned source notices; do not infer
terms for uninspected modules.

## Open-source Qt packaging

The owner selected the open-source Qt route in
[ADR-0013](adr/0013-open-source-qt.md). A paid Qt subscription is not a platform
prerequisite. Marathon uses the Linux/Wayland target; QNX uses its own toolchain
and runtime. Keep those target and artifact records separate.

Proceed with eligible public Qt sources and record the exact source channel,
tag/hash, module/QPA license files and built library/plugin closure. Include
the notices, corresponding source and library replacement/relinking materials
required by the selected terms. The existing LGPL-compatible module subset
stays in place; optional GPL-only modules need an explicit compatible product
choice. A commercial Qt subscription is one optional route, not the default
action or an approval stop for open-source development.

Qt's [general licensing page](https://doc.qt.io/qt-6/licensing.html) documents
the open-source option; [the LGPL terms](https://doc.qt.io/qt-6/lgpl.html) describe
the associated conditions. The [QNX commercial product page](https://doc.qt.io/qt-6/qnx.html)
does not replace the per-file/source audit for the selected open-source build.

### Public-source Qt 6.12.0 for QNX (2026-11-12)

The first public-source build is recorded in
[the Pi 400 public Qt receipt](evidence/pi400-public-qt-2026-11-12-b51b49c.md),
with every runtime file's SHA-256 in
[the closure manifest](evidence/qt-public-runtime-closure-2026-11-12-b51b49c.json).

- **Source:** `qt-everywhere-src-6.12.0.tar.xz` from
  `download.qt.io/official_releases/qt/6.12/6.12.0/single/`, SHA-256
  `98ff4f44bac6ec3e1e62ee2a4316ae0e3d15badb015d753cc0268a20db52f165`, MD5
  `ac677cc64158740f257fd37a5b4c5ffb`. No 6.12.1 was published on 2026-11-12.
  The three published qtbase 6.12 security diffs (`CVE-2026-116337` 0001 and
  0002, `CVE-2026-105924`) are applied to `src/` before building. A fourth,
  `CVE-2026-105943-qtbase-6.12.diff` (SHA-256
  `dd22629ce948cf0a900421323cca331907180242a9b51c3fd75b25c75f068099`), was
  published on 2026-11-13 and is not applied: it changes only code under
  `QT_CONFIG(sspi)` (Windows SSPI), and this configuration has
  `FEATURE_sspi=OFF`. Check `download.qt.io/official_releases/qt/6.12/` again
  before each release; the recheck on 2026-11-21 is in
  [the distribution receipt](evidence/distribution-2026-11-21/README.md).
- **Modules:** qtbase (Core, Gui, Network, OpenGL), qtdeclarative (Qml,
  QmlMeta, QmlModels, QmlWorkerScript, Quick, QuickShapes) and the QNX QPA
  plugin `plugins/platforms/libqqnx.so`, plus the QtQml, Models, WorkerScript,
  QtQuick and Shapes QML plugins. qtshadertools is a host build tool only.
  This is the evaluation build's subset; nothing was added.
- **Terms:** the audit covers every file the compiler read, headers and
  `#include`d sources included. Every Qt module file offers `LGPL-3.0-only`
  and no file is GPL-only. Bundled third-party code (20 `3rdparty`
  components plus attributed code inside Qt sources) is permissive, public
  domain, CC0, Apache-2.0 (emoji-segmenter, BLAKE2 option), MPL-2.0 data
  (Public Suffix List) or, for FreeType, `FTL OR GPL-2.0-only` with the FTL
  taken. The receipt lists each component.
- **Optimisation:** `-O2`, per [ADR-0017](adr/0017-qt-qnx-optimization-level.md).
  The 2026-11-12 build passed `-optimize-size`, which in Qt 6.12.0 gives qcc
  no `-O` flag at all, so its libraries are unoptimised. `configure-qnx.sh`
  now drops that option and fails unless the Release flags contain `-O2`. The
  qualified runtime hash, and every runner or package that includes Qt, must
  come from a build made with `-O2`; the first 2026-11-12 hashes (tarball
  `64afc468…`) do not qualify. The `-O2` rebuild, with both QNX plugin
  patches, is recorded in
  [the -O2 receipt](evidence/pi400-public-qt-o2-2026-11-12-a79e16a.md): runtime
  tarball `452bb9fb7e9c2e7b5520a620655fd9b14963a662498d0ab4f3c58c62be94189e`,
  `SHA256SUMS` `edddf6bdfef37f33ae1c7f83ad667305276c67751d6322b6abbbdff163637185`,
  rebuilt on 2026-11-13 because PR #141 changed `qtbase-qnx-resize-swap.patch`
  (only `libqqnx.so` and `manifest.json` differ from the superseded
  `9ead47f4…`/`17319f43…` runtime), per-file hashes in
  [its closure manifest](evidence/qt-public-runtime-closure-o2-2026-11-12-a79e16a.json).
  That is the runtime hash runners and packages build on. QtCore and QtGui
  compile at `-O3`, which Qt applies to those two modules whenever
  `optimize_size` is off. On the Pi 400 only the component gallery app has run
  on it; the first receipt's hello world, Nitro and Pressable runs have not
  been repeated, and no release gate depends on this hash yet.
- **Recipes:** [`scripts/qt-public/`](../scripts/qt-public/) holds the
  extract, patch, host-tool and QNX configure scripts, the toolchain file,
  the runtime staging script that checks the `DT_NEEDED` closure, the SPDX
  audit and the device launchers. Its [README](../scripts/qt-public/README.md)
  gives the expected container layout and run order.

#### Material to ship with a runtime built this way

Per [Qt's LGPL page](https://doc.qt.io/qt-6/lgpl.html) and LGPL-3.0, a package
that includes these Qt libraries carries:

1. **Notices:** the staged `licenses/` tree (LGPL-3.0-only and GPL texts from
   each module's `LICENSES/`, every bundled third-party LICENSE, COPYING,
   LICENCE and FreeType `FTL.TXT` file, and the license files named by the
   `qt_attribution.json` entries the audit found), plus
   `licenses/THIRD_PARTY_ATTRIBUTIONS.txt`. That file names each bundled
   component with its copyright line and SPDX id, which covers components
   that ship no license file of their own, such as emoji-segmenter
   (Apache-2.0, Copyright 2019 Google LLC), MD4, MD5, SipHash, SHA-1 and the
   Unicode data. Add a statement that the application uses Qt under
   LGPL-3.0.
2. **FreeType credit:** the FTL requires this line in the product's
   documentation, not only in the license directory: "Portions of this
   software are copyright © 2025 The FreeType Project (https://freetype.org).
   All rights reserved." The year is the one in bundled FreeType 2.14.3's
   `include/freetype/freetype.h` (`1996-2025`); update it with FreeType.
3. **Corresponding source:** the exact archive above, identified by URL and
   checksum, the three security diffs with their checksums, and the scripts in
   `scripts/qt-public/`. If the package is distributed, offer that source from
   the same place or with a written offer, as GPL-3.0 section 6 requires for
   the library's object code (LGPL-3.0 incorporates the GPL). Relying on a
   third-party mirror requires that mirror to keep serving that source.
4. **Library replacement:** Qt is linked as shared libraries
   (`libQt6*.so.6`), so a user can rebuild Qt from the source above with the
   same configure line and put the result on `LD_LIBRARY_PATH`, or replace the
   files in the runtime directory. The Pi 400 receipt shows this path working:
   application binaries linked against the evaluation libraries ran
   unchanged on the public-source libraries.
   Shipped Qt libraries, plugins and application binaries must not carry a
   build-host `DT_RPATH`. Qt libraries and plugins built before 2026-11-22 did:
   all 16 ELF files in the staged 2026-11-12 `-O2` runtime had one
   (`/home/qnxbuild/qt-6.12.0-public/qnx-build/qtbase/lib`;
   `libQt6Core` had 23 empty entries, which mean the current directory), and
   the RN executable had
   `/home/qnxbuild/qt-6.12.0-public/qnx-build/qtbase/lib:/home/qnxbuild/qt-6.12.0-public/svg-qnx/lib:/home/qnxbuild/hermes-qnx-full/lib:`.
   QNX's loader searches `DT_RPATH` before `LD_LIBRARY_PATH`. On the QNX VM a
   probe whose build-host directory exists loaded that directory's library and
   ignored the one on `LD_LIBRARY_PATH`
   ([probe](evidence/distribution-2026-11-21/vm/rpath-probe.txt)). On the Pi
   the replacement worked only because those directories do not exist there.
   `$ORIGIN` does not fix this: QNX 8.0.5's loader does not expand it (same
   probe, the loader tries the literal `$ORIGIN/lib/libfoo.so.1`). A
   `DT_RUNPATH` that names the install directory is searched after
   `LD_LIBRARY_PATH`, so a user's library on `LD_LIBRARY_PATH` or a file copied
   over the one in the runtime directory decides which Qt is loaded.
   **The scripts now build that way** (2026-11-22,
   [receipt](evidence/distribution-2026-11-22/README.md)): the Qt build and the
   app link use `CMAKE_BUILD_WITH_INSTALL_RPATH=ON` and `-Wl,--enable-new-dtags`,
   so all 26 libraries and plugins and the playground app carry
   `DT_RUNPATH` `/data/qt612-public/lib` and no `DT_RPATH`, and a replacement
   `libQt6Svg.so.6` on `LD_LIBRARY_PATH` was loaded on the QNX VM. Check a
   staged runtime with
   [`verify-closure.py`](../scripts/qt-public/verify-closure.py) and
   `normalize-rpath.py --check`
   ([`normalize-rpath.py`](../scripts/qt-public/normalize-rpath.py) still
   rewrites a runtime built from older scripts). For a locked-down device
   ("User Product" under LGPL-3.0 section 4e and GPL-3.0 section 6), the
   installation information needed to run a modified library must also be
   supplied.

Keep the runtime package and every runner archive free of QNX SDP files (sysroot, headers,
`libscreen`, `libEGL`, `libc++` and other system libraries from the board),
the Pi 400 Mesa/libdrm overlay under `/data/pi400-graphics-compat` (QNX
Software Center payloads), evaluation artifacts and account or license
material. The closure manifest lists those QNX libraries as dependencies
only. Redistributing any QNX SDP or target-image file is out of scope until the
owner has checked QNX's licence terms for it; nothing in this repository is a
reading of those terms. [ADR-0018](adr/0018-runner-hosting-and-sdp-boundary.md)
records how `rnqnx runner fetch` enforces this.

A draft written source offer is in [docs/distribution/source-offer.md](distribution/source-offer.md),
`scripts/qt-public/make-source-bundle.sh` assembles the Corresponding Source bundle, and
[release-units.json](releases/release-units.json) defines the release units. None is
published. The owner has to review the offer and fill in its contact line first.

No package has been produced yet. The public runtime currently exists only as
a local build output and the board copies under the test user's home
(`qt612-public` for the first build, `qt612-public-o2` for the `-O2` build).

## Qt Multimedia add-on and FFmpeg (2026-11-13)

`scripts/qt-media/` builds an optional add-on in its own directory
(`/data/home/qnxuser/qt612-media`); the Qt core runtime is unchanged.

| Component     | Version and source                                                                                             | SHA-256                                                            | Licence                                                                                                                                                                |
| ------------- | -------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------ | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Qt Multimedia | 6.12.0, `download.qt.io/official_releases/qt/6.12/6.12.0/submodules/qtmultimedia-everywhere-src-6.12.0.tar.xz` | `3143f53b64257ba2a0685c940f5dce476c75871ff86b516de45cfd54ea93a62d` | LGPL-3.0-only OR GPL-2.0-only OR GPL-3.0-only (as Qt core, ADR-0013)                                                                                                   |
| FFmpeg        | 8.0, `ffmpeg.org/releases/ffmpeg-8.0.tar.xz`                                                                   | `b2751fccb6cc4c77708113cd78b561059b6fa904b24162fa0be2d60273d27b8e` | LGPL-3.0-or-later with OpenSSL 3 (Apache-2.0) for https, built with `--enable-version3`; the first build without OpenSSL reported `License: LGPL version 2.1 or later` |

FFmpeg is configured with `--disable-gpl --disable-nonfree --enable-version3
--enable-openssl --disable-autodetect`, no external codec libraries (the SDP's
OpenSSL 3 is linked for https), shared libraries only, and
a fixed decoder list (H.264, VP8, VP9, MPEG-4, MJPEG, AAC, MP3, Opus, Vorbis,
FLAC, PCM). The shared libraries are replaceable: an app that ships them must
ship the FFmpeg and Qt Multimedia source references above, the LGPL texts, and
the build scripts, so a user can rebuild and substitute them. Patent licences
for H.264 and AAC are the shipper's concern and are not addressed here. The
Pi image's own FFmpeg (GPL, `--enable-gpl --enable-version3`, no H.264 decoder)
is not used. `libQt6Concurrent`, built from the existing Qt tree, ships in the
same directory. Per-file hashes: `docs/evidence/media/SHA256SUMS.txt`.

## Pi 400 evaluation authorization (2026-11-06)

The owner requested the free ten-day Qt evaluation. The signed-in commercial
Qt portal was inspected and showed **Qt for Device Creation Enterprise,
Evaluation, Active**, expiring **17 November 2026**. This records a temporary
evaluation basis for the private Pi 400 bring-up, not a production or
redistribution authorization for those artifacts.
[ADR-0013](adr/0013-open-source-qt.md) selects the separate open-source Qt path.

The licensed account Downloads page supplied Qt **6.12.0 LTS**, full-framework
UNIX source archive `qt-everywhere-src-6.12.0.tar.xz`, SHA-256
`98ff4f44bac6ec3e1e62ee2a4316ae0e3d15badb015d753cc0268a20db52f165`.
Its top-level `.tag` is `ef25002ed292b132d1ed3246bfcee1d24a9cd966`.
The archive also matches the portal-provided `md5sums-6.12.0` value
`ac677cc64158740f257fd37a5b4c5ffb`. These are integrity checks, not an
independently verified vendor signature. Account identifiers, license numbers, credentials, and licensed
source are excluded from the repository.

Only qtbase (Core, Gui, Network), qtdeclarative (Qml, Quick), and qtshadertools
(matching host shader tools) are selected for this experiment. Their exact
source notices, QNX support, built dependencies, and deployment files must be
checked before the target runtime is accepted. Other optional modules remain
excluded. The evaluation does not accept this ADR's broader module matrix or
authorize release packaging. The expiry applies to these evaluation artifacts; it does not expire
independently obtained open-source Qt.

Sources: [Qt account licenses](https://account.qt.io/s/),
[Device Creation tiers](https://www.qt.io/development/qt-framework/target-devices),
[Qt for QNX](https://doc.qt.io/qt-6/qnx.html).

### Evaluation deployment subset

ADR-0011's restricted evaluation decision also records QmlMeta, Qml Models,
Qml WorkerScript and Quick Shapes, required by the existing Qt Quick runner.
The source headers were checked against the acquired 6.12.0 archive. Only
selected build targets and their actual runtime closure will be deployed;
Quick Controls, Quick Layouts, Widgets and other optional modules remain
outside this application deployment. Binary size, target build time and
rendered-window proof remain pending.

## npm packages

`@rn-qnx` is provisional. Do not publish until the owner supplies the real npm
organization, package ownership, provenance/authentication policy, and
CODEOWNERS identities. Per-package changelogs, automated versioning and npm
publishing are not set up; [CONTRIBUTING.md](../CONTRIBUTING.md#releases) lists
the release tooling that exists today.

## Release evidence

A release claiming QNX support requires, at minimum:

1. frozen dependency/source identities;
2. a licensed qcc cross-build on the supported host;
3. execution of the phase acceptance binary/app on the named QNX target;
4. cited installed/pinned native seams;
5. generated Nitrogen output when a HybridObject spec changes;
6. updated support/gap tables and an honest list of unimplemented capabilities.

### Observed OpenGL runtime dependency

The 6.12.0 QNX build also produces Qt OpenGL from qtbase, required by the
selected Quick rendering path. It is included in this restricted private
evaluation runtime. `qtbase/src/opengl/qopenglshaderprogram.cpp` offers
`LicenseRef-Qt-Commercial` alongside LGPLv3/GPL alternatives. The built QNX QPA
plugin is `plugins/platforms/libqqnx.so`; QML plugin filenames and the shared
library closure were inspected from the built artifacts, rather than assumed.

## Expo run modes

An Expo app reaches a QNX board or a desktop host in one of three ways. All
three use the same `native-app.json` from `rnqnx project prepare-native`.

| Mode                        | What runs                                                                   | Needs the SDP | Status on this branch                                                                                                                                                  |
| --------------------------- | --------------------------------------------------------------------------- | ------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Prebuilt development runner | A published native host for one exact SDP + Qt + React Native set           | No (host)     | `rnqnx runner pack` builds the archive and manifest; `runner fetch` downloads and verifies it; `project run --runtime` checks it against the app; nothing is published |
| Custom development build    | A native host built from this checkout with the app's native modules linked | Yes (QNX)     | Not a separate command yet; `rnqnx project build-native` is the build path                                                                                             |
| Standalone package          | The app executable plus its staged bundle (`.hbc` on QNX)                   | Yes (QNX)     | `rnqnx project build-native`; device launch not run                                                                                                                    |

The three modes, what each needs, and how to choose between them are in
[Runner tiers](getting-started/runner-tiers.md).

### Runner manifest format

`rnqnx runner fetch` reads a JSON manifest with schema
`rnqnx-runner-manifest/v1`:

```json
{
  "schema": "rnqnx-runner-manifest/v1",
  "publishedAt": "2026-11-12T00:00:00Z",
  "runners": [
    {
      "id": "qnx-pi400-dev-0.1.0",
      "target": "qnx-aarch64-pi400",
      "kind": "development",
      "versions": {
        "reactNativeQnx": "0.1.0",
        "reactNative": "0.88.2",
        "hermes": "<version>",
        "qt": "6.12.0",
        "sdp": "8.0.5"
      },
      "url": "runners/qnx-pi400-dev-0.1.0.tar.gz",
      "sha256": "<64 lowercase hex>",
      "size": 123456789,
      "format": "tar.gz",
      "targetLibraries": ["libc.so.6", "libc++.so.2", "libscreen.so.1", "libEGL.so.1"]
    }
  ]
}
```

- `target` is one of `qnx-aarch64-pi400`, `macos-arm64`, `macos-x86_64`,
  `linux-x86_64`, `linux-aarch64`. Host runners set `versions.sdp` to `null`;
  QNX runners must name the SDP, and `fetch` for a QNX target requires
  `--sdp <version>`.
- The client picks the single `development` entry whose target and all five
  versions match exactly. A near miss fails and lists the published entries
  for that target, then points at `rnqnx project build-native`.
- QNX entries must list `targetLibraries`, the QNX libraries the runner loads
  from the board. Host entries may omit it.
- `url` may be relative to the manifest. Manifests and archives must use
  `https`; plain `http` is accepted only for loopback test servers. URLs with
  credentials are refused. Redirects are refused except from a GitHub Release
  download path on `github.com` to another such path or to an https
  `githubusercontent.com` host (ADR-0018).
- The archive is streamed to a temporary file, checked against `size` and
  `sha256`, and only then renamed into
  `$XDG_CACHE_HOME/rnqnx/runners/<sha256>/` (default `~/.cache`). A mismatch
  deletes the download. A cached archive is re-hashed before reuse.
- After the hash check, `fetch` lists the archive without extracting it. It
  refuses absolute or `..` paths, and for QNX targets any file named like a
  QNX SDP or target-image library (`QNX_SDP_FILE_PATTERNS` in `runner.mjs`)
  or listed in `targetLibraries`.
- `fetch --target-libs <file>` checks `targetLibraries` against a listing made
  on the board with `ls -1 /usr/lib /lib /proc/boot`. Without it the output
  reports `targetLibrariesChecked: false`.
- Requests ask for `accept-encoding: identity`; a compressed response is
  refused, so `content-length` is the archive size. The manifest is read with
  a 1 MiB byte counter. A download that receives no data for 30 seconds is
  abandoned.
- `fetch` does not unpack, install or launch the runner and does not contact
  a device.

Limitation: apart from GitHub Release downloads, the client refuses every
redirect (any 3xx), so other hosts must serve the manifest and archives at
their final URLs.

`tests/js/qnx-runner-manifest.test.mjs` covers the format and client against a
local fixture server with synthetic archives.

### Runner runtime descriptor

A runner is compared with an app on three values: the React Native version, the
Hermes bytecode version and the Nitro ABI. The runner states them in
`rnqnx-runtime.json`, a file at the top of its archive, and in the manifest
entry's `runtime` object (which carries the same three fields without the
identity fields). `rnqnx runner pack` writes both from the same values.

```json
{
  "schema": "rnqnx-runtime/v1",
  "runnerId": "macos-arm64-dev-0.1.0",
  "target": "macos-arm64",
  "versions": {
    "reactNativeQnx": "0.1.0",
    "reactNative": "0.88.2",
    "hermes": "hermes-v260318099.0.5",
    "qt": "6.12.0",
    "sdp": null
  },
  "hermesBytecodeVersion": 99,
  "nitroAbi": "1.0.0-nightly.145.g8bde43445887",
  "builtins": {
    "nitroModules": [{ "package": "name", "version": "1.0.0" }],
    "expoModules": [],
    "fabricComponents": []
  }
}
```

- Only `hermesBytecodeVersion` is measured. `reactNative`, `nitroAbi`, the other
  versions and `builtins` are asserted by whoever runs `pack`; nothing ties them
  to the files in the stage. The maintainer who packs a runner is responsible
  for them, and the release notes name the commit and lockfile it was built from.
- `hermesBytecodeVersion` is measured: `pack` compiles an empty file with the
  runner's own `hermesc` and reads the 32-bit version after the 8-byte magic
  of the `.hbc` header. The app's value comes from the header of its bundle
  the same way. A JavaScript source bundle has no bytecode version; the check
  reports it as not checked.
- `nitroAbi` is the exact Nitro runtime version string. Nitro 1.x is an alpha
  with no ABI promise (AGENTS.md), so the version is the ABI identity. The
  app's value is the installed `nitro-core`, else `react-native-nitro-modules`;
  an app with neither is reported as not checked.
- `builtins` lists the Nitro modules, Expo modules and Fabric component
  packages the runner links, each with its exact version. `rnqnx analyze`
  uses it.
- The archive's `rnqnx-runtime.json` is added by `pack`; a stage that already
  holds one is refused. `pack` never overwrites an existing archive or manifest.
- The archive hash is stable for one stage, one Node version and one zlib
  build: entries are sorted and owner and time fields are zero, but file modes
  (masked to 0755) and zlib output come from the machine that packs.
- The check runs twice. On the development host, in the launch step of
  `rnqnx project run --runtime`, before the bundle is copied. That command
  also writes `build/<platform>/rnqnx-app.json` (the modules, React Native
  version and Nitro ABI the app needs). The native runner reads that file and
  this one from its own directory and refuses the app before any JavaScript
  runs when a module is missing or at another version, or React Native, Nitro
  or Hermes bytecode differ. Contract and states:
  [S6 native runner preflight](nitro/API_CONTRACTS.md#s6-native-runner-preflight-internal-no-javascript-api).
- Not done: the dedicated preflight screen (copy-command button, close button;
  gate item G4), a source signature so a same-version native edit is detected
  (A2), a custom development build that writes its own `rnqnx-runtime.json`
  (A1; until then a build without that file is not checked), and the
  copy of `rnqnx-app.json` to the board (`project run` stops at `deploy`).
  No run on a device or the VM has exercised the native check yet.

Commands:

```bash
rnqnx analyze --project . --runtime <rnqnx-runtime.json>
rnqnx runner check --runtime <rnqnx-runtime.json> --project . --bundle build/qnx/app.bundle.hbc
rnqnx runner pack --stage <dir> --out <dir> --id <id> --target <target> --hermesc <path> \
  --hermes <v> --qt <v> --sdp <v>|none --builtins <json> [--target-libs <file>] \
  (--published-at <ISO date> | SOURCE_DATE_EPOCH=<seconds>)
```

`runner pack` writes three files into `--out` and refuses to overwrite any of them:
`<id>.tar.gz`, `rnqnx-runner-manifest.json` (one entry, with the archive's `sha256`
and `size`) and `rnqnx-runtime.json` (the same bytes that sit inside the archive).
The output is reproducible. Tar entries are sorted with zero owner and time fields,
gzip carries no timestamp, every JSON file has sorted keys, and `targetLibraries`
is sorted. The only time value is the manifest's `publishedAt`, which comes from
`--published-at` or `SOURCE_DATE_EPOCH` and never from the clock. Without one of
them the command stops. Running it twice on the same stage and inputs gives
byte-identical files. Publishing the result is a separate, owner-approved step:
[Publish a runner release](releases/publish-runner-release.md).

### Runner publication (ADR-0018)

The owner delegated the open runner items; [ADR-0018](adr/0018-runner-hosting-and-sdp-boundary.md)
records the decision.

- **Host:** GitHub Releases of `mikevocalz/react-native-qnx`. The manifest is
  the release asset `rnqnx-runner-manifest.json`. After the first runner is
  published, the default for `RNQNX_RUNNER_MANIFEST` becomes
  `https://github.com/mikevocalz/react-native-qnx/releases/latest/download/rnqnx-runner-manifest.json`.
  Until then no default exists and `fetch` says so.
- **Signing:** per-archive SHA-256 in the manifest (checked by `fetch`), a
  `SHA256SUMS` release asset, and GitHub artifact attestations for the archive
  and manifest from `.github/workflows/runner-release.yml`. Check one with
  `gh attestation verify <file> --repo mikevocalz/react-native-qnx`. The
  attestation names the publishing workflow and commit, not the machine that
  compiled the archive; each release names the source commit, lockfile hash
  and Qt runtime hash it was built from.
- **QNX SDP files:** none in any runner archive. The archive holds
  project-built binaries, the public-source Qt runtime from an `-O2` build
  (ADR-0017) and the Qt/LGPL material listed above. The developer's own
  licensed SDP and target image supply the QNX libraries. Redistributing SDP
  files is out of scope until QNX's terms have been checked.
- **Real archives:** still to be built. ADR-0018 lists the release steps.
