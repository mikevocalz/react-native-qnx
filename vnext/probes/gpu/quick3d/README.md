# Qt Quick 3D Vulkan diagnostic

This optional standalone program renders a green cube with Qt Quick 3D.
It exercises a separate graphics path from the Three.js probe. The React
Native playground does not link this module. Qt Quick 3D is available
under [GPLv3 or a commercial license](https://doc.qt.io/qt-6/qtquick3d-index.html#licenses-and-attributions).
Review distribution obligations for any build that includes it.

Use the QNX SDK and Qt settings from the [Vulkan diagnostic](../README.md).
Include Qt 6.12 Quick 3D, its QML plugins and their runtime dependencies.

```sh
cmake --preset qnx-aarch64-debug -B build/qnx-quick3d \
  -DRNQNX_ENABLE_VULKAN=ON -DRNQNX_BUILD_QUICK3D_PROBE=ON \
  -DCMAKE_PREFIX_PATH="$QNX_QT_PREFIX" -DQT_HOST_PATH="$QT_HOST_PATH"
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
