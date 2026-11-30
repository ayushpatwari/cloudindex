cmake_minimum_required(VERSION 3.28)
project(CloudIndex VERSION 0.1.0 LANGUAGES CXX)
include(FetchContent)
include(CTest)
option(CLOUDINDEX_BUILD_VISUALIZER "Build the SFML window" ON)
option(CLOUDINDEX_BUILD_BENCHMARKS "Build infrastructure benchmark" ON)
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

# An interface target keeps the core empty until the learner adds implementation files.
# Convert to STATIC and add sources when the first compiled core module is needed.
add_library(cloudindex_core INTERFACE)
add_library(CloudIndex::Core ALIAS cloudindex_core)
target_include_directories(cloudindex_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(cloudindex_core INTERFACE cloudindex_options)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Static dependencies")
if(CLOUDINDEX_BUILD_VISUALIZER)
    set(SFML_BUILD_AUDIO OFF CACHE BOOL "Unused" FORCE)
    set(SFML_BUILD_NETWORK OFF CACHE BOOL "Unused" FORCE)
    FetchContent_Declare(SFML
        GIT_REPOSITORY https://github.com/SFML/SFML.git
        GIT_TAG 0fa201c969e48ecc253581c5841ce73f44d42f49) # 3.0.2
    FetchContent_MakeAvailable(SFML)
    add_executable(cloudindex_visualizer apps/visualizer/main.cpp)
    target_link_libraries(cloudindex_visualizer PRIVATE CloudIndex::Core SFML::Graphics)
    target_compile_definitions(cloudindex_visualizer PRIVATE
        CLOUDINDEX_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
endif()

if(BUILD_TESTING)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG b514bdc898e2951020cbdca1304b75f5950d1f59) # 1.15.2
    FetchContent_MakeAvailable(googletest)
    add_executable(cloudindex_tests tests/smoke_test.cpp)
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
    add_executable(cloudindex_benchmarks benchmarks/smoke_benchmark.cpp)
    target_link_libraries(cloudindex_benchmarks PRIVATE CloudIndex::Core benchmark::benchmark_main)
endif()
