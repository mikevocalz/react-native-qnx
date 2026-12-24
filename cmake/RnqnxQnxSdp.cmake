# SPDX-License-Identifier: MIT
# QNX SDP version assertion shared by the QNX toolchain files
# (vnext/cmake/qnx-aarch64le.toolchain.cmake and cmake/toolchains/qnx-8.0.cmake).
#
# The repository is built and tested with QNX SDP 8.0.5 (GCC 12.2.0). QNX does
# not expose the installed 8.0.x update in one machine-readable file, so the
# check combines three sources, each for what it can prove:
#
#   1. $QNX_TARGET/usr/include/sys/nto_version.h: _NTO_VERSION is the OS ABI
#      line (800 for QNX 8.0). It does not change between 8.0.x updates.
#   2. `qcc -V`: lists "<gcc version>,<target>" for every installed compiler
#      target. SDP 8.0.x ships GCC 12.2.0.
#   3. RNQNX_QNX_SDP_VERSION (CMake cache entry or environment variable): the
#      8.0.x update the operator read from QNX Software Center (Installed >
#      QNX Software Development Platform, or `qnxsoftwarecenter_clt
#      -listInstalled`). When it is unset the update level is reported as not
#      declared; nothing is guessed.
#
# Anything older than the minimums stops configure. -DRNQNX_ALLOW_UNSUPPORTED_SDP=ON
# turns those errors into warnings.
#
# Sources:
#   https://www.qnx.com/developers/docs/8.0/com.qnx.doc.neutrino.utilities/topic/q/qcc.html
#   https://www.qnx.com/developers/docs/qsc/com.qnx.doc.qsc.user_guide/topic/commandline_qsc.html
#   https://www.qnx.com/developers/docs/relnotes8.0/com.qnx.doc.release_notes/topic/8.0.5_prod_release_notes/8.0.5_rn.html
include_guard(GLOBAL)

set(RNQNX_QNX_SDP_MINIMUM "8.0.5")
set(RNQNX_QNX_NTO_MINIMUM 800)
set(RNQNX_QNX_GCC_MINIMUM "12.2.0")

# rnqnx_qnx_sdp_check(<target root> <qcc> <gcc_nto... variant> <declared 8.0.x or "">
#                     <allow unsupported: bool>)
#
# Positional, so an empty declared version stays an argument. Sets
# RNQNX_QNX_NTO_VERSION, RNQNX_QNX_GCC_VERSION and
# RNQNX_QNX_SDP_DECLARED_VERSION in the caller's scope.
function(rnqnx_qnx_sdp_check arg_TARGET_ROOT arg_COMPILER arg_VARIANT arg_DECLARED arg_ALLOW_UNSUPPORTED)
  set(problems "")
  set(nto "")
  set(gcc "")

  set(header "${arg_TARGET_ROOT}/usr/include/sys/nto_version.h")
  if(EXISTS "${header}")
    file(STRINGS "${header}" nto_lines REGEX "^#[ \t]*define[ \t]+_NTO_VERSION[ \t]+[0-9]+")
    if(nto_lines)
      list(GET nto_lines 0 nto_line)
      string(REGEX REPLACE "^#[ \t]*define[ \t]+_NTO_VERSION[ \t]+([0-9]+).*$" "\\1" nto "${nto_line}")
    endif()
  endif()
  if(nto STREQUAL "")
    list(APPEND problems
      "Could not read _NTO_VERSION from ${header}. QNX_TARGET does not look like an installed SDP sysroot.")
  elseif(nto LESS RNQNX_QNX_NTO_MINIMUM)
    math(EXPR nto_major "${nto} / 100")
    math(EXPR nto_minor "(${nto} % 100) / 10")
    list(APPEND problems
      "QNX_TARGET is a QNX ${nto_major}.${nto_minor} sysroot (_NTO_VERSION ${nto}), but this repository needs the QNX 8.0 line (_NTO_VERSION ${RNQNX_QNX_NTO_MINIMUM}).")
  endif()

  execute_process(
    COMMAND "${arg_COMPILER}" -V
    RESULT_VARIABLE qcc_status
    OUTPUT_VARIABLE qcc_output
    ERROR_VARIABLE qcc_output
    TIMEOUT 60)
  if(NOT qcc_status EQUAL 0)
    string(REGEX REPLACE "\n.*" "" qcc_first_line "${qcc_output}")
    list(APPEND problems
      "${arg_COMPILER} -V failed (${qcc_status}): ${qcc_first_line}. Check the QNX license with scripts/verify-qnx-license.sh.")
  else()
    # Lines look like "<tab>12.2.0,gcc_ntoaarch64le<tab>(default)". The
    # trailing class keeps gcc_ntoaarch64le from matching gcc_ntoaarch64le_cxx.
    string(REGEX MATCHALL "[0-9]+\\.[0-9]+\\.[0-9]+,${arg_VARIANT}[^A-Za-z0-9_]"
      variant_entries "${qcc_output}\n")
    foreach(entry IN LISTS variant_entries)
      string(REGEX REPLACE ",.*$" "" entry_version "${entry}")
      if(gcc STREQUAL "" OR entry_version VERSION_GREATER gcc)
        set(gcc "${entry_version}")
      endif()
    endforeach()
    if(gcc STREQUAL "")
      list(APPEND problems
        "${arg_COMPILER} -V does not list the ${arg_VARIANT} target. Install the SDP 8.0 target packages for this architecture in QNX Software Center.")
    elseif(gcc VERSION_LESS RNQNX_QNX_GCC_MINIMUM)
      list(APPEND problems
        "${arg_VARIANT} uses GCC ${gcc}, but QNX SDP ${RNQNX_QNX_SDP_MINIMUM} ships GCC ${RNQNX_QNX_GCC_MINIMUM}.")
    endif()
  endif()

  set(declared "${arg_DECLARED}")
  if(declared STREQUAL "")
    # Reported below, after the checks that can stop configure.
  elseif(NOT declared MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    list(APPEND problems
      "RNQNX_QNX_SDP_VERSION='${declared}' is not a version such as ${RNQNX_QNX_SDP_MINIMUM}.")
  elseif(declared VERSION_LESS RNQNX_QNX_SDP_MINIMUM)
    list(APPEND problems
      "RNQNX_QNX_SDP_VERSION declares QNX SDP ${declared}, but this repository needs ${RNQNX_QNX_SDP_MINIMUM} or newer.")
  endif()

  if(problems)
    list(JOIN problems "\n  - " detail)
    set(text "Unsupported QNX SDP:\n  - ${detail}\n"
      "This repository is built and tested with QNX SDP ${RNQNX_QNX_SDP_MINIMUM} (GCC ${RNQNX_QNX_GCC_MINIMUM}). "
      "Install SDP ${RNQNX_QNX_SDP_MINIMUM} or newer with QNX Software Center and source its qnxsdp-env.sh.")
    if(arg_ALLOW_UNSUPPORTED)
      message(WARNING ${text} " Continuing because RNQNX_ALLOW_UNSUPPORTED_SDP is ON. The result is unsupported.")
    else()
      message(FATAL_ERROR ${text} " To continue anyway, configure with -DRNQNX_ALLOW_UNSUPPORTED_SDP=ON.")
    endif()
  elseif(declared STREQUAL "")
    message(WARNING
      "QNX SDP update level not declared. _NTO_VERSION ${nto} and GCC ${gcc} identify the QNX 8.0 line, not the 8.0.x update. "
      "Confirm SDP ${RNQNX_QNX_SDP_MINIMUM} or newer in QNX Software Center (Installed > QNX Software Development Platform, "
      "or qnxsoftwarecenter_clt -listInstalled), then set RNQNX_QNX_SDP_VERSION=${RNQNX_QNX_SDP_MINIMUM} (or the newer update) "
      "in the environment or with -D.")
  endif()

  set(RNQNX_QNX_NTO_VERSION "${nto}" PARENT_SCOPE)
  set(RNQNX_QNX_GCC_VERSION "${gcc}" PARENT_SCOPE)
  set(RNQNX_QNX_SDP_DECLARED_VERSION "${declared}" PARENT_SCOPE)
endfunction()

# rnqnx_qnx_sdp_toolchain_check(<QNX_TARGET in CMake path form> <qcc> <variant>)
# Runs the check once per CMake run for a toolchain file. try_compile projects
# re-read the toolchain and are skipped: the parent configure already checked
# the same SDP.
macro(rnqnx_qnx_sdp_toolchain_check target_root compiler variant)
  get_property(_rnqnx_sdp_in_try GLOBAL PROPERTY IN_TRY_COMPILE)
  get_property(_rnqnx_sdp_checked GLOBAL PROPERTY RNQNX_QNX_SDP_CHECKED)
  if(NOT _rnqnx_sdp_in_try AND NOT _rnqnx_sdp_checked)
    set_property(GLOBAL PROPERTY RNQNX_QNX_SDP_CHECKED TRUE)
    set(RNQNX_ALLOW_UNSUPPORTED_SDP OFF CACHE BOOL
      "Continue configuring with a QNX SDP older than the supported 8.0.5")
    # -DRNQNX_QNX_SDP_VERSION wins. The environment variable is read on every
    # configure and never cached, so an SDP env file can carry it.
    if(DEFINED RNQNX_QNX_SDP_VERSION)
      set(_rnqnx_sdp_declared "${RNQNX_QNX_SDP_VERSION}")
    else()
      set(_rnqnx_sdp_declared "$ENV{RNQNX_QNX_SDP_VERSION}")
    endif()
    rnqnx_qnx_sdp_check("${target_root}" "${compiler}" "${variant}"
      "${_rnqnx_sdp_declared}" "${RNQNX_ALLOW_UNSUPPORTED_SDP}")
    unset(_rnqnx_sdp_declared)
    if(RNQNX_QNX_SDP_DECLARED_VERSION STREQUAL "")
      set(_rnqnx_sdp_label "not declared")
    else()
      set(_rnqnx_sdp_label "${RNQNX_QNX_SDP_DECLARED_VERSION} (declared)")
    endif()
    message(STATUS "QNX SDP: ${_rnqnx_sdp_label}, _NTO_VERSION ${RNQNX_QNX_NTO_VERSION}, ${variant} GCC ${RNQNX_QNX_GCC_VERSION}")
    unset(_rnqnx_sdp_label)
  endif()
  unset(_rnqnx_sdp_in_try)
  unset(_rnqnx_sdp_checked)
endmacro()
