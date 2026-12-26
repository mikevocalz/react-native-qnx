# Separate application runtime builds from Marathon board support

Proposed for review. Hardware support remains unverified.

## Scope

Keep Fabric, Hermes, Yoga, Qt rendering, Nitro and developer runners usable without a Marathon checkout. Marathon consumes the embedded host and owns production startup, drivers, boot images and updates.

## Implementation sequence

Inventory tools/rabbit-r1 consumers and pin the migration reference. Keep fixtures and compatibility commands until Marathon reproduces their outputs. Pass capabilities through the native host and return explicit unavailable results for missing services. Keep the runner distribution boundary in [ADR-0018](../adr/0018-runner-hosting-and-sdp-boundary.md).

## Acceptance tests

Build the standalone runner without BSP sources and the embedded host against the same runtime revision. Check mounting, input, shutdown and missing services. Compare Pi and VM smoke results separately from physical R1 evidence. Inspect release archives for accidental firmware or SDK inclusion.

## Proposed application API

This public contract passed a Node TypeScript syntax check. Type checking, Nitrogen generation and QNX execution remain pending.

```ts
interface AppSession {
  dispose(): void
}
interface ApplicationHost {
  openApplication(appId: string): Promise<AppSession>
}
async function runApp(host: ApplicationHost, id: string, untilExit: Promise<void>) {
  const app = await host.openApplication(id)
  try {
    await untilExit
  } finally {
    app.dispose()
  }
}
```

Keep the default-constructible Nitro root free of board initialization. Resolve openApplication only once the native surface is mounted. Reject missing providers, startup timeout and shutdown with JavaScript Error objects. Keep transport error records private. The host validates app IDs against its authorized registry.

Use RAII for surface and subscription ownership. Queue UI operations on the Qt owner thread and perform blocking IPC elsewhere. On shutdown cancel unresolved opens, invalidate pending callbacks and release native resources before destroying the JS runtime. Test teardown during mount, repeated disposal and a late completion after a new host starts.

## Native review decisions

[Margelo revision 1e9e17be6f41c838db472d6a4b943fc26355a3be](https://github.com/margelo/react-native-skills/tree/1e9e17be6f41c838db472d6a4b943fc26355a3be/skills)

| Guidance | Decision |
| --- | --- |
| api-design | Return a ready application handle and propagate startup errors. |
| build-nitro-modules | Verify the generated Nitro v1 C++ signatures before implementing the adapter. Keep wire types private. |
| cpp | Tie surface release to host lifetime. |
