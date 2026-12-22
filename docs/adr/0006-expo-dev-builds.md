# ADR-0006: Expo development builds instead of Expo Go

## Status

Accepted

## Context

Expo Go provides a generic runtime for development, but it cannot include QNX-specific native code, QNX Screen integration, or proprietary BSP libraries. A custom development build is required for any QNX-specific native module or renderer.

## Decision

Target Expo development builds, not Expo Go. The platform provides Continuous Native Generation (CNG) for QNX through its own CLI, not through Expo CLI.

Correction, 2026-12-21: this ADR first said the `expo-qnx` layer implements
prebuild, `run:qnx` and `export --platform qnx`. Expo CLI cannot run any of
these for a new platform, and until 2026-12-21 none existed under those names
(`packages/expo-qnx` only inspects and prepares Expo module link files). They
now exist as `rnqnx prebuild`, `rnqnx run qnx` (`rnqnx run:qnx`) and the
production bundle that prebuild writes; see
[ADR-0026](0026-expo-commands-for-out-of-tree-platforms.md). There is no
`npx expo run:qnx`.

## Consequences

- Application developers build a QNX-specific development client.
- Fast Refresh, bundle reload, and the developer menu are provided by the QNX development client.
  Implemented 2026-11-13 as the `RNQNX_ENABLE_DEV_SUPPORT` build of the consumer
  app; see [the development workflow](../getting-started/dev-workflow.md).
- Expo Go is not supported and never will be for this platform.

## Alternatives considered

- Expo Go adaptation: rejected because QNX native code cannot ship inside the generic Expo Go binary.

## Related files

- `packages/expo-qnx/`
- `packages/react-native-qnx-cli/src/expo-commands.mjs`
- `template/qnx/`

## Notes

Development builds reuse the same QNX CMake build path as production builds.
