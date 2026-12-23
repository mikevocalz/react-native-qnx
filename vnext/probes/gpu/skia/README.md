# Skia Graphite platform adapter

Use an external unpacked react-native-skia 3.14.0. From the repository root
run `git -C "$SKIA_DIR" apply "$PWD/vnext/probes/gpu/skia/skia-vulkan.patch"`.
This selects Vulkan and preserves shader robustness. Apply the same compile
definitions to all RN Skia translation units to keep inline code consistent.
Use react-native-webgpu 0.28.0 for the matching generated Dawn headers.

The rnqnx_skia_context archive requires Qt Core, RN 0.88.1, the patched Skia
package and the matching WebGPU package. The consuming executable still needs
the matching Graphite, FreeType custom-data font manager, React Native Skia,
JSI and shared Dawn libraries. This archive alone does not install JSI bindings.

On the Qt application thread, pass the runtime's CallInvoker, pixel density
and 1–16 bundled font URIs to makeQtSkiaContext. Pass the result into the
RNSkManager constructor. Resources use qrc:/rnqnx-skia/ paths and a 16 MiB
per-resource bound. Other schemes return an empty stream. Offscreen rendering
uses DawnContext and reports failure instead of substituting CPU rasterization.

Keep a strong owner until producers stop. Call closeQtSkiaContext on the Qt
thread before destroying the manager and JS runtime. This drains stream
workers and cancels pending GUI tasks. Stream callbacks must not wait on the
GUI thread. Post-close stream requests receive a null stream synchronously.
The rnqnx_skia_resources test checks resource reads, rejection and teardown.
It does not link Graphite or prove GPU output.

Remove the adapter from the build and reverse the external patch with
`git -C "$SKIA_DIR" apply -R "$PWD/vnext/probes/gpu/skia/skia-vulkan.patch"`.
