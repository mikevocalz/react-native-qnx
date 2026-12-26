include_guard(GLOBAL)

# VisionCamera's Nitro specs as nitrogen C++, built into the QNX/Marathon host
# (native/vision-camera-qnx). Off by default. The package sources come from
# RNQNX_VISION_CAMERA_PACKAGE_DIR and RNQNX_NITRO_IMAGE_PACKAGE_DIR, which
# scripts/fetch-nitro-package-sources.mjs fills from the pins in
# native/vision-camera-qnx/upstream.json.
option(RNQNX_ENABLE_NITRO_VISION_CAMERA
  "Build VisionCamera's Nitro C++ glue for QNX (no camera source yet)" OFF)
if(NOT RNQNX_ENABLE_NITRO_VISION_CAMERA)
  return()
endif()
if(NOT TARGET rnqnx_nitro_qnx)
  message(FATAL_ERROR "RNQNX_ENABLE_NITRO_VISION_CAMERA requires RNQNX_BUILD_NITRO_QNX")
endif()

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../native/vision-camera-qnx"
  "${CMAKE_BINARY_DIR}/vision-camera-qnx")

if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING AND TARGET rnqnx_nitro_qt)
  add_executable(rnqnx_nitro_vision_camera_test tests/cpp/NitroVisionCameraHostTest.cpp)
  target_link_libraries(rnqnx_nitro_vision_camera_test PRIVATE
    rnqnx_nitro_pkg_VisionCamera rnqnx_nitro_qt rnqnx_nitro_qnx)
  target_compile_options(rnqnx_nitro_vision_camera_test PRIVATE "-include" "${RNQNX_NITRO_V1_COMPAT}")
  rnqnx_enable_strict_warnings(rnqnx_nitro_vision_camera_test)
  add_test(NAME nitro_vision_camera COMMAND rnqnx_nitro_vision_camera_test -platform offscreen)
  set_tests_properties(nitro_vision_camera PROPERTIES TIMEOUT 60
    PASS_REGULAR_EXPRESSION "PASS nitro VisionCamera host"
    ENVIRONMENT "QT_QUICK_BACKEND=software;ASAN_OPTIONS=detect_leaks=0:halt_on_error=1")
endif()
