# Canonical G0-A QNX OS 8 toolchain for Raspberry Pi 4.
#
# Source anchors:
# - QNX Everywhere Porting Guide, "CMake": CMAKE_SYSTEM_NAME QNX,
#   CMAKE_SYSTEM_PROCESSOR aarch64, q++, gcc_ntoaarch64le, QNX_TARGET sysroot.
# - QNX SDP 8 Utilities Reference, "q++, qcc": gcc_ntoaarch64le target.
#
# The installed target list still must be captured with qcc -V. This file only
# prepares the documented target; scripts/validate-g0-a.sh performs the gate.

set(CMAKE_SYSTEM_NAME QNX)
set(CMAKE_SYSTEM_VERSION 8.0)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

if("$ENV{QNX_HOST}" STREQUAL "")
  message(FATAL_ERROR
    "QNX_HOST is empty. Source qnxsdp-env.sh from the installed QNX SDP 8.0 environment.")
endif()

if("$ENV{QNX_TARGET}" STREQUAL "")
  message(FATAL_ERROR
    "QNX_TARGET is empty. Source qnxsdp-env.sh from the installed QNX SDP 8.0 environment.")
endif()

file(TO_CMAKE_PATH "$ENV{QNX_HOST}" RNQNX_QNX_HOST)
file(TO_CMAKE_PATH "$ENV{QNX_TARGET}" RNQNX_QNX_TARGET)

set(RNQNX_QCC_TARGET "gcc_ntoaarch64le" CACHE STRING
  "Installed qcc target used for the QNX Pi 4 build")
if(NOT RNQNX_QCC_TARGET STREQUAL "gcc_ntoaarch64le")
  message(FATAL_ERROR
    "The qnx-pi4 preset requires gcc_ntoaarch64le; got ${RNQNX_QCC_TARGET}. Record qcc -V before changing this lock.")
endif()

# On Windows the QNX host tools ship as .exe; find_program tolerates the
# extension while preserving the explicit QNX host path.
find_program(CMAKE_C_COMPILER
  NAMES qcc qcc.exe
  HINTS "${RNQNX_QNX_HOST}/usr/bin"
  NO_DEFAULT_PATH
  REQUIRED
)
find_program(CMAKE_CXX_COMPILER
  NAMES q++ q++.exe
  HINTS "${RNQNX_QNX_HOST}/usr/bin"
  NO_DEFAULT_PATH
  REQUIRED
)

# Stop on an SDP older than the supported 8.0.5 (RNQNX_ALLOW_UNSUPPORTED_SDP=ON
# overrides). See cmake/RnqnxQnxSdp.cmake for what each source proves.
include("${CMAKE_CURRENT_LIST_DIR}/../../cmake/RnqnxQnxSdp.cmake")
rnqnx_qnx_sdp_toolchain_check("${RNQNX_QNX_TARGET}" "${CMAKE_C_COMPILER}" "${RNQNX_QCC_TARGET}")

find_program(CMAKE_AR
  NAMES aarch64-unknown-nto-qnx8.0.0-ar aarch64-unknown-nto-qnx8.0.0-ar.exe
  HINTS "${RNQNX_QNX_HOST}/usr/bin"
  NO_DEFAULT_PATH
  REQUIRED
)

find_program(CMAKE_RANLIB
  NAMES aarch64-unknown-nto-qnx8.0.0-ranlib aarch64-unknown-nto-qnx8.0.0-ranlib.exe
  HINTS "${RNQNX_QNX_HOST}/usr/bin"
  NO_DEFAULT_PATH
  REQUIRED
)

set(CMAKE_SYSROOT "${RNQNX_QNX_TARGET}")

# CMake's QCC MOC predefinitions command includes COMPILER_ARG1 but omits
# CMAKE_CXX_FLAGS and COMPILER_TARGET. Keep its architecture and native header
# feature surface identical to ordinary compilation.
set(CMAKE_C_COMPILER_ARG1 "-V${RNQNX_QCC_TARGET} -D_QNX_SOURCE")
set(CMAKE_CXX_COMPILER_ARG1 "-V${RNQNX_QCC_TARGET} -D_QNX_SOURCE")

# qcc/q++ select the OS/CPU variant with -V.  The wrapper ignores CMake's
# generic compiler-target property, so pass the variant through the flags.
# Strict language modes otherwise select a smaller sched_param layout in the
# QNX headers, changing pthread_attr_t's ABI relative to the target libc.
# -fstack-protector-strong is qcc's default, with -fPIE, -pie, -z relro and
# -z now. It is named so the app build does not depend on the wrapper keeping
# that default; scripts/check-qnx-binary-hardening.sh checks the result.
set(CMAKE_C_FLAGS "-V${RNQNX_QCC_TARGET} -D_QNX_SOURCE -fstack-protector-strong" CACHE STRING "Initial C compile flags" FORCE)
set(CMAKE_CXX_FLAGS "-V${RNQNX_QCC_TARGET} -D_QNX_SOURCE -fstack-protector-strong" CACHE STRING "Initial C++ compile flags" FORCE)

# Qt for QNX exports _FORTIFY_SOURCE=2 to every consumer (Qt6::Platform), even
# unoptimized ones; Qt's Linux path adds it only to optimized builds. QNX's
# sys/compiler_gnu.h then warns "_FORTIFY_SOURCE > 0 requires compiling with
# optimization enabled (-O); applying 0 instead", which -Werror turns into an
# error. Fortify is already off at -O0, so undefine it in Debug: the flags come
# after the definitions on the compile line.
#
# These are cache entries, not *_INIT values: CMake's QCC module appends its own
# "-O3 -DNDEBUG" to *_FLAGS_RELEASE_INIT, which would override -O2 below. A -D
# on the command line still wins.
set(CMAKE_C_FLAGS_DEBUG "-g -U_FORTIFY_SOURCE" CACHE STRING "C flags for Debug")
set(CMAKE_CXX_FLAGS_DEBUG "-g -U_FORTIFY_SOURCE" CACHE STRING "C++ flags for Debug")

# React Native builds its own sources with -Werror. At -O2, QCC 12.2.0 (GCC 12)
# reports false maybe-uninitialized and related diagnostics in them. Keep them
# as warnings, and -Werror for everything else. This is the list that
# scripts/qt-public/build-app-qnx.sh and the 2026-11-19 PR 149 build used.
set(RNQNX_QCC_O2_WARNING_DEMOTIONS
  "-Wno-error=maybe-uninitialized -Wno-error=array-bounds -Wno-error=stringop-overflow -Wno-error=restrict -Wno-error=free-nonheap-object -Wno-error=dangling-pointer -Wno-error=use-after-free -Wno-error=null-dereference -Wno-error=stringop-overread -Wno-error=uninitialized")
# Release also gets -D_FORTIFY_SOURCE=2 itself. Before 2026-12-24 only targets
# that link Qt got it, through Qt6::Platform, so the G0 probe and
# rnqnx_playground were optimized without it and imported printf, not
# __printf_chk. Qt's identical definition does not conflict with this one.
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG -D_FORTIFY_SOURCE=2" CACHE STRING "C flags for Release")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG -D_FORTIFY_SOURCE=2 ${RNQNX_QCC_O2_WARNING_DEMOTIONS}"
  CACHE STRING "C++ flags for Release")

set(CMAKE_FIND_ROOT_PATH "${RNQNX_QNX_TARGET}")
# Qt for QNX is built outside the SDP sysroot (scripts/qt-public). Packages are
# searched only under CMAKE_FIND_ROOT_PATH, so add its prefix when given.
# project build-native passes it; try_compile projects inherit it.
if(RNQNX_QT_QNX_PREFIX)
  list(APPEND CMAKE_FIND_ROOT_PATH "${RNQNX_QT_QNX_PREFIX}")
endif()
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES RNQNX_QT_QNX_PREFIX)
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
