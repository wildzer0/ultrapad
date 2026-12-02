/**
 * @file base64.h
 * @brief Standard base64 (RFC 4648, with padding) for binary payloads inside the JSON protocol. No SDK, no allocation.
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace base64 {

/** Characters needed to encode `bytes` bytes (without a terminator). */
constexpr size_t encoded_length(size_t bytes) {
    return (bytes + 2) / 3 * 4;
}

/** @return length written, or 0 if `cap` is too small. Writes no terminator. */
inline size_t encode(const uint8_t* data, size_t size, char* out, size_t cap) {
    static const char kAlphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (cap < encoded_length(size)) return 0;
    size_t written = 0;
    for (size_t index = 0; index < size; index += 3) {
        const uint32_t first  = data[index];
        const uint32_t second = index + 1 < size ? data[index + 1] : 0;
        const uint32_t third  = index + 2 < size ? data[index + 2] : 0;
        const uint32_t group  = (first << 16) | (second << 8) | third;
        out[written++]        = kAlphabet[(group >> 18) & 63];
        out[written++]        = kAlphabet[(group >> 12) & 63];
        out[written++]        = index + 1 < size ? kAlphabet[(group >> 6) & 63] : '=';
        out[written++]        = index + 2 < size ? kAlphabet[group & 63] : '=';
    }
    return written;
}

/**
 * Decode `length` characters. @return bytes written, or -1 for a character outside the alphabet, bad padding,
 * a length that is not a multiple of 4, or if `cap` is too small.
 */
inline int decode(const char* text, size_t length, uint8_t* out, size_t cap) {
    if (length % 4 != 0) return -1;
    size_t written = 0;
    for (size_t index = 0; index < length; index += 4) {
        uint32_t group   = 0;
        int      padding = 0;
        for (int offset = 0; offset < 4; ++offset) {
            const char character = text[index + offset];
            int        value;
            if (character >= 'A' && character <= 'Z')
                value = character - 'A';
            else if (character >= 'a' && character <= 'z')
                value = character - 'a' + 26;
            else if (character >= '0' && character <= '9')
                value = character - '0' + 52;
            else if (character == '+')
                value = 62;
            else if (character == '/')
                value = 63;
            else if (character == '=' && index + 4 == length && offset >= 2)
                value = 0, ++padding;
            else
                return -1;
            if (padding > 0 && character != '=') return -1;  // data after padding
            group = (group << 6) | static_cast<uint32_t>(value);
        }
        const size_t count = 3 - static_cast<size_t>(padding);
        if (written + count > cap) return -1;
        if (count > 0) out[written++] = static_cast<uint8_t>(group >> 16);
        if (count > 1) out[written++] = static_cast<uint8_t>(group >> 8);
        if (count > 2) out[written++] = static_cast<uint8_t>(group);
    }
    return static_cast<int>(written);
}

}  // namespace base64
