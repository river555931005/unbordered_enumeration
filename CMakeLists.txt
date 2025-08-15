cmake_minimum_required(VERSION 3.10)
project(MyValgrindProject)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

find_library(SDSL_LIB sdsl)
find_library(DIVSUFSORT_LIB divsufsort)
find_library(DIVSUFSORT64_LIB divsufsort64)

if (NOT SDSL_LIB OR NOT DIVSUFSORT_LIB OR NOT DIVSUFSORT64_LIB)
  message(FATAL_ERROR "Missing SDSL or divsufsort libraries")
endif()

enable_testing()

find_package(Threads REQUIRED)

add_executable(test_all
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/enumeration.cc
  src/string_utils/sa_construction.cpp
  tests/test_lyndonEnumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_s_parsing.cpp
  tests/test_repetition.cpp
  tests/test_unborderedEnumeration.cpp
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
  ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB}
)

target_link_libraries(exp
  PRIVATE
  ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB}
)

#target_link_libraries(gen_index ${SDSL_LIB} ${DIVSUFSORT_LIB} ${DIVSUFSORT64_LIB})

add_test(NAME LyndonEnumerationTest COMMAND test_all)