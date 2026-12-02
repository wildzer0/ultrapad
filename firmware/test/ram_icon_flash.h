// A flash in RAM for the icon store tests: erase sets 0xFF, program can only clear bits.
#pragma once

#include <cstring>
#include <vector>

#include "storage/icon_store.h"

struct RamFlash : icons::Flash {
    std::vector<uint8_t> bytes         = std::vector<uint8_t>(icons::kRegionSize, 0xFF);
    int                  programs_left = -1;  // when it reaches 0, further programs fail (simulates a power cut)
    int                  erases        = 0;

    const uint8_t* region() const override { return bytes.data(); }
    bool           erase(uint32_t offset, uint32_t size) override {
        if (offset % 4096 || size % 4096 || offset + size > bytes.size()) return false;
        std::memset(bytes.data() + offset, 0xFF, size);
        ++erases;
        return true;
    }
    bool program(uint32_t offset, const uint8_t* data, uint32_t size) override {
        if (offset % 256 || size % 256 || offset + size > bytes.size()) return false;
        if (programs_left == 0) return false;
        if (programs_left > 0) --programs_left;
        for (uint32_t index = 0; index < size; ++index)
            bytes[offset + index] &= data[index];
        return true;
    }
};
