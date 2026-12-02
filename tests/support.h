#ifndef CANOPY_TEST_SUPPORT_H
#define CANOPY_TEST_SUPPORT_H

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fails;

#define EXPECT(cond)                                                                 \
    do {                                                                             \
        if (!(cond)) {                                                               \
            fprintf(stderr, "FAIL %s:%d %s\n", __FILE__, __LINE__, #cond);         \
            g_fails++;                                                               \
        }                                                                            \
    } while (0)

#define EXPECT_EQ(a, b)                                                              \
    do {                                                                             \
        long long _a = (long long)(a);                                               \
        long long _b = (long long)(b);                                               \
        if (_a != _b) {                                                              \
            fprintf(stderr, "FAIL %s:%d %lld != %lld\n", __FILE__, __LINE__, _a, _b); \
            g_fails++;                                                               \
        }                                                                            \
    } while (0)

#define EXPECT_NEAR(a, b, eps)                                                       \
    do {                                                                             \
        double _a = (double)(a);                                                     \
        double _b = (double)(b);                                                     \
        double _e = (double)(eps);                                                   \
        if (!(_a == _a) || !(_b == _b) || fabs(_a - _b) > _e) {                     \
            fprintf(stderr, "FAIL %s:%d %.8f vs %.8f\n", __FILE__, __LINE__, _a, _b); \
            g_fails++;                                                               \
        }                                                                            \
    } while (0)

#define FINISH() return g_fails ? 1 : 0

#endif
