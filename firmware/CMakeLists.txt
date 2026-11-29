# Macropad firmware (Pico SDK 2.x, C/C++17, no Arduino).
#   export PICO_SDK_PATH=~/pico-sdk
#   cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j
cmake_minimum_required(VERSION 3.13)

include(external/pico_sdk_import.cmake)

project(macropad C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

pico_sdk_init()

add_executable(macropad
  src/main.cpp
  src/input/hw_input.cpp
)

target_include_directories(macropad PRIVATE src)
target_compile_options(macropad PRIVATE -Wall -Wextra $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)

target_link_libraries(macropad PRIVATE pico_stdlib hardware_gpio pico_bootrom)

# USB serial for logging and the web app; UART output is not used.
pico_enable_stdio_usb(macropad 1)
pico_enable_stdio_uart(macropad 0)

pico_add_extra_outputs(macropad)  # produces macropad.uf2
