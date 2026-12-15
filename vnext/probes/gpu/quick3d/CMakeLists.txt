if(NOT RNQNX_ENABLE_VULKAN)
  message(FATAL_ERROR "The Qt Quick 3D probe requires RNQNX_ENABLE_VULKAN=ON")
endif()

find_package(Qt6 6.12 REQUIRED COMPONENTS Quick Quick3D)
add_executable(rnqnx_quick3d_probe main.cpp)
target_link_libraries(rnqnx_quick3d_probe PRIVATE Qt6::Quick Qt6::Quick3D)
qt_add_resources(rnqnx_quick3d_probe "quick3d_scene" PREFIX "/gpu" FILES Cube.qml)
rnqnx_enable_strict_warnings(rnqnx_quick3d_probe)
