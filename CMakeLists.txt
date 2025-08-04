enable_testing()

find_package(Threads REQUIRED)

add_executable(test_all
  tests/test_enumeration.cpp
  tests/test_KMP_unbordered.cpp
  tests/test_KMP_LP.cpp
  tests/test_LZ_parsing.cpp
)
target_link_libraries(test_all
  PRIVATE
  gtest
  gtest_main
  Threads::Threads
)

add_test(NAME LyndonEnumerationTest COMMAND test_all)
