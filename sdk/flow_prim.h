#ifndef FLOW_PRIM_H
#define FLOW_PRIM_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_PRIM — Shared Pure-C17 Header-Only Hashing & PRNG Primitives
 * ============================================================================ */

static inline uint64_t flow_fnv1a64_bytes(const void *data, size_t len) {
    uint64_t h = 14695981039346656037ULL;
    if (!data) {
        return h;
    }
    const uint8_t *p = (const uint8_t *)data;
    for (size_t i = 0U; i < len; ++i) {
        h = (h ^ (uint64_t)p[i]) * 1099511628211ULL;
    }
    return h;
}

static inline uint64_t flow_fnv1a64_str(const char *s) {
    uint64_t h = 14695981039346656037ULL;
    if (!s) {
        return h;
    }
    for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
        h = (h ^ (uint64_t)*p) * 1099511628211ULL;
    }
    return h;
}

static inline uint64_t flow_splitmix64_next(uint64_t *state) {
    uint64_t z = (*state += 0x9E3779B97F4A7C15ULL);
    z = (z ^ (z >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27U)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31U);
}

static inline double flow_splitmix64_unit(uint64_t *state) {
    uint64_t r = flow_splitmix64_next(state) >> 11U;
    return (double)r * (1.0 / 9007199254740992.0);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_PRIM_H */
