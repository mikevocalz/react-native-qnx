include_guard(GLOBAL)

# librnqnx-embed: React Native mounted in a Qt Quick item that another
# application owns (Marathon's marathon-screen on the R1). A shared library a
# host dlopen()s at run time through the C entry point in rnqnx_embed.h, with
# the C++ API in ReactRoot.h behind it.
option(RNQNX_BUILD_EMBED "Build librnqnx-embed, the dlopen-able embedding library" OFF)
# The R1 image ships Qt 6.12.0 with Core, Gui, Network, OpenGL, Qml, QmlMeta,
# QmlModels, QmlWorkerScript, Quick and Svg only. This profile refuses every
# option that would link anything else, or that the R1 does not run.
option(RNQNX_EMBED_R1_PROFILE "Refuse options that pull in Qt modules or services the R1 image lacks" OFF)

if(RNQNX_EMBED_R1_PROFILE AND NOT RNQNX_BUILD_EMBED)
  message(FATAL_ERROR "RNQNX_EMBED_R1_PROFILE needs RNQNX_BUILD_EMBED=ON")
endif()

if(RNQNX_BUILD_EMBED)
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|QNX|Darwin)$")
    message(FATAL_ERROR "RNQNX_BUILD_EMBED supports Linux, QNX and macOS hosts, not ${CMAKE_SYSTEM_NAME}")
  endif()
  # Every static library folded into the shared object must be position
  # independent; set before any target is declared.
  set(CMAKE_POSITION_INDEPENDENT_CODE ON)
  # The library's image provider must not share an id with a copy of React
  # Native the host links itself. ReactRoot::mount sets "rnqnx-embed" at run
  # time (QnxImageProvider::setProviderId), so the id stays inside the library
  # and the tests and runners built in this tree keep "rnqnx".
endif()

function(rnqnx_check_embed_r1_profile)
  if(NOT RNQNX_EMBED_R1_PROFILE)
    return()
  endif()
  # Each of these links Qt WebSockets, Qt Quick Controls or another module the
  # R1 image does not have, serves a development workflow (Metro, the
  # inspector) the store build does not ship, or draws window-level UI that
  # belongs to the shell.
  foreach(forbidden IN ITEMS
      RNQNX_ENABLE_WEBSOCKETS RNQNX_ENABLE_DEV_SUPPORT RNQNX_ENABLE_INSPECTOR
      RNQNX_ENABLE_CUTE_KEYBOARD RNQNX_ENABLE_QT_DOCUMENTS RNQNX_ENABLE_WINDOW_CHROME RNQNX_ENABLE_VULKAN)
    if(${forbidden})
      message(FATAL_ERROR "RNQNX_EMBED_R1_PROFILE: ${forbidden} must be OFF")
    endif()
  endforeach()
endfunction()

function(rnqnx_add_embed_target)
  if(NOT RNQNX_BUILD_EMBED OR TARGET rnqnx_embed)
    return()
  endif()
  if(NOT TARGET rnqnx_react_host)
    message(FATAL_ERROR "RNQNX_BUILD_EMBED needs the React host (RNQNX_BUILD_HERMES=ON)")
  endif()
  rnqnx_check_embed_r1_profile()
  find_package(Qt6 6.12.0 REQUIRED COMPONENTS Core Gui Qml Quick)

  set(root "${RNQNX_REACT_QT_ROOT}")
  add_library(rnqnx_embed SHARED
    "${root}/vnext/src/embed/ReactRoot.cpp"
    "${root}/vnext/src/embed/CEntry.cpp"
    "${root}/vnext/src/embed/EmbeddedRootItem.cpp"
    "${root}/vnext/src/embed/JsonToDynamic.cpp"
    "${root}/vnext/src/embed/host/HostTable.cpp"
    "${root}/vnext/src/embed/host/camera/CameraPreviewView.cpp"
    "${root}/vnext/src/embed/host/camera/CameraPreviewView.h"
    "${root}/vnext/src/embed/host/NitroInstall.cpp"
    "${root}/vnext/src/embed/host/PixelWorker.cpp"
    "${root}/vnext/src/embed/host/RootHostServices.cpp"
  )
  rnqnx_add_embed_host_services()
  add_library(rnqnx::embed ALIAS rnqnx_embed)
  target_include_directories(rnqnx_embed PUBLIC
    "$<BUILD_INTERFACE:${root}/vnext/include>"
    "$<INSTALL_INTERFACE:include>")
  target_link_libraries(rnqnx_embed
    PUBLIC Qt6::Qml Qt6::Quick
    PRIVATE rnqnx_react_host rnqnx_nitro_pkg_MarathonMedia rnqnx_nitro_pkg_MarathonCamera
      rnqnx_nitro_pkg_MarathonSettings)
  rnqnx_enable_strict_warnings(rnqnx_embed)
  # CameraPreviewView.h declares a QML type.
  set_target_properties(rnqnx_embed PROPERTIES AUTOMOC ON)
  set_target_properties(rnqnx_embed PROPERTIES
    OUTPUT_NAME rnqnx-embed
    EXPORT_NAME embed
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
  # Hermes and JSI sit beside the library in the store's lib/; Qt comes from
  # the system path.
  if(APPLE)
    set_target_properties(rnqnx_embed PROPERTIES INSTALL_RPATH "@loader_path")
  else()
    set_target_properties(rnqnx_embed PROPERTIES INSTALL_RPATH "\$ORIGIN")
    # Export only the C entry points and the C++ API; every folly, React
    # Native and Hermes symbol stays internal, so a host that links its own
    # copies cannot bind to these. Fail the link on any unresolved symbol.
    set(version_script "${root}/vnext/src/embed/rnqnx_embed.map")
    target_link_options(rnqnx_embed PRIVATE
      "LINKER:--version-script=${version_script}" "LINKER:-z,defs")
    set_property(TARGET rnqnx_embed APPEND PROPERTY LINK_DEPENDS "${version_script}")
  endif()

  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  install(TARGETS rnqnx_embed EXPORT RnqnxEmbedTargets
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}" COMPONENT rnqnx_embed)
  # The Hermes VM and JSI are shared libraries the embed library needs at run
  # time; they go in the same directory, where $ORIGIN finds them.
  foreach(runtime_lib IN ITEMS hermesvm jsi)
    if(TARGET ${runtime_lib})
      get_target_property(type ${runtime_lib} TYPE)
      if(type STREQUAL "SHARED_LIBRARY")
        install(FILES "$<TARGET_FILE:${runtime_lib}>" DESTINATION "${CMAKE_INSTALL_LIBDIR}"
          COMPONENT rnqnx_embed)
      endif()
    endif()
  endforeach()
  install(FILES
    "${root}/vnext/include/react-native-qnx/embed/ReactRoot.h"
    "${root}/vnext/include/react-native-qnx/embed/rnqnx_embed.h"
    "${root}/vnext/include/react-native-qnx/embed/rnqnx_embed_host.h"
    "${root}/vnext/include/react-native-qnx/embed/rnqnx_embed_loader.h"
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/react-native-qnx/embed" COMPONENT rnqnx_embed)
  set(config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/RnqnxEmbed")
  install(EXPORT RnqnxEmbedTargets NAMESPACE rnqnx:: DESTINATION "${config_dir}"
    COMPONENT rnqnx_embed)
  configure_package_config_file("${root}/cmake/RnqnxEmbedConfig.cmake.in"
    "${CMAKE_BINARY_DIR}/RnqnxEmbedConfig.cmake" INSTALL_DESTINATION "${config_dir}")
  write_basic_package_version_file("${CMAKE_BINARY_DIR}/RnqnxEmbedConfigVersion.cmake"
    VERSION "${PROJECT_VERSION}" COMPATIBILITY SameMinorVersion)
  install(FILES
    "${CMAKE_BINARY_DIR}/RnqnxEmbedConfig.cmake"
    "${CMAKE_BINARY_DIR}/RnqnxEmbedConfigVersion.cmake"
    DESTINATION "${config_dir}" COMPONENT rnqnx_embed)

  rnqnx_add_embed_host_test()
endfunction()

# The Nitro classes the host table backs (rnqnx_embed_host.h), as three static
# libraries folded into librnqnx-embed: MarathonMedia (C++ namespace
# `marathon`: MediaLibrary, PhotoEditor, MediaInput, R1CameraStatus),
# MarathonCamera (`camera`: the part of VisionCamera's CameraFactory the host
# backs) and MarathonSettings (`marathon`: ShellSettings, WifiSettings,
# BluetoothSettings, CellularStatus, CalendarStore). One nitro.json names
# one namespace, hence a package for `camera`; the settings are a package of
# their own so the media apps' specs do not change with them. MarathonMedia and
# MarathonSettings share a namespace, so no type name may appear in both.
# Their specs are in native/embed-host-services and their code in
# vnext/src/embed/host.
#
# A build without Node.js (the QNX SDK container) passes
# -DRNQNX_NITRO_VARIANT_DIR_MarathonMedia=<dir>,
# -DRNQNX_NITRO_VARIANT_DIR_MarathonCamera=<dir> and
# -DRNQNX_NITRO_VARIANT_DIR_MarathonSettings=<dir>, each holding what
# scripts/nitro-qnx-variant.mjs wrote for that package on a machine that has it.
function(rnqnx_add_embed_host_services)
  include("${RNQNX_REACT_QT_ROOT}/cmake/RnqnxNitroPackage.cmake")
  set(specs "${RNQNX_REACT_QT_ROOT}/native/embed-host-services")
  set(code "${RNQNX_REACT_QT_ROOT}/vnext/src/embed/host")
  rnqnx_add_nitro_package(
    NAME MarathonMedia
    PACKAGE_DIR "${specs}/media"
    CONFIG "${specs}/media/qnx-nitro.json"
    SOURCES
      "${code}/camera/HostCamera.cpp"
      "${code}/media/EditPixels.cpp"
      "${code}/media/HostPhotos.cpp"
      "${code}/media/HybridEditSession.cpp"
      "${code}/media/HybridMediaInput.cpp"
      "${code}/media/HybridMediaLibrary.cpp"
      "${code}/media/HybridPhotoEditor.cpp"
      "${code}/media/HybridPreviewImage.cpp"
      "${code}/media/HybridR1CameraStatus.cpp"
    INCLUDE_DIRS "${code}" "${code}/media" "${code}/camera")
  rnqnx_add_nitro_package(
    NAME MarathonCamera
    PACKAGE_DIR "${specs}/camera"
    CONFIG "${specs}/camera/qnx-nitro.json"
    SOURCES
      "${code}/camera/HybridCameraDeviceFactory.cpp"
      "${code}/camera/HybridCameraFactory.cpp"
      "${code}/camera/HybridCameraPhotoOutput.cpp"
      "${code}/camera/HybridCameraSession.cpp"
    INCLUDE_DIRS "${code}" "${code}/camera")
  rnqnx_add_nitro_package(
    NAME MarathonSettings
    PACKAGE_DIR "${specs}/settings"
    CONFIG "${specs}/settings/qnx-nitro.json"
    SOURCES
      "${code}/settings/HostSettings.cpp"
      "${code}/settings/HybridCalendarStore.cpp"
      "${code}/settings/HybridBluetoothSettings.cpp"
      "${code}/settings/HybridCellularStatus.cpp"
      "${code}/settings/HybridShellSettings.cpp"
      "${code}/settings/HybridWifiSettings.cpp"
      "${code}/settings/ScanStateJson.cpp"
      "${code}/settings/SettingsJson.cpp"
    INCLUDE_DIRS "${code}" "${code}/settings")
  foreach(package IN ITEMS
      rnqnx_nitro_pkg_MarathonMedia rnqnx_nitro_pkg_MarathonCamera rnqnx_nitro_pkg_MarathonSettings)
    # Qt Gui for QImage, which the R1 image has; the photo and camera work
    # itself is the host's, so nothing else is linked. The settings objects
    # use Qt Core's JSON reader and writer only.
    target_include_directories(${package} PRIVATE "${RNQNX_REACT_QT_ROOT}/vnext/include")
    target_link_libraries(${package} PRIVATE Qt6::Gui Qt6::Quick)
  endforeach()
  # The camera objects read the store's record of a captured photo.
  target_link_libraries(rnqnx_nitro_pkg_MarathonCamera PRIVATE rnqnx_nitro_pkg_MarathonMedia)
endfunction()

function(rnqnx_add_embed_host_test)
  if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING)
    return()
  endif()
  set(root "${RNQNX_REACT_QT_ROOT}")
  set(bundle "${CMAKE_BINARY_DIR}/rnqnx-embed-fixture.bundle.js")
  add_custom_target(rnqnx_embed_fixture_bundle BYPRODUCTS "${bundle}"
    COMMAND "${root}/node_modules/.bin/metro" build
      embed-fixture.js --platform qnx --dev false --out "${bundle}"
    WORKING_DIRECTORY "${root}/apps/rn-playground"
    COMMENT "Bundling the embed host test fixture"
    VERBATIM)

  # Stands in for a store whose library was built for another ABI: it reports
  # the next ABI version and aborts if anything calls past the check.
  add_library(rnqnx_embed_wrong_abi MODULE "${root}/tests/cpp/embed/WrongAbiLibrary.c")
  target_include_directories(rnqnx_embed_wrong_abi PRIVATE "${root}/vnext/include")
  set_target_properties(rnqnx_embed_wrong_abi PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")

  # The test reaches the library the way marathon-screen does, through
  # dlopen() and the C entry point; it does not link it.
  add_executable(rnqnx_embed_host_test "${root}/tests/cpp/embed/EmbedHostTest.cpp")
  target_include_directories(rnqnx_embed_host_test PRIVATE "${root}/vnext/include")
  target_link_libraries(rnqnx_embed_host_test PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick ${CMAKE_DL_LIBS})
  add_dependencies(rnqnx_embed_host_test rnqnx_embed rnqnx_embed_wrong_abi rnqnx_embed_fixture_bundle)
  target_compile_definitions(rnqnx_embed_host_test PRIVATE
    RNQNX_EMBED_LIBRARY="$<TARGET_FILE:rnqnx_embed>"
    RNQNX_EMBED_WRONG_ABI_LIBRARY="$<TARGET_FILE:rnqnx_embed_wrong_abi>"
    RNQNX_EMBED_FIXTURE_BUNDLE="${bundle}")
  rnqnx_enable_strict_warnings(rnqnx_embed_host_test)
  set_target_properties(rnqnx_embed_host_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  if(RNQNX_ENABLE_HOST_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(rnqnx_embed_host_test PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_embed_host_test PRIVATE -fsanitize=address)
  endif()
  # The same, with a fake host table: the Nitro objects of rnqnx_embed_host.h.
  set(media_bundle "${CMAKE_BINARY_DIR}/rnqnx-embed-media-fixture.bundle.js")
  add_custom_target(rnqnx_embed_media_fixture_bundle BYPRODUCTS "${media_bundle}"
    COMMAND "${root}/node_modules/.bin/metro" build
      embed-media-fixture.js --platform qnx --dev false --out "${media_bundle}"
    WORKING_DIRECTORY "${root}/apps/rn-playground"
    COMMENT "Bundling the embed media host test fixture"
    VERBATIM)
  add_executable(rnqnx_embed_media_host_test "${root}/tests/cpp/embed/EmbedMediaHostTest.cpp")
  target_include_directories(rnqnx_embed_media_host_test PRIVATE "${root}/vnext/include")
  target_link_libraries(rnqnx_embed_media_host_test PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick ${CMAKE_DL_LIBS})
  add_dependencies(rnqnx_embed_media_host_test rnqnx_embed rnqnx_embed_media_fixture_bundle)
  target_compile_definitions(rnqnx_embed_media_host_test PRIVATE
    RNQNX_EMBED_LIBRARY="$<TARGET_FILE:rnqnx_embed>"
    RNQNX_EMBED_MEDIA_FIXTURE_BUNDLE="${media_bundle}")
  rnqnx_enable_strict_warnings(rnqnx_embed_media_host_test)
  set_target_properties(rnqnx_embed_media_host_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  if(RNQNX_ENABLE_HOST_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(rnqnx_embed_media_host_test PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_embed_media_host_test PRIVATE -fsanitize=address)
  endif()
  # The same, with a fake host that shares its settings.
  set(settings_bundle "${CMAKE_BINARY_DIR}/rnqnx-embed-settings-fixture.bundle.js")
  add_custom_target(rnqnx_embed_settings_fixture_bundle BYPRODUCTS "${settings_bundle}"
    COMMAND "${root}/node_modules/.bin/metro" build
      embed-settings-fixture.js --platform qnx --dev false --out "${settings_bundle}"
    WORKING_DIRECTORY "${root}/apps/rn-playground"
    COMMENT "Bundling the embed settings host test fixture"
    VERBATIM)
  add_executable(rnqnx_embed_settings_host_test "${root}/tests/cpp/embed/EmbedSettingsHostTest.cpp")
  target_include_directories(rnqnx_embed_settings_host_test PRIVATE "${root}/vnext/include")
  target_link_libraries(rnqnx_embed_settings_host_test PRIVATE Qt6::Gui Qt6::Qml Qt6::Quick ${CMAKE_DL_LIBS})
  add_dependencies(rnqnx_embed_settings_host_test rnqnx_embed rnqnx_embed_settings_fixture_bundle)
  target_compile_definitions(rnqnx_embed_settings_host_test PRIVATE
    RNQNX_EMBED_LIBRARY="$<TARGET_FILE:rnqnx_embed>"
    RNQNX_EMBED_SETTINGS_FIXTURE_BUNDLE="${settings_bundle}")
  rnqnx_enable_strict_warnings(rnqnx_embed_settings_host_test)
  set_target_properties(rnqnx_embed_settings_host_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  if(RNQNX_ENABLE_HOST_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(rnqnx_embed_settings_host_test PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_embed_settings_host_test PRIVATE -fsanitize=address)
  endif()
  add_test(NAME rnqnx_embed_settings_host_test COMMAND rnqnx_embed_settings_host_test -platform offscreen)
  set_tests_properties(rnqnx_embed_settings_host_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QUICK_BACKEND=software;QV4_FORCE_INTERPRETER=1;QML_DISABLE_DISK_CACHE=1;ASAN_OPTIONS=detect_leaks=0")

  add_test(NAME rnqnx_embed_media_host_test COMMAND rnqnx_embed_media_host_test -platform offscreen)
  set_tests_properties(rnqnx_embed_media_host_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QUICK_BACKEND=software;QV4_FORCE_INTERPRETER=1;QML_DISABLE_DISK_CACHE=1;ASAN_OPTIONS=detect_leaks=0")

  add_test(NAME rnqnx_embed_host_test COMMAND rnqnx_embed_host_test -platform offscreen)
  # The R1 runs marathon-screen with this environment. Qt and Hermes keep
  # singletons until exit, so LSan's exit report is off; the test measures
  # heap growth across remounts itself.
  set_tests_properties(rnqnx_embed_host_test PROPERTIES
    TIMEOUT 120
    ENVIRONMENT "QT_QUICK_BACKEND=software;QV4_FORCE_INTERPRETER=1;QML_DISABLE_DISK_CACHE=1;ASAN_OPTIONS=detect_leaks=0")
endfunction()
