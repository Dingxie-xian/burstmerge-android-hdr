cmake_minimum_required(VERSION 3.22.1)
project(burstmerge_tests LANGUAGES C CXX)

enable_testing()
add_subdirectory(../../main/cpp/burstmerge burstmerge)
add_executable(raw_input_test raw_input_test.cpp)
target_link_libraries(raw_input_test PRIVATE burstmerge_core)
add_test(NAME raw_input COMMAND raw_input_test)

add_executable(burstmerge_test burstmerge_test.cpp)
target_include_directories(burstmerge_test PRIVATE ../../../vendor/burstmerge/libburstmerge/include)
target_link_libraries(burstmerge_test PRIVATE burstmerge_core)
add_test(NAME burstmerge COMMAND burstmerge_test)

add_executable(burstmerge_c_test burstmerge_c_test.c)
target_link_libraries(burstmerge_c_test PRIVATE burstmerge_core)
add_test(NAME burstmerge_c COMMAND burstmerge_c_test)
