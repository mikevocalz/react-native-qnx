include_guard(GLOBAL)

# Builds a third-party Nitro v1 package for QNX and Marathon from nitrogen's
# own C++ output. scripts/nitro-qnx-variant.mjs produces that output from the
# package's specs (rewritten to C++); this file compiles it together with the
# package's hand-written QNX implementation and links the shared Nitro core.
#
#   rnqnx_add_nitro_package(
#     NAME VisionCamera                    # nitro.json module name
#     PACKAGE_DIR <dir>                    # contains nitro.json and the specs
#     CONFIG <qnx-nitro.json>              # see scripts/nitro-qnx-variant.mjs
#     SOURCES <impl .cpp files>
#     INCLUDE_DIRS <impl header dirs>      # PRIVATE
#     RESOLVE <pkg>=<dir> ...)              # cross-module spec packages
#
# Creates the static library `rnqnx_nitro_pkg_<NAME>`. A host registers the
# package by calling rnqnx::nitro::registerNitroPackage(
# &rnqnx::nitro::packages::register<NAME>) before installQnxNitroRuntime.

include("${CMAKE_CURRENT_LIST_DIR}/RnqnxNitroV1.cmake")

function(rnqnx_generate_nitro_qnx_variant name package_dir config out_dir resolve)
  find_program(RNQNX_NODE_EXECUTABLE node REQUIRED)
  set(_script "${RNQNX_NITRO_V1_REPO_ROOT}/scripts/nitro-qnx-variant.mjs")
  file(GLOB_RECURSE _specs CONFIGURE_DEPENDS "${package_dir}/src/*.ts")
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    "${_script}" "${config}" "${package_dir}/nitro.json" ${_specs})
  set(_resolve_args)
  foreach(_entry IN LISTS resolve)
    list(APPEND _resolve_args --resolve "${_entry}")
  endforeach()
  execute_process(
    COMMAND "${RNQNX_NODE_EXECUTABLE}" "${_script}"
      --package "${package_dir}" --config "${config}" --out "${out_dir}"
      ${_resolve_args}
    RESULT_VARIABLE _result
    OUTPUT_VARIABLE _output
    ERROR_VARIABLE _error)
  if(NOT _result EQUAL 0)
    message(FATAL_ERROR "Nitro QNX variant for ${name} failed:\n${_output}${_error}")
  endif()
  message(STATUS "${_output}")
endfunction()

function(rnqnx_add_nitro_package)
  cmake_parse_arguments(ARG "" "NAME;PACKAGE_DIR;CONFIG" "SOURCES;INCLUDE_DIRS;RESOLVE" ${ARGN})
  set(_required_args NAME CONFIG SOURCES)
  if(NOT DEFINED RNQNX_NITRO_VARIANT_DIR_${ARG_NAME})
    list(APPEND _required_args PACKAGE_DIR)
  endif()
  foreach(_required IN LISTS _required_args)
    if(NOT ARG_${_required})
      message(FATAL_ERROR "rnqnx_add_nitro_package: ${_required} is required")
    endif()
  endforeach()
  if(NOT ARG_NAME MATCHES "^[A-Za-z_][A-Za-z0-9_]*$")
    message(FATAL_ERROR "rnqnx_add_nitro_package: invalid NAME ${ARG_NAME}")
  endif()
  if(NOT DEFINED RNQNX_NITRO_VARIANT_DIR_${ARG_NAME} AND NOT EXISTS "${ARG_PACKAGE_DIR}/nitro.json")
    message(FATAL_ERROR "rnqnx_add_nitro_package: ${ARG_PACKAGE_DIR} has no nitro.json")
  endif()

  rnqnx_add_nitro_v1_core()

  # RNQNX_NITRO_VARIANT_DIR_<NAME> points at output the script already wrote,
  # for builds whose environment has no Node.js (the QNX SDK container).
  if(DEFINED RNQNX_NITRO_VARIANT_DIR_${ARG_NAME})
    set(_generated "${RNQNX_NITRO_VARIANT_DIR_${ARG_NAME}}")
    if(NOT EXISTS "${_generated}/qnx-variant.json")
      message(FATAL_ERROR "RNQNX_NITRO_VARIANT_DIR_${ARG_NAME} has no qnx-variant.json")
    endif()
  else()
    set(_generated "${CMAKE_CURRENT_BINARY_DIR}/nitro-qnx-variant/${ARG_NAME}")
    rnqnx_generate_nitro_qnx_variant("${ARG_NAME}" "${ARG_PACKAGE_DIR}" "${ARG_CONFIG}"
      "${_generated}" "${ARG_RESOLVE}")
  endif()

  file(GLOB _shared "${_generated}/shared/*.cpp")
  file(GLOB _classes "${_generated}/classes/*.cpp")
  set(_register "${_generated}/QnxRegister${ARG_NAME}.cpp")
  if(NOT _classes OR NOT EXISTS "${_register}")
    message(FATAL_ERROR "Nitro QNX variant for ${ARG_NAME} produced no classes")
  endif()

  set(_target "rnqnx_nitro_pkg_${ARG_NAME}")
  add_library(${_target} STATIC ${_shared} ${_classes} "${_register}" ${ARG_SOURCES})
  target_include_directories(${_target} PUBLIC "${_generated}/shared/include")
  # Implementation headers stay private: hosts only call register<NAME>().
  target_include_directories(${_target} PRIVATE ${ARG_INCLUDE_DIRS})
  # Generated sources follow nitrogen's style, not rnqnx's warning set.
  set_source_files_properties(${_shared} ${_classes} "${_register}" PROPERTIES
    COMPILE_OPTIONS "-Wno-unused-parameter;-Wno-shadow")
  rnqnx_configure_nitro_v1_adapter(${_target})
endfunction()
