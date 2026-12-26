#pragma once

#include <cstdio>
#include <cstdlib>

// Unlike assert(): always compiled in, says what was compared, and goes on to the next check.
inline int gFailures = 0;
inline const char *gCase = "";

#define CHECK(cond)                                                                            \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            ++gFailures;                                                                       \
            std::printf("FAIL [%s] %s:%d: %s\n", gCase, __FILE__, __LINE__, #cond);            \
        }                                                                                      \
    } while (0)

#define CHECK_EQ(a, b)                                                                         \
    do {                                                                                       \
        const long long va = static_cast<long long>(a), vb = static_cast<long long>(b);        \
        if (va != vb) {                                                                        \
            ++gFailures;                                                                       \
            std::printf("FAIL [%s] %s:%d: %s == %s (%lld vs %lld)\n", gCase, __FILE__, __LINE__, #a, #b, va, vb); \
        }                                                                                      \
    } while (0)

#define RUN(fn)                                                                                \
    do {                                                                                       \
        gCase = #fn;                                                                           \
        const int before = gFailures;                                                          \
        fn();                                                                                  \
        std::printf("%s %s\n", gFailures == before ? "ok  " : "FAIL", #fn);                    \
    } while (0)

inline int finish() {
    std::printf(gFailures == 0 ? "ALL PASSED\n" : "%d CHECKS FAILED\n", gFailures);
    return gFailures == 0 ? 0 : 1;
}
