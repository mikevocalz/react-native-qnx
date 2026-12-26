# Separate application runtime builds from Marathon board support

Proposed for review. Hardware support remains unverified.

## Scope

Keep Fabric, Hermes, Yoga, Qt rendering, Nitro and developer runners usable without a Marathon checkout. Marathon consumes the embedded host and owns production startup, drivers, boot images and updates.

## Implementation sequence

Inventory tools/rabbit-r1 consumers and pin the migration reference. Keep fixtures and compatibility commands until Marathon reproduces their outputs. Pass capabilities through the native host and return explicit unavailable results for missing services. Keep the runner distribution boundary in [ADR-0018](../adr/0018-runner-hosting-and-sdp-boundary.md).

## Acceptance tests

Build the standalone runner without BSP sources and the embedded host against the same runtime revision. Check mounting, input, shutdown and missing services. Compare Pi and VM smoke results separately from physical R1 evidence. Inspect release archives for accidental firmware or SDK inclusion.
