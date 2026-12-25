include_guard(GLOBAL)

# Nitro HybridViews on the Qt Quick renderer (RNQNX_ENABLE_NITRO_HYBRID_VIEWS).
#
# rnqnx_fabric_adapter carries the Nitro-free registry
# (vnext/src/fabric/NitroHybridViews.cpp). rnqnx_nitro_views is what a package
# links for its view: the registry, the pinned Nitro core, and the props
# helpers react-native-nitro-modules ships for generated views
# (ReactProp.hpp, ViewComponentDescriptor.hpp, RawPropsCompat.cpp).
#
#   rnqnx_nitro_hybrid_view_host_test  a camera.PreviewView-shaped view whose
#       resizeMode prop is a nitro::ReactProp: Fabric creates it from Hermes,
#       the Qt item mounts, and prop updates repaint the same item.
function(rnqnx_add_nitro_hybrid_views)
  if(TARGET rnqnx_nitro_views)
    return()
  endif()
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    message(FATAL_ERROR "RNQNX_ENABLE_NITRO_HYBRID_VIEWS is audited only on Linux and macOS hosts")
  endif()
  if(NOT RNQNX_ENABLE_NITRO_QT_DISPATCHER OR NOT TARGET rnqnx_nitro_core OR NOT TARGET rnqnx_fabric_adapter)
    message(FATAL_ERROR "RNQNX_ENABLE_NITRO_HYBRID_VIEWS requires the full renderer and the pinned Nitro core "
      "(RNQNX_ENABLE_NITRO_QT_DISPATCHER=ON with RNQNX_NITRO_CORE_ROOT)")
  endif()
  set(nitro_modules "${RNQNX_REACT_QT_ROOT}/node_modules/react-native-nitro-modules")
  file(READ "${nitro_modules}/package.json" nitro_modules_package)
  string(JSON nitro_modules_version GET "${nitro_modules_package}" version)
  if(NOT nitro_modules_version STREQUAL "1.0.0-nightly.145.g8bde43445887")
    message(FATAL_ERROR "Nitro HybridViews are audited against react-native-nitro-modules "
      "1.0.0-nightly.145.g8bde43445887, found ${nitro_modules_version}")
  endif()
  foreach(header ReactProp.hpp ViewComponentDescriptor.hpp ViewPropsHolderState.hpp RawPropsCompat.hpp)
    if(NOT EXISTS "${nitro_modules}/include/NitroModules/${header}")
      message(FATAL_ERROR "Pinned Nitro view header is missing: ${header}")
    endif()
  endforeach()

  add_library(rnqnx_nitro_views STATIC "${nitro_modules}/cpp/src/RawPropsCompat.cpp")
  target_include_directories(rnqnx_nitro_views PUBLIC "${nitro_modules}/include")
  target_link_libraries(rnqnx_nitro_views PUBLIC rnqnx_fabric_adapter rnqnx_nitro_core)
  target_compile_features(rnqnx_nitro_views PUBLIC cxx_std_20)
  target_compile_options(rnqnx_nitro_views PRIVATE "-include" "${RNQNX_NITRO_V1_COMPAT}")

  if(NOT BUILD_TESTING OR CMAKE_CROSSCOMPILING)
    return()
  endif()
  set(name rnqnx_nitro_hybrid_view_host_test)
  add_executable(${name}
    "${RNQNX_REACT_QT_ROOT}/tests/cpp/NitroHybridViewHostTest.cpp"
    "${RNQNX_REACT_QT_ROOT}/tests/cpp/support/NitroTestPreviewView.cpp"
    "${RNQNX_REACT_QT_ROOT}/tests/cpp/support/NitroTestPreviewView.hpp")
  set_target_properties(${name} PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  target_include_directories(${name} PRIVATE "${RNQNX_REACT_QT_ROOT}/tests/cpp")
  target_link_libraries(${name} PRIVATE rnqnx_nitro_views rnqnx_react_host)
  target_compile_options(${name} PRIVATE "-include" "${RNQNX_NITRO_V1_COMPAT}")
  # The test evaluates Nitro's own getHostComponent to take the component name.
  target_compile_definitions(${name} PRIVATE
    RNQNX_NITRO_GET_HOST_COMPONENT_JS="${nitro_modules}/lib/commonjs/views/getHostComponent.js")
  rnqnx_enable_strict_warnings(${name})
  if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_options(${name} PRIVATE -Wno-nullability-extension)
  endif()
  add_test(NAME ${name} COMMAND ${name} -platform offscreen)
  set_tests_properties(${name} PROPERTIES TIMEOUT 60
    ENVIRONMENT "QT_QUICK_BACKEND=software;ASAN_OPTIONS=detect_leaks=0:halt_on_error=1")
endfunction()
