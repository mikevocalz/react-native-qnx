include_guard(GLOBAL)

# react-native-mmkv's Nitro specs as nitrogen C++ plus the port's C++, over
# Marathon's QNX build of the Tencent MMKV 2.4.0 core (native/mmkv-qnx). Off
# by default. RNQNX_MMKV_PACKAGE_DIR and RNQNX_MMKV_CORE_DIR come from
# scripts/fetch-nitro-package-sources.mjs and the pins in
# native/mmkv-qnx/upstream.json.
option(RNQNX_ENABLE_NITRO_MMKV
  "Build react-native-mmkv for QNX and Marathon (single-process only)" OFF)
if(NOT RNQNX_ENABLE_NITRO_MMKV)
  return()
endif()
if(NOT CMAKE_SYSTEM_NAME MATCHES "^(QNX|Linux|Darwin)$")
  message(FATAL_ERROR "RNQNX_ENABLE_NITRO_MMKV supports QNX, Linux and macOS hosts, not ${CMAKE_SYSTEM_NAME}")
endif()
if(NOT TARGET rnqnx_nitro_qnx)
  message(FATAL_ERROR "RNQNX_ENABLE_NITRO_MMKV requires RNQNX_BUILD_NITRO_QNX")
endif()

add_subdirectory("${CMAKE_CURRENT_LIST_DIR}/../native/mmkv-qnx"
  "${CMAKE_BINARY_DIR}/mmkv-qnx")
