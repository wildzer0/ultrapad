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
		auto it = files.find(path);
		if (it == files.end()) return -1;
		const size_t n = it->second.size() < cap ? it->second.size() : cap;
		std::memcpy(buf, it->second.data(), n);
		return static_cast<int>(n);
	}
	bool write(const char* path, const char* data, size_t len) override {
		if (fail_writes) return false;
		size_t used = 0;
		for (const auto& f : files)
			used += f.second.size();
		if (used + len > capacity) return false;
		files[path] = std::string(data, len);
		return true;
	}
	bool remove(const char* path) override { return files.erase(path) > 0; }
	bool exists(const char* path) override { return files.count(path) > 0; }
	int  list(const char* dir, char (*names)[32], int max) override {
		const std::string prefix = std::string(dir) + "/";
		int               n      = 0;
		for (const auto& f : files) {
			if (f.first.compare(0, prefix.size(), prefix) == 0 && n < max) {
				std::snprintf(names[n++], 32, "%s", f.first.c_str() + prefix.size());
			}
		}
		return n;
	}
	uint32_t free_bytes() override {
		size_t used = 0;
		for (const auto& f : files)
			used += f.second.size();
		return used >= capacity ? 0 : static_cast<uint32_t>(capacity - used);
	}
};
