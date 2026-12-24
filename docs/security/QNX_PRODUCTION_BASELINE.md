# QNX production security baseline

This repository builds the React Native QNX runtime. It does not own the QNX
kernel, board boot chain, system image, device provisioning or Marathon's
package sandbox. The runtime can enforce build-time and application-boundary
controls; the image integrator must enforce controls below the process boundary.

This checklist is an engineering target, not a claim of QNX certification or
a claim that the current Marathon image implements every control.

## Runtime and binary controls

- [x] Explicit stack-protector and FORTIFY compiler flags in both QNX toolchains.
- [x] QNX qchecksec gate wired into the SDP cross-build for the two current
      validation executables (G0 probe and playground), checking RELRO, stack
      canary, PIE, NX, RPATH/RUNPATH and FORTIFY.
- [ ] Extend the gate to every shipped executable and shared library in the
      final release image; the current validation script does not yet enumerate
      every transitive/native artifact.
- [ ] Run the gate with the licensed QNX SDP 8.0.5 toolchain on AArch64 and
      x86_64; retain the complete reports as build evidence.
- [ ] Verify Dawn, Tint, Hermes, Qt and all bundled native modules individually.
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
