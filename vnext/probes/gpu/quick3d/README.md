# Qt Quick 3D Vulkan diagnostic

This optional standalone program renders a green cube with Qt Quick 3D.
It exercises a separate graphics path from the Three.js probe. The React
Native playground does not link this module. Qt Quick 3D is available
under [GPLv3 or a commercial license](https://doc.qt.io/qt-6/qtquick3d-index.html#licenses-and-attributions).
Review distribution obligations for any build that includes it.

Use the QNX SDK and Qt settings from the [Vulkan diagnostic](../README.md).
Include Qt 6.12 Quick 3D, its QML plugins and their runtime dependencies.
Keep the Quick 3D source and build outside the public Qt runtime. The
diagnostic needs the target ShaderTools library for runtime materials.
The host and target Quick 3D packages must match Qt 6.12.0.

For a split build set `QUICK3D_QNX_PREFIX` to the target Quick 3D build
directory containing `lib/cmake/Qt6Quick3D`. Set `QUICK3D_HOST_PREFIX` to
the host prefix containing `lib/cmake/Qt6Quick3DTools`. If the modules are
already installed alongside their Qt builds, use the corresponding Qt
prefixes. The package paths below keep host tools and target libraries
separate.

```sh
target_paths="$QNX_QT_PREFIX;${QUICK3D_QNX_PREFIX:-$QNX_QT_PREFIX}"
cmake --preset qnx-aarch64-debug -B build/qnx-quick3d \
  -DRNQNX_ENABLE_VULKAN=ON -DRNQNX_BUILD_QUICK3D_PROBE=ON \
  -DRNQNX_QT_QNX_PREFIX="$target_paths" -DCMAKE_PREFIX_PATH="$target_paths" \
  -DQT_ADDITIONAL_PACKAGES_PREFIX_PATH="${QUICK3D_QNX_PREFIX:-$QNX_QT_PREFIX}" \
  -DQt6Quick3DTools_DIR="${QUICK3D_HOST_PREFIX:-$QT_HOST_PATH}/lib/cmake/Qt6Quick3DTools" \
  -DQT_HOST_PATH="$QT_HOST_PATH"
cmake --build build/qnx-quick3d --target rnqnx_quick3d_probe
```

Run the deployed executable with an external 20-second watchdog. Expect
a JSON record with reason `cube-readback`, platform `qnx` and exit 0.
Capture the display independently. A frame swap and readback cannot
verify the physical screen. Exit 1 means a scene load failure, 2 a scene
graph error, 3 a rejected backend or device, 4 a timeout and 5 a failed
image check. A missing result also fails.

On a host with PySide6 and Qt Quick 3D, run
`python3 vnext/probes/gpu/quick3d/check_scene.py` to check QML loading,
dimensions and the model source. This check skips rendering. Disable
RNQNX_BUILD_QUICK3D_PROBE to remove the extra target.
