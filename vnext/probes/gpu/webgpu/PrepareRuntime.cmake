# Produce a build-only copy. Never edit a package manager's shared store.
set(source "${RNQNX_WEBGPU_DIR}/cpp/rnwgpu/WebGPURuntime.cpp")
file(SHA256 "${source}" digest)
if(NOT digest STREQUAL "ae68987b41e4998d17f0250fec3f8dba2014a480cf3606510b683dec86b85544")
  message(FATAL_ERROR "Unexpected WebGPURuntime.cpp. Review the QNX adapter before updating.")
endif()
file(READ "${source}" runtime)
# Android-only experimental features are not needed for offscreen Vulkan.
string(REPLACE "  static const char *const kEnabledToggles[]" "#ifdef __ANDROID__\n  static const char *const kEnabledToggles[]" runtime "${runtime}")
string(REPLACE "  instanceDesc.nextInChain = &toggles;" "  instanceDesc.nextInChain = &toggles;\n#endif" runtime "${runtime}")
# Foreign windows would take the Metal branch on every non-Android platform.
# Upstream accepts a null surface for an offscreen view. Its foreign-window
# constructor instead reports an error, without touching an arbitrary pointer.
string(REPLACE "#if defined(__ANDROID__)" [=[#if defined(__QNXNTO__) || defined(__linux__) && !defined(__ANDROID__)
  (void)gpu;
  (void)nativeSurface;
  return nullptr;
#else
#if defined(__ANDROID__)]=] runtime "${runtime}")
string(REPLACE "  return gpu.CreateSurface(&descriptor);" "  return gpu.CreateSurface(&descriptor);\n#endif" runtime "${runtime}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/WebGPURuntime.cpp" "${runtime}")
