# react-native-qnx-codegen (placeholder, not a package)

This directory has no `package.json` and nothing is published from it. It is
kept so the planned package name stays reserved and
`scripts/validate-architecture.mjs` can check the layout.

Code generation lives in `scripts/`, behind one command:

```sh
pnpm codegen         # node scripts/codegen.mjs --write: regenerate all committed output
pnpm codegen:check   # node scripts/codegen.mjs --check: fail and name each stale generator
node scripts/codegen.mjs --list
```

| Generator                                                                                                                    | Output                                                                                                                                       |
| ---------------------------------------------------------------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------- |
| `scripts/nitro-platform-codegen.mjs`                                                                                         | Nitro v1 `HybridClass` bindings in `packages/qnx-nitro-runtime/cpp/generated` and `native/platform/linux-host/nitro/generated`               |
| `scripts/window-api-codegen.mjs`                                                                                             | `packages/qnx-nitro-runtime/cpp/generated/WindowBindings.hpp` and `packages/qnx-nitro-runtime/window.d.ts`                                   |
| `scripts/qt-svg-codegen.mjs`, `qt-video-codegen.mjs`, `qt-rnsvg-codegen.mjs`, `qt-native-ui-codegen.mjs`, `rive-codegen.mjs` | Fabric C++ under `vnext/generated/react/renderer/components`                                                                                 |
| `scripts/fabric-codegen.mjs`                                                                                                 | Third-party Fabric C++ (Reanimated, Gesture Handler) in the CMake build directory at build time. Not committed and not run by `pnpm codegen` |

The generators read only sources and `node_modules`. They need no network and
no native build, so the required `validate` job in
`.github/workflows/sdk58-validation.yml` runs `pnpm codegen:check`.

Why the generators are scripts and not this package:

- Nitrogen, the upstream Nitro generator, has no QNX target, so the Nitro
  bindings come from a constrained, fail-closed generator in this repository.
  A package here would suggest a general, supported generator that does not
  exist.
- The Fabric generators call `@react-native/codegen` parser and generator
  modules that the package does not export as a public API, behind an exact
  version guard. They are repository tooling tied to the pinned React Native
  release.
- Moving the scripts would break the CMake files, workflows and documents that
  name them.

[ADR-0029](../../docs/adr/0029-platform-codegen-without-nitrogen.md) records the
decision, its consequences and the upstream path. If the generators become a
published tool, this directory is where that package goes.
