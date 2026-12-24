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

| #   | Attack                                                                      | What stops it today                                                                                                                                                                                                                       | What does not                                                                                                                                                                                                                                                     |
| --- | --------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| Q1  | A bug in the app is used to take over more of the board                     | The app runs as an ordinary user, asks for no `procmgr` ability and opens no device node itself ([ADR-0028](../adr/0028-device-access-safety.md))                                                                                         | No QNX security policy exists for the runner, and no test shows an operation being refused (row E2 of [hardening coverage](../v1/hardening-coverage.md))                                                                                                          |
| Q2  | A crafted image, SVG or shader corrupts memory                              | Images stop at 16 MiB encoded and 16 M pixels, SVGs at 512 elements and 32 levels. The SVG renderer's host tests run under ASan and UBSan                                                                                                 | No fuzz target. Dawn and Tint, which compile shaders, are built by the clang toolchain in Q3                                                                                                                                                                      |
| Q3  | A memory bug is easier to exploit because a binary lacks standard hardening | `qcc`/`q++` defaults are supplemented with explicit stack-protector and FORTIFY flags; the QNX cross-build now gates each executable through `qchecksec` | This PR adds explicit `-fstack-protector-strong` and `-D_FORTIFY_SOURCE=2` to both QNX toolchains and checks RELRO, canary, PIE, NX, RPATH, RUNPATH and FORTIFY using QNX's `qchecksec`. The SDP-backed run is still required to prove the compiler/linker output. |
| Q4  | Someone on the network changes what the app loads                           | TLS certificates are verified; an image redirect from HTTPS to HTTP is refused, and headers are dropped when a redirect changes host (`QtImageFetcher.cpp`, `QtWebSocketTransport.cpp`)                                                   | An app can use `http://` and `ws://` to any host. There is no allow-list and no switch to forbid cleartext                                                                                                                                                        |
| Q5  | Someone on the developer's network feeds code to a development build        | The development client is off by default and a release build contains none of it (`RNQNX_ENABLE_DEV_SUPPORT`)                                                                                                                             | It runs whatever its Metro address returns, over plain HTTP. `project start` listens on every interface, so the network can also read the app's source                                                                                                            |
| Q6  | The app is steered into showing a file it should not                        | The path must decode as an image and be under 16 MiB                                                                                                                                                                                      | `Image` accepts any absolute path the process user can read. An app that puts outside text into `source.uri` passes that on                                                                                                                                       |
| Q7  | A prebuilt runner is swapped                                                | `runner fetch` checks size and SHA-256, follows redirects only within GitHub's hosts, and runners carry a GitHub attestation ([ADR-0018](../adr/0018-runner-hosting-and-sdp-boundary.md))                                                 | The hash comes from the same release as the file, and `fetch` does not check the attestation. The attestation names the workflow that published the file, not the machine that built it                                                                           |
| Q8  | A pull request runs code on the machine holding the QNX SDP                 | The self-hosted jobs run only for the owner, on `main` or `release/*`, never for a pull request, and the runner's own hook checks again ([QNX lanes](../ci/qnx-vm-lane.md))                                                               | Jobs run as the maintainer's own macOS user, so code on those branches can read that user's files. A separate account is suggested but not set up                                                                                                                 |
| Q9  | An npm dependency turns hostile or vulnerable                               | Frozen lockfile, `pnpm audit:dependencies`, OSV over every lockfile, a 7-day wait on Dependabot updates                                                                                                                                   | Native sources fetched by CMake and scripts (Hermes, Qt, Dawn) are in no lockfile, so no check compares them with advisories                                                                                                                                      |
| Q10 | An app on Marathon acts beyond its permissions                              | Marathon's own sandbox, once the app is packaged for it                                                                                                                                                                                   | The Linux host asks for no Marathon permission and has no managed package yet ([architecture](../marathon/ARCHITECTURE.md))                                                                                                                                       |

Not assessed: the window manager in `tools/qnx-winmgr`, the Rabbit R1 work, and
third-party native modules.

## What to do next

Each is its own pull request. A device result has to come from a named board.

1. **Q1:** run the playground under a policy from `secpolgenerate`, keep only
   the abilities it needs, and add one refused operation as a test. ADR-0028
   already plans this; production policy and POSIX ACLs remain board-image work.
2. **Q2:** add libFuzzer targets for image decoding and SVG validators, run
   nightly on the Linux host, and add bounded Dawn/Tint shader fuzz inputs.
3. **Q4-Q6:** add production-enforced cleartext denial, host allow-lists, app-root
   file access and localhost-only Metro defaults with explicit remote opt-in.
4. **Q7-Q9:** verify runner attestations, generate an SBOM including Hermes,
   Qt and Dawn, and isolate the self-hosted SDP runner under a dedicated account.
5. **Board image:** prove hardware-rooted secure boot, anti-rollback, signed
   updates, QNX security policies, pathtrust/QNX Trusted Disk where supported,
   least-privilege POSIX permissions/ACLs, encrypted sensitive storage, key
   rotation and protected device identity on each named target.
6. **Q3 follow-through:** run the new qchecksec gate with the licensed SDP,
   verify Dawn/Tint and both architectures, then evaluate PAC/BTI flags only
   where the selected SoC, compiler and ABI support them.
3. **Q2:** libFuzzer targets for `decodeImage` and the SVG validators, run
   nightly on the Linux host.
4. **Q7:** have `runner fetch` verify the attestation, and say so when it cannot.
5. **Q5:** make `project start` listen on localhost unless `--host` is given.
6. **Q4, Q6:** decide in an ADR whether release builds refuse cleartext and
   limit file paths to the app's own directories.
7. **Q9:** an SBOM for each runner that includes Hermes, Qt and Dawn.

## When to update this

In the same pull request as a change to file, network or device access, the
toolchain files, runner publishing or the self-hosted jobs. Remove a gap only
with a link to the test or receipt that closed it.
