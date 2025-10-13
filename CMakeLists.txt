cmake_minimum_required(VERSION 3.10)
project(MyValgrindProject LANGUAGES CXX)

# ============================================================
# Build configuration
# ============================================================
set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-O3")

# ============================================================
# Locate dependencies (divsufsort)
# ============================================================
find_library(DIVSUFSORT_LIB NAMES divsufsort
  HINTS
    /opt/homebrew/lib
    /usr/local/lib
    /usr/lib
    ${CMAKE_PREFIX_PATH}/lib
    $ENV{HOME}/.local/lib
)

find_library(DIVSUFSORT64_LIB NAMES divsufsort64
  HINTS
    /opt/homebrew/lib
    /usr/local/lib
    /usr/lib
    ${CMAKE_PREFIX_PATH}/lib
    $ENV{HOME}/.local/lib
)

if(NOT DIVSUFSORT_LIB OR NOT DIVSUFSORT64_LIB)
  message(STATUS "DIVSUFSORT_LIB    = ${DIVSUFSORT_LIB}")
  message(STATUS "DIVSUFSORT64_LIB  = ${DIVSUFSORT64_LIB}")
  message(FATAL_ERROR
    "Required libraries not found.\n"
    "Hints:\n"
    "  1) If installed with ./install.sh \$HOME/.local, use: -DCMAKE_PREFIX_PATH=\$HOME/.local\n"
    "  2) On macOS (Homebrew): brew install divsufsort\n"
  )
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
set(CPM_SOURCE_CACHE "$ENV{HOME}/.cache/CPM")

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

message(STATUS "libsais_SOURCE_DIR = ${libsais_SOURCE_DIR}")

# ============================================================
# Source and executables
# ============================================================
set(COMMON_SOURCES
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/run_structure/repetition.cpp
  src/string_utils/sa_construction.cpp
  src/enumeration.cc
)

set(TEST_SOURCES
  tests/test_lyndonEnumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_s_parsing.cpp
  tests/test_repetition.cpp
  tests/test_unborderedEnumeration.cpp
  tests/test_SA_LCP.cpp
)

add_executable(test_all ${COMMON_SOURCES} ${TEST_SOURCES})
add_executable(exp       ${COMMON_SOURCES} src/exp.cc)

# ============================================================
# Include directories and linking
# ============================================================
set(COMMON_LIBS
  ${DIVSUFSORT_LIB}
  ${DIVSUFSORT64_LIB}
  Threads::Threads
  libsais
)

target_include_directories(test_all PRIVATE ${libsais_SOURCE_DIR}/include)
target_include_directories(exp PRIVATE ${libsais_SOURCE_DIR}/include)

target_link_libraries(test_all PRIVATE gtest gtest_main ${COMMON_LIBS})
target_link_libraries(exp PRIVATE ${COMMON_LIBS})

# ============================================================
# Tests
# ============================================================
add_test(NAME LyndonEnumerationTest COMMAND test_all)