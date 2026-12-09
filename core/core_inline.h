#ifndef CORE_INLINE_H
#define CORE_INLINE_H

#include "core_ring0.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * CORE Header-Only Pure-GPR Inline Primitives (Freestanding C17 & C++20)
 * ============================================================================
 * Zero external dependencies, zero libc, zero heap, zero float/SIMD,
 * zero hardware udiv/sdiv, zero indirect branches, zero jump tables.
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * Wire LE, Bit & CRC-32 Helpers
 * ---------------------------------------------------------------------------- */

static inline void core_inline_wr16_le(uint8_t *p, uint16_t v) {
    uint32_t u = (uint32_t)v;
    p[0] = (uint8_t)(u & UINT32_C(0xFF));
    p[1] = (uint8_t)((u >> 8U) & UINT32_C(0xFF));
}

static inline uint16_t core_inline_rd16_le(const uint8_t *p) {
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8U));
}

static inline void core_inline_wr32_le(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & UINT32_C(0xFF));
    p[1] = (uint8_t)((v >> 8U) & UINT32_C(0xFF));
    p[2] = (uint8_t)((v >> 16U) & UINT32_C(0xFF));
    p[3] = (uint8_t)((v >> 24U) & UINT32_C(0xFF));
}

static inline uint32_t core_inline_rd32_le(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) | ((uint32_t)p[3] << 24U);
}

static inline void core_inline_wr64_le(uint8_t *p, uint64_t v) {
    for (uint32_t i = UINT32_C(0); i < UINT32_C(8); ++i) {
        p[i] = (uint8_t)((v >> (i * UINT32_C(8))) & UINT64_C(0xFF));
    }
}

static inline uint64_t core_inline_rd64_le(const uint8_t *p) {
    uint64_t v = UINT64_C(0);
    for (uint32_t i = UINT32_C(0); i < UINT32_C(8); ++i) {
        v |= ((uint64_t)p[i]) << (i * UINT32_C(8));
    }
    return v;
}

static inline uint32_t core_inline_popcount_u32(uint32_t x) {
    uint32_t c = UINT32_C(0);
    while (x != UINT32_C(0)) {
        c += (x & UINT32_C(1));
        x >>= UINT32_C(1);
    }
    return c;
}

static inline uint32_t core_inline_floor_log2_u32(uint32_t x) {
    uint32_t r = UINT32_C(0);
    while (x > UINT32_C(1)) {
        x >>= UINT32_C(1);
        r++;
    }
    return r;
}

static inline uint64_t core_inline_splitmix64(uint64_t x) {
    x += UINT64_C(0x9E3779B97F4A7C15);
    x = (x ^ (x >> UINT32_C(30))) * UINT64_C(0xBF58476D1CE4E5B9);
    x = (x ^ (x >> UINT32_C(27))) * UINT64_C(0x94D049BB133111EB);
    return x ^ (x >> UINT32_C(31));
}

static inline uint64_t core_inline_fnv_mix(uint64_t h, uint64_t val) {
    h ^= core_inline_splitmix64(val);
    h *= UINT64_C(0x100000001B3);
    return h;
}

static inline uint32_t core_inline_rd32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24U) | ((uint32_t)p[1] << 16U) |
           ((uint32_t)p[2] << 8U) | (uint32_t)p[3];
}

static inline void core_inline_wr32_be(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)((v >> 24U) & UINT32_C(0xFF));
    p[1] = (uint8_t)((v >> 16U) & UINT32_C(0xFF));
    p[2] = (uint8_t)((v >> 8U) & UINT32_C(0xFF));
    p[3] = (uint8_t)(v & UINT32_C(0xFF));
}

static inline uint32_t core_inline_rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (UINT32_C(32) - n));
}

static inline void core_inline_sha256_compress(uint32_t state[8], const uint8_t block[64]) {
    static const uint32_t K[64] = {
        UINT32_C(0x428A2F98), UINT32_C(0x71374491), UINT32_C(0xB5C0FBCF), UINT32_C(0xE9B5DBA5),
        UINT32_C(0x3956C25B), UINT32_C(0x59F111F1), UINT32_C(0x923F82A4), UINT32_C(0xAB1C5ED5),
        UINT32_C(0xD807AA98), UINT32_C(0x12835B01), UINT32_C(0x243185BE), UINT32_C(0x550C7DC3),
        UINT32_C(0x72BE5D74), UINT32_C(0x80DEB1FE), UINT32_C(0x9BDC06A7), UINT32_C(0xC19BF174),
        UINT32_C(0xE49B69C1), UINT32_C(0xEFBE4786), UINT32_C(0x0FC19DC6), UINT32_C(0x240CA1CC),
        UINT32_C(0x2DE92C6F), UINT32_C(0x4A7484AA), UINT32_C(0x5CB0A9DC), UINT32_C(0x76F988DA),
        UINT32_C(0x983E5152), UINT32_C(0xA831C66D), UINT32_C(0xB00327C8), UINT32_C(0xBF597FC7),
        UINT32_C(0xC6E00BF3), UINT32_C(0xD5A79147), UINT32_C(0x06CA6351), UINT32_C(0x14292967),
        UINT32_C(0x27B70A85), UINT32_C(0x2E1B2138), UINT32_C(0x4D2C6DFC), UINT32_C(0x53380D13),
        UINT32_C(0x650A7354), UINT32_C(0x766A0ABB), UINT32_C(0x81C2C92E), UINT32_C(0x92722C85),
        UINT32_C(0xA2BFE8A1), UINT32_C(0xA81A664B), UINT32_C(0xC24B8B70), UINT32_C(0xC76C51A3),
        UINT32_C(0xD192E819), UINT32_C(0xD6990624), UINT32_C(0xF40E3585), UINT32_C(0x106AA070),
        UINT32_C(0x19A4C116), UINT32_C(0x1E376C08), UINT32_C(0x2748774C), UINT32_C(0x34B0BCB5),
        UINT32_C(0x391C0CB3), UINT32_C(0x4ED8AA4A), UINT32_C(0x5B9CCA4F), UINT32_C(0x682E6FF3),
        UINT32_C(0x748F82EE), UINT32_C(0x78A5636F), UINT32_C(0x84C87814), UINT32_C(0x8CC70208),
        UINT32_C(0x90BEFFFA), UINT32_C(0xA4506CEB), UINT32_C(0xBEF9A3F7), UINT32_C(0xC67178F2)
    };

    uint32_t w[64];
    for (uint32_t i = UINT32_C(0); i < UINT32_C(16); ++i) {
        w[i] = core_inline_rd32_be(block + (size_t)i * 4U);
    }
    for (uint32_t i = UINT32_C(16); i < UINT32_C(64); ++i) {
        uint32_t s0 = core_inline_rotr32(w[i - 15U], UINT32_C(7)) ^
                      core_inline_rotr32(w[i - 15U], UINT32_C(18)) ^
                      (w[i - 15U] >> UINT32_C(3));
        uint32_t s1 = core_inline_rotr32(w[i - 2U], UINT32_C(17)) ^
                      core_inline_rotr32(w[i - 2U], UINT32_C(19)) ^
                      (w[i - 2U] >> UINT32_C(10));
        w[i] = w[i - 16U] + s0 + w[i - 7U] + s1;
    }

    uint32_t a = state[0];
    uint32_t b = state[1];
    uint32_t c = state[2];
    uint32_t d = state[3];
    uint32_t e = state[4];
    uint32_t f = state[5];
    uint32_t g = state[6];
    uint32_t h = state[7];

    for (uint32_t i = UINT32_C(0); i < UINT32_C(64); ++i) {
        uint32_t s1 = core_inline_rotr32(e, UINT32_C(6)) ^
                      core_inline_rotr32(e, UINT32_C(11)) ^
                      core_inline_rotr32(e, UINT32_C(25));
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + s1 + ch + K[i] + w[i];
        uint32_t s0 = core_inline_rotr32(a, UINT32_C(2)) ^
                      core_inline_rotr32(a, UINT32_C(13)) ^
                      core_inline_rotr32(a, UINT32_C(22));
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = s0 + maj;

        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

static inline bool core_inline_sha256(const uint8_t *data, size_t len,
                                      core_sha256_digest_t *out_digest) {
    if (data == NULL || out_digest == NULL) {
        return false;
    }

    uint32_t state[8] = {
        UINT32_C(0x6A09E667), UINT32_C(0xBB67AE85), UINT32_C(0x3C6EF372), UINT32_C(0xA54FF53A),
        UINT32_C(0x510E527F), UINT32_C(0x9B05688C), UINT32_C(0x1F83D9AB), UINT32_C(0x5BE0CD19)
    };

    size_t off = 0U;
    while (len - off >= 64U) {
        core_inline_sha256_compress(state, data + off);
        off += 64U;
    }

    uint8_t tail[64];
    for (size_t i = 0U; i < sizeof(tail); ++i) {
        tail[i] = UINT8_C(0);
    }
    size_t rem = len - off;
    for (size_t i = 0U; i < rem; ++i) {
        tail[i] = data[off + i];
    }
    tail[rem] = UINT8_C(0x80);

    if (rem >= 56U) {
        core_inline_sha256_compress(state, tail);
        for (size_t i = 0U; i < sizeof(tail); ++i) {
            tail[i] = UINT8_C(0);
        }
    }

    uint64_t bit_len_lo = ((uint64_t)len) << UINT32_C(3);
    uint64_t bit_len_hi = ((uint64_t)len) >> UINT32_C(61);
    core_inline_wr32_be(tail + 56U, (uint32_t)(bit_len_hi & UINT64_C(0xFFFFFFFF)));
    core_inline_wr32_be(tail + 60U, (uint32_t)(bit_len_lo & UINT64_C(0xFFFFFFFF)));
    if (bit_len_hi == UINT64_C(0)) {
        core_inline_wr32_be(tail + 56U, (uint32_t)(bit_len_lo >> UINT32_C(32)));
        core_inline_wr32_be(tail + 60U, (uint32_t)(bit_len_lo & UINT64_C(0xFFFFFFFF)));
    }
    core_inline_sha256_compress(state, tail);

    for (uint32_t i = UINT32_C(0); i < UINT32_C(8); ++i) {
        core_inline_wr32_be(out_digest->bytes + (size_t)i * 4U, state[i]);
    }
    return true;
}

static inline uint32_t core_inline_crc32_ieee(const uint8_t *buf, size_t len) {
    if (buf == NULL || len == 0U) {
        return UINT32_C(0);
    }
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint32_t)buf[i];
        for (uint32_t b = UINT32_C(0); b < UINT32_C(8); ++b) {
            uint32_t mask = UINT32_C(0) - (crc & UINT32_C(1));
            crc = (crc >> UINT32_C(1)) ^ (UINT32_C(0xEDB88320) & mask);
        }
    }
    return ~crc;
}

/* ----------------------------------------------------------------------------
 * Pillar 1: Belnap B4, Klein-V4 norm, CT & Saturating, Shift-Sub DivMod
 * ---------------------------------------------------------------------------- */

static inline core_b4_t core_inline_b4_tmeet(core_b4_t a, core_b4_t b) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (core_b4_t)(((ua & ub) & UINT32_C(2)) | ((ua | ub) & UINT32_C(1)));
}

static inline core_b4_t core_inline_b4_tjoin(core_b4_t a, core_b4_t b) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (core_b4_t)(((ua | ub) & UINT32_C(2)) | ((ua & ub) & UINT32_C(1)));
}

static inline core_b4_t core_inline_b4_kmeet(core_b4_t a, core_b4_t b) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (core_b4_t)((ua & ub) & UINT32_C(3));
}

static inline core_b4_t core_inline_b4_kjoin(core_b4_t a, core_b4_t b) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (core_b4_t)((ua | ub) & UINT32_C(3));
}

static inline core_b4_t core_inline_b4_neg(core_b4_t a) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    return (core_b4_t)(((ua & UINT32_C(1)) << UINT32_C(1)) |
                       ((ua & UINT32_C(2)) >> UINT32_C(1)));
}

static inline core_b4_t core_inline_b4_conf(core_b4_t a) {
    uint32_t neg = (uint32_t)core_inline_b4_neg(a);
    return (core_b4_t)(neg ^ UINT32_C(3));
}

static inline bool core_inline_b4_tle(core_b4_t a, core_b4_t b) {
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (uint32_t)core_inline_b4_tjoin(a, b) == ub;
}

static inline bool core_inline_b4_kle(core_b4_t a, core_b4_t b) {
    uint32_t ua = (uint32_t)a & UINT32_C(3);
    uint32_t ub = (uint32_t)b & UINT32_C(3);
    return (ua & ub) == ua;
}

static inline uint8_t core_inline_v4_involution(uint8_t r, uint8_t op_mask) {
    return (uint8_t)(((uint32_t)r & UINT32_C(7)) ^ ((uint32_t)op_mask & UINT32_C(3)));
}

static inline core_hohfeld_t core_inline_hohfeld_correlative(core_hohfeld_t r) {
    return (core_hohfeld_t)core_inline_v4_involution((uint8_t)r, UINT8_C(1));
}

static inline core_hohfeld_t core_inline_hohfeld_opposite(core_hohfeld_t r) {
    return (core_hohfeld_t)core_inline_v4_involution((uint8_t)r, UINT8_C(2));
}

static inline core_hohfeld_t core_inline_hohfeld_dual(core_hohfeld_t r) {
    return (core_hohfeld_t)core_inline_v4_involution((uint8_t)r, UINT8_C(3));
}

static inline uint8_t core_inline_v4_add(uint8_t a, uint8_t b) {
    return (uint8_t)(((uint32_t)a ^ (uint32_t)b) & UINT32_C(3));
}

static inline uint64_t core_inline_ct_eq_u64(uint64_t a, uint64_t b) {
    uint64_t x = a ^ b;
    uint64_t nz = (x | (UINT64_C(0) - x)) >> UINT32_C(63);
    return nz ^ UINT64_C(1);
}

static inline uint64_t core_inline_ct_select_u64(uint64_t cond, uint64_t a, uint64_t b) {
    uint64_t nz = (cond | (UINT64_C(0) - cond)) >> UINT32_C(63);
    uint64_t mask = UINT64_C(0) - nz;
    return (a & mask) | (b & ~mask);
}

static inline uint64_t core_inline_sat_add_u64(uint64_t a, uint64_t b) {
    uint64_t s = a + b;
    uint64_t ov = (uint64_t)(s < a);
    uint64_t mask = UINT64_C(0) - ov;
    return s | mask;
}

static inline uint64_t core_inline_sat_sub_u64(uint64_t a, uint64_t b) {
    uint64_t d = a - b;
    uint64_t ok = (uint64_t)(a >= b);
    uint64_t mask = UINT64_C(0) - ok;
    return d & mask;
}

static inline int64_t core_inline_sat_add_i64(int64_t a, int64_t b) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    uint64_t us = ua + ub;
    uint64_t sa = ua >> UINT32_C(63);
    uint64_t sb = ub >> UINT32_C(63);
    uint64_t ss = us >> UINT32_C(63);
    uint64_t ov = (sa ^ sb ^ UINT64_C(1)) & (sa ^ ss);
    uint64_t sat = (uint64_t)INT64_MAX + sa;
    return (int64_t)core_inline_ct_select_u64(ov, sat, us);
}

static inline int64_t core_inline_sat_sub_i64(int64_t a, int64_t b) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    uint64_t ud = ua - ub;
    uint64_t sa = ua >> UINT32_C(63);
    uint64_t sb = ub >> UINT32_C(63);
    uint64_t sd = ud >> UINT32_C(63);
    uint64_t ov = (sa ^ sb) & (sa ^ sd);
    uint64_t sat = (uint64_t)INT64_MAX + sa;
    return (int64_t)core_inline_ct_select_u64(ov, sat, ud);
}

static inline int32_t core_inline_clamp_i64_to_i32(int64_t x) {
    uint64_t too_hi = (uint64_t)(x > (int64_t)INT32_MAX);
    uint64_t too_lo = (uint64_t)(x < (int64_t)INT32_MIN);
    uint64_t res = core_inline_ct_select_u64(too_hi, (uint64_t)(int64_t)INT32_MAX, (uint64_t)x);
    res = core_inline_ct_select_u64(too_lo, (uint64_t)(int64_t)INT32_MIN, res);
    return (int32_t)(int64_t)res;
}

static inline int32_t core_inline_q16_sat_add(int32_t a, int32_t b) {
    return core_inline_clamp_i64_to_i32((int64_t)a + (int64_t)b);
}

static inline int32_t core_inline_q16_sat_sub(int32_t a, int32_t b) {
    return core_inline_clamp_i64_to_i32((int64_t)a - (int64_t)b);
}

static inline int32_t core_inline_q16_sat_mul(int32_t a, int32_t b) {
    int64_t prod = (int64_t)a * (int64_t)b;
    uint64_t uprod = (prod < 0) ? (UINT64_C(0) - (uint64_t)prod) : (uint64_t)prod;
    uint64_t mag = uprod >> UINT32_C(16);
    int64_t scaled = (prod < 0) ? -(int64_t)mag : (int64_t)mag;
    return core_inline_clamp_i64_to_i32(scaled);
}

static inline bool core_inline_divmod_u64(uint64_t num, uint64_t den, core_divmod_u64_t *out) {
    if (out == NULL) {
        return false;
    }
    if (den == UINT64_C(0)) {
        out->quot = UINT64_C(0);
        out->rem = UINT64_C(0);
        return false;
    }
    uint64_t q = UINT64_C(0);
    uint64_t r = UINT64_C(0);
    for (uint32_t bit = UINT32_C(64); bit > UINT32_C(0); --bit) {
        uint32_t shift = bit - UINT32_C(1);
        uint64_t carry = r >> UINT32_C(63);
        r = (r << UINT32_C(1)) | ((num >> shift) & UINT64_C(1));
        uint64_t take = carry | (uint64_t)(r >= den);
        uint64_t mask = UINT64_C(0) - take;
        r -= (den & mask);
        q |= (take << shift);
    }
    out->quot = q;
    out->rem = r;
    return true;
}

static inline bool core_inline_divmod_i64(int64_t num, int64_t den, core_divmod_i64_t *out) {
    if (out == NULL) {
        return false;
    }
    if (den == 0 || (num == INT64_MIN && den == -1)) {
        out->quot = 0;
        out->rem = 0;
        return false;
    }
    uint64_t unum = (num < 0) ? (UINT64_C(0) - (uint64_t)num) : (uint64_t)num;
    uint64_t uden = (den < 0) ? (UINT64_C(0) - (uint64_t)den) : (uint64_t)den;
    core_divmod_u64_t udm;
    if (!core_inline_divmod_u64(unum, uden, &udm)) {
        out->quot = 0;
        out->rem = 0;
        return false;
    }
    bool neg_q = ((num < 0) != (den < 0));
    out->quot = neg_q ? (int64_t)(UINT64_C(0) - udm.quot) : (int64_t)udm.quot;
    out->rem = (num < 0) ? (int64_t)(UINT64_C(0) - udm.rem) : (int64_t)udm.rem;
    return true;
}

/* ----------------------------------------------------------------------------
 * Pillar 2: Cech Z4/V4 Holonomy & Coboundary, Chain d^2=0 & Exact Integer SNF
 * ---------------------------------------------------------------------------- */

static inline uint8_t core_inline_z4_holonomy(const uint8_t *edges, uint32_t len) {
    if (edges == NULL) {
        return UINT8_C(0);
    }
    uint32_t sum = UINT32_C(0);
    for (uint32_t i = UINT32_C(0); i < len; ++i) {
        sum += (uint32_t)edges[i] & UINT32_C(3);
    }
    return (uint8_t)(sum & UINT32_C(3));
}

static inline uint8_t core_inline_v4_holonomy(const uint8_t *edges, uint32_t len) {
    if (edges == NULL) {
        return UINT8_C(0);
    }
    uint32_t acc = UINT32_C(0);
    for (uint32_t i = UINT32_C(0); i < len; ++i) {
        acc ^= (uint32_t)edges[i] & UINT32_C(3);
    }
    return (uint8_t)(acc & UINT32_C(3));
}

static inline uint8_t core_inline_z4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02) {
    uint32_t a = (uint32_t)e01 & UINT32_C(3);
    uint32_t b = (uint32_t)e12 & UINT32_C(3);
    uint32_t c = (uint32_t)e02 & UINT32_C(3);
    return (uint8_t)((a + b + (UINT32_C(4) - c)) & UINT32_C(3));
}

static inline bool core_inline_z4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02,
                                                 uint8_t out_phi[3]) {
    uint8_t defect = core_inline_z4_cycle3(e01, e12, e02);
    if (defect != UINT8_C(0)) {
        if (out_phi != NULL) {
            out_phi[0] = UINT8_C(0);
            out_phi[1] = UINT8_C(0);
            out_phi[2] = UINT8_C(0);
        }
        return false;
    }
    if (out_phi != NULL) {
        out_phi[0] = UINT8_C(0);
        out_phi[1] = (uint8_t)((uint32_t)e01 & UINT32_C(3));
        out_phi[2] = (uint8_t)((uint32_t)e02 & UINT32_C(3));
    }
    return true;
}

static inline uint8_t core_inline_v4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02) {
    uint32_t a = (uint32_t)e01 & UINT32_C(3);
    uint32_t b = (uint32_t)e12 & UINT32_C(3);
    uint32_t c = (uint32_t)e02 & UINT32_C(3);
    return (uint8_t)((a ^ b ^ c) & UINT32_C(3));
}

static inline bool core_inline_v4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02,
                                                 uint8_t out_phi[3]) {
    uint8_t defect = core_inline_v4_cycle3(e01, e12, e02);
    if (defect != UINT8_C(0)) {
        if (out_phi != NULL) {
            out_phi[0] = UINT8_C(0);
            out_phi[1] = UINT8_C(0);
            out_phi[2] = UINT8_C(0);
        }
        return false;
    }
    if (out_phi != NULL) {
        out_phi[0] = UINT8_C(0);
        out_phi[1] = (uint8_t)((uint32_t)e01 & UINT32_C(3));
        out_phi[2] = (uint8_t)((uint32_t)e02 & UINT32_C(3));
    }
    return true;
}

typedef struct {
    uint64_t w[3];
} core_inline_u192_t;

static inline void core_inline_u192_add_u128(core_inline_u192_t *acc, uint64_t lo, uint64_t hi) {
    uint64_t old0 = acc->w[0];
    acc->w[0] += lo;
    uint64_t c0 = (uint64_t)(acc->w[0] < old0);

    uint64_t old1 = acc->w[1];
    uint64_t sum1 = old1 + hi;
    uint64_t c1a = (uint64_t)(sum1 < old1);
    uint64_t sum1b = sum1 + c0;
    uint64_t c1b = (uint64_t)(sum1b < sum1);
    acc->w[1] = sum1b;
    acc->w[2] += c1a + c1b;
}

static inline void core_inline_mul_u64_to_u128(uint64_t a, uint64_t b,
                                               uint64_t *out_lo, uint64_t *out_hi) {
    uint64_t a0 = a & UINT64_C(0xFFFFFFFF);
    uint64_t a1 = a >> UINT32_C(32);
    uint64_t b0 = b & UINT64_C(0xFFFFFFFF);
    uint64_t b1 = b >> UINT32_C(32);

    uint64_t p00 = a0 * b0;
    uint64_t p01 = a0 * b1;
    uint64_t p10 = a1 * b0;
    uint64_t p11 = a1 * b1;

    uint64_t mid = (p00 >> UINT32_C(32)) + (p01 & UINT64_C(0xFFFFFFFF)) +
                   (p10 & UINT64_C(0xFFFFFFFF));
    *out_lo = (p00 & UINT64_C(0xFFFFFFFF)) | (mid << UINT32_C(32));
    *out_hi = p11 + (p01 >> UINT32_C(32)) + (p10 >> UINT32_C(32)) + (mid >> UINT32_C(32));
}

static inline uint64_t core_inline_abs_u64(int64_t x) {
    return (x < 0) ? (UINT64_C(0) - (uint64_t)x) : (uint64_t)x;
}

static inline bool core_inline_checked_add_i64(int64_t a, int64_t b, int64_t *out) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    uint64_t us = ua + ub;
    uint64_t sa = ua >> UINT32_C(63);
    uint64_t sb = ub >> UINT32_C(63);
    uint64_t ss = us >> UINT32_C(63);
    if ((sa == sb) && (ss != sa)) {
        return false;
    }
    *out = (int64_t)us;
    return true;
}

static inline bool core_inline_checked_sub_i64(int64_t a, int64_t b, int64_t *out) {
    uint64_t ua = (uint64_t)a;
    uint64_t ub = (uint64_t)b;
    uint64_t ud = ua - ub;
    uint64_t sa = ua >> UINT32_C(63);
    uint64_t sb = ub >> UINT32_C(63);
    uint64_t sd = ud >> UINT32_C(63);
    if ((sa != sb) && (sd != sa)) {
        return false;
    }
    *out = (int64_t)ud;
    return true;
}

static inline bool core_inline_checked_neg_i64(int64_t a, int64_t *out) {
    if (a == INT64_MIN) {
        return false;
    }
    *out = (int64_t)(UINT64_C(0) - (uint64_t)a);
    return true;
}

static inline bool core_inline_checked_mul_i64(int64_t a, int64_t b, int64_t *out) {
    if (a == 0 || b == 0) {
        *out = 0;
        return true;
    }
    bool neg = ((a < 0) != (b < 0));
    uint64_t ua = core_inline_abs_u64(a);
    uint64_t ub = core_inline_abs_u64(b);
    uint64_t lo = UINT64_C(0);
    uint64_t hi = UINT64_C(0);
    core_inline_mul_u64_to_u128(ua, ub, &lo, &hi);
    if (hi != UINT64_C(0)) {
        return false;
    }
    if (!neg) {
        if (lo > (uint64_t)INT64_MAX) {
            return false;
        }
        *out = (int64_t)lo;
        return true;
    }
    uint64_t abs_min = (uint64_t)INT64_MAX + UINT64_C(1);
    if (lo > abs_min) {
        return false;
    }
    *out = (int64_t)(UINT64_C(0) - lo);
    return true;
}

static inline bool core_inline_chain_check_nilpotent(const core_mat_i64_t *d_prev,
                                                   const core_mat_i64_t *d_curr) {
    if (d_prev == NULL || d_curr == NULL) {
        return false;
    }
    if (d_prev->rows == UINT32_C(0) || d_prev->cols == UINT32_C(0) ||
        d_curr->rows == UINT32_C(0) || d_curr->cols == UINT32_C(0)) {
        return false;
    }
    if (d_prev->rows > CORE_SNF_MAX_DIM || d_prev->cols > CORE_SNF_MAX_DIM ||
        d_curr->rows > CORE_SNF_MAX_DIM || d_curr->cols > CORE_SNF_MAX_DIM) {
        return false;
    }
    if (d_prev->cols != d_curr->rows) {
        return false;
    }

    for (uint32_t i = UINT32_C(0); i < d_prev->rows; ++i) {
        for (uint32_t j = UINT32_C(0); j < d_curr->cols; ++j) {
            core_inline_u192_t pos = {{UINT64_C(0), UINT64_C(0), UINT64_C(0)}};
            core_inline_u192_t neg = {{UINT64_C(0), UINT64_C(0), UINT64_C(0)}};
            for (uint32_t k = UINT32_C(0); k < d_prev->cols; ++k) {
                int64_t a = d_prev->data[i][k];
                int64_t b = d_curr->data[k][j];
                if (a == 0 || b == 0) {
                    continue;
                }
                uint64_t lo = UINT64_C(0);
                uint64_t hi = UINT64_C(0);
                core_inline_mul_u64_to_u128(core_inline_abs_u64(a), core_inline_abs_u64(b),
                                            &lo, &hi);
                if ((a < 0) != (b < 0)) {
                    core_inline_u192_add_u128(&neg, lo, hi);
                } else {
                    core_inline_u192_add_u128(&pos, lo, hi);
                }
            }
            if (pos.w[0] != neg.w[0] || pos.w[1] != neg.w[1] || pos.w[2] != neg.w[2]) {
                return false;
            }
        }
    }
    return true;
}

static inline void core_inline_chain_build_triangle_boundary(core_mat_i64_t *out_d1,
                                                             core_mat_i64_t *out_d2) {
    if (out_d1 != NULL) {
        out_d1->rows = UINT32_C(3);
        out_d1->cols = UINT32_C(3);
        for (uint32_t r = UINT32_C(0); r < CORE_SNF_MAX_DIM; ++r) {
            for (uint32_t c = UINT32_C(0); c < CORE_SNF_MAX_DIM; ++c) {
                out_d1->data[r][c] = 0;
            }
        }
        out_d1->data[0][0] = -1;
        out_d1->data[1][0] = 1;
        out_d1->data[1][1] = -1;
        out_d1->data[2][1] = 1;
        out_d1->data[0][2] = -1;
        out_d1->data[2][2] = 1;
    }
    if (out_d2 != NULL) {
        out_d2->rows = UINT32_C(3);
        out_d2->cols = UINT32_C(1);
        for (uint32_t r = UINT32_C(0); r < CORE_SNF_MAX_DIM; ++r) {
            for (uint32_t c = UINT32_C(0); c < CORE_SNF_MAX_DIM; ++c) {
                out_d2->data[r][c] = 0;
            }
        }
        out_d2->data[0][0] = 1;
        out_d2->data[1][0] = 1;
        out_d2->data[2][0] = -1;
    }
}

static inline void core_inline_snf_swap_rows(core_mat_i64_t *m, uint32_t r1, uint32_t r2) {
    if (r1 == r2) {
        return;
    }
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        int64_t tmp = m->data[r1][c];
        m->data[r1][c] = m->data[r2][c];
        m->data[r2][c] = tmp;
    }
}

static inline void core_inline_snf_swap_cols(core_mat_i64_t *m, uint32_t c1, uint32_t c2) {
    if (c1 == c2) {
        return;
    }
    for (uint32_t r = UINT32_C(0); r < m->rows; ++r) {
        int64_t tmp = m->data[r][c1];
        m->data[r][c1] = m->data[r][c2];
        m->data[r][c2] = tmp;
    }
}

static inline bool core_inline_snf_negate_row(core_mat_i64_t *m, uint32_t r) {
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        if (!core_inline_checked_neg_i64(m->data[r][c], &m->data[r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_inline_snf_row_sub_mul(core_mat_i64_t *m, uint32_t dst_r,
                                               uint32_t src_r, int64_t q) {
    if (q == 0) {
        return true;
    }
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        int64_t prod = 0;
        if (!core_inline_checked_mul_i64(q, m->data[src_r][c], &prod)) {
            return false;
        }
        if (!core_inline_checked_sub_i64(m->data[dst_r][c], prod, &m->data[dst_r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_inline_snf_col_sub_mul(core_mat_i64_t *m, uint32_t dst_c,
                                               uint32_t src_c, int64_t q) {
    if (q == 0) {
        return true;
    }
    for (uint32_t r = UINT32_C(0); r < m->rows; ++r) {
        int64_t prod = 0;
        if (!core_inline_checked_mul_i64(q, m->data[r][src_c], &prod)) {
            return false;
        }
        if (!core_inline_checked_sub_i64(m->data[r][dst_c], prod, &m->data[r][dst_c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_inline_snf_row_add(core_mat_i64_t *m, uint32_t dst_r, uint32_t src_r) {
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        if (!core_inline_checked_add_i64(m->data[dst_r][c], m->data[src_r][c],
                                         &m->data[dst_r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_inline_snf_i64(const core_mat_i64_t *mat, core_snf_result_t *out) {
    if (mat == NULL || out == NULL) {
        return false;
    }
    if (mat->rows == UINT32_C(0) || mat->cols == UINT32_C(0) ||
        mat->rows > CORE_SNF_MAX_DIM || mat->cols > CORE_SNF_MAX_DIM) {
        return false;
    }

    out->rows = mat->rows;
    out->cols = mat->cols;
    out->rank = UINT32_C(0);
    for (uint32_t i = UINT32_C(0); i < CORE_SNF_MAX_DIM; ++i) {
        out->diag[i] = 0;
        for (uint32_t j = UINT32_C(0); j < CORE_SNF_MAX_DIM; ++j) {
            out->smith.data[i][j] =
                (i < mat->rows && j < mat->cols) ? mat->data[i][j] : 0;
        }
    }
    out->smith.rows = mat->rows;
    out->smith.cols = mat->cols;

    core_mat_i64_t *m = &out->smith;
    uint32_t min_dim = (m->rows < m->cols) ? m->rows : m->cols;
    uint32_t k = UINT32_C(0);

    while (k < min_dim) {
        bool found = false;
        uint32_t best_r = k;
        uint32_t best_c = k;
        uint64_t best_abs = UINT64_MAX;
        for (uint32_t r = k; r < m->rows; ++r) {
            for (uint32_t c = k; c < m->cols; ++c) {
                int64_t v = m->data[r][c];
                if (v == 0) {
                    continue;
                }
                uint64_t av = core_inline_abs_u64(v);
                if (!found || av < best_abs) {
                    found = true;
                    best_abs = av;
                    best_r = r;
                    best_c = c;
                }
            }
        }
        if (!found) {
            break;
        }

        core_inline_snf_swap_rows(m, k, best_r);
        core_inline_snf_swap_cols(m, k, best_c);
        if (m->data[k][k] < 0) {
            if (!core_inline_snf_negate_row(m, k)) {
                return false;
            }
        }

        int64_t pivot = m->data[k][k];
        if (pivot <= 0) {
            return false;
        }

        bool reduced = false;
        for (uint32_t r = k + UINT32_C(1); r < m->rows; ++r) {
            if (m->data[r][k] == 0) {
                continue;
            }
            core_divmod_i64_t dm;
            if (!core_inline_divmod_i64(m->data[r][k], pivot, &dm)) {
                return false;
            }
            if (!core_inline_snf_row_sub_mul(m, r, k, dm.quot)) {
                return false;
            }
            if (m->data[r][k] != 0) {
                reduced = true;
            }
        }
        if (reduced) {
            continue;
        }

        for (uint32_t c = k + UINT32_C(1); c < m->cols; ++c) {
            if (m->data[k][c] == 0) {
                continue;
            }
            core_divmod_i64_t dm;
            if (!core_inline_divmod_i64(m->data[k][c], pivot, &dm)) {
                return false;
            }
            if (!core_inline_snf_col_sub_mul(m, c, k, dm.quot)) {
                return false;
            }
            if (m->data[k][c] != 0) {
                reduced = true;
            }
        }
        if (reduced) {
            continue;
        }

        bool div_broken = false;
        for (uint32_t r = k + UINT32_C(1); r < m->rows && !div_broken; ++r) {
            for (uint32_t c = k + UINT32_C(1); c < m->cols; ++c) {
                if (m->data[r][c] == 0) {
                    continue;
                }
                core_divmod_i64_t dm;
                if (!core_inline_divmod_i64(m->data[r][c], pivot, &dm)) {
                    return false;
                }
                if (dm.rem != 0) {
                    if (!core_inline_snf_row_add(m, k, r)) {
                        return false;
                    }
                    div_broken = true;
                    break;
                }
            }
        }
        if (div_broken) {
            continue;
        }

        out->diag[k] = m->data[k][k];
        k++;
    }

    out->rank = k;
    return true;
}

/* ----------------------------------------------------------------------------
 * Bounded Quotient DAG Kahn Topological Sort (Zero Alloc, Pure-GPR)
 * ---------------------------------------------------------------------------- */

#define CORE_DAG_TOPO_MAX_NODES UINT32_C(256)

typedef struct {
    uint16_t src;
    uint16_t dst;
    uint8_t kind;
    uint8_t active;
} core_work_edge_t;

static inline bool core_inline_dag_topo_sort(uint32_t n_nodes, const uint8_t *active_node,
                                             uint32_t n_edges, const core_work_edge_t *edges,
                                             uint16_t *topo_out, uint32_t *out_active_cnt) {
    if (active_node == NULL || topo_out == NULL || out_active_cnt == NULL ||
        n_nodes > CORE_DAG_TOPO_MAX_NODES) {
        return false;
    }
    if (n_edges > UINT32_C(0) && edges == NULL) {
        return false;
    }

    uint16_t indeg[CORE_DAG_TOPO_MAX_NODES];
    uint8_t visited[CORE_DAG_TOPO_MAX_NODES];
    uint32_t active_total = UINT32_C(0);

    for (uint32_t i = UINT32_C(0); i < n_nodes; ++i) {
        indeg[i] = UINT16_C(0);
        visited[i] = UINT8_C(0);
        if (active_node[i] != UINT8_C(0)) {
            active_total++;
        }
    }

    for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
        if (edges[e].active == UINT8_C(0)) {
            continue;
        }
        uint32_t s = (uint32_t)edges[e].src;
        uint32_t d = (uint32_t)edges[e].dst;
        if (s >= n_nodes || d >= n_nodes || s == d) {
            return false;
        }
        if (active_node[s] == UINT8_C(0) || active_node[d] == UINT8_C(0)) {
            return false;
        }
        indeg[d]++;
    }

    uint32_t count = UINT32_C(0);
    while (count < active_total) {
        bool progressed = false;
        for (uint32_t i = UINT32_C(0); i < n_nodes; ++i) {
            if (active_node[i] != UINT8_C(0) && visited[i] == UINT8_C(0) &&
                indeg[i] == UINT16_C(0)) {
                visited[i] = UINT8_C(1);
                topo_out[count++] = (uint16_t)i;
                for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
                    if (edges[e].active != UINT8_C(0) && (uint32_t)edges[e].src == i) {
                        uint32_t d = (uint32_t)edges[e].dst;
                        if (indeg[d] > UINT16_C(0)) {
                            indeg[d]--;
                        }
                    }
                }
                progressed = true;
                break;
            }
        }
        if (!progressed) {
            return false;
        }
    }
    *out_active_cnt = count;
    return true;
}

static inline bool core_inline_dag_has_edge(uint32_t n_edges, const core_work_edge_t *edges,
                                            uint16_t src, uint16_t dst, uint8_t kind) {
    if (edges == NULL) {
        return false;
    }
    for (uint32_t e = UINT32_C(0); e < n_edges; ++e) {
        if (edges[e].active != UINT8_C(0) && edges[e].src == src && edges[e].dst == dst &&
            edges[e].kind == kind) {
            return true;
        }
    }
    return false;
}

/* ----------------------------------------------------------------------------
 * SSOT Gate Primitives: 4-Margin Min, FNV-1a 32-Bit & Verdict Gate (0/1/2)
 * ---------------------------------------------------------------------------- */

static inline int64_t core_inline_min4_i64(int64_t a, int64_t b, int64_t c, int64_t d) {
    int64_t ab = (a <= b) ? a : b;
    int64_t cd = (c <= d) ? c : d;
    return (ab <= cd) ? ab : cd;
}

static inline uint32_t core_inline_fnv1a_32(const uint8_t *buf, size_t len) {
    if (buf == NULL) {
        return UINT32_C(0);
    }
    uint32_t h = UINT32_C(0x811C9DC5);
    for (size_t i = 0U; i < len; ++i) {
        h ^= (uint32_t)buf[i];
        h *= UINT32_C(0x01000193);
    }
    return h;
}

/* Returns 0=PASS, 1=WARN, 2=VETO */
static inline uint8_t core_inline_verdict_gate_u8(int64_t m_star, uint32_t breach_norm,
                                                  int64_t deficit, uint32_t cascade_hops,
                                                  uint32_t veto_hops, uint32_t warn_hops,
                                                  int64_t warn_m_star_bps) {
    if (m_star < INT64_C(0) || breach_norm != UINT32_C(0) || deficit > INT64_C(0) ||
        cascade_hops >= veto_hops) {
        return UINT8_C(2);
    }
    if (m_star < warn_m_star_bps || cascade_hops >= warn_hops) {
        return UINT8_C(1);
    }
    return UINT8_C(0);
}

#ifdef __cplusplus
}
#endif

#endif /* CORE_INLINE_H */
