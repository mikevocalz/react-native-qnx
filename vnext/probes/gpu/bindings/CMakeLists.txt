# Both upstream managers must resolve the same Dawn ABI. Require the target
# libraries explicitly, never pick up a desktop SDK from the search path.
set(RNQNX_GPU_FONT "" CACHE FILEPATH "Licensed TrueType font bundled into the test app")
set(RNQNX_GPU_DAWN "" CACHE FILEPATH "Target libwebgpu_dawn.a or libwebgpu_dawn.so")
set(RNQNX_GRAPHITE_LIBS "" CACHE STRING "Ordered target Skia Graphite and support library paths")
if(NOT EXISTS "${RNQNX_GPU_FONT}" OR NOT EXISTS "${RNQNX_GPU_DAWN}"
    OR NOT RNQNX_GPU_DAWN MATCHES "(^|/)libwebgpu_dawn[.](a|so([.][0-9]+)*)$" OR NOT RNQNX_GRAPHITE_LIBS)
  message(FATAL_ERROR "Set RNQNX_GPU_FONT, RNQNX_GPU_DAWN and RNQNX_GRAPHITE_LIBS")
endif()
foreach(lib IN LISTS RNQNX_GRAPHITE_LIBS)
  if(NOT EXISTS "${lib}" OR lib MATCHES "lib(webgpu_)?dawn" OR
     (RNQNX_GPU_DAWN MATCHES "[.]a$" AND NOT lib MATCHES "[.]a$"))
    message(FATAL_ERROR "Missing dependency, duplicate Dawn, or mixed static/shared Graphite: ${lib}")
  endif()
endforeach()
set(sk "${RNQNX_SKIA_DIR}/cpp")
set(w "${RNQNX_WEBGPU_DIR}/cpp")
file(READ "${RNQNX_SKIA_DIR}/package.json" manifest)
string(JSON version GET "${manifest}" version)
if(NOT version STREQUAL "3.14.0")
  message(FATAL_ERROR "Expected react-native-skia 3.14.0")
endif()
foreach(dir IN ITEMS "${RNQNX_SKIA_DIR}" "${RNQNX_WEBGPU_DIR}")
  file(READ "${dir}/binaries.json" binaries)
  string(JSON revision GET "${binaries}" dawn commit)
  if(NOT revision STREQUAL "1716e88cc9e58398fab5d4473f7f2e858667b677")
    message(FATAL_ERROR "Unexpected Dawn revision in ${dir}")
  endif()
endforeach()

# Keep package-private includes isolated. DawnEventPump and DawnBlobCache
# are byte-identical in these releases and must each have one definition.
file(GLOB api CONFIGURE_DEPENDS "${w}/rnwgpu/api/*.cpp" "${w}/rnwgpu/async/*.cpp")
if(NOT RNQNX_ENABLE_VULKAN)
  set(gpu_source "${w}/rnwgpu/api/GPU.cpp")
  file(READ "${gpu_source}" gpu_api)
  if(NOT gpu_api MATCHES "kDefaultBackendType = wgpu::BackendType::Vulkan")
    message(FATAL_ERROR "Review the WebGPU adapter selector")
  endif()
  string(REPLACE "kDefaultBackendType = wgpu::BackendType::Vulkan;"
    "kDefaultBackendType = wgpu::BackendType::OpenGLES;\n  aOptions.featureLevel = wgpu::FeatureLevel::Compatibility;"
    gpu_api "${gpu_api}")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/GPU.cpp" "${gpu_api}")
  list(REMOVE_ITEM api "${gpu_source}")
  list(APPEND api "${CMAKE_CURRENT_BINARY_DIR}/GPU.cpp")
endif()
add_library(rnqnx_webgpu_jsi OBJECT StartWebGPU.cpp ${api}
  "${w}/jsi/Promise.cpp" "${w}/jsi/JSICache.cpp"
  "${w}/rnwgpu/DawnEventPump.cpp" "${w}/rnwgpu/DawnBlobCache.cpp"
  "${w}/rnwgpu/GpuPurge.cpp" "${w}/rnwgpu/NativeBufferViewRegistry.cpp"
  "${w}/rnwgpu/AnimationFrames.cpp" "${w}/rnwgpu/RNWebGPUManager.cpp")
target_link_libraries(rnqnx_webgpu_jsi PRIVATE rnqnx_webgpu_context rnqnx_react_host)
target_include_directories(rnqnx_webgpu_jsi SYSTEM PRIVATE
  "${w}/rnwgpu" "${w}/rnwgpu/api" "${w}/rnwgpu/api/descriptors" "${w}/jsi" "${w}/platform")

add_library(rnqnx_graphite_jsi OBJECT StartSkia.cpp
  "${sk}/jsi/Promise.cpp" "${sk}/jsi/JSICache.cpp" "${sk}/jsi/JsiPromises.cpp"
  "${sk}/rnskia/RNSkManager.cpp" "${sk}/rnskia/RNSkGraphiteProducer.cpp"
  "${sk}/rnskia/RNSkWindowSurface.cpp" "${sk}/rnskia/RNDawnInterop.cpp"
  "${sk}/api/third_party/CSSColorParser.cpp" "${sk}/api/third_party/base64.cpp"
  "${sk}/api/third_party/SkottieUtils.cpp")
target_compile_definitions(rnqnx_graphite_jsi PRIVATE SK_GRAPHITE SK_RELEASE
  ${graphite_backend} SK_DISABLE_LEGACY_SHAPER_FACTORY SK_IMAGE_READ_PIXELS_DISABLE_LEGACY_API)
target_include_directories(rnqnx_graphite_jsi SYSTEM PRIVATE "${sk}" "${sk}/skia"
  "${w}/dawn/include" "${sk}/api" "${sk}/jsi" "${sk}/rnskia" "${sk}/rnskia/values" "${sk}/utils")
target_link_libraries(rnqnx_graphite_jsi PRIVATE rnqnx_react_host)

set_source_files_properties("${RNQNX_GPU_FONT}" PROPERTIES QT_RESOURCE_ALIAS "default.ttf")
qt_add_resources(rnqnx_playground_qnx "gpu_font" PREFIX "/rnqnx-skia" FILES "${RNQNX_GPU_FONT}")
target_link_libraries(rnqnx_playground_qnx PRIVATE rnqnx_webgpu_jsi rnqnx_graphite_jsi
  rnqnx_webgpu_context rnqnx_webgpu_runtime rnqnx_skia_context
  ${RNQNX_GRAPHITE_LIBS} "${RNQNX_GPU_DAWN}" ${CMAKE_DL_LIBS})
if(NOT RNQNX_ENABLE_VULKAN)
  target_link_libraries(rnqnx_playground_qnx PRIVATE screen EGL GLESv2)
endif()
target_link_options(rnqnx_playground_qnx PRIVATE "LINKER:--export-dynamic-symbol=rnskia_getWGPUInstance")
target_compile_definitions(rnqnx_playground_qnx PRIVATE RNQNX_ENABLE_GPU_BINDINGS=1)
