# Host-side unit tests for the pure-logic modules (no Pico SDK needed).
#   cmake -S firmware/test -B build-test && cmake --build build-test && ctest --test-dir build-test
cmake_minimum_required(VERSION 3.13)
project(macropad_tests CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Werror)

enable_testing()

# Add one test executable per test_*.cpp file. To add a test: create
# test_<name>.cpp and list <name> here.
foreach(name debounce encoder)
  add_executable(test_${name} test_${name}.cpp)
  target_include_directories(test_${name} PRIVATE ../src .)
  add_test(NAME ${name} COMMAND test_${name})
endforeach()
