# Contributing

This repository implements an out-of-tree React Native platform for QNX. Read
[`docs/handoff/CURRENT_STATE.md`](docs/handoff/CURRENT_STATE.md) and the rest of
the handoff set before starting.

## Architecture locks

- React Native New Architecture only: Fabric plus JSI. Do not add the legacy
  bridge.
- Qt Quick is the view backend. QNX Screen is the window-system layer beneath
  Qt's QPA plugin and may also support a separately documented bare-Screen
  experiment; it is not the React Native component backend.
- Yoga is the only layout authority. Qt items are absolutely positioned leaves.
- Native modules use Nitro v1 HybridObjects. The platform's own classes
  register in `packages/qnx-nitro-runtime/cpp/QnxNitroRuntime.cpp`; an app's
  Nitro packages declare their QNX build in `package.json` and are registered
  by the header `prepare-native` generates
  ([ADR-0019](docs/adr/0019-nitro-package-metadata.md)). Do not introduce
  TurboModules as the QNX module architecture.
- Hermes is the JavaScript engine and must be built from the source tag selected
  by the pinned React Native release.

## Gates and evidence

The G0 gates (SDP identity and cross-build, the device deploy loop, the
source-pinned Qt build and the built-in-item strategy) set the order for
bringing the platform up. Their records are in [the toolchain
notes](docs/toolchain.md) and ADR-0001 and ADR-0002; ADR-0002 still lists
G0-C's 1,000-item Pi benchmark as open. Since v1.0.0 (2026-12-17), release work
is held to the eleven gates in [the readiness
record](docs/releases/v1-readiness.md); `pnpm validate:v1` reviews them.

A locally prepared harness is not a passed gate. Host emulation, configuration
failure, and official documentation are useful evidence but cannot replace an
installed-header audit, a QNX cross-build, or target execution. Label host,
QNX VM and physical-board results separately.

Work that does not depend on the QNX toolchain or the target device can proceed
on the authoring host: anything verifiable against an installed header of
React Native, Yoga, Nitro, Expo, Hermes or a host Qt installation, provided its
seams are cited and its portability claims stay honest.

## Source and API discipline

- Before calling a QNX, Qt, React Native, Hermes, Yoga, Nitro, or Expo native
  symbol, cite the installed header/source file and symbol or an exact pinned
  upstream source path in the [Cited Seams ledger](docs/cited-seams.md).
- Stop when the authoritative source is unavailable or disagrees with the
  proposed API. Never infer a native API shape from another platform.
- Write the Nitro spec first. Nitrogen has no QNX target, so the repository
  does not run it and `pnpm codegen:check` rejects a `nitro.json` under
  `packages/`. Add the spec to the list in `scripts/nitro-platform-codegen.mjs`
  (`packages/qnx-nitro-runtime/specs/*.nitro.ts`), run
  `pnpm nitro:platform:generate`, and commit the generated
  `packages/qnx-nitro-runtime/cpp/generated/<Name>.binding.cpp` with the spec.
  `pnpm nitro:platform:check` and `pnpm codegen:check` (which also checks the
  window API bindings from `scripts/window-api-codegen.mjs`) fail when the
  committed output differs. The generator accepts only the types listed in
  [the Nitro API contracts](docs/nitro/API_CONTRACTS.md); do not hand-write a
  binding.
- Unsupported behavior is an explicit typed error, documented no-op, or honest
  support-table gap. Never return invented success data.
- Do not commit QNX headers, libraries, images, license material, account data,
  device credentials, private keys, or proprietary Qt deliverables.

## License headers

New source files (`.cpp`, `.h`, `.hpp`, `.c`, `.mjs`, `.js`, `.ts`, `.tsx`,
`.qml`, `.cmake`, `.py`, `.sh`) start with an SPDX header in their first ten
lines, after any shebang:

```cpp
// SPDX-License-Identifier: MIT
```

Use `#` instead of `//` in `.cmake`, `.py` and `.sh` files. `pnpm check:spdx`
checks the files added since `origin/main` (`--base <ref>` or `SPDX_BASE`
selects another base). Existing files are not required to change. Paths under
`patches/` and `docs/evidence/`, and any path with a `generated`, `vendor`,
`third_party`, `third-party`, `3rdparty` or `node_modules` directory, are
skipped, because their license is not ours to set or a generator writes them.

## Changes

- Use a Conventional Commit subject such as `feat(toolchain): add Pi probe` or
  `fix(screen): preserve errno`. Include a task identifier only when that task is
  defined in the repository.
- Keep a change focused. Include tests, generated Nitro bindings, cited native
  seams, support-table changes, and documentation with the implementation.
- Fill in the [pull request template](.github/pull_request_template.md); it is
  the report AGENTS.md requires.
- Do not claim a real QNX build or runtime result without the recorded host,
  target, command, exit status, and observable evidence.

## Dependency and release discipline

- Use exact direct dependency pins and a frozen pnpm lockfile. A version bump
  requires registry verification, peer/source-contract validation, and a
  recorded decision when the platform specification pins a conflicting version.
- `pnpm typecheck` is a hard gate. It runs `tsc --noEmit` for every project
  listed in `scripts/typecheck.mjs`: the root `tsconfig.json` (scripts and tests
  checked through JSDoc), each package's `tsconfig.json`, and the type-level
  tests in `tests/types/` that pin the shipped `.d.ts` files to their Nitro and
  Fabric specs. It also checks the repository's own `.d.ts` files, which
  `skipLibCheck` would skip, and fails when a TypeScript file in `packages/`
  belongs to no project. Package configs extend `tsconfig.base.json`, with
  `strict`, `noUncheckedIndexedAccess` and `exactOptionalPropertyTypes`.
- `pnpm lint` is a hard gate: Prettier's check, then ESLint (`eslint.config.mjs`:
  `@eslint/js` recommended, type-aware `typescript-eslint` recommended, and the
  Rules of Hooks). Fix findings instead of disabling rules inline. Packages that
  another workstream owns (`packages/expo-*`, `packages/react-native-qnx-cli`,
  `packages/qnx-devtools`, `template/`) are linted with their current findings
  reported as warnings.
- `tests/js/declaration-exports.test.mjs` checks that each hand-written `.d.ts`
  exports the same values as its CommonJS module.
- Keep implementation, tests, generated artifacts, cited seams, support tables,
  and relevant docs in the same change.
- Do not publish, tag, or claim QNX support until the applicable real-device
  acceptance gate has passed. The `@rn-qnx` scope remains provisional until the
  owner supplies the publishable organization.

## Local validation

Install the exact package-manager version from `package.json`, then use the
frozen lockfile:

```bash
pnpm install --frozen-lockfile
pnpm validate:macos   # macOS; on Linux run the checks below directly
pnpm format:check
pnpm typecheck
pnpm test:js
pnpm codegen:check
pnpm check:spdx
pnpm validate:docs    # when docs change
git diff --check
```

Run the narrowest relevant checks while iterating, then run the complete locally
applicable suite before handoff.

QNX validation must use the exact commands and evidence requirements in
[`docs/handoff/NEXT_ACTIONS.md`](docs/handoff/NEXT_ACTIONS.md). Never promote a
QNX validation row from a host-only result. Host tests are not a substitute for
compiling against the installed SDP and running on the target.

## Fuzzing

`tests/fuzz` holds libFuzzer targets for the native parsers that read app-,
network- or config-supplied input: the Qt SVG document validator
(`SvgDocument`), react-native-svg path data (`RnsvgPath`), the BlurHash and
ThumbHash decoders (`ImageHash`), the runner preflight reader
(`RuntimePreflight`) and the window chrome config and QPA spec parsing
(`WindowChromeConfig`). Each target compiles only its parser plus Qt Core and
Gui, so it needs neither Hermes nor the React Native graph. The
[`fuzz` workflow](.github/workflows/fuzz.yml) runs every target for 60 seconds
on pull requests that touch a fuzzed parser and for 10 minutes weekly.

The build needs LLVM Clang with its compiler-rt runtime (Ubuntu:
`clang-18 libclang-rt-18-dev`; AppleClang has no libFuzzer) and the project's
host Qt. `RNQNX_BUILD_FUZZERS` defaults to OFF and is rejected for QNX and
cross builds.

```bash
cmake -S . -B build/fuzz -G Ninja \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DBUILD_TESTING=OFF -DRNQNX_FETCH_REACT_NATIVE_DEPS=OFF \
  -DRNQNX_BUILD_FUZZERS=ON
cmake --build build/fuzz
# Fuzz one target for a minute from a scratch copy of its seeds:
mkdir -p /tmp/rnqnx-fuzz && cp tests/fuzz/corpus/RnsvgPath/* /tmp/rnqnx-fuzz/
build/fuzz/fuzz/rnqnx_fuzz_RnsvgPath /tmp/rnqnx-fuzz \
  -dict=tests/fuzz/dict/RnsvgPath.dict -max_total_time=60
# Reproduce a saved crash:
build/fuzz/fuzz/rnqnx_fuzz_RnsvgPath crash-<hash>
```

A finding is a bug in the parser, not in the target: fix the source, add the
minimised input to `tests/fuzz/corpus/<Target>/` as `regression-<what>`, and
add a unit test next to the parser's existing tests. Keep seed files small and
hand-written. A target may also assert a property the parser documents
(`RNQNX_FUZZ_ASSERT` in `tests/fuzz/FuzzSupport.h`); a broken property fails
like a sanitizer report.

## Handoff

Keep the handoff usable throughout the work, not only at the end. Before
yielding, update:

- `docs/handoff/CURRENT_STATE.md` with the actual outcome and dirty-tree scope;
- `docs/handoff/TEST_STATUS.md` with commands, host/target, exits, and evidence;
- `docs/handoff/BLOCKERS.md` with reproducible blockers and required authority;
- `docs/handoff/NEXT_ACTIONS.md` with the next executable step;
- `docs/handoff/SESSION_LOG.md` and `.project-state.json` with consistent state.

The next person must be able to continue without reconstructing decisions from a
conversation. Do not describe untracked work as committed or reproducible from
`HEAD`.

## Releases

What exists today:

- One hand-written [`CHANGELOG.md`](CHANGELOG.md) at the root. Add an entry
  under `Unreleased` with each user-visible change.
- Platform tags, such as `v1.0.0`, which the owner creates once every gate in
  [the readiness record](docs/releases/v1-readiness.md) is passed or waived.
  `scripts/qnx-release-dossier.mjs` builds the candidate dossier
  ([release dossier](docs/getting-started/release-dossier.md)).
- Prebuilt development runners, packed by `scripts/pack-*-runner.sh` and
  published to a GitHub prerelease with `scripts/publish-runner-release.mjs`
  and the Runner release attestation workflow
  ([procedure](docs/releases/publish-runner-release.md),
  [ADR-0018](docs/adr/0018-runner-hosting-and-sdp-boundary.md)).
- The planned release units in
  [release-units.json](docs/releases/release-units.json), still marked
  provisional.

Not set up yet: per-package changelogs, automated versioning (no
release-please or Changesets configuration exists) and npm publishing. The
`@rn-qnx` npm scope does not exist, so do not publish to npm.
[`.github/CODEOWNERS`](.github/CODEOWNERS) names the repository owner only; do
not add owners the owner has not named.
