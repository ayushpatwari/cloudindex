cmake_minimum_required(VERSION 3.28)
project(CloudIndex VERSION 0.1.0 LANGUAGES CXX)
include(FetchContent)
include(CTest)
option(CLOUDINDEX_BUILD_VISUALIZER "Build the SFML window" ON)
option(CLOUDINDEX_BUILD_BENCHMARKS "Build spatial search benchmarks" ON)
option(CLOUDINDEX_ENABLE_SANITIZERS "Enable ASan and UBSan (Linux GCC/Clang)" OFF)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

add_library(cloudindex_options INTERFACE)
target_compile_features(cloudindex_options INTERFACE cxx_std_20)
if(MSVC)
    target_compile_options(cloudindex_options INTERFACE /W4 /permissive-)
else()
    target_compile_options(cloudindex_options INTERFACE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
endif()
if(CLOUDINDEX_ENABLE_SANITIZERS)
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(cloudindex_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(cloudindex_options INTERFACE -fsanitize=address,undefined)
    else()
        message(FATAL_ERROR "This sanitizer configuration supports Linux GCC/Clang only. Disable it for MinGW.")
    endif()
endif()

# Compile learner-written core modules independently of the graphics layer.
add_library(cloudindex_core STATIC src/core/kdtree.cpp
        src/core/csv.cpp
        src/core/kitti.cpp
        src/core/quadtree.cpp)
add_library(CloudIndex::Core ALIAS cloudindex_core)
include(GNUInstallDirs)
find_package(Threads REQUIRED)
target_include_directories(cloudindex_core PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
set_target_properties(cloudindex_core PROPERTIES EXPORT_NAME Core)
target_link_libraries(cloudindex_core PUBLIC Threads::Threads)
option(CLOUDINDEX_BUILD_EXAMPLES "Build the library example" OFF)
if(CLOUDINDEX_BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

include(CMakePackageConfigHelpers)
set(cloudindex_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/CloudIndex")
configure_package_config_file(cmake/CloudIndexConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/CloudIndexConfig.cmake"
    INSTALL_DESTINATION "${cloudindex_package_dir}")
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/CloudIndexConfigVersion.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(TARGETS cloudindex_core cloudindex_options EXPORT CloudIndexTargets
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}")
install(DIRECTORY include/cloudindex DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
install(EXPORT CloudIndexTargets NAMESPACE CloudIndex::
    DESTINATION "${cloudindex_package_dir}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/CloudIndexConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/CloudIndexConfigVersion.cmake"
    DESTINATION "${cloudindex_package_dir}")
target_link_libraries(cloudindex_core PUBLIC cloudindex_options)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Static dependencies")
if(CLOUDINDEX_BUILD_VISUALIZER)
    set(SFML_BUILD_AUDIO OFF CACHE BOOL "Unused" FORCE)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "Unused" FORCE)
    set(cloudindex_sfml_patch)
    if(APPLE)
        list(APPEND cloudindex_sfml_patch PATCH_COMMAND
            "${CMAKE_COMMAND}" "-DSFML_SOURCE_DIR=<SOURCE_DIR>"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchSfmlMacOS.cmake")
    endif()
    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 0fa201c969e48ecc253581c5841ce73f44d42f49 # 3.0.2
        ${cloudindex_sfml_patch})
    FetchContent_MakeAvailable(SFML)
    add_executable(cloudindex_visualizer apps/visualizer/main.cpp)
    if(APPLE)
        set_target_properties(cloudindex_visualizer PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "org.cloudindex.visualizer")
    endif()
    target_link_libraries(cloudindex_visualizer PRIVATE CloudIndex::Core SFML::Graphics)
    target_compile_definitions(cloudindex_visualizer PRIVATE
        CLOUDINDEX_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")

    find_package(OpenGL REQUIRED)
    add_executable(cloudindex_visualizer_3d apps/visualizer3d/main.cpp)
    target_link_libraries(cloudindex_visualizer_3d PRIVATE CloudIndex::Core SFML::Graphics OpenGL::GL)
    target_compile_definitions(cloudindex_visualizer_3d PRIVATE
        CLOUDINDEX_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
    if(APPLE)
        target_compile_definitions(cloudindex_visualizer_3d PRIVATE GL_SILENCE_DEPRECATION)
        set_target_properties(cloudindex_visualizer_3d PROPERTIES
            MACOSX_BUNDLE TRUE
            MACOSX_BUNDLE_GUI_IDENTIFIER "org.cloudindex.visualizer3d")
    endif()
endif()

if(BUILD_TESTING)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59) # 1.15.2
    FetchContent_MakeAvailable(googletest)
    add_executable(cloudindex_tests
        tests/smoke_test.cpp
        tests/kdtree_construction_test.cpp
        tests/search_test.cpp
        tests/quadtree_test.cpp
        tests/dimensions_test.cpp
        tests/octree_test.cpp
        tests/remaining_features_test.cpp
        tests/orbit_camera_test.cpp)
    target_include_directories(cloudindex_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/apps/visualizer3d")
    target_link_libraries(cloudindex_tests PRIVATE CloudIndex::Core GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(cloudindex_tests DISCOVERY_MODE PRE_TEST)
endif()

if(CLOUDINDEX_BUILD_BENCHMARKS)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googlebenchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG 31c66f47f60d06790a4885a261d682ba339bd100) # 1.9.4
    FetchContent_MakeAvailable(googlebenchmark)
    add_executable(cloudindex_benchmarks benchmarks/search_benchmark.cpp
            include/cloudindex/quadtree.hpp)
    target_link_libraries(cloudindex_benchmarks PRIVATE CloudIndex::Core benchmark::benchmark_main)
    add_executable(cloudindex_profile_3d benchmarks/profile_3d.cpp)
    target_link_libraries(cloudindex_profile_3d PRIVATE CloudIndex::Core)
    if(WIN32)
        target_link_libraries(cloudindex_profile_3d PRIVATE psapi)
    endif()
endif()
