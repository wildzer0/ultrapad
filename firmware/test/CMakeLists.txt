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

# Default profiles embedded from profiles/*.json (same script as the firmware build).
set(DEFAULTS_CPP ${CMAKE_CURRENT_BINARY_DIR}/defaults_data.cpp)
file(GLOB PROFILE_JSONS ${REPO}/profiles/*.json)
add_custom_command(
  OUTPUT ${DEFAULTS_CPP}
  COMMAND python3 ${REPO}/tools/embed_profiles.py ${DEFAULTS_CPP} ${REPO}/profiles
  DEPENDS ${PROFILE_JSONS} ${REPO}/tools/embed_profiles.py)
# One target generates the file, every executable waits for it: otherwise a parallel build runs the script
# several times at once and a compiler can read a half-written file.
add_custom_target(defaults_data_gen DEPENDS ${DEFAULTS_CPP})

# add_unit_test(<name> [sources...])
#   builds test_<name>.cpp together with the given sources from firmware/src.
function(add_unit_test name)
  add_executable(test_${name} test_${name}.cpp ${ARGN})
  add_dependencies(test_${name} defaults_data_gen)
  target_include_directories(test_${name} PRIVATE ${SRC} ${SRC}/../external .)
  target_compile_definitions(test_${name} PRIVATE REPO_DIR="${REPO}")
  add_test(NAME ${name} COMMAND test_${name})
endfunction()

add_unit_test(debounce)
add_unit_test(encoder)
add_unit_test(led_blinker)
add_unit_test(hid_keys ${SRC}/actions/hid_keys.cpp)
add_unit_test(profile_parser
  ${SRC}/storage/profile_parser.cpp ${SRC}/storage/json_view.cpp ${SRC}/actions/hid_keys.cpp)
add_unit_test(gesture ${SRC}/input/gesture.cpp)
add_unit_test(timer)
add_unit_test(icon_store ${SRC}/storage/icon_store.cpp)
add_unit_test(stats ${SRC}/storage/stats.cpp ${SRC}/storage/json_view.cpp)
add_unit_test(executor
  ${SRC}/actions/executor.cpp ${SRC}/actions/layout.cpp ${SRC}/actions/hid_keys.cpp
  ${SRC}/storage/profile_parser.cpp ${SRC}/storage/json_view.cpp)
add_unit_test(profile_store
  ${SRC}/storage/profile_store.cpp ${SRC}/storage/settings.cpp ${SRC}/storage/profile_parser.cpp
  ${SRC}/storage/json_view.cpp ${SRC}/actions/hid_keys.cpp ${DEFAULTS_CPP})
add_unit_test(protocol
  ${SRC}/protocol/protocol.cpp ${SRC}/protocol/events.cpp
  ${SRC}/storage/profile_store.cpp ${SRC}/storage/settings.cpp ${SRC}/storage/profile_parser.cpp
  ${SRC}/storage/json_view.cpp ${SRC}/actions/hid_keys.cpp ${SRC}/storage/icon_store.cpp ${DEFAULTS_CPP})
add_unit_test(app
  ${SRC}/app/app.cpp ${SRC}/input/gesture.cpp
  ${SRC}/actions/executor.cpp ${SRC}/actions/layout.cpp ${SRC}/actions/hid_keys.cpp ${SRC}/actions/describe.cpp
  ${SRC}/protocol/protocol.cpp ${SRC}/protocol/events.cpp
  ${SRC}/storage/profile_store.cpp ${SRC}/storage/settings.cpp ${SRC}/storage/stats.cpp ${SRC}/storage/icon_store.cpp ${SRC}/storage/profile_parser.cpp
  ${SRC}/storage/json_view.cpp ${DEFAULTS_CPP})

# Simulator used by tools/test_client_sim.py (real App + Protocol over stdin/stdout).
add_executable(sim_serial sim_serial.cpp
  ${SRC}/app/app.cpp ${SRC}/input/gesture.cpp
  ${SRC}/actions/executor.cpp ${SRC}/actions/layout.cpp ${SRC}/actions/hid_keys.cpp ${SRC}/actions/describe.cpp
  ${SRC}/protocol/protocol.cpp ${SRC}/protocol/events.cpp
  ${SRC}/storage/profile_store.cpp ${SRC}/storage/settings.cpp ${SRC}/storage/stats.cpp ${SRC}/storage/icon_store.cpp ${SRC}/storage/profile_parser.cpp
  ${SRC}/storage/json_view.cpp ${DEFAULTS_CPP})
add_dependencies(sim_serial defaults_data_gen)
target_include_directories(sim_serial PRIVATE ${SRC} ${SRC}/../external .)

find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
  add_test(NAME client_sim
    COMMAND ${Python3_EXECUTABLE} ${REPO}/tools/test_client_sim.py $<TARGET_FILE:sim_serial>)
  add_test(NAME ui_names
    COMMAND ${Python3_EXECUTABLE} ${REPO}/tools/check_ui_names.py ${REPO})
  add_test(NAME autoswitch
    COMMAND ${Python3_EXECUTABLE} ${REPO}/tools/test_autoswitch.py $<TARGET_FILE:sim_serial>
    WORKING_DIRECTORY ${REPO}/tools)
endif()
