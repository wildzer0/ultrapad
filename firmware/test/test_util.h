/**
 * @file test_util.h
 * @brief Tiny dependency-free test helpers (no external framework needed).
 *
 * Usage: CHECK(cond) / CHECK_EQ(a, b) inside a test function; return
 * test_failures() from main(). ctest treats a non-zero exit code as failure.
 */
#pragma once

#include <cstdio>

inline int& failure_counter() {
	static int n = 0;
	return n;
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

#define CHECK_EQ(a, b)                                                                                                 \
	do {                                                                                                               \
		auto va = (a);                                                                                                 \
		auto vb = (b);                                                                                                 \
		if (!(va == vb)) {                                                                                             \
			std::printf("FAIL %s:%d  %s == %s  (%ld vs %ld)\n", __FILE__, __LINE__, #a, #b, static_cast<long>(va),     \
			            static_cast<long>(vb));                                                                        \
			++failure_counter();                                                                                       \
		}                                                                                                              \
	} while (0)
