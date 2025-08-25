cmake_minimum_required(VERSION 3.10)
project(MyValgrindProject)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-O3")

find_library(SDSL_LIB sdsl)
find_library(DIVSUFSORT_LIB divsufsort)
find_library(DIVSUFSORT64_LIB divsufsort64)

if (NOT SDSL_LIB OR NOT DIVSUFSORT_LIB OR NOT DIVSUFSORT64_LIB)
  message(FATAL_ERROR "Missing SDSL or divsufsort libraries")
endif()

enable_testing()

find_package(Threads REQUIRED)

# ---- CPM.cmake bootstrap（自動下載）----
set(CPM_DOWNLOAD_VERSION 0.40.5) # 版本號可調整
set(CPM_SOURCE_CACHE "$ENV{HOME}/.cache/CPM") # 可選：快取位置
if(NOT EXISTS "${CMAKE_BINARY_DIR}/cmake/CPM.cmake")
  file(DOWNLOAD
    "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${CPM_DOWNLOAD_VERSION}/CPM.cmake"
    "${CMAKE_BINARY_DIR}/cmake/CPM.cmake"
    EXPECTED_HASH SHA256=9d2aa1a6c7f0d1b0a1e0b7f95f5a3e0a28b7b9c7a4bb8dfef9c1f1c4f3c8b3e4
    TLS_VERIFY ON)
endif()
include("${CMAKE_BINARY_DIR}/cmake/CPM.cmake")
# ----------------------------------------

CPMAddPackage( NAME libsais GITHUB_REPOSITORY IlyaGrebnov/libsais GIT_TAG v2.8.5 OPTIONS "LIBSAIS_USE_OPENMP OFF" "LIBSAIS_BUILD_SHARED_LIB OFF" )

add_executable(test_all
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/enumeration.cc
  src/string_utils/sa_construction.cpp
  #tests/test_lyndonEnumeration.cpp
  #tests/test_KMP_unbordered.cpp
  #tests/test_KMP_LP.cpp
  #tests/test_s_parsing.cpp
  #tests/test_repetition.cpp
  #tests/test_unborderedEnumeration.cpp
  tests/test_SA_LCP.cpp
)

add_executable(exp
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/enumeration.cc
  src/exp.cc
  src/string_utils/sa_construction.cpp
)

target_link_libraries(test_all
  PRIVATE
  gtest
  gtest_main
  Threads::Threads
  ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB} libsais
)

target_link_libraries(exp
  PRIVATE
  ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB} libsais
)

#target_link_libraries(gen_index ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB})

add_test(NAME LyndonEnumerationTest COMMAND test_all)