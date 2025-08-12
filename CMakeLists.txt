enable_testing()

find_package(Threads REQUIRED)

add_executable(test_all
  src/string_utils/KMP_LP.cpp
  src/string_utils/KMP_unbordered.cpp
  src/string_utils/suffix_tree.cpp
  src/lyndon/enumeration.cpp
  src/run_structure/repetition.cpp
  src/exp.cc
  tests/test_enumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_s_parsing.cpp
  tests/test_repetition.cpp
  tests/test_exp.cpp
)
target_link_libraries(test_all
  PRIVATE
  gtest
  gtest_main
  Threads::Threads
)

add_test(NAME LyndonEnumerationTest COMMAND test_all)
