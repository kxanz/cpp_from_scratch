find_package(Threads REQUIRED)

add_executable(mutex_test mutex_test.cpp)
target_link_libraries(mutex_test PRIVATE mystl GTest::gtest_main Threads::Threads)
add_test(NAME mutex_test COMMAND mutex_test)
