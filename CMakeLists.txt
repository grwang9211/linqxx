cmake_minimum_required(VERSION 3.16)
project(linqxx)

enable_testing()

add_executable(linqxx_test linqxx_test.cc)
target_compile_features(linqxx_test PRIVATE cxx_std_20)
target_link_libraries(linqxx_test gtest_main)
add_test(LinqxxTest linqxx_test)
