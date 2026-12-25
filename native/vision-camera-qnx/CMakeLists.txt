cmake_minimum_required(VERSION 3.31.9)

# VisionCamera (Nitro v1 port) for QNX and Marathon, built from nitrogen's C++
# output for the package's own specs. Off by default (RNQNX_ENABLE_NITRO_VISION_CAMERA).
#
# Inputs: RNQNX_VISION_CAMERA_PACKAGE_DIR (packages/react-native-vision-camera of
# the port) and RNQNX_NITRO_IMAGE_PACKAGE_DIR (packages/react-native-nitro-image),
# for example from scripts/fetch-nitro-package-sources.mjs. Or
# RNQNX_NITRO_VARIANT_DIR_VisionCamera, the output of scripts/nitro-qnx-variant.mjs
# for a build environment without Node.js.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/RnqnxNitroPackage.cmake")

if(NOT DEFINED RNQNX_NITRO_VARIANT_DIR_VisionCamera)
  foreach(_input RNQNX_VISION_CAMERA_PACKAGE_DIR RNQNX_NITRO_IMAGE_PACKAGE_DIR)
    if(NOT ${_input} OR NOT EXISTS "${${_input}}/nitro.json")
      message(FATAL_ERROR "${_input} must point at a Nitro package with nitro.json")
    endif()
  endforeach()
endif()

set(RNQNX_NITRO_VARIANT_RESOLVE
  "react-native-nitro-image=${RNQNX_NITRO_IMAGE_PACKAGE_DIR}")
rnqnx_add_nitro_package(
  NAME VisionCamera
  PACKAGE_DIR "${RNQNX_VISION_CAMERA_PACKAGE_DIR}"
  CONFIG "${CMAKE_CURRENT_LIST_DIR}/qnx-nitro.json"
  RESOLVE "${RNQNX_NITRO_VARIANT_RESOLVE}"
  SOURCES
    cpp/VisionCamera.cpp
    cpp/HybridNativeThreadFactory.cpp
    cpp/HybridFrameConverter.cpp
    "cpp/HybridImageSpecCxx+NitroImage.qnx.cpp"
  INCLUDE_DIRS "${CMAKE_CURRENT_LIST_DIR}/cpp")
