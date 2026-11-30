/**
 * @file mem_storage.h
 * @brief In-memory Storage used by the unit tests (host only).
 */
#pragma once

#include <cstring>
#include <map>
#include <string>

#include "storage/storage.h"

class MemStorage : public Storage {
public:
    std::map<std::string, std::string> files;
    uint32_t                           capacity    = 64 * 1024;
    bool                               fail_writes = false;

    int read(const char* path, char* buf, size_t cap) override {
        auto entry = files.find(path);
        if (entry == files.end()) return -1;
        const size_t copy_length = entry->second.size() < cap ? entry->second.size() : cap;
        std::memcpy(buf, entry->second.data(), copy_length);
        return static_cast<int>(copy_length);
    }
    bool write(const char* path, const char* data, size_t len) override {
        if (fail_writes) return false;
        size_t used = 0;
        for (const auto& file : files)
            used += file.second.size();
        if (used + len > capacity) return false;
        files[path] = std::string(data, len);
        return true;
    }
    bool remove(const char* path) override { return files.erase(path) > 0; }
    bool exists(const char* path) override { return files.count(path) > 0; }
    int  list(const char* dir, char (*names)[32], int max) override {
        const std::string prefix = std::string(dir) + "/";
        int               count  = 0;
        for (const auto& file : files) {
            if (file.first.compare(0, prefix.size(), prefix) == 0 && count < max) {
                std::snprintf(names[count++], 32, "%s", file.first.c_str() + prefix.size());
            }
        }
        return count;
    }
    uint32_t free_bytes() override {
        size_t used = 0;
        for (const auto& file : files)
            used += file.second.size();
        return used >= capacity ? 0 : static_cast<uint32_t>(capacity - used);
    }
};
