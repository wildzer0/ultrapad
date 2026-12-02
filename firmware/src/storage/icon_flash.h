/**
 * @file icon_flash.h
 * @brief The icon region on the Pico flash (icons::Flash). Core 0 writes, any core reads.
 *
 * Layout: [ firmware | free | icons (icons::kRegionSize) | littlefs (kFsSize) ] up to the end of the flash.
 * Writes use flash_safe_execute(), like littlefs: the LCD core is paused while a sector is erased or programmed.
 */
#pragma once

#include "storage/icon_store.h"

class IconFlash : public icons::Flash {
public:
    const uint8_t* region() const override;
    bool           erase(uint32_t offset, uint32_t size) override;
    bool           program(uint32_t offset, const uint8_t* data, uint32_t size) override;
};
