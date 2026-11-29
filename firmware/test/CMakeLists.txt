# Host-side unit tests for the pure-logic modules (no Pico SDK needed).
#   cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
cmake_minimum_required(VERSION 3.13)
project(macropad_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Werror)

enable_testing()

set(SRC ${CMAKE_CURRENT_SOURCE_DIR}/../src)
set(REPO ${CMAKE_CURRENT_SOURCE_DIR}/../..)

# add_unit_test(<name> [sources...])
#   builds test_<name>.cpp together with the given sources from firmware/src.
function(add_unit_test name)
  add_executable(test_${name} test_${name}.cpp ${ARGN})
  target_include_directories(test_${name} PRIVATE ${SRC} ${SRC}/../external .)
  target_compile_definitions(test_${name} PRIVATE REPO_DIR="${REPO}")
  add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_unit_test(debounce)
add_unit_test(encoder)
add_unit_test(hid_keys ${SRC}/actions/hid_keys.cpp)
add_unit_test(profile_parser
  ${SRC}/storage/profile_parser.cpp ${SRC}/storage/json_view.cpp ${SRC}/actions/hid_keys.cpp)
add_unit_test(gesture ${SRC}/input/gesture.cpp)
add_unit_test(executor
  ${SRC}/actions/executor.cpp ${SRC}/actions/layout.cpp ${SRC}/actions/hid_keys.cpp
  ${SRC}/storage/profile_parser.cpp ${SRC}/storage/json_view.cpp)
