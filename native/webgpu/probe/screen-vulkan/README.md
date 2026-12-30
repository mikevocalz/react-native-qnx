# Direct Vulkan on QNX Screen

This standalone executable owns a temporary Screen window. It requires a Vulkan loader with VK_KHR_surface and VK_QNX_screen_surface, a non-CPU physical device with VK_KHR_swapchain, and a graphics queue capable of presenting to that window. Both loader and device must expose Vulkan 1.4. Older versions fail before drawing. The system loader must discover a compatible driver. No ICD or system configuration is changed.

From this directory with the ARM64 SDP active, build with `q++ -Vgcc_ntoaarch64le -std=c++17 main.cpp GpuSession.cpp Swapchain.cpp Check.cpp -lscreen -lvulkan -o screen-vulkan`. Run `./screen-vulkan` as an ordinary Screen client on a test display. Expect a mint square moving on navy with no old squares left behind. Record the image revision, driver, device, stderr, stdout and a display capture. Repeat separately on R1 and Pi. A missing extension, zero extent, device loss or timeout is a failure. An out-of-date swapchain discards all image histories.

The 300 intervals after warmup measure host time between successful FIFO present calls returning. The 16.67 ms count is a 60 Hz diagnostic. Actual scanout timing requires compositor or display measurements. This executable does not exercise Fabric, Graphite, Dawn or Qt.

With Vulkan headers installed on a host, run `c++ -std=c++17 DamageTest.cpp -o damage-test && ./damage-test`. The test checks damage bounds across image reuse, wraps and first use.

The sources split by responsibility: `GpuSession` owns the Screen window, instance, surface and device, `Swapchain` owns the swapchain and per-image state, `Check` holds the error helpers, `Vulkan.h` sets the Screen platform macro before the Vulkan include. To check that all four translation units compile without the SDP, run `c++ -std=c++17 -fsyntax-only -Wall -Wextra -Werror -Ihost-stub main.cpp GpuSession.cpp Swapchain.cpp Check.cpp` with the Vulkan headers installed. The stub declares Screen only. It proves syntax and types against the Khronos headers, not behavior or the QNX Screen ABI.

## Capture regression test

Save one successful run's stdout as `probe.log`. During that same run, capture
two unscaled Screen BMPs at different tile positions with the window unobscured.
From the repository root run:

```sh
python3 scripts/webgpu/check-screen-vulkan.py probe.log early.bmp late.bmp
```

For a windowed test add `--window X Y WIDTH HEIGHT` in physical pixels.
The checker requires a complete 48px tile in both images, no trails, distinct
positions and a p95 queue interval within 16.67 ms. Use `--budget-ms` for
a different display budget. A pass cannot establish scanout timing or app FPS.
The synthetic tests run with `python3 scripts/webgpu/test-screen-vulkan.py`.
