# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

# React Native DevTools over the Chrome DevTools Protocol: jsinspector-modern's
# HostTarget/InstanceTarget/RuntimeTarget, React Native's
# HermesRuntimeTargetDelegate and an InspectorPackagerConnection to Metro's
# /inspector/device endpoint over Qt WebSockets. OFF by default; see
# docs/getting-started/devtools.md.
#
# Part of the development client only (RNQNX_ENABLE_DEV_SUPPORT), so a release
# build never contains it, and Qt WebSockets is already required there
# (RNQNX_ENABLE_DEV_SUPPORT needs RNQNX_ENABLE_WEBSOCKETS). Even when built, it
# does nothing until the app constructs a QnxInspector (the playground does so
# only for --inspector).
#
# React Native compiles jsinspector-modern with REACT_NATIVE_DEBUGGER_ENABLED
# and hermes_inspector_modern with HERMES_ENABLE_DEBUGGER only when
# CMAKE_BUILD_TYPE matches Debug or REACT_NATIVE_DEBUG_OPTIMIZED is set
# (ReactCommon/jsinspector-modern/CMakeLists.txt,
# ReactCommon/hermes/inspector-modern/CMakeLists.txt); without them the page
# registers but every CDP domain is the fallback stub, so such a build is
# rejected here instead of shipping a debugger that cannot debug.
#
# Host only (Linux, macOS) until a device run proves the Hermes CDP build and
# the inspector thread on the target; QNX is rejected.
option(RNQNX_ENABLE_INSPECTOR
  "Build React Native DevTools support into the development client (host Debug builds only; opt in at run time)"
  OFF)

if(RNQNX_ENABLE_INSPECTOR)
  if(NOT RNQNX_ENABLE_DEV_SUPPORT)
    message(FATAL_ERROR
      "RNQNX_ENABLE_INSPECTOR needs RNQNX_ENABLE_DEV_SUPPORT=ON: the inspector "
      "connects to the Metro server the development client loads from.")
  endif()
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    message(FATAL_ERROR
      "RNQNX_ENABLE_INSPECTOR is host-only (Linux, macOS) until a device run "
      "proves it; CMAKE_SYSTEM_NAME is ${CMAKE_SYSTEM_NAME}.")
  endif()
  if(NOT CMAKE_BUILD_TYPE MATCHES Debug AND NOT REACT_NATIVE_DEBUG_OPTIMIZED)
    message(FATAL_ERROR
      "RNQNX_ENABLE_INSPECTOR needs CMAKE_BUILD_TYPE=Debug (or React Native's "
      "REACT_NATIVE_DEBUG_OPTIMIZED=ON): React Native builds jsinspector-modern "
      "and its Hermes CDP agent with the debugger only then. Got "
      "'${CMAKE_BUILD_TYPE}'.")
  endif()
endif()

# Called by rnqnx_configure_dev_support after rnqnx_dev_support exists, and
# after the React Native renderer modules (jsinspector-modern) are added.
function(rnqnx_configure_inspector)
  if(NOT RNQNX_ENABLE_INSPECTOR OR TARGET rnqnx_inspector)
    return()
  endif()
  if(NOT TARGET rnqnx_hermes OR NOT TARGET hermesvm OR NOT TARGET jsinspector)
    message(FATAL_ERROR
      "RNQNX_ENABLE_INSPECTOR needs the host Hermes build (RNQNX_BUILD_HERMES=ON) "
      "and the React Native renderer modules (RNQNX_FETCH_REACT_NATIVE_DEPS=ON)")
  endif()
  find_package(Qt6 6.12.0 REQUIRED COMPONENTS Core Network WebSockets)

  # React Native's own CMakeLists for HermesRuntimeTargetDelegate and its
  # agent, as for every other ReactCommon module. It links Hermes by the name
  # React Native's Android prefab gives it; rnqnx_hermes carries hermesvm and
  # the Hermes API include directories (cmake/dependencies/Hermes.cmake).
  if(NOT TARGET hermes-engine::hermesvm)
    add_library(hermes-engine::hermesvm ALIAS rnqnx_hermes)
  endif()
  add_subdirectory(
    "${REACT_COMMON_DIR}/hermes/inspector-modern"
    "${CMAKE_BINARY_DIR}/react-native/hermes/inspector-modern")
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    # Same libstdc++ 15 <cstdint> gap ReactNativeRenderer.cmake closes for
    # other upstream modules.
    target_compile_options(hermes_inspector_modern PRIVATE
      "$<$<COMPILE_LANGUAGE:CXX>:-include>"
      "$<$<COMPILE_LANGUAGE:CXX>:cstdint>")
  endif()

  add_library(rnqnx_inspector STATIC
    "${RNQNX_REACT_QT_ROOT}/vnext/src/runtime/InspectorThread.cpp"
    "${RNQNX_REACT_QT_ROOT}/vnext/src/runtime/QtInspectorWebSocket.cpp"
    "${RNQNX_REACT_QT_ROOT}/vnext/src/runtime/QnxInspector.cpp"
    "${RNQNX_REACT_QT_ROOT}/vnext/src/runtime/QnxInspectorRuntime.cpp"
    "${RNQNX_REACT_QT_ROOT}/vnext/include/react-native-qnx/runtime/QnxInspector.h")
  # hermes_inspector_modern is an OBJECT library: linking it directly puts its
  # objects in this archive. jsinspector-modern itself is not linked here: its
  # objects already reach every executable through rnqnx_react_native_renderer
  # (ReactNativeRenderer.cmake), and a second copy would mean a second
  # process-wide inspector singleton.
  target_link_libraries(rnqnx_inspector
    PUBLIC rnqnx_react_host Qt6::Core Qt6::Network
    PRIVATE hermes_inspector_modern Qt6::WebSockets)
  target_compile_definitions(rnqnx_inspector PUBLIC RNQNX_ENABLE_INSPECTOR=1)
  target_compile_definitions(rnqnx_inspector PRIVATE QT_NO_KEYWORDS)
  rnqnx_enable_strict_warnings(rnqnx_inspector)
  if(RNQNX_ENABLE_HOST_SANITIZERS AND
     CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    # Address only, like the QtReactHost host tests: these objects call into
    # Hermes and Qt, which are not built with UBSan's vptr checks.
    target_compile_options(rnqnx_inspector PRIVATE
      -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_inspector PUBLIC -fsanitize=address)
  endif()

  if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
    # A QWebSocketServer stands in for Metro's inspector proxy: the device
    # URL, getPages, connect, CDP round trips through HostTarget, Page.reload,
    # disconnect, reconnect after the proxy restarts, and the page going away
    # on teardown. No Metro and no JavaScript runtime are needed.
    add_executable(qnx_inspector_host_test
      "${RNQNX_REACT_QT_ROOT}/tests/cpp/QnxInspectorHostTest.cpp")
    target_include_directories(qnx_inspector_host_test PRIVATE
      "${RNQNX_REACT_QT_ROOT}/vnext/src/runtime")
    target_link_libraries(qnx_inspector_host_test PRIVATE
      rnqnx_inspector Qt6::WebSockets)
    target_compile_definitions(qnx_inspector_host_test PRIVATE QT_NO_KEYWORDS)
    rnqnx_enable_strict_warnings(qnx_inspector_host_test)
    set_target_properties(qnx_inspector_host_test PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    if(RNQNX_ENABLE_HOST_SANITIZERS AND
       CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
      target_compile_options(qnx_inspector_host_test PRIVATE
        -fsanitize=address -fno-omit-frame-pointer)
    endif()
    add_test(NAME qnx_inspector_host_test
      COMMAND $<TARGET_FILE:qnx_inspector_host_test>)
    set_tests_properties(qnx_inspector_host_test PROPERTIES
      TIMEOUT 60
      ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0:halt_on_error=1")
  endif()
endfunction()
