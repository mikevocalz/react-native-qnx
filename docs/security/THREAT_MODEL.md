# Threat model

What an attacker could do to an app built on React Native QNX, what stops it
today and what does not. Checked against `6efaed3f` on 2026-12-23 by reading
the source and records linked here. Nothing was run on QNX for it.

It follows [Shostack's four questions](https://github.com/adamshostack/4QuestionFrame):
what are we working on, what can go wrong, what are we doing about it, and did
we do a good job.

## Scope

This repository supplies the runtime, the build tools and prebuilt runners. It
is one process, with the app's JavaScript inside it. It does not supply the
QNX kernel, the board image, secure boot or updates: whoever builds the image
owns those, and [QNX's integrator guide](https://qnx.com/developers/docs/8.0/com.qnx.doc.security.system/topic/manual/about.html)
covers them. On the Marathon target, the shell's own
[security model](https://github.com/mikevocalz/Marathon-Shell/blob/main/docs/SECURITY_MODEL.md)
applies.

**Trusted:** the app's own JavaScript and native modules, the board image, and
the developer's machine. **Not trusted:** anything from the network, files the
app is given, other processes on the board, and npm packages until reviewed.

There is no wall between the app's JavaScript and the runtime. Code that runs
in Hermes can do whatever the process's user can, so a malicious npm package is
as dangerous as a malicious app.

## What can go wrong

Ordered by what to fix first: how easily it is reached, then how much it gives.

| #   | Attack                                                                      | What stops it today                                                                                                                                                                                                                                  | What does not                                                                                                                                                                                                                                                                                                                         |
| --- | --------------------------------------------------------------------------- | ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Q1  | A bug in the app is used to take over more of the board                     | The app runs as an ordinary user, asks for no `procmgr` ability and opens no device node itself ([ADR-0028](../adr/0028-device-access-safety.md))                                                                                                    | No QNX security policy exists for the runner, and no test shows an operation being refused (row E2 of [hardening coverage](../v1/hardening-coverage.md))                                                                                                                                                                              |
| Q2  | A crafted image, SVG or shader corrupts memory                              | Images stop at 16 MiB encoded and 16 M pixels, SVGs at 512 elements and 32 levels. The SVG renderer's host tests run under ASan and UBSan                                                                                                            | No fuzz target. Dawn and Tint, which compile shaders, are built by the clang toolchain in Q3                                                                                                                                                                                                                                          |
| Q3  | A memory bug is easier to exploit because a binary lacks standard hardening | qcc/q++ link with PIE, `-z relro -z now` and `-fstack-protector-strong` by default; the toolchains name the stack protector too and add `-D_FORTIFY_SOURCE=2` to optimized qcc builds; the QNX cross-build gates each executable through `qchecksec` | `check-qnx-binary-hardening.sh` fails on missing full RELRO, canary, PIE, NX, or on any RPATH/RUNPATH, and a CI test proves it. qchecksec cannot see FORTIFY in qcc output, so FORTIFY is recorded, not enforced. The clang compile lane has no FORTIFY. The gate covers the G0 probe and playground only, not every shipped library. |
| Q4  | Someone on the network changes what the app loads                           | TLS certificates are verified; an image redirect from HTTPS to HTTP is refused, and headers are dropped when a redirect changes host (`QtImageFetcher.cpp`, `QtWebSocketTransport.cpp`)                                                              | An app can use `http://` and `ws://` to any host. There is no allow-list and no switch to forbid cleartext                                                                                                                                                                                                                            |
| Q5  | Someone on the developer's network feeds code to a development build        | The development client is off by default and a release build contains none of it (`RNQNX_ENABLE_DEV_SUPPORT`)                                                                                                                                        | It runs whatever its Metro address returns, over plain HTTP. `project start` listens on every interface, so the network can also read the app's source                                                                                                                                                                                |
| Q6  | The app is steered into showing a file it should not                        | The path must decode as an image and be under 16 MiB                                                                                                                                                                                                 | `Image` accepts any absolute path the process user can read. An app that puts outside text into `source.uri` passes that on                                                                                                                                                                                                           |
| Q7  | A prebuilt runner is swapped                                                | `runner fetch` checks size and SHA-256, follows redirects only within GitHub's hosts, and runners carry a GitHub attestation ([ADR-0018](../adr/0018-runner-hosting-and-sdp-boundary.md))                                                            | The hash comes from the same release as the file, and `fetch` does not check the attestation. The attestation names the workflow that published the file, not the machine that built it                                                                                                                                               |
| Q8  | A pull request runs code on the machine holding the QNX SDP                 | The self-hosted jobs run only for the owner, on `main` or `release/*`, never for a pull request, and the runner's own hook checks again ([QNX lanes](../ci/qnx-vm-lane.md))                                                                          | Jobs run as the maintainer's own macOS user, so code on those branches can read that user's files. A separate account is suggested but not set up                                                                                                                                                                                     |
| Q9  | An npm dependency turns hostile or vulnerable                               | Frozen lockfile, `pnpm audit:dependencies`, OSV over every lockfile, a 7-day wait on Dependabot updates                                                                                                                                              | Native sources fetched by CMake and scripts (Hermes, Qt, Dawn) are in no lockfile, so no check compares them with advisories                                                                                                                                                                                                          |
| Q10 | An app on Marathon acts beyond its permissions                              | Marathon's own sandbox, once the app is packaged for it                                                                                                                                                                                              | The Linux host asks for no Marathon permission and has no managed package yet ([architecture](../marathon/ARCHITECTURE.md))                                                                                                                                                                                                           |

Not assessed: the window manager in `tools/qnx-winmgr`, the Rabbit R1 work, and
third-party native modules.

## What to do next

Each remaining item is a separate implementation or target-integration task. A
device result must identify the board and firmware that produced it.

1. **Q1 — process isolation:** generate a QNX security policy for the playground
   with `secpolgenerate`, reduce it to the abilities actually used, and add a
   negative test proving a forbidden operation is denied. Production policy
   and POSIX ACLs remain board-image responsibilities.
2. **Q2 — parser resilience:** add libFuzzer targets for image decoding and SVG
   validation, plus bounded Dawn/Tint shader-input fuzzing. Run host fuzzers
   under ASan/UBSan and preserve crashing corpus cases.
3. **Q4/Q5 — network and development:** add production cleartext denial and
   optional host allow-lists; make Metro bind to localhost by default, with
   explicit authenticated/encrypted remote-development opt-in.
4. **Q6 — file boundaries:** constrain file-backed assets to app-owned roots or
   explicit user-granted URIs, canonicalize paths, and test traversal/symlink
   escapes and denied access.
5. **Q7/Q9 — supply chain:** verify runner attestations during fetch, generate
   an SBOM covering npm plus CMake-fetched Hermes, Qt, Dawn and Tint sources,
   and monitor advisories for every shipped component.
6. **Q8 — build isolation:** move the licensed SDP build to a dedicated
   least-privilege account with ephemeral workspaces; do not run untrusted PR
   code on the licensed runner.
7. **Q3 — binary proof:** run the new `qchecksec` gate with licensed SDP 8.0.5
   for all release executables and shared libraries on each supported ABI;
   verify Dawn/Tint linkage and evaluate PAC/BTI only where the SoC, compiler
   and ABI support them.
8. **Board image:** prove hardware-rooted secure boot, anti-rollback, signed
   updates, Pathtrust/QNX Trusted Disk where supported, encrypted sensitive
   storage, device identity, key rotation and recovery on each named target.

Do not close a gap because a document or host build exists. Close it only with
a reproducible test or signed evidence receipt from the named target.

## When to update this

In the same pull request as a change to file, network or device access, the
toolchain files, runner publishing or the self-hosted jobs. Remove a gap only
with a link to the test or receipt that closed it.
