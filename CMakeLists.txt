cmake_minimum_required(VERSION 3.24)

include(cmake/CPM.cmake)
CPMAddPackage("gh:stlab/cpp-library@7.2.0")
include("${cpp-library_SOURCE_DIR}/cpp-library.cmake")
cpp_library_enable_dependency_tracking()

project(stlab-forest LANGUAGES CXX)
include(CTest)

cpp_library_setup(
    DESCRIPTION "An ordered forest container and algorithms."
    NAMESPACE stlab
    HEADERS forest.hpp forest_algorithms.hpp
    TESTS forest_test.cpp transform_forest_test.cpp
    INSTALL_OPTION STLAB_FOREST_INSTALL
    ENABLE_THREADS OFF
)

CPMAddPackage("gh:stlab/stlab-node-algorithms@0.0.0")
target_link_libraries(stlab-forest INTERFACE
    $<BUILD_INTERFACE:stlab::node-algorithms>
    $<INSTALL_INTERFACE:stlab::$<1:node-algorithms>>)
cpp_library_map_dependency("stlab::node-algorithms" "stlab-node-algorithms 0.0.0")

configure_file(
    include/stlab/forest/config.hpp.in
    "${CMAKE_CURRENT_BINARY_DIR}/include/stlab/forest/config.hpp"
    @ONLY
)
target_include_directories(stlab-forest INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}/include>)
target_sources(stlab-forest INTERFACE
    FILE_SET headers
    TYPE HEADERS
    BASE_DIRS "${CMAKE_CURRENT_BINARY_DIR}/include"
    FILES "${CMAKE_CURRENT_BINARY_DIR}/include/stlab/forest/config.hpp")
