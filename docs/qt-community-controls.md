# Standalone Qt input and documents

The [Tron controls](https://github.com/mikevocalz/NYC-Tron-UI/pull/130) consume the existing React Native QNX Fabric tree. Use Qt 6.12.1 for host validation. The existing public QNX 6.12.0 runtime lacks the optional dialog and keyboard modules. Rebuild those modules and the plugin with the matching target SDK before deployment. Start with a working standalone Qt playground or consumer configuration. All three additions default to OFF. Reconfigure that same build directory and rebuild the app.

```sh
cmake -S . -B "$BUILD_DIR" -DRNQNX_ENABLE_QT_DOCUMENTS=ON -DRNQNX_ENABLE_TABLET_INPUT=ON
cmake --build "$BUILD_DIR"
ctest --test-dir "$BUILD_DIR" -R 'qt_documents|qt_tablet_input' --output-on-failure
```

Run CTest on a Linux preview with testing enabled. Deploy Qt Quick Dialogs, Controls, their QML dependencies and platform plugins alongside the target app. See [keyboard setup](qt-cute-keyboard.md) for the separately pinned MIT plugin and [tablet input](qt-tablet-input.md) for the event contract.

## Documents

Import `createQtDocumentSources` from `@rn-qnx/react-native-qnx/qt/documents` once per mounted screen. Pass the owner's documentSource and dropSource to DropZone. Dispose the owner on unmount. A picker cancellation returns an empty list. A second concurrent picker fails. A drag is copy-only and requires a platform plugin that delivers file URLs.

QtDocuments owns the dialog and attaches each drop target to its mounted Qt item. It holds at most 64 drop targets at once; a further `subscribe` gets an error until one detaches or its view unmounts. The standalone single-thread host registers a private JS command alongside its existing startup hooks. It copies arguments onto the GUI queue and checks object lifetime before dispatch. Responses use rnqnxDocuments on the existing device emitter. Neither the runtime nor JS values cross the queue. The hook is unavailable with a separate JS thread. No Nitro ABI, renderer or shell IME changes are required.

Only local file metadata is returned, up to 128 files. Treat URLs and inferred MIME types as untrusted. Apply app-specific permissions, canonical path and size checks before reading. This adapter provides no file reader, uploads or persistent grants. Marathon retains shell control of documents and keyboard. Verify tablet support independently on each shell.

## Review and acceptance

| Source reviewed                              | Revision                                 | Decision                                                             |
| -------------------------------------------- | ---------------------------------------- | -------------------------------------------------------------------- |
| QNX native API and platform validation       | e085f552                                 | Keep host and device evidence separate                               |
| Margelo api-design, build-nitro-modules, cpp | 1e9e17be6f41c838db472d6a4b943fc26355a3be | Keep Qt ownership local and separate event delivery from file access |
| Callstack react-native-best-practices        | 59e9d17446a248b21d86f078fcd0bd2d36db1ca4 | Scope subscriptions to the lifetime of mounted targets               |

Before enabling a product build, test a supported Qt host and the QNX target. Exercise focus, input behind the panel, file accept and cancel, drag leave, unmount, hover, capture and pressure. Check startup, memory and frame timing against the same build with the flags off. Confirm Marathon shell input is unchanged. Disable the three flags and rebuild to roll back.
