# Builds against an installed librnqnx-embed the way an outside project does,
# through find_package, and checks the library loads from its install prefix.
cmake_minimum_required(VERSION 3.31.9)
project(rnqnx_embed_consumer LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(RnqnxEmbed 0.1 CONFIG REQUIRED)
add_executable(rnqnx_embed_consumer main.cpp)
target_link_libraries(rnqnx_embed_consumer PRIVATE rnqnx::embed)
enable_testing()
add_test(NAME rnqnx_embed_consumer COMMAND rnqnx_embed_consumer)
