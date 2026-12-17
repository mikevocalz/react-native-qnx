# React Native QNX v1 documentation

This is the documentation set for v1.0.0, released on 2026-12-17, the first
release of the React Native 0.88 line on QNX SDP 8.0.5. Ten of the eleven gates
in the [readiness record](../releases/v1-readiness.md) passed, and the owner
waived `cold-boot`. Every device claim names the board it ran on. Results from
the QNX VM are labelled as such and do not count as board results. The packages
are not on npm yet.

## Get started

Pick the page for the board you have. The custom Pi 400 image and stock Pi 4
QSTI are different targets with different results.

| You have                        | Start here                                                                                                                                                        |
| ------------------------------- | ----------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| A macOS or Linux host, no board | [CLI commands and limits](../getting-started/qnx-cli.md)                                                                                                          |
| Stock Pi 4 or Pi 5 with QSTI    | [Raspberry Pi today](../getting-started/raspberry-pi-today.md)                                                                                                    |
| The custom Pi 400 image         | [Pi 400 setup](../getting-started/raspberry-pi-400.md), then [runtime bring-up](../getting-started/pi400-hello-world.md)                                          |
| An existing Expo app            | [Add QNX to an existing Expo app](../getting-started/expo-add-to-existing.md); for a new app, [create an Expo project](../getting-started/expo-project-create.md) |
| A QNX SDP host and a board      | [Build and deploy](../getting-started/build-and-deploy.md)                                                                                                        |

## API and support limits

- [Component support](../component-support.md): host, Pi 400 and Pi 4 QSTI
  results in separate columns, with partial props and intentional no-ops.
- [Compatibility matrix](../getting-started/compatibility-matrix.md): pinned
  React Native, React, Expo, Metro, Nitro, Hermes and toolchain versions.
- [Nitro v1 API policy](../platform-modernization/NITRO_V1_API_POLICY.md) and
  [API contracts](../nitro/API_CONTRACTS.md): what native modules can use.
- [Reanimated and Gesture Handler on QNX](../reanimated-gesture-handler-qnx.md):
  what ran on the Pi 400 on 2026-11-19 and what did not (pinch, rotation,
  multi-pointer, busy-JS rendering, 1920x1080). The earlier
  [map](../reanimated-gesture-handler-qnx-map.md) predates the integration.

## Evidence

[Evidence gallery](evidence-gallery.md): every receipt, sorted by host, QNX VM,
Pi 400 and stock Pi 4 QSTI. The stock Pi 4 section is empty today.

## Decisions

[Architecture decision records](../adr/index.md). ADR-0013 is the open-source Qt
decision; the Marathon Linux/Wayland target ADR is 0015, renumbered from a
duplicate 0013.

## Release notes

[v1.0.0 release notes](release-notes.md): pinned dependencies, what v1
covers, the waived gate and known limits.

## Design notes

[Template and conformance app handoff](app-design-handoff.md): colours, sizes
and accessibility findings for the app template and the device test apps.
