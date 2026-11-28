/* SPDX-License-Identifier: MIT */
#ifndef FLOW_LAT4_HOLONOMY_RING0_H
#define FLOW_LAT4_HOLONOMY_RING0_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_LAT4_HOLONOMY_RING0 — Layer 1 Freestanding Pure-GPR Lat4 & Z4/V4 Holonomy
 * ============================================================================
 * Domain-neutral algebraic primitives over the 4-element interlaced lattice
 * (bit1 = upper/pos polarity, bit0 = lower/neg polarity) and 3-edge Z4 / V4
 * cocycle holonomy & coboundary predicates.
 * Zero libc, zero heap, zero floats, zero branches, zero hardware div/SIMD.
 * ============================================================================ */

static inline uint8_t flow_lat4_flip(uint8_t x) {
    uint32_t xm = (uint32_t)x & UINT32_C(3);
    return (uint8_t)(((xm & UINT32_C(2)) >> UINT32_C(1)) | ((xm & UINT32_C(1)) << UINT32_C(1)));
}

static inline uint8_t flow_lat4_dual(uint8_t x) {
    return (uint8_t)((uint32_t)flow_lat4_flip(x) ^ UINT32_C(3));
}

static inline uint8_t flow_lat4_meet_t(uint8_t x, uint8_t y) {
    uint32_t xu = (uint32_t)x;
    uint32_t yu = (uint32_t)y;
    return (uint8_t)(((xu & yu) & UINT32_C(2)) | ((xu | yu) & UINT32_C(1)));
}

static inline uint8_t flow_lat4_join_t(uint8_t x, uint8_t y) {
    uint32_t xu = (uint32_t)x;
    uint32_t yu = (uint32_t)y;
    return (uint8_t)(((xu | yu) & UINT32_C(2)) | ((xu & yu) & UINT32_C(1)));
}

static inline uint8_t flow_lat4_meet_k(uint8_t x, uint8_t y) {
    return (uint8_t)(((uint32_t)x & (uint32_t)y) & UINT32_C(3));
}

static inline uint8_t flow_lat4_join_k(uint8_t x, uint8_t y) {
    return (uint8_t)(((uint32_t)x | (uint32_t)y) & UINT32_C(3));
}

static inline bool flow_lat4_le_t(uint8_t x, uint8_t y) {
    uint32_t xt = (uint32_t)x & UINT32_C(2);
    uint32_t yt = (uint32_t)y & UINT32_C(2);
    uint32_t xf = (uint32_t)x & UINT32_C(1);
    uint32_t yf = (uint32_t)y & UINT32_C(1);
    return ((((~xt) | yt) & UINT32_C(2)) != UINT32_C(0)) &&
           ((((~yf) | xf) & UINT32_C(1)) != UINT32_C(0));
}

static inline bool flow_lat4_le_k(uint8_t x, uint8_t y) {
    return (((uint32_t)x & UINT32_C(3)) & (~((uint32_t)y & UINT32_C(3)))) == UINT32_C(0);
}

static inline uint8_t flow_z4_cycle3(uint8_t g01, uint8_t g12, uint8_t g20) {
    return (uint8_t)(((uint32_t)g01 + (uint32_t)g12 + (uint32_t)g20) & UINT32_C(3));
}

static inline uint8_t flow_z4_path_defect3(uint8_t g01, uint8_t g12, uint8_t g02) {
    return (uint8_t)(((uint32_t)g01 + (uint32_t)g12 + UINT32_C(4) - ((uint32_t)g02 & UINT32_C(3))) &
                     UINT32_C(3));
}

static inline uint8_t flow_v4_cycle3(uint8_t g01, uint8_t g12, uint8_t g20) {
    return (uint8_t)(((uint32_t)g01 ^ (uint32_t)g12 ^ (uint32_t)g20) & UINT32_C(3));
}

static inline bool flow_z4_is_coboundary3(uint8_t g01, uint8_t g12, uint8_t g20) {
    return flow_z4_cycle3(g01, g12, g20) == UINT8_C(0);
}

static inline bool flow_v4_is_coboundary3(uint8_t g01, uint8_t g12, uint8_t g20) {
    return flow_v4_cycle3(g01, g12, g20) == UINT8_C(0);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_LAT4_HOLONOMY_RING0_H */
