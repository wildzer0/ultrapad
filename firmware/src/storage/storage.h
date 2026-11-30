/**
 * @file storage.h
 * @brief Minimal file-system interface used by the profile store.
 *
 * Implemented by flash_fs.cpp (littlefs on the Pico) and by an in-memory fake
 * in the unit tests. Keeping this interface tiny is what lets the storage logic
 * run on the PC.
 */
#pragma once

#include <cstddef>
#include <cstdint>

class Storage {
public:
    virtual ~Storage() = default;
    /** Read a whole file. @return bytes read (truncated to cap) or -1 if missing. */
    virtual int read(const char* path, char* buf, size_t cap) = 0;
    /** Create or replace a file. @return false on any error (e.g. full). */
    virtual bool write(const char* path, const char* data, size_t len) = 0;
    virtual bool remove(const char* path)                              = 0;
    virtual bool exists(const char* path)                              = 0;
    /**
   * List regular files in `dir`.
   * @param names  receives file names (without directory), each up to 31 chars
   * @return number of names written (<= max)
   */
    virtual int list(const char* dir, char (*names)[32], int max) = 0;
    /** Approximate free space in bytes. */
    virtual uint32_t free_bytes() = 0;
    /**
   * Diagnostic code of the last failed write (0 = none). Only used to make error messages
   * useful; the format is up to the implementation (see FlashFs).
   */
    virtual int last_error() const { return 0; }
};
