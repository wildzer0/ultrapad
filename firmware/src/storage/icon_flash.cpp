/**
 * @file icon_flash.cpp
 * @brief See icon_flash.h.
 */
#include "storage/icon_flash.h"

#include <cstring>

#include "hardware/flash.h"
#include "pico/flash.h"
#include "pico/stdlib.h"
#include "storage/flash_fs.h"

namespace {

// Just below the file system, which is in the last kFsSize bytes.
constexpr uint32_t kRegionOffset = PICO_FLASH_SIZE_BYTES - kFsSize - icons::kRegionSize;

struct FlashOp {
    uint32_t       offset;
    const uint8_t* data;
    uint32_t       size;
};

// Run inside flash_safe_execute(): the other core is paused and interrupts are off.
void do_erase(void* context) {
    const FlashOp* flash_op = static_cast<const FlashOp*>(context);
    flash_range_erase(flash_op->offset, flash_op->size);
}
void do_program(void* context) {
    const FlashOp* flash_op = static_cast<const FlashOp*>(context);
    flash_range_program(flash_op->offset, flash_op->data, flash_op->size);
}

}  // namespace

const uint8_t* IconFlash::region() const {
    return reinterpret_cast<const uint8_t*>(XIP_BASE + kRegionOffset);
}

bool IconFlash::erase(uint32_t offset, uint32_t size) {
    if (offset + size > icons::kRegionSize) return false;
    FlashOp flash_op{kRegionOffset + offset, nullptr, size};
    return flash_safe_execute(do_erase, &flash_op, 1000) == PICO_OK;
}

bool IconFlash::program(uint32_t offset, const uint8_t* data, uint32_t size) {
    if (offset + size > icons::kRegionSize || size % FLASH_PAGE_SIZE != 0) return false;
    // The source must be in RAM: while flash is programmed it cannot be read (XIP is off), so a pointer into the
    // flash itself (e.g. a `static const` table) would hang the chip. Copy page by page to be safe.
    uint8_t page[FLASH_PAGE_SIZE];
    for (uint32_t done = 0; done < size; done += FLASH_PAGE_SIZE) {
        std::memcpy(page, data + done, FLASH_PAGE_SIZE);
        FlashOp flash_op{kRegionOffset + offset + done, page, FLASH_PAGE_SIZE};
        if (flash_safe_execute(do_program, &flash_op, 1000) != PICO_OK) return false;
    }
    return true;
}
