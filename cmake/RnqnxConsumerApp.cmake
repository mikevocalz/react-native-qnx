include_guard(GLOBAL)

# Reads the optional `window` object that prepare-native writes (PR #122 shape:
# controls, titleBarStyle, initialSize, plus unavailableControls) and generates
# a header for main.cpp.
# The same rules as resolveQnxWindow and rnqnx::window::parseWindowChromeConfig.
# A descriptor without `window` predates the field and keeps the chromeless
# window. See docs/adr/0016.
function(rnqnx_consumer_window_chrome config output_dir out_header)
  set(controls "macos")
  set(style "none")
  set(unavailable "hide")
  set(width 0)
  set(height 0)
  string(JSON window_type ERROR_VARIABLE json_error TYPE "${config}" window)
  if(json_error STREQUAL "NOTFOUND")
    if(NOT window_type STREQUAL "OBJECT")
      message(FATAL_ERROR "Consumer window must be an object")
    endif()
    set(style "default")
    string(JSON member_count LENGTH "${config}" window)
    if(member_count GREATER 0)
      math(EXPR last "${member_count} - 1")
      foreach(index RANGE ${last})
        string(JSON key MEMBER "${config}" window ${index})
        if(NOT key MATCHES "^(controls|titleBarStyle|initialSize|unavailableControls)$")
          message(FATAL_ERROR "Consumer window.${key} is not a supported window option")
        endif()
      endforeach()
    endif()
    foreach(pair "controls;controls;^(macos|windows)$" "titleBarStyle;style;^(default|hidden|none)$"
        "unavailableControls;unavailable;^(hide|disable)$")
      list(GET pair 0 key)
      list(GET pair 1 variable)
      list(GET pair 2 pattern)
      string(JSON kind ERROR_VARIABLE json_error TYPE "${config}" window ${key})
      if(json_error STREQUAL "NOTFOUND")
        string(JSON value GET "${config}" window ${key})
        if(NOT kind STREQUAL "STRING" OR NOT value MATCHES "${pattern}")
          message(FATAL_ERROR "Invalid consumer window.${key}")
        endif()
        set(${variable} "${value}")
      endif()
    endforeach()
    string(JSON kind ERROR_VARIABLE json_error TYPE "${config}" window initialSize)
    if(json_error STREQUAL "NOTFOUND")
      string(JSON size_members ERROR_VARIABLE size_error LENGTH "${config}" window initialSize)
      if(NOT kind STREQUAL "OBJECT" OR NOT size_members EQUAL 2)
        message(FATAL_ERROR "Consumer window.initialSize must be {width, height}")
      endif()
      foreach(edge width height)
        string(JSON edge_kind ERROR_VARIABLE edge_error TYPE "${config}" window initialSize ${edge})
        string(JSON value ERROR_VARIABLE value_error GET "${config}" window initialSize ${edge})
        if(NOT edge_error STREQUAL "NOTFOUND" OR NOT value_error STREQUAL "NOTFOUND" OR
            NOT edge_kind STREQUAL "NUMBER" OR NOT value MATCHES "^[1-9][0-9]*$" OR value GREATER 16384)
          message(FATAL_ERROR "Consumer window.initialSize.${edge} must be an integer from 1 to 16384")
        endif()
        set(${edge} "${value}")
      endforeach()
    endif()
  endif()
  set(RNQNX_WINDOW_CONTROLS "${controls}")
  set(RNQNX_WINDOW_STYLE "${style}")
  set(RNQNX_WINDOW_UNAVAILABLE "${unavailable}")
  set(RNQNX_WINDOW_WIDTH "${width}")
  set(RNQNX_WINDOW_HEIGHT "${height}")
  set(header "${output_dir}/WindowChrome.generated.h")
  configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ConsumerWindowChrome.h.in" "${header}" @ONLY)
  set(${out_header} "${header}" PARENT_SCOPE)
endfunction()

# Shared by the nitroModules and expoModules arrays, which have the same entry
# shape (docs/adr/0019): adds each package's CMakeLists.txt, checks it defines
# the declared target and collects declarations and calls of each initializer.
function(_rnqnx_consumer_declared_modules array label config count out_targets out_declarations out_calls)
  string(TOLOWER "${label}" binary_dir)
  set(targets "")
  set(declarations "")
  set(calls "")
  math(EXPR last "${count} - 1")
  foreach(index RANGE ${last})
    string(JSON members ERROR_VARIABLE json_error LENGTH "${config}" ${array} ${index})
    if(NOT json_error STREQUAL "NOTFOUND" OR NOT members EQUAL 6)
      message(FATAL_ERROR "Consumer ${array} entry ${index} must have exactly package, version, root, cmakeLists, target and initializer")
    endif()
    foreach(key package version root cmakeLists target initializer)
      string(JSON kind ERROR_VARIABLE json_error TYPE "${config}" ${array} ${index} ${key})
      if(NOT json_error STREQUAL "NOTFOUND" OR NOT kind STREQUAL "STRING")
        message(FATAL_ERROR "Consumer ${array} entry ${index} needs a string ${key}")
      endif()
      string(JSON nitro_${key} GET "${config}" ${array} ${index} ${key})
    endforeach()
    if(NOT nitro_package MATCHES "^(@[a-z0-9~-][a-z0-9._~-]*/)?[a-z0-9~-][a-z0-9._~-]*$")
      message(FATAL_ERROR "Consumer ${array} entry ${index} has an invalid package name")
    endif()
    if(NOT nitro_target MATCHES "^[A-Za-z_][A-Za-z0-9_.+-]*$" OR nitro_target MATCHES "^[Rr][Nn][Qq][Nn][Xx]_")
      message(FATAL_ERROR "${label} module ${nitro_package} declares an invalid CMake target")
    endif()
    if(NOT nitro_initializer MATCHES "^[A-Za-z_][A-Za-z0-9_]*(::[A-Za-z_][A-Za-z0-9_]*)*$")
      message(FATAL_ERROR "${label} module ${nitro_package} declares an invalid C++ initializer")
    endif()
    string(FIND "${nitro_cmakeLists}" "${nitro_root}/" root_prefix)
    get_filename_component(cmake_name "${nitro_cmakeLists}" NAME)
    get_filename_component(module_dir "${nitro_cmakeLists}" DIRECTORY)
    if(NOT IS_ABSOLUTE "${nitro_root}" OR NOT IS_DIRECTORY "${nitro_root}" OR IS_SYMLINK "${nitro_root}" OR
        nitro_root MATCHES "[;\"$\n\r]" OR nitro_cmakeLists MATCHES "[;\"$\n\r]" OR
        nitro_cmakeLists MATCHES "/\\.\\.?/" OR NOT root_prefix EQUAL 0 OR
        NOT cmake_name STREQUAL "CMakeLists.txt" OR NOT EXISTS "${nitro_cmakeLists}" OR
        IS_DIRECTORY "${nitro_cmakeLists}" OR IS_SYMLINK "${nitro_cmakeLists}")
      message(FATAL_ERROR "${label} module ${nitro_package} must name a regular CMakeLists.txt inside its package root")
    endif()
    # rnqnx_consumer_add_module_packages may have added the package already:
    # the consumer app itself is configured in a deferred call, where CMake
    # does not allow add_subdirectory.
    get_property(added GLOBAL PROPERTY RNQNX_CONSUMER_ADDED_MODULE_TARGETS)
    if(NOT nitro_target IN_LIST added)
      if(TARGET ${nitro_target})
        message(FATAL_ERROR "${label} module ${nitro_package} target ${nitro_target} already exists")
      endif()
      add_subdirectory("${module_dir}" "${CMAKE_BINARY_DIR}/consumer-${binary_dir}/${index}")
      set_property(GLOBAL APPEND PROPERTY RNQNX_CONSUMER_ADDED_MODULE_TARGETS ${nitro_target})
    endif()
    if(NOT TARGET ${nitro_target})
      message(FATAL_ERROR "${label} module ${nitro_package} did not define target ${nitro_target}")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${nitro_cmakeLists}")
    message(STATUS "Consumer ${label} module: ${nitro_package}@${nitro_version} -> ${nitro_target}")
    list(APPEND targets ${nitro_target})
    string(FIND "${nitro_initializer}" "::" separator REVERSE)
    if(separator EQUAL -1)
      string(APPEND declarations "void ${nitro_initializer}();\n")
    else()
      string(SUBSTRING "${nitro_initializer}" 0 ${separator} namespace)
      math(EXPR name_start "${separator} + 2")
      string(SUBSTRING "${nitro_initializer}" ${name_start} -1 function)
      string(APPEND declarations "namespace ${namespace} {\nvoid ${function}();\n}\n")
    endif()
    string(APPEND calls "  ::${nitro_initializer}(); // ${nitro_package}\n")
  endforeach()
  set(${out_targets} "${targets}" PARENT_SCOPE)
  set(${out_declarations} "${declarations}" PARENT_SCOPE)
  set(${out_calls} "${calls}" PARENT_SCOPE)
endfunction()

function(_rnqnx_consumer_add_expo_core)
  if(NOT TARGET rnqnx_expo_modules_qnx)
    add_subdirectory("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../packages/expo-modules-core-qnx"
      "${CMAKE_BINARY_DIR}/consumer-expo-core")
  endif()
endfunction()

# Adds the QNX Expo host and the CMake packages of the descriptor's
# expoModules right away. RnqnxReactQt.cmake calls this before it defers
# rnqnx_add_consumer_app, because add_subdirectory is not allowed in a deferred
# call. The deferred call validates the same entries again and links the
# targets added here. Expo packages only need rnqnx_expo_modules_qnx, which is
# added first; Nitro packages keep their deferred path because they depend on
# the Nitro runtime targets declared later in the top-level CMakeLists.txt.
function(rnqnx_consumer_add_module_packages)
  if(NOT IS_ABSOLUTE "${RNQNX_CONSUMER_CONFIG}" OR NOT EXISTS "${RNQNX_CONSUMER_CONFIG}" OR
      IS_DIRECTORY "${RNQNX_CONSUMER_CONFIG}")
    return()
  endif()
  file(READ "${RNQNX_CONSUMER_CONFIG}" config)
  string(JSON kind ERROR_VARIABLE json_error TYPE "${config}" expoModules)
  if(NOT json_error STREQUAL "NOTFOUND" OR NOT kind STREQUAL "ARRAY")
    return()
  endif()
  string(JSON count LENGTH "${config}" expoModules)
  if(count LESS 1 OR count GREATER 64)
    return()
  endif()
  _rnqnx_consumer_add_expo_core()
  _rnqnx_consumer_declared_modules(expoModules Expo "${config}" ${count} targets declarations calls)
endfunction()

# Reads the optional `nitroModules` array that prepare-native writes from each
# dependency's package.json "react-native-qnx".nitro declaration (docs/adr/0019).
# Adds each package's CMakeLists.txt, checks it defines the declared target and
# generates a header whose rnqnx::consumer::registerNitroModules() calls every
# declared initializer. A descriptor without the array links no modules.
function(rnqnx_consumer_nitro_modules config output_dir out_header out_targets)
  set(${out_header} "" PARENT_SCOPE)
  set(${out_targets} "" PARENT_SCOPE)
  string(JSON nitro_type ERROR_VARIABLE json_error TYPE "${config}" nitroModules)
  if(NOT json_error STREQUAL "NOTFOUND")
    return()
  endif()
  string(JSON count ERROR_VARIABLE json_error LENGTH "${config}" nitroModules)
  if(NOT nitro_type STREQUAL "ARRAY" OR count LESS 1 OR count GREATER 64)
    message(FATAL_ERROR "Consumer nitroModules must be an array of 1 to 64 entries")
  endif()
  if(NOT TARGET rnqnx_nitro_qnx)
    message(FATAL_ERROR "Consumer nitroModules need the Nitro runtime; configure with RNQNX_BUILD_NITRO_QNX=ON")
  endif()
  _rnqnx_consumer_declared_modules(nitroModules Nitro "${config}" ${count} targets declarations calls)
  set(header "${output_dir}/NitroModules.generated.h")
  file(CONFIGURE OUTPUT "${header}" CONTENT
"// Generated from native-app.json nitroModules by RnqnxConsumerApp.cmake. Do not edit.
#pragma once

${declarations}
namespace rnqnx::consumer {
inline void registerNitroModules() {
${calls}}
} // namespace rnqnx::consumer
" @ONLY)
  set(${out_header} "${header}" PARENT_SCOPE)
  set(${out_targets} "${targets}" PARENT_SCOPE)
endfunction()

# Reads the optional `expoModules` array (same entry shape, from each
# dependency's "react-native-qnx".expo declaration) and the `expoConfig` object
# prepare-native writes with it. Links the QNX Expo host
# (packages/expo-modules-core-qnx) and each module, and generates a header
# whose rnqnx::consumer::installExpoModules(runtime) registers every module,
# hands the app config to the host and installs globalThis.expo. A descriptor
# without the array links nothing.
function(rnqnx_consumer_expo_modules config output_dir out_header out_targets)
  set(${out_header} "" PARENT_SCOPE)
  set(${out_targets} "" PARENT_SCOPE)
  string(JSON expo_type ERROR_VARIABLE json_error TYPE "${config}" expoModules)
  if(NOT json_error STREQUAL "NOTFOUND")
    return()
  endif()
  string(JSON count ERROR_VARIABLE json_error LENGTH "${config}" expoModules)
  if(NOT expo_type STREQUAL "ARRAY" OR count LESS 1 OR count GREATER 64)
    message(FATAL_ERROR "Consumer expoModules must be an array of 1 to 64 entries")
  endif()
  string(JSON config_type ERROR_VARIABLE json_error TYPE "${config}" expoConfig)
  if(NOT json_error STREQUAL "NOTFOUND" OR NOT config_type STREQUAL "OBJECT")
    message(FATAL_ERROR "Consumer expoModules need the expoConfig object; run project prepare-native")
  endif()
  string(JSON expo_config GET "${config}" expoConfig)
  string(FIND "${expo_config}" ")rnqnx_cfg\"" reserved)
  if(NOT reserved EQUAL -1)
    message(FATAL_ERROR "Consumer expoConfig contains a reserved sequence")
  endif()
  _rnqnx_consumer_add_expo_core()
  _rnqnx_consumer_declared_modules(expoModules Expo "${config}" ${count} targets declarations calls)
  # Written through configure_file(COPYONLY) so an unchanged header keeps its
  # timestamp, and without @VAR@ substitution inside the embedded JSON.
  set(header "${output_dir}/ExpoModules.generated.h")
  file(WRITE "${header}.in"
"// Generated from native-app.json expoModules by RnqnxConsumerApp.cmake. Do not edit.
#pragma once

#include \"ExpoQnxInstaller.hpp\"

${declarations}
namespace rnqnx::consumer {
inline void installExpoModules(facebook::jsi::Runtime& runtime, bool debugBuild) {
  ::rnqnx::expo::setAppManifestJson(R\"rnqnx_cfg(${expo_config})rnqnx_cfg\");
  ::rnqnx::expo::setDebugBuild(debugBuild);
${calls}  ::rnqnx::expo::installExpoModulesQnx(runtime);
}
} // namespace rnqnx::consumer
")
  configure_file("${header}.in" "${header}" COPYONLY)
  set(${out_header} "${header}" PARENT_SCOPE)
  set(${out_targets} rnqnx_expo_modules_qnx ${targets} PARENT_SCOPE)
endfunction()

# Reuse the existing renderer and native main. This is an opt-in source build,
# not an installer, SDK bundle or proof that target plugins are distributable.
function(rnqnx_add_consumer_app)
  if(NOT TARGET rnqnx_react_host)
    message(FATAL_ERROR "Consumer app requires the existing full Qt/Hermes/Fabric host")
  endif()
  if(NOT IS_ABSOLUTE "${RNQNX_CONSUMER_CONFIG}" OR
      NOT EXISTS "${RNQNX_CONSUMER_CONFIG}" OR
      IS_DIRECTORY "${RNQNX_CONSUMER_CONFIG}" OR IS_SYMLINK "${RNQNX_CONSUMER_CONFIG}")
    message(FATAL_ERROR "RNQNX_CONSUMER_CONFIG must be an absolute regular generated JSON file")
  endif()
  file(SIZE "${RNQNX_CONSUMER_CONFIG}" config_size)
  if(config_size GREATER 65536 OR config_size LESS 1)
    message(FATAL_ERROR "Consumer configuration exceeds its size limit")
  endif()
  file(READ "${RNQNX_CONSUMER_CONFIG}" config)
  string(JSON schema ERROR_VARIABLE json_error GET "${config}" schemaVersion)
  if(NOT json_error STREQUAL "NOTFOUND" OR NOT schema STREQUAL "1")
    message(FATAL_ERROR "Invalid consumer configuration schema")
  endif()
  foreach(key generatedBy appId displayName componentName platform bundle bundleSha256 shortName)
    string(JSON kind ERROR_VARIABLE json_error TYPE "${config}" "${key}")
    if(NOT json_error STREQUAL "NOTFOUND" OR NOT kind STREQUAL "STRING")
      message(FATAL_ERROR "Missing or invalid consumer field ${key}")
    endif()
    string(JSON "${key}" GET "${config}" "${key}")
  endforeach()
  if(NOT generatedBy STREQUAL "react-native-qnx/prepare-native-v1")
    message(FATAL_ERROR "Consumer configuration has an unsupported generator")
  endif()
  string(LENGTH "${appId}" id_size)
  string(LENGTH "${componentName}" component_size)
  if(id_size GREATER 255 OR appId MATCHES "[^A-Za-z0-9_.]" OR NOT appId MATCHES "^[A-Za-z][A-Za-z0-9_]*(\\.[A-Za-z][A-Za-z0-9_]*)+$" OR appId MATCHES "\\.desktop$")
    message(FATAL_ERROR "Invalid consumer application ID")
  endif()
  if(component_size GREATER 128 OR componentName MATCHES "[^A-Za-z0-9_]" OR NOT componentName MATCHES "^[A-Za-z][A-Za-z0-9_]*$")
    message(FATAL_ERROR "Invalid consumer component name")
  endif()
  if(displayName STREQUAL "" OR displayName MATCHES "[\n\r\t]")
    message(FATAL_ERROR "Invalid consumer display name")
  endif()
  if(platform STREQUAL "qnx")
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "QNX")
      if(NOT RNQNX_CONSUMER_HOST_PREVIEW OR NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        message(FATAL_ERROR "QNX consumer needs a QNX toolchain; Linux preview must be explicitly enabled")
      endif()
      message(STATUS "Consumer evidence scope: Linux host preview, NOT QNX execution")
    endif()
  elseif(platform STREQUAL "marathon")
    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
      message(FATAL_ERROR "Marathon consumer needs a Linux toolchain")
    endif()
  else()
    message(FATAL_ERROR "Consumer platform must be qnx or marathon")
  endif()
  if(NOT IS_ABSOLUTE "${bundle}" OR NOT EXISTS "${bundle}" OR IS_DIRECTORY "${bundle}" OR IS_SYMLINK "${bundle}" OR bundle MATCHES "[;\"$\n\r]")
    message(FATAL_ERROR "Consumer bundle must be an absolute regular file")
  endif()
  file(SIZE "${bundle}" bundle_size)
  if(bundle_size LESS 1 OR bundle_size GREATER 268435456)
    message(FATAL_ERROR "Consumer bundle exceeds its size limit")
  endif()
  if(CMAKE_SYSTEM_NAME STREQUAL "QNX" AND NOT bundle MATCHES "\\.hbc$")
    message(FATAL_ERROR "Lean QNX Hermes requires a precompiled .hbc bundle from the matched host compiler")
  endif()
  file(SHA256 "${bundle}" actual_hash)
  if(NOT actual_hash STREQUAL bundleSha256)
    message(FATAL_ERROR "Consumer bundle hash changed; prepare its configuration again")
  endif()
  # The generated icon set: square PNGs named icon-<size>.png, each pinned by
  # the hash prepare-native recorded. Staged next to the executable.
  string(JSON icon_sizes_count ERROR_VARIABLE json_error LENGTH "${config}" icon sizes)
  if(NOT json_error STREQUAL "NOTFOUND" OR icon_sizes_count GREATER 32)
    message(FATAL_ERROR "Consumer configuration has no icon entry; run project prepare-native")
  endif()
  set(icon_sizes "")
  set(icon_files "")
  set(icon_hashes "")
  if(icon_sizes_count EQUAL 0)
    # Every app ships a generated icon set; there is no build without one.
    message(FATAL_ERROR "Consumer configuration has no generated icon set; run project prepare-native")
  endif()
  math(EXPR icon_last "${icon_sizes_count} - 1")
  set(icon_indices "")
  foreach(index RANGE ${icon_last})
    list(APPEND icon_indices "${index}")
  endforeach()
  foreach(index IN LISTS icon_indices)
    string(JSON icon_size ERROR_VARIABLE json_error GET "${config}" icon sizes ${index} size)
    string(JSON icon_path ERROR_VARIABLE path_error GET "${config}" icon sizes ${index} path)
    string(JSON icon_hash ERROR_VARIABLE hash_error GET "${config}" icon sizes ${index} sha256)
    if(NOT json_error STREQUAL "NOTFOUND" OR NOT path_error STREQUAL "NOTFOUND" OR NOT hash_error STREQUAL "NOTFOUND" OR
        NOT icon_size MATCHES "^[1-9][0-9]*$" OR icon_size GREATER 1024 OR NOT icon_hash MATCHES "^[0-9a-f]+$")
      message(FATAL_ERROR "Invalid consumer icon entry ${index}")
    endif()
    get_filename_component(icon_name "${icon_path}" NAME)
    if(NOT IS_ABSOLUTE "${icon_path}" OR NOT EXISTS "${icon_path}" OR IS_DIRECTORY "${icon_path}" OR IS_SYMLINK "${icon_path}" OR
        icon_path MATCHES "[;\"$\n\r]" OR NOT icon_name STREQUAL "icon-${icon_size}.png")
      message(FATAL_ERROR "Consumer icon ${icon_size} must be an absolute regular icon-${icon_size}.png file")
    endif()
    file(SHA256 "${icon_path}" actual_icon_hash)
    if(NOT actual_icon_hash STREQUAL icon_hash)
      message(FATAL_ERROR "Consumer icon ${icon_size} hash changed; prepare its configuration again")
    endif()
    list(APPEND icon_sizes "${icon_size}")
    list(APPEND icon_files "${icon_path}")
    list(APPEND icon_hashes "${icon_hash}")
  endforeach()
  list(JOIN icon_sizes ", " iconSizes_cpp)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${RNQNX_CONSUMER_CONFIG}" "${bundle}" ${icon_files})
  foreach(key appId displayName componentName)
    string(REPLACE "\\" "\\\\" "${key}_cpp" "${${key}}")
    string(REPLACE "\"" "\\\"" "${key}_cpp" "${${key}_cpp}")
  endforeach()
  set(output_dir "${CMAKE_BINARY_DIR}/consumer/${platform}/${appId}")
  file(MAKE_DIRECTORY "${output_dir}")
  set(header "${output_dir}/ApplicationIdentity.generated.h")
  configure_file("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/ConsumerApplicationIdentity.h.in" "${header}" @ONLY)
  # With the chrome OFF the descriptor's window object is left alone, so the
  # configure and the executable are the same as before (docs/adr/0016).
  if(RNQNX_ENABLE_WINDOW_CHROME)
    rnqnx_consumer_window_chrome("${config}" "${output_dir}" window_header)
  else()
    string(JSON window_type ERROR_VARIABLE window_error TYPE "${config}" window)
    if(window_error STREQUAL "NOTFOUND")
      message(STATUS "Consumer window chrome is not drawn: RNQNX_ENABLE_WINDOW_CHROME=OFF")
    endif()
  endif()
  add_executable(rnqnx_consumer_app "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../vnext/probes/playground/main.cpp")
  if(RNQNX_ENABLE_RIVE)
    rnqnx_add_rive_assets(rnqnx_consumer_app)
  endif()
  target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_react_host)
  if(TARGET rnqnx_worklets)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_worklets)
  endif()
  if(TARGET rnqnx_reanimated)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_reanimated)
  endif()
  if(TARGET rnqnx_gesture_handler)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_gesture_handler)
  endif()
  if(RNQNX_ENABLE_TIMING_PROBE)
    # The same recorder the playground has: --timing-json, wheel, drag and observe runs.
    set(_timing_sources "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../vnext/probes/playground/TimingProbe.cpp")
    if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
      list(APPEND _timing_sources "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../vnext/probes/timing/QnxProcessMemory.cpp")
    endif()
    target_sources(rnqnx_consumer_app PRIVATE ${_timing_sources})
    target_include_directories(rnqnx_consumer_app PRIVATE
      "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../vnext/probes/playground"
      "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../vnext/probes/timing")
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_ENABLE_TIMING_PROBE=1)
  endif()
  rnqnx_enable_strict_warnings(rnqnx_consumer_app)
  target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_CONSUMER_APP_HEADER="${header}" RNQNX_PLAYGROUND_BUNDLE_PATH="")
  if(RNQNX_ENABLE_WINDOW_CHROME)
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_CONSUMER_WINDOW_HEADER="${window_header}")
  endif()
  if(platform STREQUAL "marathon")
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_MARATHON_HOST=1)
    # main.cpp includes the Marathon Back key filter and the musl stack helper.
    target_include_directories(rnqnx_consumer_app PRIVATE
      "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../native/platform/linux-host")
  endif()
  if(TARGET rnqnx_dev_support)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_dev_support)
  endif()
  if(TARGET rnqnx_nitro_qnx)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_nitro_qnx)
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_PLAYGROUND_NITRO_QNX=1)
  endif()
  if(TARGET rnqnx_window_api)
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_window_api)
  endif()
  if(TARGET rnqnx_nitro_qt)
    if(NOT TARGET rnqnx_nitro_qnx)
      message(FATAL_ERROR "Consumer Nitro dispatcher requires its matched runtime adapter")
    endif()
    target_link_libraries(rnqnx_consumer_app PRIVATE rnqnx_nitro_qt)
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_PLAYGROUND_NITRO_QT=1)
  endif()
  rnqnx_consumer_nitro_modules("${config}" "${output_dir}" nitro_header nitro_targets)
  if(nitro_header)
    target_link_libraries(rnqnx_consumer_app PRIVATE ${nitro_targets})
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_CONSUMER_NITRO_HEADER="${nitro_header}")
  endif()
  rnqnx_consumer_expo_modules("${config}" "${output_dir}" expo_header expo_targets)
  if(expo_header)
    target_link_libraries(rnqnx_consumer_app PRIVATE ${expo_targets})
    target_compile_definitions(rnqnx_consumer_app PRIVATE RNQNX_CONSUMER_EXPO_HEADER="${expo_header}")
  endif()
  set_target_properties(rnqnx_consumer_app PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${output_dir}" OUTPUT_NAME "${appId}")
  # The executable links the Hermes VM shared library, which lives outside
  # this build tree. Stage the same library HermesQNX.cmake selected so the
  # consumer output directory is a complete deploy payload.
  if(CMAKE_SYSTEM_NAME STREQUAL "QNX" AND DEFINED RNQNX_HERMES_QNX_DIR)
    if(RNQNX_ENABLE_DEV_SUPPORT OR RNQNX_ENABLE_WORKLETS)
      set(_rnqnx_consumer_hermes_so "${RNQNX_HERMES_QNX_DIR}/lib/libhermesvm.so")
    else()
      set(_rnqnx_consumer_hermes_so "${RNQNX_HERMES_QNX_DIR}/lib/libhermesvmlean.so")
    endif()
    if(EXISTS "${_rnqnx_consumer_hermes_so}")
      add_custom_command(TARGET rnqnx_consumer_app POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy "${_rnqnx_consumer_hermes_so}" "${output_dir}/"
        VERBATIM)
    endif()
  endif()
  add_custom_command(TARGET rnqnx_consumer_app POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${bundle}" "-DDESTINATION=${output_dir}/app.bundle.js"
      "-DEXPECTED_SHA256=${bundleSha256}" -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/StageConsumerBundle.cmake" VERBATIM)
  file(MAKE_DIRECTORY "${output_dir}/icons")
  foreach(icon_size icon_path icon_hash IN ZIP_LISTS icon_sizes icon_files icon_hashes)
    add_custom_command(TARGET rnqnx_consumer_app POST_BUILD
      COMMAND "${CMAKE_COMMAND}" "-DSOURCE=${icon_path}" "-DDESTINATION=${output_dir}/icons/icon-${icon_size}.png"
        "-DEXPECTED_SHA256=${icon_hash}" -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/StageConsumerBundle.cmake" VERBATIM)
    install(FILES "${output_dir}/icons/icon-${icon_size}.png" DESTINATION icons COMPONENT ConsumerApp)
  endforeach()
  install(TARGETS rnqnx_consumer_app RUNTIME DESTINATION . COMPONENT ConsumerApp)
  install(FILES "${output_dir}/app.bundle.js" DESTINATION . COMPONENT ConsumerApp)
endfunction()
