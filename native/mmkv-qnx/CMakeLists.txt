cmake_minimum_required(VERSION 3.31.9)
# react-native-mmkv (Nitro v1 port) for QNX and Marathon, built from
# nitrogen's C++ output of the port's own specs plus the port's C++
# implementation, over Marathon's QNX build of the Tencent MMKV 2.4.0 core.
# Off by default (RNQNX_ENABLE_NITRO_MMKV).
#
# Inputs, filled by scripts/fetch-nitro-package-sources.mjs from the pins in
# upstream.json:
#   RNQNX_MMKV_PACKAGE_DIR  packages/react-native-mmkv of the port
#   RNQNX_MMKV_CORE_DIR     Marathon's storage directory (core/, LICENSE.TXT)
# RNQNX_NITRO_VARIANT_DIR_NitroMmkv may replace the package's specs for builds
# without Node.js; the port's C++ still comes from RNQNX_MMKV_PACKAGE_DIR.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/RnqnxNitroPackage.cmake")

foreach(_input RNQNX_MMKV_PACKAGE_DIR RNQNX_MMKV_CORE_DIR)
  if(NOT ${_input})
    message(FATAL_ERROR "${_input} is required (scripts/fetch-nitro-package-sources.mjs)")
  endif()
endforeach()
if(NOT EXISTS "${RNQNX_MMKV_PACKAGE_DIR}/qnx/HybridMMKVPlatformContext.cpp")
  message(FATAL_ERROR "RNQNX_MMKV_PACKAGE_DIR has no qnx/HybridMMKVPlatformContext.cpp")
endif()
set(_core "${RNQNX_MMKV_CORE_DIR}/core")
if(NOT EXISTS "${_core}/MMKV.h" OR NOT EXISTS "${_core}/fakeinclude/MMKVCore/MMKV.h")
  message(FATAL_ERROR "RNQNX_MMKV_CORE_DIR has no MMKV core")
endif()

# The same translation units Marathon's own storage build compiles
# (platforms/rabbit-r1/qnx/src/devices/qnx/storage/CMakeLists.txt). The
# Apple, Android and Win32 files compile to nothing on QNX and Linux.
add_library(rnqnx_mmkv_core STATIC
  "${_core}/CodedInputData.cpp"
  "${_core}/CodedInputDataCrypt.cpp"
  "${_core}/CodedOutputData.cpp"
  "${_core}/InterProcessLock.cpp"
  "${_core}/KeyValueHolder.cpp"
  "${_core}/MMBuffer.cpp"
  "${_core}/MMKV.cpp"
  "${_core}/MMKVLog.cpp"
  "${_core}/MMKV_IO.cpp"
  "${_core}/MemoryFile.cpp"
  "${_core}/MemoryFile_Linux.cpp"
  "${_core}/MiniPBCoder.cpp"
  "${_core}/PBUtility.cpp"
  "${_core}/ThreadLock.cpp"
  "${_core}/crc32/crc32_armv8.cpp"
  "${_core}/aes/AESCrypt.cpp"
  "${_core}/aes/openssl/openssl_aes_core.cpp"
  "${_core}/aes/openssl/openssl_cfb128.cpp"
  "${_core}/aes/openssl/openssl_md5_dgst.cpp"
  "${_core}/aes/openssl/openssl_md5_one.cpp")
# openssl_arm_arch.h selects the portable AES code on QNX. On other AArch64
# hosts, Linux and Apple alike, openssl_aes.h calls the ARMv8 AES assembly.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" AND CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64")
  enable_language(ASM)
  target_sources(rnqnx_mmkv_core PRIVATE "${_core}/aes/openssl/openssl_aesv8-armx.S")
  # GNU as rejects aese/aesmc unless the crypto extension is selected.
  if(NOT APPLE)
    set_source_files_properties("${_core}/aes/openssl/openssl_aesv8-armx.S"
      PROPERTIES COMPILE_OPTIONS "-march=armv8-a+crypto")
  endif()
endif()
target_compile_definitions(rnqnx_mmkv_core PUBLIC FORCE_POSIX)
if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
  target_compile_definitions(rnqnx_mmkv_core PRIVATE _QNX_SOURCE)
endif()
# The port includes <MMKVCore/MMKV.h>; fakeinclude maps it onto core/.
# SYSTEM: the core is third-party code and its headers are not held to
# rnqnx's warning gate.
target_include_directories(rnqnx_mmkv_core SYSTEM PUBLIC "${_core}/fakeinclude")
target_compile_features(rnqnx_mmkv_core PUBLIC cxx_std_20)
set_target_properties(rnqnx_mmkv_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
find_package(ZLIB REQUIRED)
target_link_libraries(rnqnx_mmkv_core PUBLIC ZLIB::ZLIB)

set(_port "${RNQNX_MMKV_PACKAGE_DIR}")
set(_port_sources
  "${_port}/cpp/HybridMMKV.cpp"
  "${_port}/cpp/HybridMMKVFactory.cpp"
  "${_port}/cpp/MMKVValueChangedListenerRegistry.cpp"
  "${_port}/qnx/HybridMMKVPlatformContext.cpp")
rnqnx_add_nitro_package(
  NAME NitroMmkv
  PACKAGE_DIR "${_port}"
  CONFIG "${CMAKE_CURRENT_LIST_DIR}/qnx-nitro.json"
  SOURCES ${_port_sources}
  INCLUDE_DIRS "${_port}/cpp" "${_port}/qnx")
# Marathon's QNX core keeps interprocess file locks only for multi-process
# instances, and QNX shared memory cannot provide them, so the port refuses
# `mode: 'multi-process'` with mmkv/multi-process-unsupported.
target_compile_definitions(rnqnx_nitro_pkg_NitroMmkv PRIVATE RN_MMKV_SINGLE_PROCESS_ONLY)
target_link_libraries(rnqnx_nitro_pkg_NitroMmkv PUBLIC rnqnx_mmkv_core)
