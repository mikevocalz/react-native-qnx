cmake_minimum_required(VERSION 3.31.9)
project(react-native-qnx VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RNQNX_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" ON)
# Before any target: the embed library turns on position-independent code.
include(cmake/RnqnxEmbed.cmake)
option(RNQNX_ENABLE_HOST_SANITIZERS "Enable ASan and UBSan for host tests" ON)
option(RNQNX_ENABLE_INPUT_LIFECYCLE
  "Enable experimental Qt pointer cancellation and terminal payload fixes" OFF)
if(RNQNX_ENABLE_INPUT_LIFECYCLE AND NOT
   CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
  message(FATAL_ERROR "RNQNX_ENABLE_INPUT_LIFECYCLE requires a Linux, macOS or QNX Qt host")
endif()
option(RNQNX_ENABLE_TEXT_INPUT_CONTRACT "Enable experimental owned TextInput editing and selection contract" OFF)
if(RNQNX_ENABLE_TEXT_INPUT_CONTRACT AND NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
  message(FATAL_ERROR "RNQNX_ENABLE_TEXT_INPUT_CONTRACT requires Linux, Darwin or QNX Qt host")
endif()
option(RNQNX_ENABLE_ACCESSIBILITY_BRIDGE "Enable experimental generic View Qt accessibility semantics" OFF)
if(RNQNX_ENABLE_ACCESSIBILITY_BRIDGE AND NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
  message(FATAL_ERROR "RNQNX_ENABLE_ACCESSIBILITY_BRIDGE requires Linux, Darwin or QNX Qt host")
endif()
option(RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM
  "Let a snapping ScrollView's flick carry past the next snap point (experimental until a device run)" OFF)
if(RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM AND NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
  message(FATAL_ERROR "RNQNX_ENABLE_SCROLL_FLICK_MOMENTUM requires Linux, Darwin or QNX Qt host")
endif()
option(RNQNX_REQUIRE_FULL_HOST_RENDERER
  "Require the Qt/Hermes/React host graph instead of silently skipping it" OFF)
option(RNQNX_G0_PROBE_ONLY "Build only the G0 C++20 probe on QNX" OFF)

function(rnqnx_enable_strict_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
    if(RNQNX_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    if(RNQNX_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

function(rnqnx_add_runtime_baseline_supervisor)
  if(CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
    add_executable(rnqnx_runtime_baseline_supervisor
      native/platform/qnx/tools/runtime-baseline-supervisor.cpp)
    rnqnx_enable_strict_warnings(rnqnx_runtime_baseline_supervisor)
    set_target_properties(rnqnx_runtime_baseline_supervisor PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  endif()
endfunction()

include(CTest)
option(RNQNX_ENABLE_VULKAN "Test Qt Quick Vulkan and select it for the QNX playground" OFF)
if(RNQNX_ENABLE_VULKAN)
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|QNX)$" OR RNQNX_G0_PROBE_ONLY)
    message(FATAL_ERROR "Vulkan requires Linux or QNX outside the G0-only build")
  endif()
  find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Quick)
  get_target_property(rnqnx_gui_features Qt6::Gui QT_ENABLED_PUBLIC_FEATURES)
  if(NOT "vulkan" IN_LIST rnqnx_gui_features)
    message(FATAL_ERROR "RNQNX_ENABLE_VULKAN requires a Vulkan-enabled Qt6::Gui. Check RNQNX_QT_QNX_PREFIX and the target Qt build.")
  endif()
  add_executable(rnqnx_vulkan_probe vnext/probes/gpu/VulkanProbe.cpp)
  target_link_libraries(rnqnx_vulkan_probe PRIVATE Qt6::Quick)
  rnqnx_enable_strict_warnings(rnqnx_vulkan_probe)
endif()
option(RNQNX_BUILD_DAWN_PROBE "Check an externally supplied Vulkan Dawn checkout" OFF)
if(RNQNX_BUILD_DAWN_PROBE)
  if(NOT RNQNX_ENABLE_VULKAN)
    message(FATAL_ERROR "RNQNX_BUILD_DAWN_PROBE requires RNQNX_ENABLE_VULKAN")
  endif()
  add_subdirectory(vnext/probes/gpu)
endif()
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxQtNative.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxRuntimeTrace.cmake)
rnqnx_add_runtime_trace()

option(RNQNX_BUILD_QNX_SYSTEMS_PROBES "Build finite native systems diagnostics" OFF)
if(RNQNX_BUILD_QNX_SYSTEMS_PROBES)
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxSystemsProbes.cmake)
  rnqnx_add_systems_probe()
endif()

# Installed React Native, resolved through the workspace rather than assumed.
set(RNQNX_REACT_NATIVE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/node_modules/react-native")
option(RNQNX_FETCH_REACT_NATIVE_DEPS
  "Fetch React Native's pinned C++ third-party dependencies" ON)

# Hermes is a long build and is not needed by most changes, so it is opt-in:
#   cmake --preset macos-host-tests -DRNQNX_BUILD_HERMES=ON
option(RNQNX_BUILD_HERMES "Build Hermes from source for the host" OFF)
option(RNQNX_BUILD_HERMES_QNX "Link the cross-built QNX Hermes/JSI probe" OFF)
option(RNQNX_BUILD_NITRO_QNX "Build the QNX Nitro shared C++ runtime" OFF)
option(RNQNX_ENABLE_NITRO_QT_DISPATCHER
  "Enable the experimental owned Qt/JS Nitro dispatcher and its native probe" OFF)
option(RNQNX_ENABLE_NITRO_HYBRID_VIEWS
  "Mount Nitro HybridViews (hand-written C++ descriptors) on the Qt Quick renderer" OFF)
option(RNQNX_BUILD_EXPO_MODULES_QNX "Build the QNX Expo Modules JSI bootstrap" OFF)
option(RNQNX_BUILD_REACT_QNX
  "Build the full React Native + Hermes + Fabric + Qt Quick QNX target graph" OFF)
option(RNQNX_BUILD_PLAYGROUND_QNX
  "Build the visual Qt Quick/Fabric playground for QNX" OFF)
option(RNQNX_BUILD_MARATHON_HOST
  "Build the experimental Linux/Wayland MarathonOS React Native host" OFF)
option(RNQNX_MARATHON_HOST_NITRO
  "Link and install the Marathon Nitro v1 adapter with the Qt dispatcher in the Marathon host" OFF)
option(RNQNX_ENABLE_TIMING_PROBE
  "Add --timing-json startup/frame-swap/RSS recording to the playground (Linux, macOS and QNX)" OFF)
if(RNQNX_ENABLE_TIMING_PROBE AND NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin|QNX)$")
  message(FATAL_ERROR "RNQNX_ENABLE_TIMING_PROBE supports Linux, Darwin and QNX only")
endif()
option(RNQNX_BUILD_FORGE_QNX
  "Build the opt-in native Forge Rust engine owner for QNX" OFF)

if(RNQNX_BUILD_FORGE_QNX)
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxForge.cmake)
  rnqnx_add_forge_runtime(QNX)
endif()

if(RNQNX_BUILD_PLAYGROUND_QNX)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "QNX" OR NOT RNQNX_BUILD_REACT_QNX)
    message(FATAL_ERROR
      "RNQNX_BUILD_PLAYGROUND_QNX requires QNX and RNQNX_BUILD_REACT_QNX=ON")
  endif()
endif()

if(RNQNX_REQUIRE_FULL_HOST_RENDERER)
  if(CMAKE_SYSTEM_NAME STREQUAL "QNX" OR NOT BUILD_TESTING OR
     NOT RNQNX_BUILD_HERMES OR NOT RNQNX_FETCH_REACT_NATIVE_DEPS)
    message(FATAL_ERROR
      "RNQNX_REQUIRE_FULL_HOST_RENDERER requires a host build with "
      "BUILD_TESTING, RNQNX_BUILD_HERMES and RNQNX_FETCH_REACT_NATIVE_DEPS enabled")
  endif()
endif()

include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxReactQt.cmake)

# This target is the executable G0-A language/runtime proof. Compiling it on a
# host validates the TU itself; only a qcc cross-build followed by execution on
# the Pi satisfies G0-A.
if(CMAKE_SYSTEM_NAME STREQUAL "QNX" OR BUILD_TESTING)
  find_package(Threads REQUIRED)
  add_executable(rnqnx_g0_cxx20_probe
    vnext/probes/cxx20/main.cpp
  )
  target_link_libraries(rnqnx_g0_cxx20_probe PRIVATE Threads::Threads)
  rnqnx_enable_strict_warnings(rnqnx_g0_cxx20_probe)
  set_target_properties(rnqnx_g0_cxx20_probe PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )

  if(BUILD_TESTING)
    add_test(NAME rnqnx_g0_cxx20_probe
      COMMAND $<TARGET_FILE:rnqnx_g0_cxx20_probe>)
    set_tests_properties(rnqnx_g0_cxx20_probe PROPERTIES
      PASS_REGULAR_EXPRESSION
        "RNQNX_G0_CXX20_OK ranges=12 designated=21 (jthread=34|thread=34 jthread=unsupported)"
    )
  endif()
endif()

# Gesture Handler recognizer registry: pure C++ with no Qt or React dependency,
# so it is host-tested everywhere. Device behavior is a separate gate.
if(BUILD_TESTING AND NOT CMAKE_SYSTEM_NAME STREQUAL "QNX")
  add_executable(rnqnx_gesture_core_test
    vnext/src/gesture/GestureHandlerCore.cpp
    tests/native/gesture-handler/GestureHandlerCoreTest.cpp
  )
  target_include_directories(rnqnx_gesture_core_test PRIVATE vnext/include)
  rnqnx_enable_strict_warnings(rnqnx_gesture_core_test)
  set_target_properties(rnqnx_gesture_core_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
  )
  add_test(NAME rnqnx_gesture_core_test
    COMMAND $<TARGET_FILE:rnqnx_gesture_core_test>)
  set_tests_properties(rnqnx_gesture_core_test PROPERTIES
    PASS_REGULAR_EXPRESSION "RNQNX_GESTURE_CORE_OK")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
  message(STATUS "Configuring react-native-qnx for QNX")

  if(NOT RNQNX_G0_PROBE_ONLY)
    # Screen is a window-system probe and possible future bare-Screen path. The
    # component backend is Qt Quick, which remains behind G0-B.
    add_library(qnx_platform STATIC
      native/platform/qnx/screen/QnxScreenSurface.cpp
    )
    target_include_directories(qnx_platform PUBLIC
      ${CMAKE_CURRENT_SOURCE_DIR}/native/platform/qnx
    )
    target_link_libraries(qnx_platform PUBLIC screen)
    rnqnx_enable_strict_warnings(qnx_platform)

    add_executable(rnqnx_playground
      native/platform/qnx/application/main.cpp
      vnext/src/runtime/CrashReporting.cpp
    )
    target_include_directories(rnqnx_playground PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/vnext/include)
    target_link_libraries(rnqnx_playground PRIVATE qnx_platform)
    rnqnx_enable_strict_warnings(rnqnx_playground)
    set_target_properties(rnqnx_playground PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
  endif()

  if(RNQNX_BUILD_NITRO_QNX)
    add_subdirectory(packages/qnx-nitro-runtime)
  endif()

  if(RNQNX_BUILD_EXPO_MODULES_QNX)
    add_subdirectory(packages/expo-modules-core-qnx)
  endif()

  if(RNQNX_BUILD_HERMES_QNX)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/HermesQNX.cmake)

    add_executable(rnqnx_hermes_qnx_probe
      vnext/probes/hermes/main.cpp
    )
    target_link_libraries(rnqnx_hermes_qnx_probe PRIVATE
      rnqnx_hermes
      Threads::Threads
    )
    rnqnx_enable_strict_warnings(rnqnx_hermes_qnx_probe)
    set_target_properties(rnqnx_hermes_qnx_probe PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )

    if(RNQNX_BUILD_NITRO_QNX AND RNQNX_BUILD_EXPO_MODULES_QNX)
      add_executable(rnqnx_runtime_qnx_probe
        vnext/probes/runtime-qnx/main.cpp
      )
      target_link_libraries(rnqnx_runtime_qnx_probe PRIVATE
        rnqnx_nitro_qnx
        rnqnx_expo_modules_qnx
        rnqnx_hermes
        Threads::Threads
      )
      rnqnx_enable_strict_warnings(rnqnx_runtime_qnx_probe)
      set_target_properties(rnqnx_runtime_qnx_probe PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
      )
    endif()
  endif()

  if(RNQNX_BUILD_REACT_QNX)
    if(NOT RNQNX_BUILD_HERMES_QNX)
      message(FATAL_ERROR
        "RNQNX_BUILD_REACT_QNX requires RNQNX_BUILD_HERMES_QNX=ON")
    endif()
    if(NOT RNQNX_FETCH_REACT_NATIVE_DEPS)
      message(FATAL_ERROR
        "RNQNX_BUILD_REACT_QNX requires RNQNX_FETCH_REACT_NATIVE_DEPS=ON")
    endif()

    find_package(Qt6 6.12.0 REQUIRED COMPONENTS Core Gui Qml Quick)
    message(STATUS
      "Qt ${Qt6_VERSION} found; building full React/Fabric/Qt Quick QNX targets")

    rnqnx_add_qt_views_target()
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/ReactNativeThirdParty.cmake)
    add_executable(rnqnx_folly_qnx_probe vnext/probes/folly-qnx/main.cpp)
    target_link_libraries(rnqnx_folly_qnx_probe PRIVATE
      rnqnx_folly_runtime Threads::Threads)
    rnqnx_enable_strict_warnings(rnqnx_folly_qnx_probe)
    set_target_properties(rnqnx_folly_qnx_probe PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/ReactNativeRenderer.cmake)
    rnqnx_add_fabric_adapter_target()
    rnqnx_add_react_host_target()
    # librnqnx-embed for a QNX shell that mounts apps in its own window.
    rnqnx_add_embed_target()

    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxInputLifecycle.cmake)
    rnqnx_add_input_lifecycle_probe()

    if(RNQNX_ENABLE_NITRO_QT_DISPATCHER)
      if(NOT RNQNX_BUILD_NITRO_QNX)
        message(FATAL_ERROR "Qt Nitro dispatcher requires RNQNX_BUILD_NITRO_QNX")
      endif()
      include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxNitroQt.cmake)
      rnqnx_add_nitro_qt_dispatcher()
    endif()

    if(RNQNX_BUILD_PLAYGROUND_QNX)
      rnqnx_add_runtime_baseline_supervisor()
      add_executable(rnqnx_playground_qnx vnext/probes/playground/main.cpp)
      target_link_libraries(rnqnx_playground_qnx PRIVATE rnqnx_react_host)
      # The prebuilt Pi 400 development runner is this target built with
      # RNQNX_ENABLE_DEV_SUPPORT=ON; without the link it rejects --dev-server.
      if(TARGET rnqnx_dev_support)
        target_link_libraries(rnqnx_playground_qnx PRIVATE rnqnx_dev_support)
      endif()
      if(RNQNX_ENABLE_VULKAN)
        target_compile_definitions(rnqnx_playground_qnx PRIVATE RNQNX_ENABLE_VULKAN=1)
      endif()
      rnqnx_link_runtime_extensions(rnqnx_playground_qnx)
      if(RNQNX_BUILD_NITRO_QNX)
        target_link_libraries(rnqnx_playground_qnx PRIVATE rnqnx_nitro_qnx)
        target_compile_definitions(rnqnx_playground_qnx PRIVATE
          RNQNX_PLAYGROUND_NITRO_QNX=1)
      endif()
      if(RNQNX_ENABLE_NITRO_QT_DISPATCHER)
        target_link_libraries(rnqnx_playground_qnx PRIVATE rnqnx_nitro_qt)
        target_compile_definitions(rnqnx_playground_qnx PRIVATE
          RNQNX_PLAYGROUND_NITRO_QT=1)
      endif()
      if(RNQNX_ENABLE_TIMING_PROBE)
        target_sources(rnqnx_playground_qnx PRIVATE
          vnext/probes/playground/TimingProbe.cpp
          vnext/probes/timing/QnxProcessMemory.cpp)
        target_include_directories(rnqnx_playground_qnx PRIVATE
          vnext/probes/playground vnext/probes/timing)
        target_compile_definitions(rnqnx_playground_qnx PRIVATE RNQNX_ENABLE_TIMING_PROBE=1)
      endif()
      rnqnx_enable_strict_warnings(rnqnx_playground_qnx)
      # Lean Hermes consumes precompiled bytecode, supplied with --bundle.
      target_compile_definitions(rnqnx_playground_qnx PRIVATE
        RNQNX_PLAYGROUND_BUNDLE_PATH="")
      set_target_properties(rnqnx_playground_qnx PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
    endif()

    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxReactProbe.cmake)
    rnqnx_add_react_render_probe(rnqnx_react_qnx_probe)

    # ADR-0021 on QNX: the JS-thread test, cross-built so the QEMU VM can run it.
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxJsThreadQnxTest.cmake)
    rnqnx_add_js_thread_qnx_test()
  endif()

else()
  message(STATUS "Configuring react-native-qnx for host development")

  if(BUILD_TESTING)
    # Compile the concrete QNX Screen wrapper against a test-only emulation of
    # the documented QNX 8 Screen C API. This catches API sequencing, resource
    # ownership, and buffer-management bugs without claiming QNX runtime proof.
    add_executable(qnx_screen_surface_host_test
      native/platform/qnx/screen/QnxScreenSurface.cpp
      tests/cpp/qnx-screen-fake/FakeQnxScreen.cpp
      tests/cpp/QnxScreenSurfaceHostTest.cpp
    )
    target_include_directories(qnx_screen_surface_host_test PRIVATE
      ${CMAKE_CURRENT_SOURCE_DIR}/native/platform/qnx/screen
      ${CMAKE_CURRENT_SOURCE_DIR}/tests/cpp/qnx-screen-fake
    )
    rnqnx_enable_strict_warnings(qnx_screen_surface_host_test)

    if(RNQNX_ENABLE_HOST_SANITIZERS AND
       CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
      target_compile_options(qnx_screen_surface_host_test PRIVATE
        -fsanitize=address,undefined
        -fno-sanitize-recover=undefined
        -fno-omit-frame-pointer
      )
      target_link_options(qnx_screen_surface_host_test PRIVATE
        -fsanitize=address,undefined
      )
    endif()

    set_target_properties(qnx_screen_surface_host_test PROPERTIES
      RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    add_test(NAME qnx_screen_surface_host_test
      COMMAND $<TARGET_FILE:qnx_screen_surface_host_test>)
    set_tests_properties(qnx_screen_surface_host_test PROPERTIES
      ENVIRONMENT
        "ASAN_OPTIONS=detect_leaks=0:halt_on_error=1;UBSAN_OPTIONS=halt_on_error=1"
    )

    # Qt Quick view work is developed against an installed host Qt (ADR-0010).
    # It is optional so that a host without Qt still builds and tests the rest.
    # The host component list is the source of truth; see docs/build-qt-modules.md.
    set(RNQNX_QT_HOST_MODULES Core Gui Qml Quick)
    if(RNQNX_REQUIRE_FULL_HOST_RENDERER)
      find_package(Qt6 6.12.0 REQUIRED COMPONENTS ${RNQNX_QT_HOST_MODULES})
    else()
      find_package(Qt6 6.12.0 COMPONENTS ${RNQNX_QT_HOST_MODULES} QUIET)
    endif()
    if(Qt6_FOUND)
      message(STATUS "Qt ${Qt6_VERSION} found; building Qt Quick host targets (minimum 6.12.0)")

      rnqnx_add_qt_views_target()

      # Compiling real React Native renderer headers requires folly and glog,
      # which the installed package does not vendor. Fetching is opt-out because
      # it needs network access on a first configure.
      if(RNQNX_FETCH_REACT_NATIVE_DEPS)
        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/ReactNativeThirdParty.cmake)
        if(RNQNX_BUILD_HERMES)
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/Hermes.cmake)

          add_executable(rnqnx_hermes_probe vnext/probes/hermes/main.cpp)
          target_link_libraries(rnqnx_hermes_probe PRIVATE rnqnx_hermes)
          rnqnx_enable_strict_warnings(rnqnx_hermes_probe)
          set_target_properties(rnqnx_hermes_probe PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
          )
          add_test(NAME rnqnx_hermes_probe
            COMMAND $<TARGET_FILE:rnqnx_hermes_probe>)
          set_tests_properties(rnqnx_hermes_probe PROPERTIES
            PASS_REGULAR_EXPRESSION
              "RNQNX_HERMES_OK arithmetic es6 async-arrow host-function"
          )

          # The VM must not be the HERMES_SLOW_DEBUG build (Hermes.cmake forces
          # it off). Host only: this reads HermesInternal, which the QNX lean VM
          # does not provide.
          add_executable(rnqnx_hermes_build_mode vnext/probes/hermes/build_mode.cpp)
          target_link_libraries(rnqnx_hermes_build_mode PRIVATE rnqnx_hermes)
          rnqnx_enable_strict_warnings(rnqnx_hermes_build_mode)
          set_target_properties(rnqnx_hermes_build_mode PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
          )
          add_test(NAME rnqnx_hermes_build_mode
            COMMAND $<TARGET_FILE:rnqnx_hermes_build_mode>)
          set_tests_properties(rnqnx_hermes_build_mode PROPERTIES
            TIMEOUT 30
            PASS_REGULAR_EXPRESSION "RNQNX_HERMES_BUILD_MODE (Debug|Release)"
            FAIL_REGULAR_EXPRESSION "RNQNX_HERMES_BUILD_MODE_FAIL"
          )

          # The runtime/renderer host: the five pieces React Native ships no
          # generic implementation of. Built after the renderer modules, so the
          # target is declared here and its sources added below.
          set(RNQNX_BUILD_REACT_HOST TRUE)
        endif()

        include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/dependencies/ReactNativeRenderer.cmake)

        if(RNQNX_BUILD_REACT_HOST)
          rnqnx_add_react_host_target()
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxInputLifecycle.cmake)
          rnqnx_add_input_lifecycle_probe()
          if(RNQNX_ENABLE_NITRO_QT_DISPATCHER)
            add_subdirectory(packages/qnx-nitro-runtime)
            include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxNitroQt.cmake)
            rnqnx_add_nitro_qt_dispatcher()
          endif()
          if(RNQNX_ENABLE_NITRO_HYBRID_VIEWS)
            include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxNitroHybridViews.cmake)
            rnqnx_add_nitro_hybrid_views()
          endif()
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxReactProbe.cmake)
          rnqnx_add_react_render_probe(rnqnx_react_render_host_probe)

          add_executable(qt_react_host_host_test
            tests/cpp/QtReactHostHostTest.cpp
          )
          target_link_libraries(qt_react_host_host_test PRIVATE rnqnx_react_host)
          # The version test compares the host's reported React Native version
          # with the pin in this file, read independently of the host build.
          target_compile_definitions(qt_react_host_host_test PRIVATE
            RNQNX_ROOT_PACKAGE_JSON="${CMAKE_CURRENT_SOURCE_DIR}/package.json")
          rnqnx_enable_strict_warnings(qt_react_host_host_test)
          set_target_properties(qt_react_host_host_test PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
          )
          # Bundle the playground with Metro so the test can load real React
          # output rather than hand-written JavaScript. The bundle is a build
          # artifact, not a checked-in file.
          set(RNQNX_PLAYGROUND_BUNDLE "${CMAKE_BINARY_DIR}/rnqnx-playground.bundle.js")
          add_custom_command(
            OUTPUT "${RNQNX_PLAYGROUND_BUNDLE}"
            COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/node_modules/.bin/metro" build
                    index.js --platform qnx --dev false
                    --out "${RNQNX_PLAYGROUND_BUNDLE}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground"
            DEPENDS
              "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground/index.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground/metro.config.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground/qnx-asset.png"
              "${CMAKE_CURRENT_SOURCE_DIR}/packages/metro-config-qnx/src/index.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/packages/react-native-qnx/Libraries/Utilities/Platform.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/packages/react-native-qnx/Libraries/NativeComponent/BaseViewConfig.js"
            COMMENT "Bundling apps/rn-playground for qnx"
            VERBATIM
          )
          add_custom_target(rnqnx_playground_bundle
            DEPENDS "${RNQNX_PLAYGROUND_BUNDLE}")
          add_dependencies(qt_react_host_host_test rnqnx_playground_bundle)
          target_compile_definitions(qt_react_host_host_test PRIVATE
            RNQNX_PLAYGROUND_BUNDLE_PATH="${RNQNX_PLAYGROUND_BUNDLE}")

          # A runnable window, so the rendered app can be looked at rather than
          # only asserted. Also renders to a PNG for machines with no display.
          rnqnx_add_runtime_baseline_supervisor()
          add_executable(rnqnx_playground_host vnext/probes/playground/main.cpp)
          target_link_libraries(rnqnx_playground_host PRIVATE rnqnx_react_host)
          if(TARGET rnqnx_dev_support)
            target_link_libraries(rnqnx_playground_host PRIVATE rnqnx_dev_support)
          endif()
          rnqnx_link_runtime_extensions(rnqnx_playground_host)
          rnqnx_enable_strict_warnings(rnqnx_playground_host)
          add_dependencies(rnqnx_playground_host rnqnx_playground_bundle)
          if(RNQNX_ENABLE_TIMING_PROBE)
            target_sources(rnqnx_playground_host PRIVATE vnext/probes/playground/TimingProbe.cpp)
            target_include_directories(rnqnx_playground_host PRIVATE vnext/probes/playground)
            target_compile_definitions(rnqnx_playground_host PRIVATE RNQNX_ENABLE_TIMING_PROBE=1)
          endif()
          target_compile_definitions(rnqnx_playground_host PRIVATE
            RNQNX_PLAYGROUND_BUNDLE_PATH="${RNQNX_PLAYGROUND_BUNDLE}")
          set_target_properties(rnqnx_playground_host PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
          )
          add_test(NAME rnqnx_playground_screenshot
            COMMAND "${CMAKE_COMMAND}"
              "-DPROBE=$<TARGET_FILE:rnqnx_playground_host>"
              "-DBUNDLE=${RNQNX_PLAYGROUND_BUNDLE}"
              "-DWORK_DIR=${CMAKE_BINARY_DIR}/playground-positive"
              -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/PlaygroundScreenshot.cmake")
          add_test(NAME rnqnx_playground_rejects_start_failure
            COMMAND "${CMAKE_COMMAND}"
              "-DPROBE=$<TARGET_FILE:rnqnx_playground_host>"
              "-DBUNDLE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/runtime-baseline/start-failure.js"
              "-DWORK_DIR=${CMAKE_BINARY_DIR}/playground-start-failure"
              -DEXPECT_FAILURE=RNQNX_TEST_APPLICATION_START_FAILURE
              -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/PlaygroundScreenshot.cmake")
          # Native runner preflight (hardening item A4): the stock runner's
          # details lack a module the app adds, so the app is refused before
          # any JavaScript runs; the custom runner's details list it, so the
          # same app runs. Host only; it proves nothing about a device.
          set(RNQNX_PREFLIGHT_FIXTURES "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/runner-preflight")
          add_test(NAME rnqnx_playground_rejects_added_module
            COMMAND "${CMAKE_COMMAND}"
              "-DPROBE=$<TARGET_FILE:rnqnx_playground_host>"
              "-DBUNDLE=${RNQNX_PLAYGROUND_BUNDLE}"
              "-DWORK_DIR=${CMAKE_BINARY_DIR}/playground-preflight-stock"
              "-DEXTRA_ARGS=--runner-details|${RNQNX_PREFLIGHT_FIXTURES}/runtime-stock.json|--app-requirements|${RNQNX_PREFLIGHT_FIXTURES}/app-added-module.json"
              -DEXPECT_BOUNDARY=PREFLIGHT
              "-DEXPECT_FAILURE=needs a native build"
              -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/PlaygroundScreenshot.cmake")
          add_test(NAME rnqnx_playground_accepts_added_module_in_custom_runner
            COMMAND "${CMAKE_COMMAND}"
              "-DPROBE=$<TARGET_FILE:rnqnx_playground_host>"
              "-DBUNDLE=${RNQNX_PLAYGROUND_BUNDLE}"
              "-DWORK_DIR=${CMAKE_BINARY_DIR}/playground-preflight-custom"
              "-DEXTRA_ARGS=--runner-details|${RNQNX_PREFLIGHT_FIXTURES}/runtime-custom.json|--app-requirements|${RNQNX_PREFLIGHT_FIXTURES}/app-added-module.json"
              -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/PlaygroundScreenshot.cmake")
          add_test(NAME rnqnx_playground_rejects_stop_failure
            COMMAND "${CMAKE_COMMAND}"
              "-DPROBE=$<TARGET_FILE:rnqnx_playground_host>"
              "-DBUNDLE=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/runtime-baseline/stop-failure.js"
              "-DWORK_DIR=${CMAKE_BINARY_DIR}/playground-stop-failure"
              -DEXPECT_FAILURE=RNQNX_TEST_APPLICATION_STOP_FAILURE
              -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/PlaygroundScreenshot.cmake")
          set_tests_properties(rnqnx_playground_screenshot
            rnqnx_playground_rejects_start_failure
            rnqnx_playground_rejects_stop_failure PROPERTIES TIMEOUT 30)
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxPlaygroundErrorTests.cmake)
          rnqnx_add_playground_error_tests()
          rnqnx_add_embed_target()

          # ASan's allocator is installed process-wide by interposition, so
          # heap use-after-free is caught in the React Native and Qt libraries
          # this links even though they are not themselves instrumented. That
          # is what makes the event-beat lifetime case a real test rather than
          # a coin flip: without it, reading a destroyed beat only sometimes
          # touches an unmapped page.
          if(RNQNX_ENABLE_HOST_SANITIZERS AND
             CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
            target_compile_options(qt_react_host_host_test PRIVATE
              -fsanitize=address
              -fno-omit-frame-pointer
            )
            target_link_options(qt_react_host_host_test PRIVATE
              -fsanitize=address
            )
          endif()

          add_test(NAME qt_react_host_host_test
            COMMAND $<TARGET_FILE:qt_react_host_host_test> -platform offscreen)
          # Qt and Hermes both allocate singletons that outlive main, exactly as
          # for the other sanitized host tests.
          set_tests_properties(qt_react_host_host_test PROPERTIES
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0"
          )

          # Deep-link input through the public Linking API (LinkingManager).
          set(RNQNX_LINKING_BUNDLE "${CMAKE_BINARY_DIR}/rnqnx-linking.bundle.js")
          add_custom_command(
            OUTPUT "${RNQNX_LINKING_BUNDLE}"
            COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/node_modules/.bin/metro" build
                    linking-probe.js --platform qnx --dev false --max-workers 2
                    --out "${RNQNX_LINKING_BUNDLE}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground"
            DEPENDS
              "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground/linking-probe.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/apps/rn-playground/metro.config.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/packages/react-native-qnx/Libraries/Linking/Linking.js"
              "${CMAKE_CURRENT_SOURCE_DIR}/pnpm-lock.yaml"
            COMMENT "Bundling the Linking probe for qnx"
            VERBATIM
          )
          add_custom_target(rnqnx_linking_bundle DEPENDS "${RNQNX_LINKING_BUNDLE}")
          add_executable(rnqnx_linking_runtime_test tests/native/linking/LinkingRuntimeTest.cpp)
          target_link_libraries(rnqnx_linking_runtime_test PRIVATE rnqnx_react_host)
          rnqnx_enable_strict_warnings(rnqnx_linking_runtime_test)
          set_target_properties(rnqnx_linking_runtime_test PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
          add_dependencies(rnqnx_linking_runtime_test rnqnx_linking_bundle)
          add_test(NAME rnqnx_linking_runtime_test
            COMMAND $<TARGET_FILE:rnqnx_linking_runtime_test> "${RNQNX_LINKING_BUNDLE}" -platform offscreen)
          set_tests_properties(rnqnx_linking_runtime_test PROPERTIES
            TIMEOUT 60
            PASS_REGULAR_EXPRESSION "RNQNX_LINKING_RUNTIME_OK"
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QUICK_BACKEND=software")

          # ADR-0021: JavaScript on its own thread, opt-in. Host evidence only.
          # Own target, because the cases construct hosts with the flag on and
          # a five-second blocked-JS case.
          add_executable(qt_react_host_js_thread_host_test
            tests/cpp/QtReactHostJsThreadHostTest.cpp
          )
          target_link_libraries(qt_react_host_js_thread_host_test PRIVATE rnqnx_react_host)
          target_compile_definitions(qt_react_host_js_thread_host_test PRIVATE
            RNQNX_JS_THREAD_SCRIPT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/js-thread"
            RNQNX_JS_THREAD_SCRIPT_EXT=".js")
          rnqnx_enable_strict_warnings(qt_react_host_js_thread_host_test)
          set_target_properties(qt_react_host_js_thread_host_test PROPERTIES
            RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
          )
          if(RNQNX_ENABLE_HOST_SANITIZERS AND
             CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
            target_compile_options(qt_react_host_js_thread_host_test PRIVATE
              -fsanitize=address
              -fno-omit-frame-pointer
            )
            target_link_options(qt_react_host_js_thread_host_test PRIVATE
              -fsanitize=address
            )
          endif()
          add_test(NAME qt_react_host_js_thread_host_test
            COMMAND $<TARGET_FILE:qt_react_host_js_thread_host_test> -platform offscreen)
          set_tests_properties(qt_react_host_js_thread_host_test PROPERTIES
            ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QUICK_BACKEND=software"
            TIMEOUT 120
          )

          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxRuntimeRobustnessTests.cmake)
          rnqnx_add_runtime_robustness_host_test()
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxExpoImageHostTests.cmake)
          rnqnx_add_expo_image_host_tests()
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxWorkletsHostTests.cmake)
          rnqnx_add_worklets_host_tests()
          include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxLegendListHostTests.cmake)
          rnqnx_add_legend_list_host_tests()
        endif()

        add_executable(rnqnx_rn_headers_probe
          vnext/probes/rn-headers/main.cpp
        )
        target_link_libraries(rnqnx_rn_headers_probe PRIVATE
          rnqnx_react_native_headers
          rnqnx_views_qt
        )
        rnqnx_enable_strict_warnings(rnqnx_rn_headers_probe)
        set_target_properties(rnqnx_rn_headers_probe PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        )
        add_test(NAME rnqnx_rn_headers_probe
          COMMAND $<TARGET_FILE:rnqnx_rn_headers_probe>)
        set_tests_properties(rnqnx_rn_headers_probe PROPERTIES
          PASS_REGULAR_EXPRESSION
            "RNQNX_RN_HEADERS_OK tag=42 frame=10.0,20.0,100.0x50.0"
        )

        rnqnx_add_fabric_adapter_target()

        add_executable(shadow_view_mutation_adapter_host_test
          tests/cpp/ShadowViewMutationAdapterHostTest.cpp
        )
        target_link_libraries(shadow_view_mutation_adapter_host_test
          PRIVATE rnqnx_fabric_adapter)
        rnqnx_enable_strict_warnings(shadow_view_mutation_adapter_host_test)
        set_target_properties(shadow_view_mutation_adapter_host_test PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        )
        add_test(NAME shadow_view_mutation_adapter_host_test
          COMMAND $<TARGET_FILE:shadow_view_mutation_adapter_host_test>
                  -platform offscreen)

        # Per-edge View borders, read back from rendered pixels.
        add_executable(view_border_host_test
          tests/cpp/ViewBorderHostTest.cpp
        )
        target_link_libraries(view_border_host_test
          PRIVATE rnqnx_fabric_adapter)
        rnqnx_enable_strict_warnings(view_border_host_test)
        set_target_properties(view_border_host_test PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        )
        add_test(NAME view_border_host_test
          COMMAND $<TARGET_FILE:view_border_host_test>
                  -platform offscreen)
        set_tests_properties(view_border_host_test PROPERTIES
          ENVIRONMENT "QT_QUICK_BACKEND=software"
          TIMEOUT 60
        )

        # The data: URI image provider keeps its "rnqnx" id in every binary
        # but librnqnx-embed, including builds with RNQNX_BUILD_EMBED=ON.
        add_executable(image_provider_id_host_test
          tests/cpp/ImageProviderIdHostTest.cpp
        )
        target_link_libraries(image_provider_id_host_test
          PRIVATE rnqnx_fabric_adapter)
        rnqnx_enable_strict_warnings(image_provider_id_host_test)
        set_target_properties(image_provider_id_host_test PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        )
        add_test(NAME image_provider_id_host_test
          COMMAND $<TARGET_FILE:image_provider_id_host_test>
                  -platform offscreen)
        set_tests_properties(image_provider_id_host_test PROPERTIES
          PASS_REGULAR_EXPRESSION "RNQNX_IMAGE_PROVIDER_ID_OK"
          TIMEOUT 60
        )


        # The full pipeline: a real ShadowTree commit, React Native's differ,
        # MountingCoordinator, the adapter, and Yoga's geometry on Qt items.
        add_executable(shadow_tree_mounting_host_test
          tests/cpp/ShadowTreeMountingHostTest.cpp
        )
        target_link_libraries(shadow_tree_mounting_host_test
          PRIVATE rnqnx_fabric_adapter)
        rnqnx_enable_strict_warnings(shadow_tree_mounting_host_test)
        set_target_properties(shadow_tree_mounting_host_test PROPERTIES
          RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
        )
        add_test(NAME shadow_tree_mounting_host_test
          COMMAND $<TARGET_FILE:shadow_tree_mounting_host_test>
                  -platform offscreen)
      endif()

      add_executable(qtquick_mounting_layer_host_test
        tests/cpp/QtQuickMountingLayerHostTest.cpp
      )
      target_link_libraries(qtquick_mounting_layer_host_test
        PRIVATE rnqnx_views_qt)
      rnqnx_enable_strict_warnings(qtquick_mounting_layer_host_test)

      if(RNQNX_ENABLE_HOST_SANITIZERS AND
         CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
        target_compile_options(qtquick_mounting_layer_host_test PRIVATE
          -fsanitize=address,undefined
          -fno-sanitize-recover=undefined
          -fno-omit-frame-pointer
        )
        target_link_options(qtquick_mounting_layer_host_test PRIVATE
          -fsanitize=address,undefined
        )
      endif()

      set_target_properties(qtquick_mounting_layer_host_test PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
      )
      add_test(NAME qtquick_mounting_layer_host_test
        COMMAND $<TARGET_FILE:qtquick_mounting_layer_host_test>
                -platform offscreen)
      # Qt allocates engine-lifetime singletons that outlive main, so leak
      # detection stays off here exactly as it does for the Screen host test.
      set_tests_properties(qtquick_mounting_layer_host_test PROPERTIES
        ENVIRONMENT
          "ASAN_OPTIONS=detect_leaks=0:halt_on_error=1;UBSAN_OPTIONS=halt_on_error=1"
      )

      add_executable(rnqnx_qtquick_host_probe
        vnext/probes/qtquick/main.cpp
      )
      target_link_libraries(rnqnx_qtquick_host_probe PRIVATE rnqnx_views_qt)
      rnqnx_enable_strict_warnings(rnqnx_qtquick_host_probe)
      set_target_properties(rnqnx_qtquick_host_probe PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
      )

      # Offscreen keeps the test headless. A windowed run is a manual command,
      # and neither one is evidence for the Pi.
      add_test(NAME rnqnx_qtquick_host_probe
        COMMAND $<TARGET_FILE:rnqnx_qtquick_host_probe> -platform offscreen)
      set_tests_properties(rnqnx_qtquick_host_probe PROPERTIES
        PASS_REGULAR_EXPRESSION "RNQNX_QTQUICK_HOST_OK items=1000"
      )
    else()
      message(STATUS "Qt6 >= 6.12.0 not found; skipping Qt Quick host targets")
    endif()
  endif()

endif()

# Opt-in native Linux Wayland host. Always configured after the existing
# host Qt/Fabric/Hermes graph; never add or relink QNX Screen targets.
if(RNQNX_BUILD_MARATHON_HOST)
  if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "RNQNX_BUILD_MARATHON_HOST is Linux-only")
  endif()
  if(NOT BUILD_TESTING OR NOT RNQNX_BUILD_HERMES OR NOT RNQNX_FETCH_REACT_NATIVE_DEPS)
    message(FATAL_ERROR
      "Marathon host requires BUILD_TESTING=ON, RNQNX_BUILD_HERMES=ON and "
      "RNQNX_FETCH_REACT_NATIVE_DEPS=ON")
  endif()
  if(NOT TARGET rnqnx_react_host)
    message(FATAL_ERROR
      "Marathon host requires the existing Qt/Hermes/Fabric renderer target; "
      "install the documented Qt host modules (>=6.12.0)")
  endif()
  if(RNQNX_MARATHON_HOST_NITRO AND NOT RNQNX_ENABLE_NITRO_QT_DISPATCHER)
    message(FATAL_ERROR
      "RNQNX_MARATHON_HOST_NITRO requires RNQNX_ENABLE_NITRO_QT_DISPATCHER=ON")
  endif()
  include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/RnqnxMarathonHost.cmake)
  rnqnx_add_marathon_host()
endif()

if(RNQNX_ENABLE_NITRO_QT_DISPATCHER AND NOT TARGET rnqnx_nitro_qt)
  message(FATAL_ERROR "Qt Nitro dispatcher requires the full Qt/Hermes React host")
endif()

if(RNQNX_ENABLE_NITRO_HYBRID_VIEWS AND NOT TARGET rnqnx_nitro_views)
  message(FATAL_ERROR "Nitro HybridViews require the full Qt/Hermes React host on Linux or macOS")
endif()

if(RNQNX_ENABLE_TEXT_INPUT_CONTRACT AND NOT TARGET rnqnx_react_host)
  message(FATAL_ERROR "TextInput contract requires the full Qt/React host graph")
endif()

if(RNQNX_ENABLE_ACCESSIBILITY_BRIDGE AND NOT TARGET rnqnx_react_host)
  message(FATAL_ERROR "Accessibility bridge requires the full Qt/React host graph")
endif()

option(RNQNX_BUILD_QUICK3D_PROBE "Build standalone Qt Quick 3D Vulkan diagnostic" OFF)
if(RNQNX_BUILD_QUICK3D_PROBE)
  add_subdirectory(vnext/probes/gpu/quick3d)
endif()

option(RNQNX_BUILD_GPU_CONTEXTS "Build Qt WebGPU and Graphite platform adapters" OFF)
option(RNQNX_ENABLE_GPU_BINDINGS "Install WebGPU and Skia into the QNX playground" OFF)
if(RNQNX_BUILD_GPU_CONTEXTS OR RNQNX_ENABLE_GPU_BINDINGS)
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(QNX|Linux)$" OR RNQNX_G0_PROBE_ONLY)
    message(FATAL_ERROR "GPU adapters require QNX or Linux outside G0")
  endif()
  if(RNQNX_ENABLE_VULKAN)
    set(graphite_backend RNQNX_GRAPHITE_VULKAN=1)
  else()
    find_package(Qt6 6.12 REQUIRED COMPONENTS Core Gui Quick)
    set(graphite_backend RNQNX_GRAPHITE_GLES=1)
  endif()
  add_subdirectory(vnext/probes/gpu/webgpu)
  add_subdirectory(vnext/probes/gpu/skia)
endif()
if(RNQNX_ENABLE_GPU_BINDINGS)
  if(NOT TARGET rnqnx_playground_qnx)
    message(FATAL_ERROR "GPU bindings require the QNX React playground")
  endif()
  add_subdirectory(vnext/probes/gpu/bindings)
endif()

option(RNQNX_BUILD_GPU_CONSUMER "Build the locked QNX Vulkan consumer with Hermes" OFF)
if(RNQNX_BUILD_GPU_CONSUMER)
  if(NOT RNQNX_ENABLE_VULKAN OR NOT RNQNX_ENABLE_GPU_BINDINGS OR
     NOT RNQNX_ENABLE_WORKLETS OR NOT RNQNX_ENABLE_REANIMATED)
    message(FATAL_ERROR "GPU consumer requires Vulkan, GPU bindings, Worklets and Reanimated")
  endif()
  add_custom_target(rnqnx_gpu_consumer
    COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/vnext/probes/gpu/consumer/check.sh"
                 "${CMAKE_CURRENT_BINARY_DIR}/gpu-hbc"
    BYPRODUCTS "${CMAKE_CURRENT_BINARY_DIR}/gpu-hbc/snapshot.hbc"
               "${CMAKE_CURRENT_BINARY_DIR}/gpu-hbc/live.hbc"
    VERBATIM)
  add_dependencies(rnqnx_playground_qnx rnqnx_gpu_consumer)
endif()

# Marathon-Shell keeps the input panel and document handling on Marathon hosts.
# These checks compile main.cpp with both definitions and expect its #error.
if(BUILD_TESTING AND TARGET rnqnx_react_host AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  foreach(_rnqnx_owner IN ITEMS "CUTE_KEYBOARD|the input panel" "QT_DOCUMENTS|document handling")
    string(REPLACE "|" ";" _rnqnx_owner "${_rnqnx_owner}")
    list(GET _rnqnx_owner 0 _rnqnx_feature)
    list(GET _rnqnx_owner 1 _rnqnx_owned)
    string(TOLOWER "${_rnqnx_feature}" _rnqnx_test)
    add_test(NAME rnqnx_marathon_rejects_${_rnqnx_test}
      COMMAND "${CMAKE_CXX_COMPILER}" -std=c++20 -fsyntax-only -x c++
        -DRNQNX_MARATHON_HOST=1 -DRNQNX_ENABLE_${_rnqnx_feature}=1
        "${CMAKE_CURRENT_SOURCE_DIR}/vnext/probes/playground/main.cpp")
    set_tests_properties(rnqnx_marathon_rejects_${_rnqnx_test} PROPERTIES
      PASS_REGULAR_EXPRESSION "Marathon-Shell owns ${_rnqnx_owned}")
  endforeach()
endif()
include(cmake/RnqnxNitroMmkv.cmake)
include(cmake/RnqnxCuteKeyboard.cmake)
include(cmake/RnqnxCommunityControls.cmake)
include(cmake/RnqnxNitroVisionCamera.cmake)
include(cmake/RnqnxBenchmarks.cmake)
include(cmake/RnqnxFuzzers.cmake)
