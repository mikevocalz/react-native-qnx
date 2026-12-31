cmake_minimum_required(VERSION 3.31.9)
project(RnqnxMountingBenchmark LANGUAGES CXX)
find_package(Qt6 6.12.0 REQUIRED COMPONENTS Quick Qml Gui Network)
get_filename_component(RNQNX_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(RNQNX_MOUNTING_SOURCE
  "${RNQNX_REPO_ROOT}/vnext/src/fabric/QtQuickMountingLayer.cpp"
  CACHE FILEPATH "Mounting implementation to benchmark; may be a saved baseline")
if(NOT EXISTS "${RNQNX_MOUNTING_SOURCE}")
  message(FATAL_ERROR "Mounting implementation not found: ${RNQNX_MOUNTING_SOURCE}")
endif()
add_executable(rnqnx_mounting_benchmark
  QtQuickMountingLayerBenchmark.cpp
  "${RNQNX_MOUNTING_SOURCE}"
  # The factory registers the Modal item and the extra items reach the image
  # pipeline, so this list follows tests/image-loader/CMakeLists.txt, which CI
  # links. The root build's RNQNX_BUILD_BENCHMARKS target links rnqnx_views_qt
  # instead and needs no list.
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QtQuickItemFactory.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QtModalQml.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QtBorderEdges.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QtBorderEdgesItem.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QtExtraItems.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/QnxImageProvider.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/image/ImageDecode.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/image/ImageDiskCache.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/image/QtImageFetcher.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/views/qt/image/ImageFetchQueue.cpp"
  "${RNQNX_REPO_ROOT}/vnext/src/fabric/QtTextFont.cpp")
target_include_directories(rnqnx_mounting_benchmark PRIVATE
  "${RNQNX_REPO_ROOT}/vnext/include")
target_compile_definitions(rnqnx_mounting_benchmark PRIVATE QT_NO_KEYWORDS)
target_compile_features(rnqnx_mounting_benchmark PRIVATE cxx_std_20)
target_link_libraries(rnqnx_mounting_benchmark PRIVATE Qt6::Quick Qt6::Qml Qt6::Gui Qt6::Network)
