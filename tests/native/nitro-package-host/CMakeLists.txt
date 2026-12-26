cmake_minimum_required(VERSION 3.31.9)
project(rnqnx_nitro_package_host LANGUAGES C CXX)

# Compile and link lane for third-party Nitro packages built from nitrogen's
# C++ output (scripts/nitro-qnx-variant.mjs). Host compiler unless a QNX
# toolchain file is given. Not a JS runtime or device proof: the Hermes run is
# tests/cpp/NitroVisionCameraHostTest.cpp.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Same warning gate as the root project, so generated code and the QNX
# implementation are held to it here too.
function(rnqnx_enable_strict_warnings target)
  target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Werror)
endfunction()

get_filename_component(RNQNX_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../.." ABSOLUTE)
set(RNQNX_REACT_NATIVE_DIR "${RNQNX_REPO_ROOT}/node_modules/react-native")
set(RNQNX_NITRO_ROOT "${RNQNX_REPO_ROOT}/node_modules/react-native-nitro-modules")
set(RNQNX_NITRO_CORE_ROOT "${RNQNX_REPO_ROOT}/node_modules/nitro-core")

add_subdirectory("${RNQNX_REPO_ROOT}/native/vision-camera-qnx"
  "${CMAKE_BINARY_DIR}/vision-camera-qnx")

# JSI's out-of-line definitions normally come from Hermes; this test has no
# engine, so it compiles them directly.
add_executable(rnqnx_nitro_package_link_test nitro_package_link_test.cpp
  "${RNQNX_REACT_NATIVE_DIR}/ReactCommon/jsi/jsi/jsi.cpp")
target_link_libraries(rnqnx_nitro_package_link_test PRIVATE rnqnx_nitro_pkg_VisionCamera)

# react-native-mmkv over Marathon's QNX MMKV core, when its pinned sources are
# given (native/mmkv-qnx/upstream.json).
if(RNQNX_MMKV_PACKAGE_DIR)
  add_subdirectory("${RNQNX_REPO_ROOT}/native/mmkv-qnx" "${CMAKE_BINARY_DIR}/mmkv-qnx")
  add_executable(rnqnx_nitro_mmkv_host_test nitro_mmkv_host_test.cpp
    "${RNQNX_REACT_NATIVE_DIR}/ReactCommon/jsi/jsi/jsi.cpp")
  target_link_libraries(rnqnx_nitro_mmkv_host_test PRIVATE rnqnx_nitro_pkg_NitroMmkv)
  # Hosts only call registerNitroMmkv(), so the package keeps its headers
  # private. This test has no JS runtime to construct objects through the
  # registry, so it constructs the implementations directly.
  target_include_directories(rnqnx_nitro_mmkv_host_test PRIVATE
    "${RNQNX_MMKV_PACKAGE_DIR}/cpp" "${RNQNX_MMKV_PACKAGE_DIR}/qnx")
endif()
