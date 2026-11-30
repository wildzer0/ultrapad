/**
 * @file test_util.h
 * @brief Tiny dependency-free test helpers (no external framework needed).
 *
 * Usage: CHECK(cond) / CHECK_EQ(actual, expected) inside a test function; return
 * test_failures() from main(). ctest treats a non-zero exit code as failure.
 */
#pragma once

#include <cstdio>

inline int& failure_counter() {
    static int count = 0;
    return count;
}
inline int test_failures() {
    return failure_counter();
}

#define CHECK(cond)                                                                                                    \
    do {                                                                                                               \
        if (!(cond)) {                                                                                                 \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                                                \
            ++failure_counter();                                                                                       \
        }                                                                                                              \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                                     \
    do {                                                                                                               \
        auto actual_value   = (actual);                                                                                \
        auto expected_value = (expected);                                                                              \
        if (!(actual_value == expected_value)) {                                                                       \
            std::printf("FAIL %s:%d  %s == %s  (%ld vs %ld)\n", __FILE__, __LINE__, #actual, #expected,                \
                        static_cast<long>(actual_value), static_cast<long>(expected_value));                           \
            ++failure_counter();                                                                                       \
        }                                                                                                              \
    } while (0)
