enable_testing()

find_package(Threads REQUIRED)

add_executable(test_enumeration tests/test_enumeration.cpp)
target_link_libraries(test_enumeration gtest gtest_main Threads::Threads)

add_test(NAME LyndonEnumerationTest COMMAND test_enumeration)
