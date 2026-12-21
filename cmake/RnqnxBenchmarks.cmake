include_guard(GLOBAL)

# Opt-in host benchmarks. They print measurements and assert only that the
# measured work was correct, so they are plain executables, not CTest tests,
# and they never gate a build. performance-budgets.yml builds and runs them.
#
# tests/benchmarks/ is also a standalone project for A/B runs against a saved
# copy of the mounting implementation; see
# docs/evidence/pi400-host-validation-2026-11-07.md. This target links the
# real rnqnx_views_qt library instead, so it cannot drift from the renderer's
# source list.
option(RNQNX_BUILD_BENCHMARKS "Build the opt-in host benchmarks (they print results and gate nothing)" OFF)

if(RNQNX_BUILD_BENCHMARKS)
  if(CMAKE_SYSTEM_NAME STREQUAL "QNX")
    message(FATAL_ERROR
      "RNQNX_BUILD_BENCHMARKS builds host benchmarks only; it is not supported for QNX targets")
  endif()
  if(NOT TARGET rnqnx_views_qt)
    message(FATAL_ERROR
      "RNQNX_BUILD_BENCHMARKS requires the Qt Quick host views: configure with "
      "BUILD_TESTING=ON and Qt >= 6.11.1 (for example RNQNX_REQUIRE_FULL_HOST_RENDERER=ON)")
  endif()
  add_executable(rnqnx_mounting_benchmark
    "${CMAKE_CURRENT_LIST_DIR}/../tests/benchmarks/QtQuickMountingLayerBenchmark.cpp")
  target_link_libraries(rnqnx_mounting_benchmark PRIVATE rnqnx_views_qt)
  set_target_properties(rnqnx_mounting_benchmark PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
