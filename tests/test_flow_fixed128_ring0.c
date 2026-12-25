/* SPDX-License-Identifier: MIT */
#include "flow_fixed128_ring0.h"

#include <stdint.h>
#include <stdio.h>

static uint64_t rng_next(uint64_t *st) {
    uint64_t z = (*st += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27U)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31U);
}

static int u128_eq(flow_u128_pair_t a, flow_u128_pair_t b) {
    return (a.hi == b.hi && a.lo == b.lo) ? 1 : 0;
}

static int check_udiv128_case(flow_u128_pair_t num, flow_u128_pair_t den,
                              flow_u128_pair_t exp_q, flow_u128_pair_t exp_r) {
    flow_u128_pair_t rem = flow_u128_make(UINT64_C(0xDEAD), UINT64_C(0xBEEF));
    flow_u128_pair_t q = flow_udiv128_ring0(num, den, &rem);
    if (!u128_eq(q, exp_q) || !u128_eq(rem, exp_r)) {
        fprintf(stderr, "udiv128 exact mismatch\n");
        return 1;
    }
    return 0;
}

static int check_udiv128_identity(flow_u128_pair_t num, flow_u128_pair_t den) {
    flow_u128_pair_t rem;
    flow_u128_pair_t q = flow_udiv128_ring0(num, den, &rem);
    if (flow_u128_cmp(rem, den) >= 0) {
        fprintf(stderr, "udiv128 rem >= den\n");
        return 1;
    }
    /* Verify q * den does not overflow 128 bits and q * den + rem == num. */
    flow_u128_pair_t p0 = flow_umul64_128_ring0(q.lo, den.lo);
    if (q.hi != UINT64_C(0) && den.hi != UINT64_C(0)) {
        fprintf(stderr, "udiv128 q*den hi*hi overflow\n");
        return 1;
    }
    flow_u128_pair_t c1 = flow_umul64_128_ring0(q.lo, den.hi);
    flow_u128_pair_t c2 = flow_umul64_128_ring0(q.hi, den.lo);
    if (c1.hi != UINT64_C(0) || c2.hi != UINT64_C(0)) {
        fprintf(stderr, "udiv128 q*den cross overflow\n");
        return 1;
    }
    flow_u128_pair_t prod = flow_u128_add(p0, flow_u128_make(c1.lo, UINT64_C(0)));
    prod = flow_u128_add(prod, flow_u128_make(c2.lo, UINT64_C(0)));
    flow_u128_pair_t recon = flow_u128_add(prod, rem);
    if (!u128_eq(recon, num)) {
        fprintf(stderr, "udiv128 reconstruction mismatch\n");
        return 1;
    }
    return 0;
}

static int check_udiv128_suite(void) {
    const flow_u128_pair_t z = flow_u128_make(UINT64_C(0), UINT64_C(0));
    const flow_u128_pair_t one = flow_u128_make(UINT64_C(0), UINT64_C(1));
    const flow_u128_pair_t max128 = flow_u128_make(FLOW_FIXED128_U64_MAX, FLOW_FIXED128_U64_MAX);
    const flow_u128_pair_t hi_bit = flow_u128_make(FLOW_FIXED128_I64_SIGN, UINT64_C(0));
    const flow_u128_pair_t hi_bit_p1 = flow_u128_make(FLOW_FIXED128_I64_SIGN, UINT64_C(1));

    if (check_udiv128_case(z, z, z, z) != 0 ||
        check_udiv128_case(max128, z, z, max128) != 0 ||
        check_udiv128_case(z, one, z, z) != 0 ||
        check_udiv128_case(max128, one, max128, z) != 0 ||
        check_udiv128_case(max128, max128, one, z) != 0 ||
        check_udiv128_case(max128, hi_bit, one,
                           flow_u128_make(FLOW_FIXED128_I64_MAX, FLOW_FIXED128_U64_MAX)) != 0 ||
        check_udiv128_case(max128, hi_bit_p1, one,
                           flow_u128_make(FLOW_FIXED128_I64_MAX, FLOW_FIXED128_U64_MAX - 1U)) != 0 ||
        check_udiv128_case(hi_bit, flow_u128_make(UINT64_C(0), UINT64_C(2)),
                           flow_u128_make(UINT64_C(0x4000000000000000), UINT64_C(0)), z) != 0) {
        return 10;
    }

    /* Verify NULL rem_out path and u64 wrapper. */
    flow_u128_pair_t q_null = flow_udiv128_ring0(max128, hi_bit, NULL);
    uint64_t r64 = UINT64_C(0);
    flow_u128_pair_t q64 = flow_udiv128_u64_ring0(
        flow_u128_make(UINT64_C(0), UINT64_C(1000003)), UINT64_C(97), &r64);
    if (!u128_eq(q_null, one) || q64.hi != UINT64_C(0) ||
        q64.lo != UINT64_C(1000003) / UINT64_C(97) ||
        r64 != UINT64_C(1000003) % UINT64_C(97)) {
        return 11;
    }

    /* Deterministic property sweep including large >= 2^127 divisors. */
    uint64_t st = UINT64_C(0xF128D17E12345678);
    for (uint32_t i = 0U; i < 4000U; ++i) {
        flow_u128_pair_t num = flow_u128_make(rng_next(&st), rng_next(&st));
        flow_u128_pair_t den;
        if ((i & 3U) == 0U) {
            den = flow_u128_make(UINT64_C(0), rng_next(&st) | UINT64_C(1));
        } else if ((i & 3U) == 1U) {
            den = flow_u128_make(rng_next(&st) | FLOW_FIXED128_I64_SIGN, rng_next(&st));
        } else {
            den = flow_u128_make(rng_next(&st), rng_next(&st));
            if (flow_u128_is_zero(den) != 0) {
                den.lo = UINT64_C(1);
            }
        }
        if (check_udiv128_identity(num, den) != 0) {
            return 12;
        }
    }
    return 0;
}

static int check_isqrt128_exact(flow_u128_pair_t x) {
    uint64_t s = flow_isqrt128_ring0(x);
    flow_u128_pair_t s_sq = flow_umul64_128_ring0(s, s);
    if (flow_u128_cmp(s_sq, x) > 0) {
        fprintf(stderr, "isqrt128 s^2 > x\n");
        return 1;
    }
    if (s < FLOW_FIXED128_U64_MAX) {
        uint64_t sp1 = s + UINT64_C(1);
        flow_u128_pair_t sp1_sq = flow_umul64_128_ring0(sp1, sp1);
        if (flow_u128_cmp(sp1_sq, x) <= 0) {
            fprintf(stderr, "isqrt128 (s+1)^2 <= x\n");
            return 1;
        }
    }
    return 0;
}

static int check_isqrt128_suite(void) {
    const flow_u128_pair_t max128 = flow_u128_make(FLOW_FIXED128_U64_MAX, FLOW_FIXED128_U64_MAX);
    const flow_u128_pair_t max_sq =
        flow_umul64_128_ring0(FLOW_FIXED128_U64_MAX, FLOW_FIXED128_U64_MAX);
    const flow_u128_pair_t max_sq_m1 =
        flow_u128_sub(max_sq, flow_u128_make(UINT64_C(0), UINT64_C(1)));

    if (flow_isqrt128_ring0(flow_u128_make(UINT64_C(0), UINT64_C(0))) != UINT64_C(0) ||
        flow_isqrt128_ring0(flow_u128_make(UINT64_C(0), UINT64_C(1))) != UINT64_C(1) ||
        flow_isqrt128_ring0(flow_u128_make(UINT64_C(0), UINT64_C(2))) != UINT64_C(1) ||
        flow_isqrt128_ring0(flow_u128_make(UINT64_C(0), UINT64_C(3))) != UINT64_C(1) ||
        flow_isqrt128_ring0(flow_u128_make(UINT64_C(0), UINT64_C(4))) != UINT64_C(2) ||
        flow_isqrt128_ring0(flow_u128_make(UINT64_C(1), UINT64_C(0))) !=
            (UINT64_C(1) << 32U) ||
        flow_isqrt128_ring0(max_sq_m1) != FLOW_FIXED128_U64_MAX - UINT64_C(1) ||
        flow_isqrt128_ring0(max_sq) != FLOW_FIXED128_U64_MAX ||
        flow_isqrt128_ring0(max128) != FLOW_FIXED128_U64_MAX) {
        return 20;
    }

    uint64_t st = UINT64_C(0x50127128ABCDEF01);
    for (uint32_t i = 0U; i < 6000U; ++i) {
        flow_u128_pair_t x;
        if ((i & 3U) == 0U) {
            uint64_t root = rng_next(&st);
            x = flow_umul64_128_ring0(root, root);
            if ((i & 4U) != 0U && flow_u128_is_zero(x) == 0) {
                x = flow_u128_sub(x, flow_u128_make(UINT64_C(0), UINT64_C(1)));
            }
        } else {
            x = flow_u128_make(rng_next(&st), rng_next(&st));
        }
        if (check_isqrt128_exact(x) != 0) {
            return 21;
        }
    }
    return 0;
}

static int check_q16_suite(void) {
    const int64_t one = FLOW_FIXED128_Q16_ONE;
    const int64_t half = INT64_C(32768);
    const int64_t q1_5 = one + half;
    const int64_t q2_25 = INT64_C(2) * one + INT64_C(16384);

    /* Basic exact Q16.16 arithmetic. */
    if (flow_q16_mul_sat_i64(q1_5, q1_5) != q2_25 ||
        flow_q16_mul_sat_i64(-q1_5, q1_5) != -q2_25 ||
        flow_q16_mul_sat_i64(q1_5, -q1_5) != -q2_25 ||
        flow_q16_mul_sat_i64(-q1_5, -q1_5) != q2_25 ||
        flow_q16_div_sat_i64(q2_25, q1_5) != q1_5 ||
        flow_q16_div_sat_i64(-q2_25, q1_5) != -q1_5 ||
        flow_q16_div_sat_i64(q2_25, -q1_5) != -q1_5 ||
        flow_q16_div_sat_i64(-q2_25, -q1_5) != q1_5 ||
        flow_q16_sqrt_sat_i64(INT64_C(4) * one) != INT64_C(2) * one ||
        flow_q16_sqrt_sat_i64(q2_25) != q1_5 ||
        flow_q16_sqrt_sat_i64(-one) != INT64_C(0) ||
        flow_q16_sqrt_sat_i64(INT64_C(0)) != INT64_C(0)) {
        return 30;
    }

    /* Odd-symmetric rounding checks for mul_round and div_round. */
    if (flow_q16_mul_round_sat_i64(half, INT64_C(1)) != INT64_C(1) ||
        flow_q16_mul_round_sat_i64(-half, INT64_C(1)) != INT64_C(-1) ||
        flow_q16_div_round_sat_i64(INT64_C(1), INT64_C(2) * one) != INT64_C(1) ||
        flow_q16_div_round_sat_i64(INT64_C(-1), INT64_C(2) * one) != INT64_C(-1)) {
        return 31;
    }

    /* Overflow saturation and division-by-zero safety (64-bit). */
    if (flow_q16_add_sat_i64(INT64_MAX, INT64_C(1)) != INT64_MAX ||
        flow_q16_add_sat_i64(INT64_MIN, INT64_C(-1)) != INT64_MIN ||
        flow_q16_sub_sat_i64(INT64_MAX, INT64_C(-1)) != INT64_MAX ||
        flow_q16_sub_sat_i64(INT64_MIN, INT64_C(1)) != INT64_MIN ||
        flow_q16_mul_sat_i64(INT64_MAX, INT64_MAX) != INT64_MAX ||
        flow_q16_mul_sat_i64(INT64_MIN, INT64_MIN) != INT64_MAX ||
        flow_q16_mul_sat_i64(INT64_MIN, INT64_MAX) != INT64_MIN ||
        flow_q16_mul_sat_i64(INT64_MIN, -one) != INT64_MAX ||
        flow_q16_mul_round_sat_i64(INT64_MIN, -one) != INT64_MAX ||
        flow_q16_div_sat_i64(INT64_C(0), INT64_C(0)) != INT64_C(0) ||
        flow_q16_div_sat_i64(one, INT64_C(0)) != INT64_MAX ||
        flow_q16_div_sat_i64(-one, INT64_C(0)) != INT64_MIN ||
        flow_q16_div_sat_i64(INT64_MIN, INT64_C(-1)) != INT64_MAX ||
        flow_q16_div_sat_i64(INT64_MAX, INT64_C(1)) != INT64_MAX ||
        flow_q16_div_round_sat_i64(INT64_C(0), INT64_C(0)) != INT64_C(0) ||
        flow_q16_div_round_sat_i64(one, INT64_C(0)) != INT64_MAX ||
        flow_q16_div_round_sat_i64(-one, INT64_C(0)) != INT64_MIN ||
        flow_q16_div_round_sat_i64(INT64_MIN, INT64_C(-1)) != INT64_MAX) {
        return 32;
    }

    /* Saturating 32-bit Q16.16 helpers. */
    if (flow_q16_mul_sat_i32(INT32_C(98304), INT32_C(98304)) != INT32_C(147456) ||
        flow_q16_mul_round_sat_i32(INT32_C(32768), INT32_C(1)) != INT32_C(1) ||
        flow_q16_mul_round_sat_i32(INT32_C(-32768), INT32_C(1)) != INT32_C(-1) ||
        flow_q16_mul_sat_i32(INT32_MAX, INT32_MAX) != INT32_MAX ||
        flow_q16_mul_sat_i32(INT32_MIN, INT32_MIN) != INT32_MAX ||
        flow_q16_mul_sat_i32(INT32_MIN, INT32_MAX) != INT32_MIN ||
        flow_q16_div_sat_i32(INT32_C(147456), INT32_C(98304)) != INT32_C(98304) ||
        flow_q16_div_round_sat_i32(INT32_C(1), INT32_C(131072)) != INT32_C(1) ||
        flow_q16_div_round_sat_i32(INT32_C(-1), INT32_C(131072)) != INT32_C(-1) ||
        flow_q16_div_sat_i32(INT32_C(0), INT32_C(0)) != INT32_C(0) ||
        flow_q16_div_sat_i32(INT32_C(65536), INT32_C(0)) != INT32_MAX ||
        flow_q16_div_sat_i32(INT32_C(-65536), INT32_C(0)) != INT32_MIN ||
        flow_q16_div_sat_i32(INT32_MIN, INT32_C(-1)) != INT32_MAX) {
        return 33;
    }

    /* Odd-symmetry sweep on Q16.16 mul/div rounding. */
    uint64_t st = UINT64_C(0x123456789ABCDEF0);
    for (uint32_t i = 0U; i < 2000U; ++i) {
        int64_t a = (int64_t)(rng_next(&st) & UINT64_C(0x0000FFFFFFFFFFFF)) -
                    INT64_C(0x0000800000000000);
        int64_t b = (int64_t)(rng_next(&st) & UINT64_C(0x00000000FFFFFFFF)) -
                    INT64_C(0x0000000080000000);
        if (b == INT64_C(0)) {
            b = INT64_C(1);
        }
        if (flow_q16_mul_round_sat_i64(-a, b) != -flow_q16_mul_round_sat_i64(a, b) ||
            flow_q16_mul_sat_i64(-a, b) != -flow_q16_mul_sat_i64(a, b) ||
            flow_q16_div_round_sat_i64(-a, b) != -flow_q16_div_round_sat_i64(a, b) ||
            flow_q16_div_sat_i64(-a, b) != -flow_q16_div_sat_i64(a, b)) {
            return 34;
        }
    }

    return 0;
}

int main(void) {
    int rc = check_udiv128_suite();
    if (rc != 0) {
        return rc;
    }
    rc = check_isqrt128_suite();
    if (rc != 0) {
        return rc;
    }
    rc = check_q16_suite();
    if (rc != 0) {
        return rc;
    }
    printf("  [FIXED128-RING0-TEST] udiv128 + isqrt128 + Q16.16 sat/round/sqrt PASS\n");
    return 0;
}
