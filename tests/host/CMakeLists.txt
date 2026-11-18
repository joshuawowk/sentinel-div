# Unit tests for the pure-C parts of the app, built for the PC with ASan and UBSan.
#   cmake -S tests/host -B build/host && cmake --build build/host && ctest --test-dir build/host
cmake_minimum_required(VERSION 3.16)
project(sentinel_div_host_tests C)
set(CMAKE_C_STANDARD 11)
add_compile_options(-Wall -Wextra -Werror -fsanitize=address,undefined -fno-omit-frame-pointer -g)
add_link_options(-fsanitize=address,undefined)
enable_testing()

set(DIV ${CMAKE_CURRENT_LIST_DIR}/../../main)

# The JanOS companion console protocol (token classify, key=val, line splitter).
add_executable(test_janos_proto test_janos_proto.c ${DIV}/janos_proto.c)
target_include_directories(test_janos_proto PRIVATE ${DIV})
add_test(NAME test_janos_proto COMMAND test_janos_proto)
