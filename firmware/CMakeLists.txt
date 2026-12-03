# Macropad firmware (Pico SDK 2.x, C/C++17, no Arduino).
#   export PICO_SDK_PATH=~/pico-sdk
#   git submodule update --init            # littlefs, lvgl
#   cmake -S firmware -B build -DPICO_BOARD=pico && cmake --build build -j
# Output: build/macropad.uf2
cmake_minimum_required(VERSION 3.13)

include(external/pico_sdk_import.cmake)

project(macropad C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

pico_sdk_init()

set(REPO ${CMAKE_CURRENT_LIST_DIR}/..)
set(FS_SIZE 524288)    # 512 KB for littlefs, see storage/flash_fs.h
set(ICON_SIZE 262144)  # 256 KB for the custom icons (32 slots), see storage/icon_store.h

# --- Default profiles embedded from profiles/*.json ---------------------------------------
set(DEFAULTS_CPP ${CMAKE_CURRENT_BINARY_DIR}/defaults_data.cpp)
file(GLOB PROFILE_JSONS ${REPO}/profiles/*.json)
add_custom_command(
  OUTPUT ${DEFAULTS_CPP}
  COMMAND python3 ${REPO}/tools/embed_profiles.py ${DEFAULTS_CPP} ${REPO}/profiles
  DEPENDS ${PROFILE_JSONS} ${REPO}/tools/embed_profiles.py)

# --- littlefs (C, no malloc) -----------------------------------------------------------------
add_library(littlefs STATIC external/littlefs/lfs.c external/littlefs/lfs_util.c)
target_include_directories(littlefs PUBLIC external/littlefs)
target_compile_definitions(littlefs PUBLIC LFS_NO_MALLOC LFS_NO_ASSERT LFS_NO_DEBUG LFS_NO_WARN LFS_NO_ERROR LFS_NO_TRACE)

# --- LVGL (built here: its own CMake targets desktop systems) -------------------------------
# Every file is guarded by the LV_USE_* switches in src/ui/lv_conf.h, so unused ones compile
# to nothing.
file(GLOB_RECURSE LVGL_SOURCES CONFIGURE_DEPENDS external/lvgl/src/*.c)
add_library(lvgl STATIC ${LVGL_SOURCES})
target_include_directories(lvgl PUBLIC external/lvgl src/ui)
target_compile_definitions(lvgl PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl PRIVATE -w)  # third-party code: no warnings
target_link_libraries(lvgl PUBLIC pico_stdlib)

# --- UI designed with LVGL Pro Editor (../ui) -------------------------------------------------------
# The editor writes *_gen.c/.h and its own CMakeLists.txt (library lib-ui, linked to the `lvgl` target above).
# Never edit generated files; our own code goes in ui/user_config.cmake or in src/ui.
add_subdirectory(${REPO}/ui ${CMAKE_BINARY_DIR}/lib-ui)
target_compile_options(lib-ui PRIVATE -w)  # generated code: no warnings

# --- Firmware ---------------------------------------------------------------------------------
add_executable(macropad
  src/main.cpp
  src/app/app.cpp
  src/input/gesture.cpp
  src/input/hw_input.cpp
  src/actions/executor.cpp
  src/actions/layout.cpp
  src/actions/hid_keys.cpp
  src/actions/describe.cpp
  src/protocol/protocol.cpp
  src/protocol/events.cpp
  src/storage/profile_parser.cpp
  src/storage/json_view.cpp
  src/storage/profile_store.cpp
  src/storage/settings.cpp
  src/storage/stats.cpp
  src/storage/icon_store.cpp
  src/storage/icon_flash.cpp
  src/storage/flash_fs.cpp
  src/hid/usb_descriptors.c
  src/hid/usb_hid_sink.cpp
  src/hid/cdc_link.cpp
  src/ui/lcd_core.cpp
  src/ui/gc9a01.cpp
  src/ui/icons.cpp
  src/ui/icon_bitmaps.cpp
  src/ui/screens.cpp
  ${DEFAULTS_CPP}
)

target_include_directories(macropad PRIVATE src src/hid external)
target_compile_options(macropad PRIVATE -Wall -Wextra -Wno-format-truncation
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)

target_link_libraries(macropad PRIVATE
  pico_stdlib pico_multicore pico_flash pico_bootrom pico_unique_id
  hardware_gpio hardware_flash hardware_sync hardware_spi hardware_dma hardware_pwm hardware_irq
  tinyusb_device
  littlefs lvgl lib-ui)

# USB comes from our own TinyUSB descriptors (src/hid), not from pico_stdio_usb.
pico_enable_stdio_usb(macropad 0)
pico_enable_stdio_uart(macropad 0)

pico_add_extra_outputs(macropad)  # produces macropad.uf2

# Fail if the image grows into the file-system area.
add_custom_command(TARGET macropad POST_BUILD
  COMMAND python3 ${REPO}/tools/check_flash_size.py $<TARGET_FILE:macropad>
          "${PICO_FLASH_SIZE_BYTES}" ${FS_SIZE} ${ICON_SIZE} ${CMAKE_OBJCOPY}
  VERBATIM)

# --- LCD test firmware -------------------------------------------------------------------------------
# Tiny stand-alone image to try the display on a breadboard (no keys, no HID, no LVGL): see lcd_test/README.md.
# Output: build/lcd_test.uf2
add_executable(lcd_test lcd_test/lcd_test.cpp src/ui/gc9a01.cpp)
target_include_directories(lcd_test PRIVATE src)
target_compile_options(lcd_test PRIVATE -Wall -Wextra -Wno-format-truncation
  $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions -fno-rtti>)
target_link_libraries(lcd_test PRIVATE
  pico_stdlib pico_bootrom hardware_gpio hardware_spi hardware_dma hardware_pwm hardware_irq)
pico_enable_stdio_usb(lcd_test 1)  # a serial port to drive the tests; the macropad image has its own USB stack
pico_enable_stdio_uart(lcd_test 0)
pico_add_extra_outputs(lcd_test)
