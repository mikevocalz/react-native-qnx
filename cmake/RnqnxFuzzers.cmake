# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

# libFuzzer targets for native code that parses app-, network- or
# config-supplied input. Each target compiles only the parser it exercises
# plus Qt Core/Gui: no Hermes, React Native, Folly or Qt Quick graph, so a
# fuzz build is a few seconds. See the "Fuzzing" section of CONTRIBUTING.md.
#
#   cmake -S . -B build/fuzz -G Ninja -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
#     -DBUILD_TESTING=OFF -DRNQNX_FETCH_REACT_NATIVE_DEPS=OFF -DRNQNX_BUILD_FUZZERS=ON
option(RNQNX_BUILD_FUZZERS "Build the libFuzzer targets in tests/fuzz (Clang on a Linux or macOS host)" OFF)
if(NOT RNQNX_BUILD_FUZZERS)
  return()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "QNX" OR CMAKE_CROSSCOMPILING)
  message(FATAL_ERROR "RNQNX_BUILD_FUZZERS is a host-only option; QNX and cross builds are not supported")
endif()
if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
  message(FATAL_ERROR "RNQNX_BUILD_FUZZERS supports Linux and macOS hosts only")
endif()
# AppleClang ships without the libFuzzer runtime; use LLVM's clang there.
if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
  message(FATAL_ERROR
    "RNQNX_BUILD_FUZZERS requires LLVM Clang with libFuzzer (found ${CMAKE_CXX_COMPILER_ID}); "
    "pass -DCMAKE_CXX_COMPILER=clang++")
endif()

include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "-fsanitize=fuzzer,address,undefined")
set(CMAKE_REQUIRED_LINK_OPTIONS "-fsanitize=fuzzer,address,undefined")
check_cxx_source_compiles([=[
#include <cstddef>
#include <cstdint>
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t*, std::size_t) { return 0; }
]=] RNQNX_HAVE_LIBFUZZER)
unset(CMAKE_REQUIRED_FLAGS)
unset(CMAKE_REQUIRED_LINK_OPTIONS)
if(NOT RNQNX_HAVE_LIBFUZZER)
  message(FATAL_ERROR
    "${CMAKE_CXX_COMPILER} cannot link -fsanitize=fuzzer,address,undefined; "
    "install the compiler-rt runtime (Ubuntu: libclang-rt-<version>-dev)")
endif()

find_package(Qt6 6.12.0 REQUIRED COMPONENTS Core Gui)

set(_rnqnx_fuzz_root "${CMAKE_CURRENT_LIST_DIR}/..")
set(_rnqnx_fuzz_dir "${_rnqnx_fuzz_root}/tests/fuzz")

# rnqnx_add_fuzzer(<name> SOURCES <code under test...> [INCLUDES <dirs...>])
# Adds rnqnx_fuzz_<name> from tests/fuzz/<Name>Fuzzer.cpp. The code under test
# is compiled into the fuzzer with the same sanitizers so its coverage guides
# the search; Qt itself is not instrumented.
function(rnqnx_add_fuzzer name)
  cmake_parse_arguments(PARSE_ARGV 1 arg "" "" "SOURCES;INCLUDES")
  set(target "rnqnx_fuzz_${name}")
  add_executable(${target} "${_rnqnx_fuzz_dir}/${name}Fuzzer.cpp" ${arg_SOURCES})
  target_include_directories(${target} PRIVATE "${_rnqnx_fuzz_dir}" ${arg_INCLUDES})
  target_link_libraries(${target} PRIVATE Qt6::Core Qt6::Gui)
  # The renderer graph builds with QT_NO_KEYWORDS (Folly defines `signals`).
  target_compile_definitions(${target} PRIVATE QT_NO_KEYWORDS)
  target_compile_options(${target} PRIVATE
    -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined
    -fno-omit-frame-pointer -g)
  target_link_options(${target} PRIVATE -fsanitize=fuzzer,address,undefined)
  rnqnx_enable_strict_warnings(${target})
  set_target_properties(${target} PROPERTIES
    AUTOMOC OFF
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/fuzz")
endfunction()

rnqnx_add_fuzzer(SvgDocument
  SOURCES
    "${_rnqnx_fuzz_root}/native/qt/svg/SvgDocumentValidation.cpp"
    "${_rnqnx_fuzz_root}/native/qt/svg/SvgPathValidation.cpp"
    "${_rnqnx_fuzz_root}/native/qt/svg/SvgTransformValidation.cpp"
  INCLUDES "${_rnqnx_fuzz_root}/native/qt/svg")

rnqnx_add_fuzzer(RnsvgPath
  SOURCES "${_rnqnx_fuzz_root}/native/qt/rnsvg/RnsvgPath.cpp"
  INCLUDES "${_rnqnx_fuzz_root}/native/qt/rnsvg")

rnqnx_add_fuzzer(ImageHash
  SOURCES
    "${_rnqnx_fuzz_root}/vnext/src/views/qt/image/BlurHash.cpp"
    "${_rnqnx_fuzz_root}/vnext/src/views/qt/image/ThumbHash.cpp"
  INCLUDES "${_rnqnx_fuzz_root}/vnext/include")

rnqnx_add_fuzzer(RuntimePreflight
  SOURCES "${_rnqnx_fuzz_root}/vnext/src/runtime/RuntimePreflight.cpp"
  INCLUDES "${_rnqnx_fuzz_root}/vnext/include")

rnqnx_add_fuzzer(WindowChromeConfig
  SOURCES "${_rnqnx_fuzz_root}/native/window-chrome/WindowChromeModel.cpp"
  INCLUDES "${_rnqnx_fuzz_root}/native/window-chrome")
