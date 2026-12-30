# Local Marathon Linux packages

Use the [Debian preparation steps](debian-package.md) for the identity, icons, bundle and matching Linux runner. The output extension selects the packaging tool. Use a runner built for the target distribution or Flatpak runtime with all its dependencies available there. The ELF header check identifies the machine architecture only.

```sh
node scripts/package-marathon-deb.mjs "$PROJECT" "$HOST" 1.0.0 notes.deb
node scripts/package-marathon-deb.mjs "$PROJECT" "$HOST" 1.0.0 notes.rpm
RNQNX_FLATPAK_RUNTIME=org.kde.Platform/6.12 node scripts/package-marathon-deb.mjs "$PROJECT" "$HOST" 1.0.0 notes.flatpak
```

Choose an installed compatible runtime ID and branch for the actual host.
KDE Platform does not include the React Native Hermes or JSI libraries. For
a dynamically linked Hermes host, set `RNQNX_FLATPAK_NATIVE_RUNTIME` to a
trusted staging directory containing the matching build's `libhermesvm.so`,
`libjsi.so`, `Hermes-LICENSE` and `ReactNative-JSI-LICENSE`. The packager checks
ELF architecture and stages only those two libraries in `/app/lib` with their
notices. The selected Flatpak runtime must provide compatible Qt and system
libraries; the script does not copy system libraries or widen sandbox access. The example identifies the argument format only. Flatpak uses the stable application branch, Wayland and DRI. No network, home directory or host filesystem permission is granted. The application ID must have at least three components. RPM uses rpmbuild and tar. Use these unsigned artifacts for local testing. The script neither installs nor publishes them.

Run `RNQNX_REQUIRE_PACKAGERS=1 node --test tests/js/marathon-deb.test.mjs tests/js/marathon-formats.test.mjs` with dpkg-deb, rpm, rpmbuild, flatpak and ostree. The fixtures inspect package contents with an echo executable. Separately launch the actual app in Marathon to qualify Qt and runtime dependencies.

## Installed package smoke gate

The Marathon native Qt host workflow also builds the real playground bundle and
host, installs the generated RPM on the disposable Ubuntu 24.04 runner and
launches it on headless Weston. Because Ubuntu's dependency database is not RPM,
the test explicitly installs with `--nodeps` and checks the host's library
resolution with `ldd`. It is not a Fedora/RHEL dependency-resolution claim.

The same host and bundle are installed as a Flatpak using the actual
`org.kde.Platform/6.12` runtime. The run uses only the package's Wayland and DRI
permissions, checks the app identity, configure acknowledgement and rendered
Wayland buffer, captures a frame from each installed app, and uninstalls both.
The workflow records the installed runtime commit, permissions and screenshots.
ABI incompatibility is a test failure, not a reason to relax the sandbox.
These new gates are pending CI; neither is a physical MarathonOS device proof.
