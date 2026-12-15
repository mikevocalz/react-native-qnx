# Qt Multimedia add-on for QNX aarch64le

This optional runtime uses public Qt Multimedia 6.12.0 and shared FFmpeg 8.0
with OpenSSL and LGPL 3.0 or later features. It uses the same Qt 6.12.0 build
tree as the core runtime. Keep the add-on separate from the board's Qt tree.
Run these commands inside the Linux SDP container after building public Qt.

```sh
export JOBS=2
bash scripts/qt-media/build-ffmpeg.sh
bash scripts/qt-media/build-qtmultimedia.sh
bash scripts/qt-media/stage-media-runtime.sh
```

Set the build tree and toolchain paths in the environment as described by
[layout.sh](layout.sh). The second script builds Concurrent in the Qt build
tree, disables the example snippets that require Qt Widgets and builds only
the two libraries and plugins needed for inline video. Its CMake edit applies
to the extracted Qt Multimedia source under `MEDIA_ROOT`.

The last step collects eight pinned libraries, relative loader links, the
FFmpeg plugin and four QML files. It removes build-tree search paths and
checks FFmpeg symbol dependencies using the SDP nm tool. It writes `SHA256SUMS` in the new
`$MEDIA_ROOT/runtime` directory. Pass a different empty destination **path**
for another run. Existing directories are refused. Copy the resulting tree
with symlinks intact to a dedicated directory on an authorized board and
run `sha256sum -c SHA256SUMS` there. The default directory on the board is
`/data/home/qnxuser/qt612-media`. This staging step excludes the probe, core
Qt and development files. It does not prepare notices or grant redistribution
rights. See [packaging](../../docs/packaging.md).

Build with `rnqnx project build-native --qt-video` or use the same option on
`project run`. Set `Qt6Multimedia_ROOT` to the host-side `qtmm-build` path
when configuring CMake. Regenerate the app's guarded launcher from the QNX
template. For a manual board launch use
`RNQNX_MEDIA_ROOT=/absolute/add-on/path ./run-media-app.sh /absolute/app/path`.
The wrapper delegates to the application's own `run-app.sh` and the same
one-instance check as a normal app launch. No boot settings change.

See [media setup and checks](../../docs/getting-started/media.md) for the
sound service, target limits and playback evidence.
