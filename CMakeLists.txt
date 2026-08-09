cmake_minimum_required(VERSION 3.10)
project(MyValgrindProject LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ============================================================
# Build configuration
# ============================================================
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-O3")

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
)

add_executable(test_all ${COMMON_SOURCES} ${TEST_SOURCES})
add_executable(exp       ${COMMON_SOURCES} src/exp.cc)
add_executable(common_target_bench ${COMMON_SOURCES} benchmarks/common_target_random_window.cpp)

# v2 benchmark harness.  The counted build carries operation counters and is
# never used for timing; the timing build compiles them out entirely.
add_executable(scan_sweep_bench ${COMMON_SOURCES} benchmarks/scan_sweep_bench.cpp)
add_executable(scan_sweep_bench_counted ${COMMON_SOURCES} benchmarks/scan_sweep_bench.cpp)
target_compile_definitions(scan_sweep_bench_counted PRIVATE BENCH_COUNTERS)
add_executable(nielsen_amortized ${COMMON_SOURCES} benchmarks/nielsen_amortized.cpp)
add_executable(enum_throughput ${COMMON_SOURCES} benchmarks/enum_throughput.cpp)
add_executable(enum_ablate ${COMMON_SOURCES} benchmarks/enum_throughput.cpp)
add_executable(nielsen_kernel ${COMMON_SOURCES} benchmarks/nielsen_kernel.cpp)
target_compile_definitions(enum_ablate PRIVATE BENCH_ABLATE)

# ============================================================
# Include directories and linking
# ============================================================
set(COMMON_LIBS
  Threads::Threads
  libsais
)

target_include_directories(test_all PRIVATE ${libsais_SOURCE_DIR}/include)
target_include_directories(exp PRIVATE ${libsais_SOURCE_DIR}/include)
target_include_directories(common_target_bench PRIVATE src ${libsais_SOURCE_DIR}/include)

target_link_libraries(test_all PRIVATE GTest::gtest GTest::gtest_main ${COMMON_LIBS})
target_link_libraries(exp PRIVATE ${COMMON_LIBS})
target_link_libraries(common_target_bench PRIVATE ${COMMON_LIBS})

foreach(bench_target scan_sweep_bench scan_sweep_bench_counted nielsen_amortized enum_throughput enum_ablate nielsen_kernel)
  target_include_directories(${bench_target} PRIVATE src ${libsais_SOURCE_DIR}/include)
  target_link_libraries(${bench_target} PRIVATE ${COMMON_LIBS})
endforeach()

# ============================================================
# Tests
# ============================================================
add_test(NAME LyndonEnumerationTest COMMAND test_all)
