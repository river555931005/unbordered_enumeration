cmake_minimum_required(VERSION 3.10)
project(unbordered_enumeration LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Build a symbol-rich executable for sampling profilers such as Windows
# Performance Recorder/Analyzer.  This is deliberately opt-in: benchmark
# timings must continue to use the ordinary Release build, while the sampling
# build keeps frame pointers and source symbols for reliable call stacks.
option(UNBORDERED_SAMPLING_PROFILE
  "Build the streaming benchmark with symbols and frame pointers"
  OFF
)
option(UNBORDERED_ENABLE_WARNINGS
  "Enable strict compiler warnings for project sources"
  OFF
)

# Default to an optimized build for single-configuration generators while
# still respecting an explicit Debug or RelWithDebInfo selection.
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ============================================================
# Threads and testing
# ============================================================
find_package(Threads REQUIRED)
enable_testing()

# ============================================================
# CPM.cmake bootstrap (for automatic dependency fetching)
# ============================================================
set(CPM_DOWNLOAD_VERSION 0.40.5)
set(CPM_SOURCE_CACHE "${CMAKE_BINARY_DIR}/cpm-cache")

if(NOT EXISTS "${CMAKE_BINARY_DIR}/cmake/CPM.cmake")
  file(DOWNLOAD
    "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake"
    "${CMAKE_BINARY_DIR}/cmake/CPM.cmake"
    EXPECTED_HASH SHA256=c46b876ae3b9f994b4f05a4c15553e0485636862064f1fcc9d8b4f832086bc5d
    TLS_VERIFY ON
  )
endif()
include("${CMAKE_BINARY_DIR}/cmake/CPM.cmake")

# ============================================================
# External library: libsais
# ============================================================
CPMAddPackage(
  NAME libsais
  GITHUB_REPOSITORY IlyaGrebnov/libsais
  GIT_TAG v2.8.5
  OPTIONS "LIBSAIS_USE_OPENMP OFF" "LIBSAIS_BUILD_SHARED_LIB OFF"
)

CPMAddPackage(
  NAME googletest
  GITHUB_REPOSITORY google/googletest
  GIT_TAG v1.15.2
  OPTIONS "INSTALL_GTEST OFF"
)

message(STATUS "libsais_SOURCE_DIR = ${libsais_SOURCE_DIR}")

# ============================================================
# Source and executables
# ============================================================
set(COMMON_SOURCES
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/nielsen_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/run_structure/repetition.cpp
  src/string_utils/sa_construction.cpp
  src/enumeration.cc
)

set(TEST_SOURCES
  tests/test_lyndonEnumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_nielsen_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_s_parsing.cpp
  tests/test_repetition.cpp
  tests/test_unborderedEnumeration.cpp
  tests/test_SA_LCP.cpp
  tests/test_uniform_enumeration.cpp
  tests/test_crossing_experiments.cpp
  tests/test_crossing_factorial.cpp
  tests/test_crossing_adaptive.cpp
  tests/test_crossing_demand.cpp
  tests/test_crossing_certificate.cpp
  tests/test_crossing_batch.cpp
  tests/test_circular_runs.cpp
)

file(GLOB_RECURSE FORMAT_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
  "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/*.cpp"
  "${CMAKE_CURRENT_SOURCE_DIR}/benchmarks/*.h"
)
find_program(CLANG_FORMAT_EXECUTABLE NAMES clang-format)
if(CLANG_FORMAT_EXECUTABLE)
  add_custom_target(format
    COMMAND ${CLANG_FORMAT_EXECUTABLE} -i ${FORMAT_SOURCES}
    COMMENT "Formatting project C++ sources"
    VERBATIM
  )
  add_custom_target(format-check
    COMMAND ${CLANG_FORMAT_EXECUTABLE} --dry-run --Werror ${FORMAT_SOURCES}
    COMMENT "Checking project C++ formatting"
    VERBATIM
  )
endif()

set(COMMON_LIBS
  Threads::Threads
  libsais
)

function(add_unbordered_executable target)
  add_executable(${target} ${COMMON_SOURCES} ${ARGN})
  target_include_directories(${target} PRIVATE src ${libsais_SOURCE_DIR}/include)
  target_link_libraries(${target} PRIVATE ${COMMON_LIBS})
  if(UNBORDERED_ENABLE_WARNINGS)
    if(MSVC)
      target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
      target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
  endif()
endfunction()

add_unbordered_executable(test_all ${TEST_SOURCES})
target_link_libraries(test_all PRIVATE GTest::gtest GTest::gtest_main)

add_unbordered_executable(test_all_hardened ${TEST_SOURCES})
target_compile_definitions(test_all_hardened PRIVATE
  _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG)
target_link_libraries(test_all_hardened PRIVATE GTest::gtest GTest::gtest_main)

add_executable(crossing_bounds_probe benchmarks/crossing_bounds_probe.cpp
  src/string_utils/KMP_LP.cpp)
target_include_directories(crossing_bounds_probe PRIVATE src)
target_compile_definitions(crossing_bounds_probe PRIVATE
  _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG)

add_unbordered_executable(exp src/exp.cc)
add_unbordered_executable(common_target_bench benchmarks/common_target_random_window.cpp)
add_unbordered_executable(duval_full_enumeration benchmarks/duval_full_enumeration.cpp)
add_unbordered_executable(duval_k_output_benchmark benchmarks/duval_k_output_benchmark.cpp)
add_unbordered_executable(
  duval_k_output_stream_benchmark
  benchmarks/duval_k_output_stream_benchmark.cpp
)

# v2 benchmark harness.  The counted build carries operation counters and is
# never used for timing; the timing build compiles them out entirely.
add_unbordered_executable(scan_sweep_bench benchmarks/scan_sweep_bench.cpp)
add_unbordered_executable(scan_sweep_bench_counted benchmarks/scan_sweep_bench.cpp)
target_compile_definitions(scan_sweep_bench_counted PRIVATE BENCH_COUNTERS)
add_unbordered_executable(nielsen_amortized benchmarks/nielsen_amortized.cpp)
add_unbordered_executable(enum_throughput benchmarks/enum_throughput.cpp)
add_unbordered_executable(enum_ablate benchmarks/enum_throughput.cpp)
add_unbordered_executable(nielsen_kernel benchmarks/nielsen_kernel.cpp)
add_unbordered_executable(nielsen_native_lz_implicit benchmarks/nielsen_native_lz_implicit.cpp)
add_unbordered_executable(lz_parser_file_benchmark benchmarks/lz_parser_file_benchmark.cpp)
add_unbordered_executable(lz_stack_constants benchmarks/lz_stack_constants.cpp)
add_unbordered_executable(lz_stack_implicit_large benchmarks/lz_stack_implicit_large.cpp)
add_unbordered_executable(lz_factorial_implicit benchmarks/lz_factorial_implicit.cpp)
add_unbordered_executable(lz_factorial_generated benchmarks/lz_factorial_generated.cpp)
add_unbordered_executable(crossing_runs_experiment benchmarks/crossing_runs_experiment.cpp)
add_unbordered_executable(crossing_factorial benchmarks/crossing_factorial.cpp)
add_unbordered_executable(crossing_adaptive benchmarks/crossing_adaptive.cpp)
add_unbordered_executable(crossing_demand benchmarks/crossing_adaptive.cpp)
target_compile_definitions(crossing_demand PRIVATE CROSSING_DEMAND_FACTORIAL)
add_unbordered_executable(nielsen_generated_explicit benchmarks/nielsen_generated_explicit.cpp)
add_unbordered_executable(uniform_full_enumeration benchmarks/uniform_full_enumeration.cpp)
add_unbordered_executable(uniform_full_inline benchmarks/uniform_full_enumeration.cpp)
target_compile_definitions(uniform_full_inline PRIVATE ENUM_INLINE_OUTPUT)
if(WIN32)
  target_link_libraries(crossing_runs_experiment PRIVATE psapi)
  target_link_libraries(crossing_factorial PRIVATE psapi)
  target_link_libraries(crossing_adaptive PRIVATE psapi)
  target_link_libraries(crossing_demand PRIVATE psapi)
  target_link_libraries(uniform_full_enumeration PRIVATE psapi)
  target_link_libraries(uniform_full_inline PRIVATE psapi)
endif()
target_compile_definitions(enum_ablate PRIVATE BENCH_ABLATE)

if(UNBORDERED_SAMPLING_PROFILE)
  if(MSVC)
    target_compile_options(duval_k_output_stream_benchmark PRIVATE /Zi /Oy-)
    set_property(TARGET duval_k_output_stream_benchmark
      APPEND_STRING PROPERTY LINK_FLAGS " /DEBUG")
    if(TARGET libsais)
      target_compile_options(libsais PRIVATE /Zi /Oy-)
      set_property(TARGET libsais APPEND_STRING PROPERTY LINK_FLAGS " /DEBUG")
    endif()
  elseif(WIN32 AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # WPA resolves native user stacks from PDB files, not the DWARF sections
    # emitted by Clang's plain -g option in MinGW mode.  CodeView plus lld's
    # --pdb output preserves optimized function names and source information.
    target_compile_options(duval_k_output_stream_benchmark PRIVATE
      -gcodeview -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    set_property(TARGET duval_k_output_stream_benchmark APPEND_STRING
      PROPERTY LINK_FLAGS
      " -Wl,--pdb=duval_k_output_stream_benchmark.pdb")
    if(TARGET libsais)
      target_compile_options(libsais PRIVATE
        -gcodeview -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    endif()
  elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(duval_k_output_stream_benchmark PRIVATE
      -g -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    if(TARGET libsais)
      target_compile_options(libsais PRIVATE
        -g -fno-omit-frame-pointer -fno-optimize-sibling-calls)
    endif()
  else()
    message(WARNING
      "UNBORDERED_SAMPLING_PROFILE is enabled, but this compiler has no "
      "configured symbol/frame-pointer flags")
  endif()
endif()

# ============================================================
# Tests
# ============================================================
add_test(NAME LyndonEnumerationTest COMMAND test_all)

# Exact short-block certificate sieve: isolated crossing experiment.
add_unbordered_executable(crossing_certificate benchmarks/crossing_certificate.cpp)
target_compile_definitions(crossing_certificate PRIVATE CROSSING_DEMAND_FACTORIAL)
add_unbordered_executable(verify_crossing_certificate_large benchmarks/verify_crossing_certificate_large.cpp)
target_include_directories(verify_crossing_certificate_large PRIVATE benchmarks)
if(WIN32)
  target_link_libraries(crossing_certificate PRIVATE psapi)
endif()

# Batch-crossing research (opt-in; Auto unchanged).
add_unbordered_executable(test_crossing_batch tests/test_crossing_batch.cpp)
target_link_libraries(test_crossing_batch PRIVATE GTest::gtest GTest::gtest_main)
add_unbordered_executable(test_crossing_batch_hardened tests/test_crossing_batch.cpp)
target_compile_definitions(test_crossing_batch_hardened PRIVATE
  _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG)
target_link_libraries(test_crossing_batch_hardened PRIVATE GTest::gtest GTest::gtest_main)
add_unbordered_executable(crossing_batch_bench benchmarks/crossing_batch_bench.cpp)
target_include_directories(crossing_batch_bench PRIVATE benchmarks)
if(WIN32)
  target_link_libraries(crossing_batch_bench PRIVATE psapi)
endif()
add_unbordered_executable(crossing_batch_ab benchmarks/crossing_batch_ab.cpp)
target_include_directories(crossing_batch_ab PRIVATE benchmarks)
add_unbordered_executable(verify_crossing_batch_large benchmarks/verify_crossing_batch_large.cpp)
target_include_directories(verify_crossing_batch_large PRIVATE benchmarks)

# Circular-runs research (opt-in; Auto unchanged).
add_unbordered_executable(test_circular_runs tests/test_circular_runs.cpp)
target_link_libraries(test_circular_runs PRIVATE GTest::gtest GTest::gtest_main)
add_unbordered_executable(test_circular_runs_hardened tests/test_circular_runs.cpp)
target_compile_definitions(test_circular_runs_hardened PRIVATE
  _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_DEBUG)
target_link_libraries(test_circular_runs_hardened PRIVATE GTest::gtest GTest::gtest_main)
add_unbordered_executable(verify_circular_runs_large benchmarks/verify_circular_runs_large.cpp)
target_include_directories(verify_circular_runs_large PRIVATE benchmarks)
