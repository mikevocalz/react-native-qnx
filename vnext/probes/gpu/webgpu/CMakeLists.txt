if(NOT EXISTS "${RNQNX_WEBGPU_DIR}/cpp/rnwgpu/PlatformContext.h")
  message(FATAL_ERROR "Set RNQNX_WEBGPU_DIR to the react-native-webgpu 0.28.0 package directory")
endif()
file(READ "${RNQNX_WEBGPU_DIR}/package.json" manifest)
string(JSON version GET "${manifest}" version)
if(NOT version STREQUAL "0.28.0")
  message(FATAL_ERROR "Expected react-native-webgpu 0.28.0")
endif()
add_library(rnqnx_webgpu_context STATIC QnxPlatformContext.cpp QtImageDecoder.cpp)
target_compile_features(rnqnx_webgpu_context PUBLIC cxx_std_20)
target_compile_definitions(rnqnx_webgpu_context PUBLIC RNQNX_WEBGPU_QT=1)
target_link_libraries(rnqnx_webgpu_context PUBLIC Qt6::Gui)
target_include_directories(rnqnx_webgpu_context PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_include_directories(rnqnx_webgpu_context SYSTEM PUBLIC
  "${RNQNX_WEBGPU_DIR}/cpp"
  "${RNQNX_WEBGPU_DIR}/cpp/dawn/include")
if(BUILD_TESTING AND NOT CMAKE_CROSSCOMPILING)
  add_executable(rnqnx_context_test ContextTest.cpp)
  target_link_libraries(rnqnx_context_test PRIVATE rnqnx_webgpu_context)
  add_test(NAME rnqnx_context_test COMMAND rnqnx_context_test)
endif()

# Use this object in place of upstream WebGPURuntime.cpp in the host.
include("${CMAKE_CURRENT_LIST_DIR}/PrepareRuntime.cmake")
add_library(rnqnx_webgpu_runtime OBJECT "${CMAKE_CURRENT_BINARY_DIR}/WebGPURuntime.cpp")
target_compile_features(rnqnx_webgpu_runtime PRIVATE cxx_std_20)
target_include_directories(rnqnx_webgpu_runtime SYSTEM PRIVATE
  "${RNQNX_WEBGPU_DIR}/cpp/rnwgpu"
  "${RNQNX_WEBGPU_DIR}/cpp/dawn/include")
set_target_properties(rnqnx_webgpu_runtime PROPERTIES POSITION_INDEPENDENT_CODE ON)
