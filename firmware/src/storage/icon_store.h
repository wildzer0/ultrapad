/**
 * @file icon_store.h
 * @brief Custom icons uploaded by the user (SPEC.md 11, step 8.5): 32 fixed slots in a dedicated flash region.
 *
 * Why not littlefs: the LCD core must read icons while it draws, and it cannot call into the file system (core 0
 * only). A slot is a fixed, memory-mapped area, so core 1 reads the pixels straight from flash (XIP) through a
 * pointer, with no copy and no locking. Writes (core 0) go through the same flash lockout as littlefs, so core 1
 * never reads while a slot is being erased or programmed.
 *
 * Layout: [ firmware | free | icon region (32 x 8 KB) | littlefs ]. A slot is: 32-byte header, then the pixels.
 * The header is programmed LAST, so a write cut by a power loss leaves an invalid slot, never a half icon.
 * Replacing an icon writes the new slot first and invalidates the old one after.
 *
 * Pixel formats (always w x h, at most 48 x 48):
 *   Mask  - A8: one alpha byte per pixel; drawn in the colour of the key/profile, like the built-in icons.
 *   Color - RGB565A8 as LVGL lays it out: w*h RGB565 values (little endian), then w*h alpha bytes.
 *
 * Pure logic over an abstract Flash, unit-tested on the PC (test/test_icon_store.cpp).
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace icons {

constexpr uint8_t  kMaxSlots   = 32;
constexpr uint32_t kSlotSize   = 8192;  // two flash sectors
constexpr uint32_t kRegionSize = kMaxSlots * kSlotSize;
constexpr size_t   kIdMax      = 12;  // characters of [a-z0-9_-]
constexpr uint8_t  kMaxDim     = 48;
constexpr size_t   kMaxData    = static_cast<size_t>(kMaxDim) * kMaxDim * 3;  // a 48x48 Color icon

enum class Format : uint8_t { Mask = 1, Color = 2 };

/** Bytes of pixel data for a w x h icon, or 0 for an unknown format. */
constexpr size_t data_size(Format format, uint8_t width, uint8_t height) {
    return format == Format::Mask    ? static_cast<size_t>(width) * height
           : format == Format::Color ? static_cast<size_t>(width) * height * 3
                                     : 0;
}

/** @return true if `id` is 1..kIdMax characters of [a-z0-9_-]. */
inline bool is_valid_id(const char* id, size_t length) {
    if (length < 1 || length > kIdMax) return false;
    for (size_t index = 0; index < length; ++index) {
        const char character = id[index];
        if (!((character >= 'a' && character <= 'z') || (character >= '0' && character <= '9') || character == '_' ||
              character == '-'))
            return false;
    }
    return true;
}

/** Where the icons live. On the device this is the flash; the tests use a RAM array. */
class Flash {
public:
    virtual ~Flash() = default;
    /** Memory-mapped start of the region (kRegionSize bytes), readable at any time. */
    virtual const uint8_t* region() const = 0;
    /** Erase `size` bytes at `offset` (multiples of 4096). */
    virtual bool erase(uint32_t offset, uint32_t size) = 0;
    /** Program `size` bytes at `offset` (multiples of 256, previously erased or only clearing bits). */
    virtual bool program(uint32_t offset, const uint8_t* data, uint32_t size) = 0;
};

/** A stored icon, pointing into the flash (valid until that slot is rewritten). */
struct View {
    char           id[kIdMax + 1] = {};
    Format         format         = Format::Mask;
    uint8_t        width          = 0;
    uint8_t        height         = 0;
    const uint8_t* data           = nullptr;
    uint16_t       size           = 0;
};

class IconStore {
public:
    explicit IconStore(Flash& flash) : flash_(flash) {}

    /** Look an icon up by id. Safe from either core (reads only). */
    bool find(const char* id, View* out) const;
    /** Fill up to `max` entries. @return how many icons exist (may exceed `max`). */
    int list(View* out, int max) const;
    int free_slots() const;

    /**
     * Store (or replace) an icon. Core 0 only. @return false for an invalid argument, a full store or a flash failure.
     * `size` must equal data_size(format, width, height).
     */
    bool put(const char* id, Format format, uint8_t width, uint8_t height, const uint8_t* data, size_t size);
    bool remove(const char* id);

    /** Increases on every put/remove: lets the display notice that an icon changed. */
    uint32_t generation() const { return generation_; }

private:
    int  slot_of(const char* id) const;
    int  free_slot() const;
    bool read(uint8_t slot, View* out) const;
    bool invalidate(uint8_t slot);

    Flash&   flash_;
    uint32_t generation_ = 0;
};

}  // namespace icons
