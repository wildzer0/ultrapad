/**
 * @file flash_fs.h
 * @brief littlefs on the last 512 KB of the Pico flash, as a Storage. Core 0 only.
 *
 * Layout: [ firmware ... | free | icons (icons::kRegionSize) | littlefs (kFsSize) ] up to the end of the flash.
 * The firmware must stay below PICO_FLASH_SIZE_BYTES - kFsSize - icons::kRegionSize (checked at build
 * time by tools/check_flash_size.py).
 *
 * Writes go through flash_safe_execute(), which pauses the other core (the LCD
 * core registers itself as a lockout victim in ui/lcd_core.cpp).
 */
#pragma once

#include <cstdint>

#include "storage/storage.h"

constexpr uint32_t kFsSize = 512 * 1024;

class FlashFs : public Storage {
public:
    /** Mount; formats the area if it holds no valid file system. @return false if unusable. */
    bool mount();

    int      read(const char* path, char* buf, size_t cap) override;
    bool     write(const char* path, const char* data, size_t len) override;
    bool     remove(const char* path) override;
    bool     exists(const char* path) override;
    int      list(const char* dir, char (*names)[32], int max) override;
    uint32_t free_bytes() override;
    /**
   * Last write failure as stage*1000 + |code|. Stages: 1 not mounted, 2 open, 3 write,
   * 4 close (littlefs error codes), 5 flash program, 6 flash erase (Pico SDK error codes,
   * e.g. 5006 = PICO_ERROR_NOT_PERMITTED... see pico/error.h).
   */
    int last_error() const override;
};
