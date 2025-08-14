cmake_minimum_required(VERSION 3.10)
project(MyValgrindProject)

set(CMAKE_BUILD_TYPE Debug)
set(CMAKE_CXX_FLAGS_DEBUG "-g -O0")

enable_testing()

find_package(Threads REQUIRED)

add_executable(test_all
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/enumeration.cc
  tests/test_lyndonEnumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_s_parsing.cpp
  tests/test_repetition.cpp
  tests/test_unborderedEnumeration.cpp
)

add_executable(exp
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/enumeration.cc
  src/exp.cc
)

target_link_libraries(test_all
  PRIVATE
  gtest
  gtest_main
  Threads::Threads
)

add_test(NAME LyndonEnumerationTest COMMAND test_all)