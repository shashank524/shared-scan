cmake_minimum_required(VERSION 3.25)
project(shared_scan LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SSCAN_SANITIZE "Build with address and undefined-behaviour sanitizers" OFF)
if(SSCAN_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include(FetchContent)
FetchContent_Declare(googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.tar.gz)
set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
FetchContent_Declare(benchmark
  URL https://github.com/google/benchmark/archive/refs/tags/v1.9.1.tar.gz)
FetchContent_MakeAvailable(googletest benchmark)

add_library(sscan src/table.cpp src/q6.cpp src/agents.cpp src/agent_masks.cpp src/shared_scan.cpp src/shared_scan_lookup.cpp src/shared_scan_grouped.cpp src/workload.cpp)
target_include_directories(sscan PUBLIC include)
target_compile_options(sscan PRIVATE -Wall -Wextra -Wpedantic -Wconversion -Wshadow)
# Tune for the machine we build on; benchmarks are not meant to be portable binaries.
if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64|aarch64")
  target_compile_options(sscan PRIVATE -mcpu=native)
else()
  target_compile_options(sscan PRIVATE -march=native)
endif()

enable_testing()
include(GoogleTest)
add_executable(sscan_tests tests/table_test.cpp tests/q6_test.cpp tests/agents_test.cpp tests/shared_scan_test.cpp)
target_link_libraries(sscan_tests PRIVATE sscan GTest::gtest_main)
target_compile_definitions(sscan_tests PRIVATE SSCAN_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
gtest_discover_tests(sscan_tests)

foreach(name q6_bench agents_bench)
  add_executable(${name} bench/${name}.cpp)
  target_link_libraries(${name} PRIVATE sscan benchmark::benchmark)
  target_compile_definitions(${name} PRIVATE SSCAN_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
endforeach()
# Counts the different masks, using a header private to the library.
target_include_directories(agents_bench PRIVATE src)
