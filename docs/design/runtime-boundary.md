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
  dispose(): void;
}
interface ApplicationHost {
  openApplication(appId: string): Promise<AppSession>;
}
async function runApp(host: ApplicationHost, id: string, untilExit: Promise<void>) {
  const app = await host.openApplication(id);
  try {
    await untilExit;
  } finally {
    app.dispose();
  }
}
```

Keep the default-constructible Nitro root free of board initialization. Resolve openApplication only once the native surface is mounted. Reject missing providers, startup timeout and shutdown with JavaScript Error objects. Keep transport error records private. The host validates app IDs against its authorized registry.

Use RAII for surface and subscription ownership. Queue UI operations on the Qt owner thread and perform blocking IPC elsewhere. On shutdown cancel unresolved opens, invalidate pending callbacks and release native resources before destroying the JS runtime. Test teardown during mount, repeated disposal and a late completion after a new host starts.

## Native review decisions

[Margelo revision 1e9e17be6f41c838db472d6a4b943fc26355a3be](https://github.com/margelo/react-native-skills/tree/1e9e17be6f41c838db472d6a4b943fc26355a3be/skills)

| Guidance            | Decision                                                                                               |
| ------------------- | ------------------------------------------------------------------------------------------------------ |
| api-design          | Return a ready application handle and propagate startup errors.                                        |
| build-nitro-modules | Verify the generated Nitro v1 C++ signatures before implementing the adapter. Keep wire types private. |
| cpp                 | Tie surface release to host lifetime.                                                                  |

## Integration and regression plan

Exercise a two-screen Expo Router client through the existing QNX port without introducing an Expo Modules dependency. The runtime owns the application session across route changes. Screen cleanup removes only its subscriptions. Test back navigation during a pending native request and shutdown during route restoration.

Check JavaScript routing, generated Nitro bindings, native mounting and physical input separately. A successful bundle cannot establish that a native navigation feature works. Record unsupported transitions as gaps and preserve the standalone runner test.

### Review sources

- [Expo Router](https://github.com/expo/skills/blob/main/plugins/expo/skills/expo-router/SKILL.md) (blob `37e6df8e7d046b2cd0ef0c29addf1ffe3e762704`)
- [QNX native API](https://github.com/mikevocalz/react-native-qnx/blob/main/.agents/skills/qnx-native-api/SKILL.md) (blob `10d3580c3554b3871deb35f1dd077f2ed8231767`)
- [QNX platform validation](https://github.com/mikevocalz/react-native-qnx/blob/main/.agents/skills/qnx-platform-validation/SKILL.md) (blob `17f2204ef7559db79421daef61a5e110050d99b7`)
