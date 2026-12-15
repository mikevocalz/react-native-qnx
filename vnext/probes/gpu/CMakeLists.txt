set(RNQNX_DAWN_SOURCE_DIR "" CACHE PATH "Prepared Dawn source with dependencies")
if(NOT EXISTS "${RNQNX_DAWN_SOURCE_DIR}/include/dawn/native/DawnNative.h")
  message(FATAL_ERROR "Set RNQNX_DAWN_SOURCE_DIR to a prepared Dawn source checkout")
endif()

# Keep Dawn settings local to the diagnostic build. No implicit dependency downloads.
set(DAWN_FETCH_DEPENDENCIES OFF)
set(DAWN_BUILD_SAMPLES OFF)
set(DAWN_BUILD_TESTS OFF)
set(DAWN_USE_GLFW OFF)
set(DAWN_ENABLE_VULKAN ON)
add_subdirectory("${RNQNX_DAWN_SOURCE_DIR}" dawn EXCLUDE_FROM_ALL)
add_executable(rnqnx_dawn_probe DawnProbe.cpp)
target_link_libraries(rnqnx_dawn_probe PRIVATE dawn::dawn_native dawn::dawn_proc)
