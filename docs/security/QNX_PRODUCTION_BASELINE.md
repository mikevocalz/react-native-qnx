# QNX production security baseline

This repository builds the React Native QNX runtime. It does not own the QNX
kernel, board boot chain, system image, device provisioning or Marathon's
package sandbox. The runtime can enforce build-time and application-boundary
controls; the image integrator must enforce controls below the process boundary.

This checklist is an engineering target, not a claim of QNX certification or
a claim that the current Marathon image implements every control.

## Runtime and binary controls

- [x] PIE, full RELRO (`-z relro -z now`) and `-fstack-protector-strong` on
      everything qcc and q++ link. These are the wrapper's defaults in SDP 8.0.5
      (`host/linux/x86_64/etc/qcc/gcc/12.2.0/gcc_ntoaarch64le.conf` and
      `gcc_ntox86_64.conf`). `cmake/toolchains/qnx-8.0.cmake`,
      `cmake/toolchains/qnx-8.0-clang.cmake` and
      `vnext/cmake/qnx-aarch64le.toolchain.cmake` also pass
      `-fstack-protector-strong` themselves, because qcc drops that default for
      `-nostdlib` and `-ffreestanding` targets.
- [x] `-D_FORTIFY_SOURCE=2` in optimized qcc builds: Qt-linked app targets get
      it from `Qt6::Platform`, and `qnx-8.0.cmake` adds it for Release,
      RelWithDebInfo and MinSizeRel (`-DRNQNX_QNX_FORTIFY_SOURCE=OFF` turns it
      off). Debug builds do not get it, because QNX's headers ignore it at `-O0`.
- [x] No FORTIFY in the clang compile lane (`qnx-8.0-clang.cmake`, used by
      `scripts/webgpu/build-dawn-clang.sh`), enforced: the toolchain adds
      `-U_FORTIFY_SOURCE` after every target definition and stops at configure
      time if a flags variable defines `_FORTIFY_SOURCE`. Shipped Dawn builds use
      `scripts/webgpu/build-dawn.sh`, which compiles with qcc and gets FORTIFY.
      SDP 8.0.5's fortified headers cannot be used with clang 23:
  1.  `sys/compiler_gnu.h` maps `__bvap` and `__bvap_len` to
      `__builtin_va_arg_pack()` and `__builtin_va_arg_pack_len()`. Clang has
      never implemented them
      ([llvm/llvm-project#7591](https://github.com/llvm/llvm-project/issues/7591),
      open since 2010; the 2019 patches
      [D57635](https://reviews.llvm.org/D57635) were abandoned).
      `fcntl_chk.h`, `stdio_chk.h`, `wchar_chk.h`, `syslog_chk.h`,
      `mqueue_chk.h`, `semaphore_chk.h`, `sys/ioctl_chk.h` and
      `sys/neutrino_chk.h` use them and do not compile.
  2.  A header-level fix was tried and rejected. A `sys/compiler_gnu.h` wrapper
      that undefines `__bvap` when `!__has_builtin(__builtin_va_arg_pack)` and
      skips `wchar_chk.h` and `sys/neutrino_chk.h` (they use `__bvap` outside
      their `#ifdef __bvap` guard) compiles, and the output is wrong in two
      ways. In C, where the wrappers are `__gnu_inline__`, clang 23 drops every
      wrapper that calls its function through an asm label (`read`, `fgets`,
      `readlink` and the rest) without a diagnostic; only the `__builtin_*`
      string wrappers such as `memcpy` keep their check. In C++,
      `__ALWAYS_INLINE` has no `__gnu_inline__` (it is added only under
      `__GNUC_STDC_INLINE__`), so each wrapper is an inline definition of
      `strcpy` or `read` whose body calls the same symbol, and clang 23 at
      `-O2` compiles `char b[16]; strcpy(d, s); return read(fd, b, sizeof b);`
      into an unconditional `__fortify_fail_overflow_dst()` call. Forcing
      `__gnu_inline__` in C++ gives the C result. Both are partial FORTIFY
      that looks complete, or a program that aborts.
  3.  The SDP has no clang path in these headers: no `__has_builtin`,
      `pass_object_size` or `diagnose_if` use in any `*_chk.h`,
      `fortify.h` or `sys/compiler_gnu.h`. A correct clang FORTIFY needs
      either `__builtin_va_arg_pack` in clang (#7591) or QNX headers written
      for clang, in the way Bionic uses `pass_object_size` overloads.
- [x] `scripts/check-qnx-binary-hardening.sh` runs qchecksec and fails on
      anything short of full RELRO, a stack canary (or none needed), PIE (or
      DSO), NX, and no RPATH or RUNPATH. `scripts/validate-qnx-805-cross.sh`
      runs it on the two current validation executables (G0 probe and
      playground).
- [x] FORTIFY is enforced for optimized builds from the dynamic imports,
      because qchecksec reports "FORTIFY unknown" for all qcc output. At
      `_FORTIFY_SOURCE=2` QNX's `stdio_chk.h` and `wchar_chk.h` replace every
      `printf`, `fprintf`, `sprintf`, `vprintf`, `vfprintf`, `vsprintf`,
      `dprintf`, `vdprintf`, `asprintf`, `vasprintf`, `gets` and wide `*printf`
      call with its `__*_chk` form, and GCC 12 never folds those back into the
      plain names (it folds some into `puts`, `putchar`, `fputs`, `fwrite` or
      `strcpy`). `--require-fortify` fails a file that imports any of those
      plain names; `validate-qnx-805-cross.sh` passes it for Release. The
      checker prints the count of `__*_chk` imports, or that the file has no
      call it can judge. `memcpy`, `strcpy` and similar wrappers are inlined
      checks with no symbol of their own, so they cannot be seen this way.
- [x] `tests/scripts/qnx-binary-hardening.test.sh` runs in the Pi tooling
      quality workflow and proves the checker fails on each missing control and
      on qchecksec output it cannot parse.
- [x] The gate runs on every ELF file each build produces for the Pi:
      `audit-and-stage.sh` checks every file in the staged Qt runtime
      (`--tree`), `build-app-qnx.sh` checks the app and the Hermes libraries,
      and `build-websockets-qnx.sh` checks `libQt6WebSockets`, all with
      `--require-fortify`. Only the DT_RUNPATH `/data/qt612-public/lib` that
      these builds write on purpose is accepted (`--allow-runpath`). The five
      QML plugins that contain no function the stack protector instruments get
      "Canary unknown" from qchecksec; for them the checker reads the ninja
      compile commands that build each one (`--stack-protector-build`) and
      requires `-fstack-protector-strong` on every one.
- [ ] Run the same gate on the files of the final Marathon image, which this
      repository does not build.
      The image integrator can run `python3 scripts/audit-qnx-release-image.py
      --image candidate.img --root unpacked --arch aarch64 --evidence audit`
      from the QNX SDP environment. Unpack that image to an offline root with
      the approved board tools; this script does not unpack or flash it.
      It records both the image digest and the ELF inventory, but cannot
      independently prove that the supplied root came from the image. Retain
      the extraction log with the audit. An intentional absolute RUNPATH
      requires a reviewed `--allow-runpath`; unknown canary evidence fails
      pending a review of the actual build. The report covers binary hardening
      only, not boot, runtime policy, or update verification.
- [ ] Run the gate with the licensed QNX SDP 8.0.5 toolchain on AArch64 and
      x86_64; retain the complete reports as build evidence.
- [x] Dawn (qcc lane, `rnqnx_webgpu_test`), Hermes (`libhermesvmlean.so`,
      `libhermesvm.so`) and every Qt library and plugin checked one by one on
      2026-12-24 with SDP 8.0.5; all pass with `--require-fortify`. The
      bundled native modules are static code inside `rnqnx_playground_qnx`,
      which is checked as one executable.
- [ ] Evaluate PAC/BTI only after checking compiler, SoC and ABI support.
- [ ] Fuzz image decode, SVG validation and shader ingestion with bounded
      inputs; run host fuzzers under ASan/UBSan and preserve crashing corpus cases.
- [ ] Apply CPU, memory, file-descriptor and connection limits to app processes.

## QNX image and device controls

These controls must be implemented and tested by the QNX/Marathon image
integrator, not simulated in this library:

- [ ] Hardware-rooted secure boot with documented chain of trust and key
      custody; fail closed when a boot stage fails verification.
- [ ] Anti-rollback protection for bootloader, OS image and application updates.
- [ ] Signed update manifests and payloads, staged installation, recovery and
      key-rotation/revocation procedures.
- [ ] QNX security policy for every production service and app runner, generated
      from observed behavior and reduced to least privilege. Include negative tests
      proving forbidden abilities and device access are refused.
- [ ] POSIX ownership, modes and ACLs for executables, configuration, logs,
      sockets, device nodes and user data. No world-writable privileged paths.
- [ ] Pathtrust and QNX Trusted Disk for immutable trusted code/filesystems
      where the selected QNX image and storage design support them.
- [ ] Encryption for sensitive persistent data, with keys protected outside
      the application bundle and a documented recovery/rotation story.
- [ ] Unique device identity, protected private keys, trusted entropy, TLS
      certificate validation and credential rotation.
- [ ] Resource-manager and driver isolation; expose only required IPC endpoints.
- [ ] Security logging, time integrity, audit retention, crash-dump access
      controls and a coordinated vulnerability response process.

## Network, files and developer tooling

- [ ] Production policy that rejects cleartext HTTP and WebSocket traffic unless
      a narrowly scoped, documented exception is approved.
- [ ] Optional host/origin allow-lists for app networking; validate redirects
      and never forward credentials across origins.
- [ ] Restrict file-backed image/document access to app-owned directories or
      explicit user-granted URIs; canonicalize paths before checking boundaries.
- [ ] Metro/dev-support binds to localhost by default; remote access requires an
      explicit flag and authenticated, encrypted transport.
- [ ] Runner downloads verify an independently trusted signature/attestation,
      not only a hash published beside the artifact.
- [ ] Self-hosted SDP jobs use a dedicated least-privilege account, ephemeral
      workspaces and no untrusted pull-request execution.
- [ ] Generate and publish an SBOM covering npm, Hermes, Qt, Dawn/Tint and
      native source fetched by CMake; monitor advisories for all of them.

## Evidence required before calling Marathon production-hardened

For each supported board, attach:

1. Board/SoC model, firmware version, QNX SDP package provenance and image digest.
2. Secure-boot and anti-rollback verification results.
3. Effective QNX policy and POSIX/ACL audit, including denied-operation tests.
4. qchecksec output for every shipped executable and shared library (not just
   the current G0 probe and playground validation binaries).
5. Fuzz, sanitizer, dependency, SBOM and vulnerability-scan reports.
6. Update-signature, recovery and key-rotation test results.
7. Network cleartext/redirect and filesystem-boundary negative tests.
8. An independent security review with findings, owners and due dates.

A checkbox is complete only when linked to reproducible evidence from a named
target or deterministic CI job. A host build passing is not proof that the
board boot chain, QNX policy or Marathon sandbox is secure.

## References

- [QNX OS 8.0 security features](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/security_features.html)
- [QNX secure boot](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/secure_boot.html)
- [QNX qchecksec](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/q/qchecksec.html)
- [QNX Trusted Disk](https://qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.sys_arch/topic/fsys_qtd.html)
