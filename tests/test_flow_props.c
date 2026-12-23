#include "flow.h"
#include "searu.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static FLOW_ALIGN64 flow_cell g_prop_arena[4];

static uint64_t prop_rng_next(uint64_t *state) {
    uint64_t z = (*state += UINT64_C(0x9E3779B97F4A7C15));
    z = (z ^ (z >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27U)) * UINT64_C(0x94D049BB133111EB);
    return z ^ (z >> 31U);
}

static int64_t prop_range_i64(uint64_t *rng, int64_t lo, int64_t hi) {
    uint64_t span = (uint64_t)hi - (uint64_t)lo + UINT64_C(1);
    uint64_t r = prop_rng_next(rng);
    return (int64_t)((uint64_t)lo + (r % span));
}

static int64_t prop_q16_rand(uint64_t *rng) {
    uint64_t r = prop_rng_next(rng);
    uint64_t sel = r & UINT64_C(7);
    if (sel == UINT64_C(0)) {
        return INT64_C(0);
    }
    if (sel == UINT64_C(1)) {
        return (r & UINT64_C(8)) != UINT64_C(0) ? FLOW_MAX_Q16 : -FLOW_MAX_Q16;
    }
    if (sel == UINT64_C(2)) {
        return prop_range_i64(rng, INT64_C(-1024), INT64_C(1024));
    }
    if (sel == UINT64_C(3)) {
        return prop_range_i64(rng, -INT64_C(262144), INT64_C(262144));
    }
    return prop_range_i64(rng, -FLOW_MAX_Q16, FLOW_MAX_Q16);
}

static int test_isqrt_props(uint64_t *rng) {
    const uint32_t trials = 100000U;
    if (flow_isqrt_round_u128((flow_u128)0ULL) != UINT64_C(0)) {
        fprintf(stderr, "prop-isqrt: x=0 failed\n");
        return 1;
    }
    for (uint32_t i = 0U; i < trials; ++i) {
        flow_u128 x = (flow_u128)0ULL;
        uint32_t mode = i & 7U;
        if (mode == 0U) {
            x = (flow_u128)(prop_rng_next(rng) & UINT64_C(0x3FF));
        } else if (mode == 1U) {
            x = (flow_u128)(prop_rng_next(rng) & UINT64_C(0xFFFFFFFF));
        } else if (mode == 2U) {
            x = (flow_u128)prop_rng_next(rng);
        } else if (mode == 3U) {
            uint64_t hi = prop_rng_next(rng) & UINT64_C(0xFFFFFFFF);
            uint64_t lo = prop_rng_next(rng);
            x = ((flow_u128)hi << 64U) | (flow_u128)lo;
        } else if (mode == 4U) {
            uint64_t hi = prop_rng_next(rng) & UINT64_C(0x1FFFFFFFFFFFFFFF);
            uint64_t lo = prop_rng_next(rng);
            x = ((flow_u128)hi << 64U) | (flow_u128)lo;
        } else if (mode == 5U) {
            /* Knife-edge exact midpoint r*(r+1) and r*(r+1)+1 */
            uint32_t sh = 1U + (uint32_t)(prop_rng_next(rng) % 61U);
            uint64_t r = (prop_rng_next(rng) & ((UINT64_C(1) << sh) - UINT64_C(1))) |
                         (UINT64_C(1) << (sh - 1U));
            x = (flow_u128)r * (flow_u128)(r + UINT64_C(1)) + (flow_u128)(i & 1U);
        } else if (mode == 6U) {
            uint64_t r = (prop_rng_next(rng) & UINT64_C(0x1FFFFFFFFFFFFFFF));
            x = (flow_u128)r * (flow_u128)r + ((i & 1U) ? (flow_u128)r : (flow_u128)0ULL);
        } else {
            uint64_t hi = prop_rng_next(rng) & UINT64_C(0x0FFFFFFFFFFFFFFF);
            uint64_t lo = prop_rng_next(rng);
            x = ((flow_u128)hi << 64U) | (flow_u128)lo;
        }

        uint64_t q = flow_isqrt_round_u128(x);
        flow_u128 p = (flow_u128)q * (flow_u128)q;
        bool lo_ok = (q == UINT64_C(0)) || (x > (p - (flow_u128)q));
        bool hi_ok = (x <= (p + (flow_u128)q));
        if (!lo_ok || !hi_ok) {
            fprintf(stderr, "prop-isqrt: failed trial=%u q=%llu\n", i, (unsigned long long)q);
            return 1;
        }
    }
    return 0;
}

static int test_sym_div_props(uint64_t *rng) {
    const uint32_t trials = 100000U;
    /* Zero-denominator saturation check */
    if (flow_sym_div128_clamped((flow_i128)1, (flow_i128)0, FLOW_MAX_Q16) != FLOW_MAX_Q16 ||
        flow_sym_div128_clamped((flow_i128)-1, (flow_i128)0, FLOW_MAX_Q16) != -FLOW_MAX_Q16 ||
        flow_sym_div128_clamped((flow_i128)0, (flow_i128)0, FLOW_MAX_Q16) != FLOW_MAX_Q16) {
        fprintf(stderr, "prop-div: zero-den saturation failed\n");
        return 1;
    }

    for (uint32_t i = 0U; i < trials; ++i) {
        int64_t cap = prop_range_i64(rng, INT64_C(1), FLOW_MAX_Q16);
        uint32_t d_bits = 1U + (uint32_t)(prop_rng_next(rng) % 61U);
        uint64_t d_mask = (UINT64_C(1) << d_bits) - UINT64_C(1);
        uint64_t d = (prop_rng_next(rng) & d_mask) | UINT64_C(1);
        bool neg_d = (prop_rng_next(rng) & UINT64_C(1)) != UINT64_C(0);
        flow_i128 den = neg_d ? -(flow_i128)d : (flow_i128)d;

        flow_u128 anum = (flow_u128)0ULL;
        uint32_t mode = i & 3U;
        if (mode == 0U) {
            uint64_t q_near = prop_rng_next(rng) % ((uint64_t)cap + UINT64_C(4));
            uint64_t rem_pick = prop_rng_next(rng) % d;
            anum = (flow_u128)q_near * (flow_u128)d + (flow_u128)rem_pick;
        } else if (mode == 1U) {
            /* Exact half-way midpoint: (q + 0.5) * d when d is even */
            uint64_t q_near = prop_rng_next(rng) % (uint64_t)cap;
            anum = (flow_u128)q_near * (flow_u128)d + (flow_u128)(d >> 1U);
        } else if (mode == 2U) {
            uint64_t hi = prop_rng_next(rng) & UINT64_C(0x00FFFFFFFFFFFFFF);
            uint64_t lo = prop_rng_next(rng);
            anum = ((flow_u128)hi << 64U) | (flow_u128)lo;
        } else {
            anum = (flow_u128)(prop_rng_next(rng) & UINT64_C(0xFFFFFFFFFFFF));
        }

        /* Bound |num| < 2^120 */
        flow_u128 max_num = ((flow_u128)1ULL << 120U) - (flow_u128)1ULL;
        if (anum > max_num) {
            anum &= max_num;
        }
        bool neg_n = (prop_rng_next(rng) & UINT64_C(1)) != UINT64_C(0);
        flow_i128 num = neg_n ? -(flow_i128)anum : (flow_i128)anum;

        int64_t r0 = flow_sym_div128_clamped(num, den, cap);
        int64_t r_nn = flow_sym_div128_clamped(-num, den, cap);
        int64_t r_nd = flow_sym_div128_clamped(num, -den, cap);
        if (r_nn != -r0 || r_nd != -r0) {
            fprintf(stderr, "prop-div: odd symmetry failed trial=%u r0=%lld rnn=%lld rnd=%lld\n", i,
                    (long long)r0, (long long)r_nn, (long long)r_nd);
            return 1;
        }

        uint64_t q = flow_abs_i64(r0);
        if (q > (uint64_t)cap) {
            fprintf(stderr, "prop-div: cap violated trial=%u q=%llu cap=%lld\n", i,
                    (unsigned long long)q, (long long)cap);
            return 1;
        }

        flow_u128 qd = (flow_u128)q * (flow_u128)d;
        if (q < (uint64_t)cap) {
            bool ok = (anum >= qd) ? (((anum - qd) << 1U) < (flow_u128)d)
                                   : (((qd - anum) << 1U) <= (flow_u128)d);
            if (!ok) {
                fprintf(stderr, "prop-div: 0-ULP rounding failed trial=%u q=%llu d=%llu\n", i,
                        (unsigned long long)q, (unsigned long long)d);
                return 1;
            }
        } else {
            bool ok = (anum >= qd) || (((qd - anum) << 1U) <= (flow_u128)d);
            if (!ok) {
                fprintf(stderr, "prop-div: clamped rounding failed trial=%u q=%llu d=%llu\n", i,
                        (unsigned long long)q, (unsigned long long)d);
                return 1;
            }
        }
    }
    return 0;
}

static int test_sym_shr_props(uint64_t *rng) {
    static const uint32_t shifts[4] = {1U, 8U, 16U, 33U};
    const uint32_t trials = 50000U;
    flow_u128 lim128 = ((flow_u128)1ULL << 94U) - (flow_u128)1ULL;

    for (uint32_t i = 0U; i < trials; ++i) {
        uint32_t sh = shifts[i & 3U];
        uint64_t hi = prop_rng_next(rng) & UINT64_C(0x3FFFFFFF);
        uint64_t lo = prop_rng_next(rng);
        flow_u128 mag128 = (((flow_u128)hi << 64U) | (flow_u128)lo) & lim128;
        flow_i128 x =
            (prop_rng_next(rng) & UINT64_C(1)) != UINT64_C(0) ? -(flow_i128)mag128 : (flow_i128)mag128;
        if (flow_sym_shr_i128(-x, sh) != -flow_sym_shr_i128(x, sh)) {
            fprintf(stderr, "prop-shr128: odd symmetry failed trial=%u sh=%u\n", i, sh);
            return 1;
        }

        uint64_t mag64 = prop_rng_next(rng) & UINT64_C(0x3FFFFFFFFFFFFFFF);
        int64_t y = (prop_rng_next(rng) & UINT64_C(1)) != UINT64_C(0) ? -(int64_t)mag64 : (int64_t)mag64;
        if (flow_sym_shr_i64(-y, sh) != -flow_sym_shr_i64(y, sh)) {
            fprintf(stderr, "prop-shr64: odd symmetry failed trial=%u sh=%u\n", i, sh);
            return 1;
        }
    }
    return 0;
}

static flow_i128 prop_eval_g0_op(int64_t b0, int64_t b1, int64_t b2, int64_t x) {
    flow_i128 b0_q49 = flow_shl_i128((flow_i128)flow_shl_i64(b0, 16U), 17U);
    return b0_q49 + flow_shl_i128((flow_i128)(b1 * x), 17U) + (flow_i128)b2 * (flow_i128)(x * x);
}

static int test_flow_step_props(uint64_t *rng) {
    const uint32_t inv_trials = 50000U;
    uint32_t g1_zero_ties = 0U;

    for (uint32_t i = 0U; i < inv_trials; ++i) {
        int64_t b0 = prop_q16_rand(rng);
        int64_t b1 = prop_q16_rand(rng);
        int64_t b2 = prop_q16_rand(rng);
        if (b1 == INT64_C(0) && b2 == INT64_C(0)) {
            b1 = INT64_C(65536);
        }
        int64_t x = prop_q16_rand(rng);
        int64_t dt_max = prop_range_i64(rng, INT64_C(1), FLOW_MAX_Q16);
        int64_t b_exit = prop_q16_rand(rng);
        int64_t b_enter = prop_q16_rand(rng);
        if (b_enter < b_exit) {
            int64_t tmp = b_enter;
            b_enter = b_exit;
            b_exit = tmp;
        }
        uint64_t w3 = ((uint64_t)(uint32_t)(int32_t)b_exit << 32U) |
                      (uint64_t)(uint32_t)(int32_t)b_enter;
        uint64_t w4 = ((uint64_t)(uint32_t)(int32_t)dt_max << 32U);

        uint64_t st[8] = {0ULL, 0ULL, 0ULL, (uint64_t)x, 0ULL, 0ULL, 0ULL, 0ULL};
        uint64_t bd[8] = {(uint64_t)b0, (uint64_t)b1, (uint64_t)b2, w3, w4, 0ULL, 0ULL, 0ULL};
        uint64_t out[8];
        flow_step(out, st, bd);

        /* 1. Gauge Invariance: (b0, b1, b2) -> (-b0, -b1, -b2) */
        uint64_t bd_g[8] = {(uint64_t)(-b0), (uint64_t)(-b1), (uint64_t)(-b2), w3, w4, 0ULL, 0ULL,
                            0ULL};
        uint64_t out_g[8];
        flow_step(out_g, st, bd_g);
        if (out_g[3] != out[3] || out_g[4] != out[4] ||
            (out_g[6] & FLOW_STATUS_CONVERGED) != (out[6] & FLOW_STATUS_CONVERGED) ||
            (int64_t)out_g[0] != -(int64_t)out[0] || (int64_t)out_g[1] != -(int64_t)out[1] ||
            (int64_t)out_g[2] != -(int64_t)out[2]) {
            fprintf(stderr, "prop-step: gauge invariance failed trial=%u\n", i);
            return 1;
        }

        /* 2. Mirror Symmetry: x -> -x, b1 -> -b1 (skip exact G1 == 0 double-root tie) */
        int64_t g1_pre = flow_shl_i64(b1, 16U) + b2 * x;
        uint64_t st_m[8] = {0ULL, 0ULL, 0ULL, (uint64_t)(-x), 0ULL, 0ULL, 0ULL, 0ULL};
        uint64_t bd_m[8] = {(uint64_t)b0, (uint64_t)(-b1), (uint64_t)b2, w3, w4, 0ULL, 0ULL, 0ULL};
        uint64_t out_m[8];
        flow_step(out_m, st_m, bd_m);
        if (g1_pre != INT64_C(0)) {
            if ((int64_t)out_m[3] != -(int64_t)out[3] || out_m[4] != out[4] ||
                (int64_t)out_m[0] != (int64_t)out[0] || (int64_t)out_m[1] != -(int64_t)out[1] ||
                (int64_t)out_m[2] != (int64_t)out[2]) {
                fprintf(stderr, "prop-step: mirror symmetry failed trial=%u\n", i);
                return 1;
            }
        } else {
            g1_zero_ties++;
        }

        /* 3. Exact 128-bit Lyapunov Monotonicity: |G0(x_post)| <= |G0(x_pre)| */
        flow_i128 g0_pre = prop_eval_g0_op(b0, b1, b2, x);
        flow_i128 g0_post = prop_eval_g0_op(b0, b1, b2, (int64_t)out[3]);
        if (flow_abs_i128(g0_post) > flow_abs_i128(g0_pre)) {
            fprintf(stderr, "prop-step: Lyapunov monotonicity violated trial=%u\n", i);
            return 1;
        }
        if (g1_pre == INT64_C(0)) {
            flow_i128 g0_m_pre = prop_eval_g0_op(b0, -b1, b2, -x);
            flow_i128 g0_m_post = prop_eval_g0_op(b0, -b1, b2, (int64_t)out_m[3]);
            if (flow_abs_i128(g0_m_post) > flow_abs_i128(g0_m_pre)) {
                fprintf(stderr, "prop-step: tie Lyapunov violated trial=%u\n", i);
                return 1;
            }
        }
    }

    /* 4. Total Boundedness under Arbitrary 64-bit Fuzz Inputs (incl. INT64_MIN/MAX) */
    const uint32_t fuzz_trials = 20000U;
    for (uint32_t i = 0U; i < fuzz_trials; ++i) {
        uint64_t st[8];
        uint64_t bd[8];
        for (uint32_t w = 0U; w < 8U; ++w) {
            uint64_t r = prop_rng_next(rng);
            if ((i & 31U) == 0U && w < 4U) {
                st[w] = (r & UINT64_C(1)) != UINT64_C(0) ? UINT64_C(0x8000000000000000)
                                                         : UINT64_C(0x7FFFFFFFFFFFFFFF);
                bd[w] = (r & UINT64_C(2)) != UINT64_C(0) ? UINT64_C(0x8000000000000000)
                                                         : UINT64_C(0x7FFFFFFFFFFFFFFF);
            } else {
                st[w] = r;
                bd[w] = prop_rng_next(rng);
            }
        }
        uint64_t out[8];
        flow_step(out, st, bd);

        int64_t xp = (int64_t)out[3];
        int64_t x_in = flow_clamp_sym((int64_t)st[3], FLOW_MAX_Q16);
        uint64_t exp_ep = ((st[6] >> 32U) + UINT64_C(1)) & UINT64_C(0xFFFFFFFF);
        if (flow_abs_i64(xp) > (uint64_t)FLOW_MAX_Q16 || out[4] != flow_abs_i64(xp - x_in) ||
            (out[6] >> 32U) != exp_ep) {
            fprintf(stderr, "prop-step: fuzz boundedness violated trial=%u\n", i);
            return 1;
        }
    }
    (void)g1_zero_ties;
    return 0;
}

static int test_arena_swap_and_seqlock(void) {
    const uint64_t cap_mask = UINT64_C(3);
    uint64_t valid_bd[8] = {
        UINT64_C(0),
        (uint64_t)FLOW_Q16_ONE,
        UINT64_C(0),
        ((uint64_t)(uint32_t)(int32_t)(-10 * FLOW_Q16_ONE) << 32U) |
            (uint64_t)(uint32_t)(int32_t)(10 * FLOW_Q16_ONE),
        ((uint64_t)(uint32_t)(int32_t)FLOW_Q16_ONE << 32U),
        (UINT64_C(1) << 24U) | (UINT64_C(2) << 16U),
        UINT64_C(0),
        UINT64_C(0),
    };
    flow_arena_publish_bound(g_prop_arena, UINT64_C(0), cap_mask, 5U, valid_bd);

    /* Reject stale epoch */
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 5U, valid_bd) ||
        flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 4U, valid_bd)) {
        fprintf(stderr, "prop-arena: stale epoch accepted\n");
        return 1;
    }

    /* Reject dt_max <= 0 */
    uint64_t bad[8];
    for (uint32_t w = 0U; w < 8U; ++w) {
        bad[w] = valid_bd[w];
    }
    bad[4] = UINT64_C(0);
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 6U, bad)) {
        fprintf(stderr, "prop-arena: dt_max <= 0 accepted\n");
        return 1;
    }

    /* Reject b_exit > b_enter */
    for (uint32_t w = 0U; w < 8U; ++w) {
        bad[w] = valid_bd[w];
    }
    bad[3] = ((uint64_t)(uint32_t)(int32_t)(5 * FLOW_Q16_ONE) << 32U) |
             (uint64_t)(uint32_t)(int32_t)(-5 * FLOW_Q16_ONE);
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 6U, bad)) {
        fprintf(stderr, "prop-arena: b_exit > b_enter accepted\n");
        return 1;
    }

    /* Reject next_lo > cap_mask and next_hi > cap_mask */
    for (uint32_t w = 0U; w < 8U; ++w) {
        bad[w] = valid_bd[w];
    }
    bad[5] = (UINT64_C(4) << 24U) | (UINT64_C(0) << 16U);
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 6U, bad)) {
        fprintf(stderr, "prop-arena: next_lo > cap_mask accepted\n");
        return 1;
    }
    bad[5] = (UINT64_C(0) << 24U) | (UINT64_C(4) << 16U);
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 6U, bad)) {
        fprintf(stderr, "prop-arena: next_hi > cap_mask accepted\n");
        return 1;
    }

    /* Valid upgrade must succeed */
    if (!flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 6U, valid_bd)) {
        fprintf(stderr, "prop-arena: valid swap rejected\n");
        return 1;
    }

    /* Inject FLOW_SWAP_LOCK_TAG -> try_swap must reject & flow_step_atlas must hold cleanly */
    g_prop_arena[0][6] = (UINT64_C(6) << 32U) | (uint64_t)FLOW_SWAP_LOCK_TAG;
    if (flow_arena_try_swap(g_prop_arena, UINT64_C(0), cap_mask, 7U, valid_bd)) {
        fprintf(stderr, "prop-arena: swap accepted while locked\n");
        return 1;
    }
    uint64_t st[8] = {
        (uint64_t)INT64_C(12345),
        (uint64_t)INT64_C(-6789),
        (uint64_t)INT64_C(42),
        (uint64_t)INT64_C(99999),
        UINT64_C(77),
        UINT64_C(0x1234),
        UINT64_C(9) << 32U,
        UINT64_C(0xAA55),
    };
    uint64_t out[8];
    flow_step_atlas(out, st, (const flow_cell *)g_prop_arena, cap_mask, INT64_C(555), 0xFFFFU);
    if (out[4] != UINT64_C(0) || out[3] != st[3] || out[0] != st[0] || out[1] != st[1] ||
        out[2] != st[2] || (out[5] & UINT64_C(0xFFFF)) != UINT64_C(0x1234)) {
        fprintf(stderr, "prop-arena: seqlock hold corrupted state\n");
        return 1;
    }
    return 0;
}

static int test_searu_kan_pin_props(uint64_t *rng) {
    const uint32_t trials = 50000U;
    for (uint32_t i = 0U; i < trials; ++i) {
        uint64_t in_eng[8];
        uint64_t pin[4];
        uint64_t frust[4];
        for (uint32_t w = 0U; w < 4U; ++w) {
            in_eng[w] = prop_rng_next(rng);
            pin[w] = prop_rng_next(rng);
            frust[w] = prop_rng_next(rng);
        }
        uint64_t chaos = SEARU_CHAOS_MIN_Q8 +
                         (prop_rng_next(rng) % (SEARU_CHAOS_MAX_Q8 - SEARU_CHAOS_MIN_Q8 + 1U));
        in_eng[4] = prop_rng_next(rng);
        in_eng[5] = chaos;
        in_eng[6] = prop_rng_next(rng) | UINT64_C(1);
        in_eng[7] = prop_rng_next(rng);

        uint64_t out_a[8];
        uint64_t out_b[8];
        uint64_t swan_a = searu_ring0_step_1bit(out_a, in_eng, pin, frust);
        uint64_t swan_b = searu_ring0_step_1bit(out_b, in_eng, pin, frust);
        if (swan_a != swan_b) {
            fprintf(stderr, "prop-searu: non-deterministic swan flag trial=%u\n", i);
            return 1;
        }
        for (uint32_t w = 0U; w < 8U; ++w) {
            if (out_a[w] != out_b[w]) {
                fprintf(stderr, "prop-searu: non-deterministic replay trial=%u w=%u\n", i, w);
                return 1;
            }
        }
        for (uint32_t w = 0U; w < 4U; ++w) {
            if ((out_a[w] & pin[w]) != (in_eng[w] & pin[w])) {
                fprintf(stderr, "prop-searu: random kan_pin violated trial=%u w=%u\n", i, w);
                return 1;
            }
        }
    }
    return 0;
}

int main(void) {
    uint64_t rng = UINT64_C(0xF100CAFE20261223);
    if (test_isqrt_props(&rng) != 0 || test_sym_div_props(&rng) != 0 ||
        test_sym_shr_props(&rng) != 0 || test_flow_step_props(&rng) != 0 ||
        test_arena_swap_and_seqlock() != 0 || test_searu_kan_pin_props(&rng) != 0) {
        return 1;
    }
    printf("[PASS] FLOW/SEARU Algebraic Property Gate:\n");
    printf("  1. isqrt_round_u128 (0-ULP [0,2^125))    : 100000/100000 PASS\n");
    printf("  2. sym_div128_clamped (0-ULP + odd sym)  : 100000/100000 PASS\n");
    printf("  3. sym_shr_{i128,i64} (odd symmetry)     : 50000/50000 PASS\n");
    printf("  4. flow_step (gauge/mirror/Lyapunov/fuzz): 50000 inv + 20000 fuzz PASS\n");
    printf("  5. arena @swap reject + seqlock hold     : 7/7 fail-closed PASS\n");
    printf("  6. searu_ring0 random kan_pin + replay   : 50000/50000 PASS\n");
    return 0;
}
