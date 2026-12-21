# ADR-0029: Platform codegen without Nitrogen

## Status

Accepted as current practice, 2026-12-21. This record describes the
generators already on `main` (the first, `scripts/nitro-platform-codegen.mjs`,
landed in `4fc8d83b` on 2026-11-02); it does not add a generator. No owner
sign-off is recorded. The generated Nitro bindings are host-tested; QNX
cross-build and Pi 400 runs on the current Nitro pin (nightly 145) are pending,
as `docs/platform-modernization/NITRO_V1_API_POLICY.md` says.

## Context

[ADR-0004](0004-nitro-modules.md) makes every application-facing native API a
Nitro HybridObject and names "Nitrogen-generated code" as the bridge. Two facts
make that impossible on this platform today.

1. **Nitrogen has no QNX or Linux target.** The installed generator,
   `nitrogen@1.0.0-nightly.145.g8bde43445887`, declares
   `const platformSchema = z.enum(['apple', 'android'])` in
   `src/getPlatformSpecs.ts:10`
   ([source at that commit](https://github.com/margelo/nitro/blob/8bde4344588738d3776c747d33294d26cb6261a7/packages/nitrogen/src/getPlatformSpecs.ts)),
   and `src/nitrogen.ts` only emits per-platform files for `apple` and
   `android` plus their shared C++. A `.nitro.ts` spec that declares neither
   produces nothing. Declaring `android` to obtain the shared C++ would label
   Android metadata as QNX support, which
   `docs/platform-modernization/NITRO_V1_API_POLICY.md` forbids ("Do not invent
   a QNX decorator or mark the existing Apple/Android metadata as QNX
   support"). Nitrogen also reads a `nitro.json` per package
   (`src/config/NitroConfig.ts`) and writes Swift Package Manager and Gradle
   autolinking (`src/autolinking/apple`, `src/autolinking/android`), neither of
   which exists on QNX. See `docs/nitro/API_CONTRACTS.md` ("Typed codegen ... blocked on
   upstream target support").
2. **React Native's codegen CLI has no QNX target either.**
   `react-native/scripts/codegen/generate-artifacts-executor/index.js:74`
   accepts only `['android', 'ios']`. The C++ Fabric generators themselves
   (`descriptors`, `events`, `props`, `states`, `shadow-nodes`) are
   platform-neutral, but `@react-native/codegen@0.88.1` has no `main` or
   `exports` field: the parser and generator are reachable only as
   `lib/parsers/typescript/parser.js` and `lib/generators/RNCodegen.js`, files
   with no stability promise between releases.

Hand-writing the C++ is not allowed either: CONTRIBUTING.md and
`docs/nitro/API_CONTRACTS.md` require generated bindings committed with the
spec that produced them, and `NITRO_V1_API_POLICY.md` limits hand-authored v1
bindings to labelled, isolated experiments.

## Decision

Generate both kinds of binding in the repository, with constrained,
fail-closed scripts, until upstream generators support the target.

**Nitro.** `scripts/nitro-platform-codegen.mjs` parses `.nitro.ts` specs with
the official TypeScript 6 compatibility package (`@typescript/typescript6`;
TypeScript 7 no longer exports the compiler API) and emits Nitro v1
`HybridClass::create` registration: `registerHybridConstructor`,
`registerHybridProperty`, `registerHybridMethod`, plus `static_assert`s that
fail the native build when the C++ implementation drifts from the spec. It
accepts a fixed type table: `number`, `boolean`, `string`, `string[]`, named
structs of scalars, struct arrays as a return or `Promise` value, `void`
returns, `Promise<T>` returns and `void` callbacks as parameters. Every other
shape is rejected with an error rather than emitted as a different contract. Outputs: `packages/qnx-nitro-runtime/cpp/generated/*.binding.cpp` and
`native/platform/linux-host/nitro/generated/MarathonPlatformInfo.binding.cpp`.
`scripts/window-api-codegen.mjs` does the same for the window API
(`WindowBindings.hpp` and `window.d.ts`).

**Nitrogen guard.** Because Nitrogen output cannot be produced or checked
here, `pnpm codegen:check` fails when any `nitro.json` exists under
`packages/` (`findNitroConfigs` in `scripts/codegen.mjs`, formerly
`scripts/codegen-check.mjs:38-41`). A module that needs bindings adds its spec
to the in-repository generator instead.

**Fabric.** `scripts/qt-svg-codegen.mjs`, `qt-video-codegen.mjs`,
`qt-native-ui-codegen.mjs`, `qt-rnsvg-codegen.mjs` and `rive-codegen.mjs` call
`@react-native/codegen`'s `TypeScriptParser` and `RNCodegen.generate` directly
and keep only the C++ outputs, under
`vnext/generated/react/renderer/components`. Each refuses to run unless the
installed codegen is exactly `0.88.1` (`if (version !== '0.88.1') throw
new Error('Re-audit ...')`; `scripts/fabric-codegen.mjs:24-26` is the same
guard before its two `require` calls). `qt-rnsvg-codegen.mjs` also pins
`react-native-svg`. `scripts/fabric-codegen.mjs` uses the same calls for
third-party libraries (Reanimated, Gesture Handler) but writes into the CMake
build directory at build time, so nothing it produces is committed.

**One entry point.** `pnpm codegen` (`scripts/codegen.mjs --write`) and
`pnpm codegen:check` (`--check`) run every committed generator in a fixed
order, report each stale one and then apply the Nitrogen guard. The required
`validate` job in `.github/workflows/sdk58-validation.yml` runs
`pnpm codegen:check`, so the Qt Fabric checks that used to run only in
`host-renderer.yml` now gate every pull request. The generators need only
sources and `node_modules`: no network and no native build.
`tests/js/codegen-runner.test.mjs` fails if a new `*-codegen.mjs` script is
not registered with the runner.

## Consequences

- Generated bindings stay reproducible and reviewed: `--write` is idempotent,
  `--check` fails on any byte of drift, and the native `static_assert`s catch
  a C++ implementation that no longer matches its spec.
- The Nitro generator covers only the shapes in its type table. Optional
  members, unions, `ArrayBuffer`, nested hybrid objects, inheritance, `AnyMap`
  and variants need generator work, with negative tests, before a spec can use
  them. This is narrower than Nitrogen.
- Third-party Nitro modules that ship Nitrogen output for Apple and Android do
  not get QNX bindings from this generator; ADR-0019 covers how such a module
  declares its own QNX build.
- Every React Native upgrade fails all Fabric generators until someone
  re-audits `@react-native/codegen`'s internal modules and bumps the guard.
  That is deliberate: the alternative is silently different C++.
- Two generator stacks live in `scripts/`, not in a package.
  `packages/react-native-qnx-codegen/` is a placeholder whose README points
  here.

## Alternatives considered

- **Use Nitrogen with an `android` or `apple` platform declaration** to get
  its shared C++. Rejected: it mislabels platform support (policy above) and
  drags in Gradle or Swift Package Manager autolinking output that QNX cannot use.
- **Fork Nitrogen with a QNX platform.** Rejected for now: a long-lived fork of
  a nightly generator, plus its runtime assumptions, without upstream review.
  The upstream path below is preferred.
- **Hand-write the Nitro and Fabric C++.** Rejected by CONTRIBUTING.md and the
  Nitro v1 policy: unreviewed drift between spec and binding is the failure
  the generators exist to prevent.
- **Call React Native's `generate-artifacts-executor`.** It accepts only
  `android` and `ios` and also writes platform registration code this host
  does not use.
- **Move the generators into `packages/react-native-qnx-codegen`.** Deferred:
  it would break the paths that CMake, workflows and documents name, and would
  present repository tooling as a supported generator.

## Upstream path

1. Propose a C++-only target (for example `qnx` or a generic `cxx`) in
   Nitrogen's `platformSchema`, emitting shared C++ and a registration
   function without Swift, Kotlin or autolinking. Nitro documentation:
   [nitro.margelo.com](https://nitro.margelo.com); source:
   [margelo/nitro](https://github.com/margelo/nitro).
2. When a released Nitrogen has that target, generate the existing specs with
   it, compare against the committed bindings, then delete
   `nitro-platform-codegen.mjs` and the window generator and replace the
   Nitrogen guard with a Nitrogen `--check` step.
3. For Fabric, use a public `@react-native/codegen` entry point if one is
   published, or upstream a pluggable platform list for
   `generate-artifacts-executor`. Until then, keep the exact version guard.

## Related files

- `scripts/codegen.mjs`
- `scripts/nitro-platform-codegen.mjs`, `scripts/window-api-codegen.mjs`
- `scripts/qt-svg-codegen.mjs`, `scripts/qt-video-codegen.mjs`,
  `scripts/qt-rnsvg-codegen.mjs`, `scripts/qt-native-ui-codegen.mjs`,
  `scripts/rive-codegen.mjs`, `scripts/fabric-codegen.mjs`
- `tests/js/codegen-runner.test.mjs`, `tests/js/nitro-platform-codegen.test.mjs`,
  `tests/js/window-api-codegen.test.mjs`
- `docs/nitro/PLATFORM_CODEGEN_POC.md`, `docs/nitro/API_CONTRACTS.md`
- `docs/platform-modernization/NITRO_V1_API_POLICY.md`
- `packages/react-native-qnx-codegen/README.md`

## Notes

The installed-source line numbers above are from the pinned packages in
`pnpm-lock.yaml` at the time of writing. Re-read them after any Nitro or
React Native version change.
