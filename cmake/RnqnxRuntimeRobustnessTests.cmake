include_guard(GLOBAL)

# Host tests for the runtime's robustness contracts (frame pacing, queue and
# thread failure paths). Called after rnqnx_react_host exists. Host evidence
# only: Qt offscreen, never a QNX target.
function(rnqnx_add_runtime_robustness_host_test)
  if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING)
    return()
  endif()
  if(NOT TARGET rnqnx_react_host)
    message(FATAL_ERROR "rnqnx_add_runtime_robustness_host_test requires rnqnx_react_host")
  endif()
  get_filename_component(root "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/.." ABSOLUTE)
  # QtUiThread is compiled in directly: rnqnx_worklets exists only with
  # RNQNX_ENABLE_WORKLETS, and this test does not link it.
  add_executable(rnqnx_runtime_robustness_host_test
    "${root}/tests/cpp/RuntimeRobustnessHostTest.cpp"
    "${root}/vnext/src/worklets/QtUiThread.cpp")
  target_link_libraries(rnqnx_runtime_robustness_host_test PRIVATE rnqnx_react_host)
  rnqnx_enable_strict_warnings(rnqnx_runtime_robustness_host_test)
  set_target_properties(rnqnx_runtime_robustness_host_test PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  if(RNQNX_ENABLE_HOST_SANITIZERS AND CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(rnqnx_runtime_robustness_host_test PRIVATE
      -fsanitize=address -fno-omit-frame-pointer)
    target_link_options(rnqnx_runtime_robustness_host_test PRIVATE -fsanitize=address)
  endif()
  add_test(NAME rnqnx_runtime_robustness_host_test
    COMMAND $<TARGET_FILE:rnqnx_runtime_robustness_host_test> -platform offscreen)
  set_tests_properties(rnqnx_runtime_robustness_host_test PROPERTIES
    TIMEOUT 60
    PASS_REGULAR_EXPRESSION "RNQNX_RUNTIME_ROBUSTNESS_OK"
    FAIL_REGULAR_EXPRESSION "\\[FAIL\\]"
    ENVIRONMENT "ASAN_OPTIONS=detect_leaks=0;QT_QUICK_BACKEND=software")
endfunction()
