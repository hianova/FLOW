/* SPDX-License-Identifier: MIT */
#ifndef FLOW_FIXED128_RING0_H
#define FLOW_FIXED128_RING0_H

/* ============================================================================
 * FLOW_FIXED128_RING0 — Freestanding Pure-GPR 128-Bit Zero-Division Arithmetic
 * ============================================================================
 * Self-contained C17 / C++20 header with:
 * - Zero external includes and zero libc dependencies.
 * - Zero FPU/SIMD instructions (-mgeneral-regs-only clean).
 * - Zero hardware division (udiv/sdiv/divq/idivq) and zero __divti3/__udivti3.
 * - Zero indirect calls/jumps (blr/br).
 * - Zero signed integer overflow / UB (strict NSW-clean unsigned arithmetic).
 * - Exact 128-bit restoring-binary division (flow_udiv128_ring0).
 * - Exact 128-bit digit-by-digit integer square root (flow_isqrt128_ring0).
 * - Saturating / overflow-safe Q16.16 fixed-point add/sub/mul/div/sqrt helpers.
 * ============================================================================ */

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__UINT64_TYPE__) && defined(__INT64_TYPE__) && \
    defined(__UINT32_TYPE__) && defined(__INT32_TYPE__)
typedef __UINT64_TYPE__ flow_f128_u64;
typedef __INT64_TYPE__ flow_f128_i64;
typedef __UINT32_TYPE__ flow_f128_u32;
typedef __INT32_TYPE__ flow_f128_i32;
#else
typedef unsigned long long flow_f128_u64;
typedef signed long long flow_f128_i64;
typedef unsigned int flow_f128_u32;
typedef signed int flow_f128_i32;
#endif

typedef struct flow_u128_pair {
    flow_f128_u64 lo;
    flow_f128_u64 hi;
} flow_u128_pair_t;

#ifdef __cplusplus
#define FLOW_F128_NULL nullptr
static_assert(sizeof(flow_f128_u64) == 8U, "flow_f128_u64 must be 64-bit");
static_assert(sizeof(flow_f128_i64) == 8U, "flow_f128_i64 must be 64-bit");
static_assert(sizeof(flow_f128_u32) == 4U, "flow_f128_u32 must be 32-bit");
static_assert(sizeof(flow_f128_i32) == 4U, "flow_f128_i32 must be 32-bit");
static_assert(sizeof(flow_u128_pair_t) == 16U, "flow_u128_pair_t must be 128-bit");
#else
#define FLOW_F128_NULL ((void *)0)
_Static_assert(sizeof(flow_f128_u64) == 8U, "flow_f128_u64 must be 64-bit");
_Static_assert(sizeof(flow_f128_i64) == 8U, "flow_f128_i64 must be 64-bit");
_Static_assert(sizeof(flow_f128_u32) == 4U, "flow_f128_u32 must be 32-bit");
_Static_assert(sizeof(flow_f128_i32) == 4U, "flow_f128_i32 must be 32-bit");
_Static_assert(sizeof(flow_u128_pair_t) == 16U, "flow_u128_pair_t must be 128-bit");
#endif

#define FLOW_FIXED128_Q16_SHIFT 16U
#define FLOW_FIXED128_Q16_ONE   ((flow_f128_i64)65536)
#define FLOW_FIXED128_Q16_HALF  ((flow_f128_u64)32768)
#define FLOW_FIXED128_U64_MAX   ((flow_f128_u64)0xFFFFFFFFFFFFFFFFULL)
#define FLOW_FIXED128_I64_MAX   ((flow_f128_i64)0x7FFFFFFFFFFFFFFFLL)
#define FLOW_FIXED128_I64_MIN   ((flow_f128_i64)(-0x7FFFFFFFFFFFFFFFLL - 1LL))
#define FLOW_FIXED128_I64_SIGN  ((flow_f128_u64)0x8000000000000000ULL)
#define FLOW_FIXED128_I32_MAX   ((flow_f128_i32)0x7FFFFFFF)
#define FLOW_FIXED128_I32_MIN   ((flow_f128_i32)(-0x7FFFFFFF - 1))
#define FLOW_FIXED128_I32_SIGN  ((flow_f128_u32)0x80000000U)

/* --- Pure 128-Bit Unsigned Limb Primitives (Zero __int128, Zero Div) --- */

static inline flow_u128_pair_t flow_u128_make(flow_f128_u64 hi, flow_f128_u64 lo) {
    flow_u128_pair_t r;
    r.lo = lo;
    r.hi = hi;
    return r;
}

static inline int flow_u128_is_zero(flow_u128_pair_t a) {
    return ((a.hi | a.lo) == (flow_f128_u64)0) ? 1 : 0;
}

static inline int flow_u128_cmp(flow_u128_pair_t a, flow_u128_pair_t b) {
    if (a.hi < b.hi) {
        return -1;
    }
    if (a.hi > b.hi) {
        return 1;
    }
    if (a.lo < b.lo) {
        return -1;
    }
    if (a.lo > b.lo) {
        return 1;
    }
    return 0;
}

static inline flow_u128_pair_t flow_u128_add(flow_u128_pair_t a, flow_u128_pair_t b) {
    flow_f128_u64 lo = a.lo + b.lo;
    flow_f128_u64 carry = (lo < a.lo) ? (flow_f128_u64)1 : (flow_f128_u64)0;
    flow_f128_u64 hi = a.hi + b.hi + carry;
    return flow_u128_make(hi, lo);
}

static inline flow_u128_pair_t flow_u128_sub(flow_u128_pair_t a, flow_u128_pair_t b) {
    flow_f128_u64 lo = a.lo - b.lo;
    flow_f128_u64 borrow = (a.lo < b.lo) ? (flow_f128_u64)1 : (flow_f128_u64)0;
    flow_f128_u64 hi = a.hi - b.hi - borrow;
    return flow_u128_make(hi, lo);
}

static inline flow_u128_pair_t flow_u128_shl1(flow_u128_pair_t a) {
    flow_f128_u64 hi = (a.hi << 1U) | (a.lo >> 63U);
    flow_f128_u64 lo = a.lo << 1U;
    return flow_u128_make(hi, lo);
}

static inline flow_u128_pair_t flow_u128_shr1(flow_u128_pair_t a) {
    flow_f128_u64 lo = (a.lo >> 1U) | (a.hi << 63U);
    flow_f128_u64 hi = a.hi >> 1U;
    return flow_u128_make(hi, lo);
}

static inline flow_u128_pair_t flow_u128_shl_u32(flow_u128_pair_t a, flow_f128_u32 sh) {
    if (sh == 0U) {
        return a;
    }
    if (sh < 64U) {
        flow_f128_u64 hi = (a.hi << sh) | (a.lo >> (64U - sh));
        flow_f128_u64 lo = a.lo << sh;
        return flow_u128_make(hi, lo);
    }
    if (sh < 128U) {
        return flow_u128_make(a.lo << (sh - 64U), (flow_f128_u64)0);
    }
    return flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
}

static inline flow_u128_pair_t flow_u128_shr_u32(flow_u128_pair_t a, flow_f128_u32 sh) {
    if (sh == 0U) {
        return a;
    }
    if (sh < 64U) {
        flow_f128_u64 lo = (a.lo >> sh) | (a.hi << (64U - sh));
        flow_f128_u64 hi = a.hi >> sh;
        return flow_u128_make(hi, lo);
    }
    if (sh < 128U) {
        return flow_u128_make((flow_f128_u64)0, a.hi >> (sh - 64U));
    }
    return flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
}

/* Exact 64x64 -> 128-bit unsigned multiplication using 32-bit partial products. */
static inline flow_u128_pair_t flow_umul64_128_ring0(flow_f128_u64 a, flow_f128_u64 b) {
    flow_f128_u64 mask32 = (flow_f128_u64)0xFFFFFFFFULL;
    flow_f128_u64 a0 = a & mask32;
    flow_f128_u64 a1 = a >> 32U;
    flow_f128_u64 b0 = b & mask32;
    flow_f128_u64 b1 = b >> 32U;

    flow_f128_u64 p00 = a0 * b0;
    flow_f128_u64 p01 = a0 * b1;
    flow_f128_u64 p10 = a1 * b0;
    flow_f128_u64 p11 = a1 * b1;

    flow_f128_u64 mid = (p00 >> 32U) + (p01 & mask32) + (p10 & mask32);
    flow_f128_u64 lo = (p00 & mask32) | (mid << 32U);
    flow_f128_u64 hi = p11 + (p01 >> 32U) + (p10 >> 32U) + (mid >> 32U);
    return flow_u128_make(hi, lo);
}

/* Exact 128/128 -> (q, r) restoring-binary unsigned division.
 * Total for all inputs: if den == 0, sets *rem_out = num (when non-null) and returns 0.
 * Otherwise returns q and *rem_out = r with num == q * den + r and 0 <= r < den.
 * Tracks the 129th carry bit (r_ovf) so divisors >= 2^127 are exact. */
static inline flow_u128_pair_t flow_udiv128_ring0(flow_u128_pair_t num, flow_u128_pair_t den,
                                                   flow_u128_pair_t *rem_out) {
    if (flow_u128_is_zero(den) != 0) {
        if (rem_out != FLOW_F128_NULL) {
            *rem_out = num;
        }
        return flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
    }

    flow_u128_pair_t q = flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
    flow_u128_pair_t r = flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
    flow_u128_pair_t n = num;

    for (flow_f128_u32 i = 0U; i < 128U; ++i) {
        flow_f128_u64 carry_bit = (n.hi >> 63U) & (flow_f128_u64)1;
        flow_f128_u64 r_ovf = (r.hi >> 63U) & (flow_f128_u64)1;
        n = flow_u128_shl1(n);
        r = flow_u128_shl1(r);
        r.lo |= carry_bit;
        q = flow_u128_shl1(q);
        if (r_ovf != (flow_f128_u64)0 || flow_u128_cmp(r, den) >= 0) {
            r = flow_u128_sub(r, den);
            q.lo |= (flow_f128_u64)1;
        }
    }

    if (rem_out != FLOW_F128_NULL) {
        *rem_out = r;
    }
    return q;
}

/* Exact 128/64 -> (q, r) restoring-binary unsigned division wrapper. */
static inline flow_u128_pair_t flow_udiv128_u64_ring0(flow_u128_pair_t num, flow_f128_u64 den,
                                                       flow_f128_u64 *rem_out) {
    flow_u128_pair_t rem;
    flow_u128_pair_t q = flow_udiv128_ring0(num, flow_u128_make((flow_f128_u64)0, den), &rem);
    if (rem_out != FLOW_F128_NULL) {
        *rem_out = rem.lo;
    }
    return q;
}

/* Exact restoring-binary (digit-by-digit) 128-bit integer square root.
 * Returns floor(sqrt(x)) for all x in [0, 2^128 - 1] with s^2 <= x < (s + 1)^2. */
static inline flow_f128_u64 flow_isqrt128_ring0(flow_u128_pair_t x) {
    flow_f128_u64 root = (flow_f128_u64)0;
    flow_u128_pair_t rem = flow_u128_make((flow_f128_u64)0, (flow_f128_u64)0);
    flow_u128_pair_t n = x;

    for (flow_f128_u32 i = 0U; i < 64U; ++i) {
        flow_f128_u64 top2 = (n.hi >> 62U) & (flow_f128_u64)3;
        n = flow_u128_shl_u32(n, 2U);
        rem = flow_u128_shl_u32(rem, 2U);
        rem.lo |= top2;

        flow_u128_pair_t trial = flow_u128_make(root >> 62U, (root << 2U) | (flow_f128_u64)1);
        root <<= 1U;
        if (flow_u128_cmp(rem, trial) >= 0) {
            rem = flow_u128_sub(rem, trial);
            root |= (flow_f128_u64)1;
        }
    }
    return root;
}

/* --- Overflow-Safe Sign/Saturation Helpers (Zero Signed Overflow / NSW) --- */

static inline flow_f128_u64 flow_fixed128_abs_i64(flow_f128_i64 x) {
    flow_f128_u64 ux = (flow_f128_u64)x;
    return (x < 0) ? ((flow_f128_u64)0 - ux) : ux;
}

static inline flow_f128_u32 flow_fixed128_abs_i32(flow_f128_i32 x) {
    flow_f128_u32 ux = (flow_f128_u32)x;
    return (x < 0) ? ((flow_f128_u32)0 - ux) : ux;
}

static inline flow_f128_i64 flow_fixed128_sat_u128_to_i64(flow_u128_pair_t mag, int neg) {
    if (neg != 0) {
        if (mag.hi != (flow_f128_u64)0 || mag.lo >= FLOW_FIXED128_I64_SIGN) {
            return FLOW_FIXED128_I64_MIN;
        }
        return (flow_f128_i64)((flow_f128_u64)0 - mag.lo);
    }
    if (mag.hi != (flow_f128_u64)0 || mag.lo > (flow_f128_u64)FLOW_FIXED128_I64_MAX) {
        return FLOW_FIXED128_I64_MAX;
    }
    return (flow_f128_i64)mag.lo;
}

static inline flow_f128_i32 flow_fixed128_sat_u128_to_i32(flow_u128_pair_t mag, int neg) {
    if (neg != 0) {
        if (mag.hi != (flow_f128_u64)0 || mag.lo >= (flow_f128_u64)FLOW_FIXED128_I32_SIGN) {
            return FLOW_FIXED128_I32_MIN;
        }
        return (flow_f128_i32)((flow_f128_u32)0 - (flow_f128_u32)mag.lo);
    }
    if (mag.hi != (flow_f128_u64)0 || mag.lo > (flow_f128_u64)FLOW_FIXED128_I32_MAX) {
        return FLOW_FIXED128_I32_MAX;
    }
    return (flow_f128_i32)(flow_f128_u32)mag.lo;
}

/* --- Saturating / Overflow-Safe Q16.16 Fixed-Point Arithmetic (64-bit) --- */

static inline flow_f128_i64 flow_q16_add_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    flow_f128_u64 ua = (flow_f128_u64)a;
    flow_f128_u64 ub = (flow_f128_u64)b;
    flow_f128_u64 us = ua + ub;
    flow_f128_u64 ovf = (~(ua ^ ub) & (ua ^ us)) & FLOW_FIXED128_I64_SIGN;
    if (ovf != (flow_f128_u64)0) {
        return ((ua & FLOW_FIXED128_I64_SIGN) != (flow_f128_u64)0) ? FLOW_FIXED128_I64_MIN
                                                                  : FLOW_FIXED128_I64_MAX;
    }
    return (flow_f128_i64)us;
}

static inline flow_f128_i64 flow_q16_sub_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    flow_f128_u64 ua = (flow_f128_u64)a;
    flow_f128_u64 ub = (flow_f128_u64)b;
    flow_f128_u64 ud = ua - ub;
    flow_f128_u64 ovf = ((ua ^ ub) & (ua ^ ud)) & FLOW_FIXED128_I64_SIGN;
    if (ovf != (flow_f128_u64)0) {
        return ((ua & FLOW_FIXED128_I64_SIGN) != (flow_f128_u64)0) ? FLOW_FIXED128_I64_MIN
                                                                  : FLOW_FIXED128_I64_MAX;
    }
    return (flow_f128_i64)ud;
}

static inline flow_f128_i64 flow_q16_mul_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    flow_u128_pair_t prod = flow_umul64_128_ring0(flow_fixed128_abs_i64(a),
                                                  flow_fixed128_abs_i64(b));
    flow_u128_pair_t scaled = flow_u128_shr_u32(prod, FLOW_FIXED128_Q16_SHIFT);
    return flow_fixed128_sat_u128_to_i64(scaled, neg);
}

static inline flow_f128_i64 flow_q16_mul_round_sat_i64(flow_f128_i64 a, flow_f128_i64 b) {
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    flow_u128_pair_t prod = flow_umul64_128_ring0(flow_fixed128_abs_i64(a),
                                                  flow_fixed128_abs_i64(b));
    flow_u128_pair_t rounded = flow_u128_add(prod, flow_u128_make((flow_f128_u64)0,
                                                                  FLOW_FIXED128_Q16_HALF));
    flow_u128_pair_t scaled = flow_u128_shr_u32(rounded, FLOW_FIXED128_Q16_SHIFT);
    return flow_fixed128_sat_u128_to_i64(scaled, neg);
}

/* Saturating Q16.16 division (num << 16) / den, truncating toward zero.
 * On den == 0: returns 0 for 0/0, I64_MAX for +/0, I64_MIN for -/0. */
static inline flow_f128_i64 flow_q16_div_sat_i64(flow_f128_i64 num, flow_f128_i64 den) {
    if (den == 0) {
        if (num == 0) {
            return 0;
        }
        return (num > 0) ? FLOW_FIXED128_I64_MAX : FLOW_FIXED128_I64_MIN;
    }
    int neg = ((num < 0) != (den < 0)) ? 1 : 0;
    flow_u128_pair_t anum = flow_u128_shl_u32(flow_u128_make((flow_f128_u64)0,
                                                             flow_fixed128_abs_i64(num)),
                                              FLOW_FIXED128_Q16_SHIFT);
    flow_u128_pair_t q = flow_udiv128_u64_ring0(anum, flow_fixed128_abs_i64(den), FLOW_F128_NULL);
    return flow_fixed128_sat_u128_to_i64(q, neg);
}

/* Saturating Q16.16 division (num << 16) / den with odd-symmetric half-away rounding.
 * On den == 0: returns 0 for 0/0, I64_MAX for +/0, I64_MIN for -/0. */
static inline flow_f128_i64 flow_q16_div_round_sat_i64(flow_f128_i64 num, flow_f128_i64 den) {
    if (den == 0) {
        if (num == 0) {
            return 0;
        }
        return (num > 0) ? FLOW_FIXED128_I64_MAX : FLOW_FIXED128_I64_MIN;
    }
    int neg = ((num < 0) != (den < 0)) ? 1 : 0;
    flow_f128_u64 aden = flow_fixed128_abs_i64(den);
    flow_u128_pair_t anum = flow_u128_shl_u32(flow_u128_make((flow_f128_u64)0,
                                                             flow_fixed128_abs_i64(num)),
                                              FLOW_FIXED128_Q16_SHIFT);
    flow_f128_u64 rem = (flow_f128_u64)0;
    flow_u128_pair_t q = flow_udiv128_u64_ring0(anum, aden, &rem);
    if (rem >= aden - rem) {
        q = flow_u128_add(q, flow_u128_make((flow_f128_u64)0, (flow_f128_u64)1));
    }
    return flow_fixed128_sat_u128_to_i64(q, neg);
}

/* Exact saturating Q16.16 square root: floor(sqrt(x * 2^16)); returns 0 for x <= 0. */
static inline flow_f128_i64 flow_q16_sqrt_sat_i64(flow_f128_i64 x) {
    if (x <= 0) {
        return 0;
    }
    flow_u128_pair_t scaled = flow_u128_shl_u32(flow_u128_make((flow_f128_u64)0,
                                                               (flow_f128_u64)x),
                                                FLOW_FIXED128_Q16_SHIFT);
    return (flow_f128_i64)flow_isqrt128_ring0(scaled);
}

/* --- Saturating / Overflow-Safe Q16.16 Fixed-Point Arithmetic (32-bit) --- */

static inline flow_f128_i32 flow_q16_mul_sat_i32(flow_f128_i32 a, flow_f128_i32 b) {
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    flow_f128_u64 prod = (flow_f128_u64)flow_fixed128_abs_i32(a) *
                         (flow_f128_u64)flow_fixed128_abs_i32(b);
    return flow_fixed128_sat_u128_to_i32(
        flow_u128_make((flow_f128_u64)0, prod >> FLOW_FIXED128_Q16_SHIFT), neg);
}

static inline flow_f128_i32 flow_q16_mul_round_sat_i32(flow_f128_i32 a, flow_f128_i32 b) {
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    flow_f128_u64 prod = (flow_f128_u64)flow_fixed128_abs_i32(a) *
                         (flow_f128_u64)flow_fixed128_abs_i32(b);
    flow_f128_u64 rounded = prod + FLOW_FIXED128_Q16_HALF;
    return flow_fixed128_sat_u128_to_i32(
        flow_u128_make((flow_f128_u64)0, rounded >> FLOW_FIXED128_Q16_SHIFT), neg);
}

static inline flow_f128_i32 flow_q16_div_sat_i32(flow_f128_i32 num, flow_f128_i32 den) {
    if (den == 0) {
        if (num == 0) {
            return 0;
        }
        return (num > 0) ? FLOW_FIXED128_I32_MAX : FLOW_FIXED128_I32_MIN;
    }
    int neg = ((num < 0) != (den < 0)) ? 1 : 0;
    flow_u128_pair_t anum = flow_u128_make((flow_f128_u64)0,
                                           (flow_f128_u64)flow_fixed128_abs_i32(num)
                                               << FLOW_FIXED128_Q16_SHIFT);
    flow_u128_pair_t q = flow_udiv128_u64_ring0(anum, (flow_f128_u64)flow_fixed128_abs_i32(den),
                                               FLOW_F128_NULL);
    return flow_fixed128_sat_u128_to_i32(q, neg);
}

static inline flow_f128_i32 flow_q16_div_round_sat_i32(flow_f128_i32 num, flow_f128_i32 den) {
    if (den == 0) {
        if (num == 0) {
            return 0;
        }
        return (num > 0) ? FLOW_FIXED128_I32_MAX : FLOW_FIXED128_I32_MIN;
    }
    int neg = ((num < 0) != (den < 0)) ? 1 : 0;
    flow_f128_u64 aden = (flow_f128_u64)flow_fixed128_abs_i32(den);
    flow_u128_pair_t anum = flow_u128_make((flow_f128_u64)0,
                                           (flow_f128_u64)flow_fixed128_abs_i32(num)
                                               << FLOW_FIXED128_Q16_SHIFT);
    flow_f128_u64 rem = (flow_f128_u64)0;
    flow_u128_pair_t q = flow_udiv128_u64_ring0(anum, aden, &rem);
    if (rem >= aden - rem) {
        q = flow_u128_add(q, flow_u128_make((flow_f128_u64)0, (flow_f128_u64)1));
    }
    return flow_fixed128_sat_u128_to_i32(q, neg);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_FIXED128_RING0_H */
