#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>

// Small test helper, so the tests need no extra library.
inline int failures = 0;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                           \
        }                                                                         \
    } while (false)

#define CHECK_NEAR(actual, expected) CHECK(std::fabs((actual) - (expected)) < 1e-4f)

inline int finishTests(const char* name) {
    std::printf("%s: %s\n", name, failures == 0 ? "all passed" : "FAILED");
    return failures == 0 ? 0 : 1;
}
