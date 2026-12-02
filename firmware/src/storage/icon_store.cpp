/**
 * @file icon_store.cpp
 * @brief See icon_store.h.
 */
#include "storage/icon_store.h"

#include <cstring>

namespace icons {

namespace {

constexpr uint32_t kMagic      = 0x314E4349u;  // "ICN1"
constexpr uint32_t kHeaderSize = 32;
constexpr uint32_t kPage       = 256;

// Fixed little-endian header at the start of a slot. The size is checked by a static_assert below.
struct Header {
    uint32_t magic;
    char     id[16];
    uint8_t  format;
    uint8_t  width;
    uint8_t  height;
    uint8_t  reserved;
    uint16_t size;
    uint8_t  pad[6];
};
static_assert(sizeof(Header) == kHeaderSize, "icon header must be 32 bytes");

}  // namespace

// A slot is valid when its header carries the magic and describes a consistent icon.
bool IconStore::read(uint8_t slot, View* out) const {
    const uint8_t* base = flash_.region() + static_cast<uint32_t>(slot) * kSlotSize;
    Header         header;
    std::memcpy(&header, base, sizeof(header));  // the flash may not be 4-byte aligned for a struct read
    if (header.magic != kMagic) return false;
    const Format format = static_cast<Format>(header.format);
    if (header.width < 1 || header.width > kMaxDim || header.height < 1 || header.height > kMaxDim) return false;
    if (data_size(format, header.width, header.height) != header.size) return false;
    if (header.id[15] != '\0' || !is_valid_id(header.id, std::strlen(header.id))) return false;
    if (out) {
        *out = View();
        std::strncpy(out->id, header.id, kIdMax);
        out->format = format;
        out->width  = header.width;
        out->height = header.height;
        out->data   = base + kHeaderSize;
        out->size   = header.size;
    }
    return true;
}

int IconStore::slot_of(const char* id) const {
    View view;
    for (uint8_t slot = 0; slot < kMaxSlots; ++slot)
        if (read(slot, &view) && std::strcmp(view.id, id) == 0) return slot;
    return -1;
}

int IconStore::free_slot() const {
    for (uint8_t slot = 0; slot < kMaxSlots; ++slot)
        if (!read(slot, nullptr)) return slot;
    return -1;
}

bool IconStore::find(const char* id, View* out) const {
    const int slot = slot_of(id);
    return slot >= 0 && read(static_cast<uint8_t>(slot), out);
}

int IconStore::list(View* out, int max) const {
    int count = 0;
    for (uint8_t slot = 0; slot < kMaxSlots; ++slot) {
        View view;
        if (!read(slot, &view)) continue;
        if (out && count < max) out[count] = view;
        ++count;
    }
    return count;
}

int IconStore::free_slots() const {
    return kMaxSlots - list(nullptr, 0);
}

// Clearing the first page (bits can only go from 1 to 0) destroys the magic: the slot is free again.
bool IconStore::invalidate(uint8_t slot) {
    // The zeros must live in RAM (a local array), never in a `static const`: that would sit in flash, which cannot
    // be read while it is being programmed (the device hangs).
    uint8_t zeros[kPage];
    std::memset(zeros, 0, sizeof(zeros));
    return flash_.program(static_cast<uint32_t>(slot) * kSlotSize, zeros, kPage);
}

bool IconStore::put(const char* id, Format format, uint8_t width, uint8_t height, const uint8_t* data, size_t size) {
    if (!id || !data || !is_valid_id(id, std::strlen(id))) return false;
    if (width < 1 || width > kMaxDim || height < 1 || height > kMaxDim) return false;
    if (format != Format::Mask && format != Format::Color) return false;
    if (size != data_size(format, width, height) || size + kHeaderSize > kSlotSize) return false;

    const int old_slot = slot_of(id);
    int       target   = free_slot();
    if (target < 0) target = old_slot;  // full: replace in place (a power loss then loses this icon, nothing else)
    if (target < 0) return false;

    const uint32_t base = static_cast<uint32_t>(target) * kSlotSize;
    if (!flash_.erase(base, kSlotSize)) return false;

    // Page 0 holds the header and the first bytes of pixels; it is programmed last (it makes the slot valid).
    Header header;
    std::memset(&header, 0, sizeof(header));
    header.magic = kMagic;
    std::strncpy(header.id, id, kIdMax);
    header.format = static_cast<uint8_t>(format);
    header.width  = width;
    header.height = height;
    header.size   = static_cast<uint16_t>(size);

    uint8_t        page[kPage];
    const uint32_t total_bytes = kHeaderSize + static_cast<uint32_t>(size);
    const uint32_t page_count  = (total_bytes + kPage - 1) / kPage;
    auto           fill_page   = [&](uint32_t page_index) {
        std::memset(page, 0xFF, sizeof(page));  // unused tail bytes stay erased
        for (uint32_t offset = 0; offset < kPage; ++offset) {
            const uint32_t position = page_index * kPage + offset;
            if (position >= total_bytes) break;
            page[offset] = position < kHeaderSize ? reinterpret_cast<const uint8_t*>(&header)[position]
                                                  : data[position - kHeaderSize];
        }
    };
    for (uint32_t page_index = 1; page_index < page_count; ++page_index) {
        fill_page(page_index);
        if (!flash_.program(base + page_index * kPage, page, kPage)) return false;
    }
    fill_page(0);
    if (!flash_.program(base, page, kPage)) return false;

    if (old_slot >= 0 && old_slot != target) invalidate(static_cast<uint8_t>(old_slot));
    ++generation_;
    return true;
}

bool IconStore::remove(const char* id) {
    const int slot = slot_of(id);
    if (slot < 0) return false;
    const bool done = invalidate(static_cast<uint8_t>(slot));
    ++generation_;
    return done;
}

}  // namespace icons
