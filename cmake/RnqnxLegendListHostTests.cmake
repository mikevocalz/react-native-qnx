# SPDX-License-Identifier: MIT
include_guard(GLOBAL)

# @legendapp/list 4.0.0-next.9 grid check (N24) on the Qt/Hermes/Fabric host.
# Metro runs on every build so the bundle always matches the installed package.
function(rnqnx_add_legend_list_host_tests)
  if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING)
    return()
  endif()
  set(bundle "${CMAKE_BINARY_DIR}/rnqnx-legend-grid.bundle.js")
  add_custom_target(rnqnx_legend_grid_bundle BYPRODUCTS "${bundle}"
    COMMAND "${RNQNX_REACT_QT_ROOT}/node_modules/.bin/metro" build
      legend-grid.js --platform qnx --dev false --out "${bundle}"
    WORKING_DIRECTORY "${RNQNX_REACT_QT_ROOT}/apps/rn-playground"
    COMMENT "Bundling the @legendapp/list grid fixture"
    VERBATIM)
  add_executable(rnqnx_legend_grid_host_test
    "${RNQNX_REACT_QT_ROOT}/tests/native/legend-list/LegendGridHostTest.cpp")
  add_dependencies(rnqnx_legend_grid_host_test rnqnx_legend_grid_bundle)
  target_compile_definitions(rnqnx_legend_grid_host_test PRIVATE
    RNQNX_LEGEND_GRID_BUNDLE_PATH="${bundle}"
    RNQNX_PERFORMANCE_BUDGETS_PATH="${RNQNX_REACT_QT_ROOT}/docs/releases/performance-budgets.json")
  target_link_libraries(rnqnx_legend_grid_host_test PRIVATE rnqnx_react_host)
  set_target_properties(rnqnx_legend_grid_host_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  rnqnx_enable_strict_warnings(rnqnx_legend_grid_host_test)
  if(RNQNX_ENABLE_HOST_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(rnqnx_legend_grid_host_test PRIVATE -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_legend_grid_host_test PRIVATE -fsanitize=address)
  endif()
  add_test(NAME rnqnx_legend_grid_host_test
    COMMAND rnqnx_legend_grid_host_test -platform offscreen)
  set_tests_properties(rnqnx_legend_grid_host_test PROPERTIES
    TIMEOUT 300
    PASS_REGULAR_EXPRESSION "RNQNX_LEGEND_GRID_OK"
    ENVIRONMENT "QT_QUICK_BACKEND=software;ASAN_OPTIONS=detect_leaks=0:halt_on_error=1")
endfunction()
