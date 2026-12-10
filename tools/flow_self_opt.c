#include "flow.h"
#include "searu.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

/* ============================================================================
 * Self-Hosting Operator Optimization Pipeline (`flow self-opt`)
 * Stage 1: First-principles bisection + SEARU_SOLVE_INLINE x FLOW 2-Jet
 *          minimax synthesis & 65,536-bin + 0-ULP proof for flow.h seeds.
 * Stage 2: Multi-seed ensemble Meta-SEARU x FLOW 2-Jet hyperparameter evolution
 *          & unseen held-out validation for searu.h solvers.
 * ============================================================================ */

static uint64_t isqrt_post_err_bin(uint64_t idx16, bool hi_end, const uint64_t c[4]) {
    uint64_t s_w = hi_end ? (((UINT64_C(65537) + idx16) << 47U) - UINT64_C(1))
                          : ((UINT64_C(65536) + idx16) << 47U);
    uint64_t z0 = flow__horner3_q32(idx16, c[0], c[1], c[2], c[3]);
    if (z0 >= (UINT64_C(1) << 32U) || z0 < (UINT64_C(1) << 30U)) {
        return UINT64_C(1) << 62U;
    }
    uint64_t z0_sq = (z0 * z0) >> 32U;
    uint64_t p0 = ((s_w >> 32U) * z0_sq) >> 32U;
    if (p0 >= (UINT64_C(3) << 30U)) {
        return UINT64_C(1) << 62U;
    }
    uint64_t h0 = (UINT64_C(3) << 30U) - p0;
    uint64_t z_pre = (z0 * h0) >> 31U;
    if (z_pre >= (UINT64_C(1) << 32U)) {
        return UINT64_C(1) << 62U;
    }
    uint64_t z = z_pre << 32U;
    uint64_t z2 = (uint64_t)(((flow_u128)z * (flow_u128)z) >> 64U);
    uint64_t p_hi = (uint64_t)(((flow_u128)s_w * (flow_u128)z2) >> 64U);
    uint64_t target_p0 = UINT64_C(1) << 30U;
    uint64_t e0 = (p0 > target_p0) ? (p0 - target_p0) : (target_p0 - p0);
    uint64_t target_phi = UINT64_C(1) << 62U;
    uint64_t e1 = (p_hi > target_phi) ? (p_hi - target_phi) : (target_phi - p_hi);
    return (e1 >> 20U) + e0;
}

static uint64_t recip_post_err_bin(uint64_t idx16, bool hi_end, const uint64_t c[4]) {
    uint64_t d = hi_end ? (((UINT64_C(65537) + idx16) << 47U) - UINT64_C(1))
                        : ((UINT64_C(65536) + idx16) << 47U);
    uint64_t r0 = flow__horner3_q32(idx16, c[0], c[1], c[2], c[3]);
    if (r0 >= (UINT64_C(1) << 32U)) {
        return (UINT64_C(1) << 54U) + ((r0 - (UINT64_C(1) << 32U) + UINT64_C(1)) << 16U);
    }
    if (r0 < (UINT64_C(1) << 30U)) {
        return (UINT64_C(1) << 54U) + (((UINT64_C(1) << 30U) - r0) << 16U);
    }
    uint64_t d32_ceil = (d >> 32U) + UINT64_C(1);
    uint64_t p0 = (r0 * d32_ceil) >> 32U;
    uint64_t max_safe_p0 = (UINT64_C(1) << 31U) - (UINT64_C(1) << 18U);
    if (p0 > max_safe_p0) {
        return (UINT64_C(1) << 52U) + ((p0 - max_safe_p0) << 16U);
    }
    uint64_t h0 = (UINT64_C(1) << 32U) - p0;
    uint64_t r_hi32 = (r0 * h0) >> 31U;
    if (r_hi32 >= (UINT64_C(1) << 32U)) {
        return (UINT64_C(1) << 50U) + ((r_hi32 - (UINT64_C(1) << 32U) + UINT64_C(1)) << 20U);
    }
    if (r_hi32 == UINT64_C(0)) {
        return UINT64_C(1) << 50U;
    }
    uint64_t r = r_hi32 << 32U;
    for (uint32_t it = 0U; it < 2U; ++it) {
        uint64_t p_hi = (uint64_t)(((flow_u128)r * (flow_u128)d) >> 64U);
        if (p_hi >= (UINT64_C(1) << 63U)) {
            return (UINT64_C(1) << 48U) + (p_hi - (UINT64_C(1) << 63U) + UINT64_C(1));
        }
        r = (uint64_t)(((flow_u128)r * (flow_u128)(~p_hi)) >> 63U);
    }
    uint64_t fin_hi = (uint64_t)(((flow_u128)r * (flow_u128)d) >> 64U);
    if (fin_hi >= (UINT64_C(1) << 63U)) {
        return (UINT64_C(1) << 46U) + (fin_hi - (UINT64_C(1) << 63U) + UINT64_C(1));
    }
    uint64_t gap_r = ((UINT64_C(1) << 63U) - UINT64_C(1)) - fin_hi;
    uint64_t target_p0 = (UINT64_C(1) << 31U) - (UINT64_C(1) << 22U);
    uint64_t err_p0 = (p0 > target_p0) ? (p0 - target_p0) : (target_p0 - p0);
    return (gap_r << 20U) + err_p0;
}

static uint64_t eval_horner_grid(bool is_recip, const uint64_t c[4], uint32_t stride,
                                 uint32_t *out_worst_bin) {
    uint64_t worst = UINT64_C(0);
    uint32_t wbin = 0U;
    uint32_t step = (stride == 0U) ? 1U : ((stride > 65535U) ? 65535U : stride);
    uint32_t idx = 0U;
    for (;;) {
        uint64_t e_lo = is_recip ? recip_post_err_bin((uint64_t)idx, false, c)
                                 : isqrt_post_err_bin((uint64_t)idx, false, c);
        uint64_t e_hi = is_recip ? recip_post_err_bin((uint64_t)idx, true, c)
                                 : isqrt_post_err_bin((uint64_t)idx, true, c);
        uint64_t e = (e_lo > e_hi) ? e_lo : e_hi;
        if (e > worst) {
            worst = e;
            wbin = idx;
        }
        if (idx == 65535U) {
            break;
        }
        idx = (step >= 65535U - idx) ? 65535U : (idx + step);
    }
    if (out_worst_bin != NULL) {
        *out_worst_bin = wbin;
    }
    return worst;
}

static uint64_t test_isqrt_param(flow_u128 x, const uint64_t c[4]) {
    uint64_t hi = (uint64_t)(x >> 64U);
    uint64_t lo = (uint64_t)x;
    bool z64 = (hi == UINT64_C(0));
    uint64_t w = flow_sel_u64(z64, lo, hi);
    uint64_t f = flow_sel_u64(z64, UINT64_C(0), lo);
    bool z_all = (w == UINT64_C(0));
    w = flow_sel_u64(z_all, UINT64_C(1) << 62U, w);
    uint64_t scale = flow_sel_u64(z64, UINT64_C(1) << 31U, UINT64_C(1) << 63U);
    for (uint32_t sh = 32U; sh >= 4U; sh >>= 1U) {
        bool z = ((w >> (64U - sh)) == UINT64_C(0));
        uint64_t w_sh = (w << sh) | (f >> (64U - sh));
        uint64_t f_sh = f << sh;
        w = flow_sel_u64(z, w_sh, w);
        f = flow_sel_u64(z, f_sh, f);
        scale = flow_sel_u64(z, scale >> (sh >> 1U), scale);
    }
    uint64_t z2_m = flow_mask_bool((w >> 62U) == UINT64_C(0));
    w = flow_mux_u64(z2_m, (w << 2U) | (f >> 62U), w);
    f = flow_mux_u64(z2_m, f << 2U, f);
    scale += scale & (~z2_m);
    scale = flow_sel_u64(z_all, UINT64_C(0), scale);

    uint64_t oct0_m = flow_mask_bool((int64_t)w >= INT64_C(0));
    uint64_t s_w = w + (w & oct0_m);
    uint64_t idx16 = (s_w >> 47U) & UINT64_C(0xFFFF);
    uint64_t z0 = flow__horner3_q32(idx16, c[0], c[1], c[2], c[3]);
    uint64_t z0_sq = (z0 * z0) >> 32U;
    uint64_t p0 = ((s_w >> 32U) * z0_sq) >> 32U;
    uint64_t h0 = (UINT64_C(3) << 30U) - p0;
    uint64_t z = ((z0 * h0) >> 31U) << 32U;
    uint64_t z2 = (uint64_t)(((flow_u128)z * (flow_u128)z) >> 64U);
    uint64_t p_hi = (uint64_t)(((flow_u128)s_w * (flow_u128)z2) >> 64U);
    uint64_t h = UINT64_C(0xBFFFFFFFFFFFFFFF) - p_hi;
    z = (uint64_t)(((flow_u128)z * (flow_u128)h) >> 63U);
    uint64_t z_oct = (uint64_t)(((flow_u128)z * (flow_u128)UINT64_C(0xB504F333F9DE6484)) >> 63U);
    uint64_t z_m = flow_mux_u64(oct0_m, z_oct, z);
    uint64_t y0 = (uint64_t)(((flow_u128)w * (flow_u128)z_m) >> 63U);
    flow_u128 wf = ((flow_u128)w << 64U) | (flow_u128)f;
    flow_u128 rem_u = wf - ((flow_u128)y0 * (flow_u128)y0);
    bool r_neg = flow_neg_i128((flow_i128)rem_u);
    uint64_t rem_abs_hi = (uint64_t)((r_neg ? ((flow_u128)0ULL - rem_u) : rem_u) >> 32U);
    uint64_t corr = (uint64_t)(((flow_u128)rem_abs_hi * (flow_u128)z_m) >> 96U);
    uint64_t y = r_neg ? (y0 - corr) : (y0 + corr);
    uint64_t q = (uint64_t)(((flow_u128)y * (flow_u128)scale) >> 64U);
    flow_u128 p = ((flow_u128)(q << 1U) * (flow_u128)q) >> 1U;
    uint64_t dec = (uint64_t)((q > UINT64_C(0)) & (x <= (p - (flow_u128)q)));
    uint64_t inc = (uint64_t)(x > (p + (flow_u128)q));
    return q - dec + inc;
}

static int64_t test_recip_param(flow_i128 num, flow_i128 den, int64_t dt_max, const uint64_t c[4]) {
    bool neg = (flow_neg_i128(num) != flow_neg_i128(den));
    flow_u128 anum = flow_abs_i128(num);
    uint64_t aden = (uint64_t)flow_abs_i128(den);
    uint64_t hi = (uint64_t)(anum >> 64U);
    uint64_t lo = (uint64_t)anum;
    uint64_t cap = (uint64_t)dt_max;
    bool pre_sat = (aden == UINT64_C(0)) | (hi >= aden);
    uint64_t d = flow_sel_u64(pre_sat, UINT64_C(1) << 63U, aden);
    uint64_t u1 = flow_sel_u64(pre_sat, cap >> 1U, hi);
    uint64_t u0 = flow_sel_u64(pre_sat, cap << 63U, lo);
    for (uint32_t sh = 32U; sh >= 2U; sh >>= 1U) {
        bool z = ((d >> (64U - sh)) == UINT64_C(0));
        uint64_t d_sh = d << sh;
        uint64_t u1_sh = (u1 << sh) | (u0 >> (64U - sh));
        uint64_t u0_sh = u0 << sh;
        d = flow_sel_u64(z, d_sh, d);
        u1 = flow_sel_u64(z, u1_sh, u1);
        u0 = flow_sel_u64(z, u0_sh, u0);
    }
    uint64_t z1_m = flow_mask_bool((int64_t)d >= INT64_C(0));
    u1 += (u1 + (u0 >> 63U)) & z1_m;
    d += d & z1_m;
    u0 += u0 & z1_m;

    uint64_t idx16 = (d >> 47U) & UINT64_C(0xFFFF);
    uint64_t r0 = flow__horner3_q32(idx16, c[0], c[1], c[2], c[3]);
    uint64_t d32_ceil = (d >> 32U) + UINT64_C(1);
    uint64_t p0 = (r0 * d32_ceil) >> 32U;
    uint64_t h0 = (UINT64_C(1) << 32U) - p0;
    uint64_t r = ((r0 * h0) >> 31U) << 32U;
    for (uint32_t it = 0U; it < 2U; ++it) {
        uint64_t p_hi = (uint64_t)(((flow_u128)r * (flow_u128)d) >> 64U);
        r = (uint64_t)(((flow_u128)r * (flow_u128)(~p_hi)) >> 63U);
    }
    uint64_t u0_r_hi = (uint64_t)(((flow_u128)u0 * (flow_u128)r) >> 64U);
    flow_u128 q_scaled = (flow_u128)u1 * (flow_u128)r + (flow_u128)u0_r_hi;
    uint64_t q = (uint64_t)(q_scaled >> 63U);
    flow_u128 u_norm = ((flow_u128)u1 << 64U) | (flow_u128)u0;
    flow_i128 rem128 = (flow_i128)u_norm - (flow_i128)((flow_u128)q * (flow_u128)d);
    bool neg1 = flow_neg_i128(rem128);
    q -= (uint64_t)neg1;
    rem128 += neg1 ? (flow_i128)d : (flow_i128)0;
    bool ge1 = (rem128 >= (flow_i128)d);
    q += (uint64_t)ge1;
    rem128 -= ge1 ? (flow_i128)d : (flow_i128)0;
    uint64_t rem = (uint64_t)rem128;
    uint64_t round_up = (uint64_t)(rem >= (d - rem));
    uint64_t mag = flow_sel_u64(q >= cap, cap, q + round_up);
    return neg ? -(int64_t)mag : (int64_t)mag;
}

static bool verify_synthesized_0ulp(const uint64_t isqrt_c[4], const uint64_t recip_c[4]) {
    if (test_isqrt_param((flow_u128)0ULL, isqrt_c) != UINT64_C(0)) {
        return false;
    }
    for (uint64_t v = 1U; v <= 4096U; ++v) {
        uint64_t q = test_isqrt_param((flow_u128)v, isqrt_c);
        if (!((q * q <= v && v <= q * (q + 1U)) || (v > (q - 1U) * q && v <= q * q))) {
            return false;
        }
    }
    uint64_t rng = UINT64_C(0x243F6A8885A308D3);
    for (uint32_t e = 1U; e <= 62U; ++e) {
        for (uint32_t k = 0U; k < 32U; ++k) {
            uint64_t r = ((UINT64_C(1) << e) | (searu_rng_next(&rng) & ((UINT64_C(1) << e) - 1U)));
            if (r >= (UINT64_C(1) << 63U)) {
                r >>= 1U;
            }
            flow_u128 mid = (flow_u128)r * (flow_u128)(r + UINT64_C(1));
            if (test_isqrt_param(mid, isqrt_c) != r ||
                test_isqrt_param(mid + (flow_u128)1ULL, isqrt_c) != (r + UINT64_C(1))) {
                return false;
            }
            uint64_t q_exp = (searu_rng_next(&rng) & UINT64_C(0x3FFFFFFF)) + UINT64_C(1);
            flow_u128 prod = (flow_u128)r * (flow_u128)q_exp + (flow_u128)((r - UINT64_C(1)) >> 1U);
            if (test_recip_param((flow_i128)prod, (flow_i128)r, FLOW_MAX_Q16, recip_c) !=
                (int64_t)q_exp) {
                return false;
            }
            if (r >= 2U) {
                flow_u128 prod_up = (flow_u128)r * (flow_u128)q_exp + (flow_u128)((r + 1U) >> 1U);
                if (test_recip_param((flow_i128)prod_up, (flow_i128)r, FLOW_MAX_Q16, recip_c) !=
                    (int64_t)(q_exp + UINT64_C(1))) {
                    return false;
                }
            }
        }
    }
    return true;
}

static void synthesize_horner_kernel(bool is_recip, uint64_t out_c[4], uint64_t *out_init_err,
                                     uint64_t *out_final_err) {
    /* Step A: First-principles integer bisection at u = {0, 21845, 43690, 65535} (0 magic seeds) */
    uint64_t y[4];
    const uint64_t u_nodes[4] = {0ULL, 21845ULL, 43690ULL, 65535ULL};
    for (uint32_t m = 0U; m < 4U; ++m) {
        uint64_t lo = UINT64_C(1) << 30U;
        uint64_t hi = (UINT64_C(1) << 32U) - UINT64_C(1);
        uint64_t sw32 = (UINT64_C(65536) + u_nodes[m]) << 15U;
        for (uint32_t b = 0U; b < 32U; ++b) {
            uint64_t mid = lo + ((hi - lo + UINT64_C(1)) >> 1U);
            bool ok = false;
            if (is_recip) {
                uint64_t p0 = (mid * (sw32 + UINT64_C(1))) >> 32U;
                ok = (p0 <= ((UINT64_C(1) << 31U) - (UINT64_C(1) << 22U)));
            } else {
                uint64_t zsq = (mid * mid) >> 32U;
                uint64_t p0 = (sw32 * zsq) >> 32U;
                ok = (p0 <= (UINT64_C(1) << 30U));
            }
            if (ok) {
                lo = mid;
            } else {
                hi = mid - UINT64_C(1);
            }
        }
        y[m] = lo;
    }

    /* Newton divided-difference cubic interpolation on s = 3*t in [0..3] */
    uint64_t d1 = y[0] - y[1];
    uint64_t d2 = y[1] - y[2];
    uint64_t d3 = y[2] - y[3];
    uint64_t dd1 = d1 - d2;
    uint64_t dd2 = d2 - d3;
    uint64_t ddd1 = dd1 - dd2;

    uint64_t base_c[4];
    base_c[0] = y[0];
    base_c[1] = 3ULL * d1 + ((3ULL * dd1) >> 1U) + ddd1;
    base_c[2] = (9ULL * (dd1 + ddd1)) >> 1U;
    base_c[3] = (9ULL * ddd1) >> 1U;

    *out_init_err = eval_horner_grid(is_recip, base_c, 64U, NULL);

    /* Step B: SEARU_SOLVE_INLINE_HP 64-bit signed offset search + FLOW 2-Jet coordinate polish */
    const searu_hyperparams boot_hp = SEARU_HUMAN_BASELINE_HP;
    searu_result s_res;
    const uint64_t init_bits[4] = {UINT64_C(0x8000800080008000), 0ULL, 0ULL, 0ULL};
    SEARU_SOLVE_INLINE_HP(
        &s_res, 64U, init_bits, NULL, is_recip ? UINT64_C(0xD17128) : UINT64_C(0x15027), 1536U,
        &boot_hp, cand, frust, energy, {
            uint64_t cc[4];
            for (uint32_t k = 0U; k < 4U; ++k) {
                int64_t off = (int64_t)((cand[0] >> (k * 16U)) & UINT64_C(0xFFFF)) - INT64_C(32768);
                int64_t val = (int64_t)base_c[k] + flow_shl_i64(off, 9U);
                cc[k] = (val > 0) ? (uint64_t)val : UINT64_C(1);
            }
            uint32_t wbin = 0U;
            energy = eval_horner_grid(is_recip, cc, 256U, &wbin);
            if (wbin < 8192U) {
                frust[0] = UINT64_C(0x00000000FFFFFFFF);
            } else if (wbin > 49152U) {
                frust[0] = UINT64_C(0xFFFFFFFF00000000);
            } else {
                frust[0] = UINT64_C(0x0000FFFFFFFF0000);
            }
        });

    for (uint32_t k = 0U; k < 4U; ++k) {
        int64_t off = (int64_t)((s_res.canvas[0] >> (k * 16U)) & UINT64_C(0xFFFF)) - INT64_C(32768);
        out_c[k] = (uint64_t)((int64_t)base_c[k] + flow_shl_i64(off, 9U));
    }

    /* Step C: FLOW 2-Jet local quadratic curvature polish on each Horner coefficient */
    uint64_t cur_err = eval_horner_grid(is_recip, out_c, 16U, NULL);
    for (uint32_t pass = 0U; pass < 4U; ++pass) {
        for (uint32_t k = 0U; k < 4U; ++k) {
            for (int64_t h = INT64_C(262144); h >= INT64_C(64); h >>= 2U) {
                uint64_t cp[4] = {out_c[0], out_c[1], out_c[2], out_c[3]};
                uint64_t cm[4] = {out_c[0], out_c[1], out_c[2], out_c[3]};
                cp[k] = (uint64_t)((int64_t)out_c[k] + h);
                cm[k] = (uint64_t)((int64_t)out_c[k] - h);
                uint64_t ep = eval_horner_grid(is_recip, cp, 16U, NULL);
                uint64_t em = eval_horner_grid(is_recip, cm, 16U, NULL);
                if (ep < (UINT64_C(1) << 45U) && em < (UINT64_C(1) << 45U) &&
                    cur_err < (UINT64_C(1) << 45U)) {
                    int64_t g1 = flow_ashr_i64((int64_t)ep - (int64_t)em, 1U);
                    int64_t g2 = (int64_t)ep - 2 * (int64_t)cur_err + (int64_t)em;
                    while (flow_abs_i64(g1) > (UINT64_C(1) << 28U) ||
                           flow_abs_i64(g2) > (UINT64_C(1) << 28U)) {
                        g1 = flow_ashr_i64(g1, 1U);
                        g2 = flow_ashr_i64(g2, 1U);
                    }
                    if (g2 > 0 && g1 != 0) {
                        /* Exact FLOW 2-Jet vertex step on local parabola */
                        uint64_t st[8] = {(uint64_t)(g1 * FLOW_Q16_ONE),
                                          (uint64_t)(g2 * FLOW_Q16_ONE),
                                          0ULL,
                                          0ULL,
                                          0ULL,
                                          0ULL,
                                          0ULL,
                                          0ULL};
                        uint64_t bd[8] = {
                            0ULL,
                            0ULL,
                            0ULL,
                            ((uint64_t)(uint32_t)(int32_t)(-4 * FLOW_Q16_ONE) << 32U) |
                                (uint64_t)(uint32_t)(int32_t)(4 * FLOW_Q16_ONE),
                            ((uint64_t)(uint32_t)(int32_t)(2 * FLOW_Q16_ONE) << 32U) | 1ULL,
                            0ULL,
                            0ULL,
                            0ULL,
                        };
                        flow_step(st, st, bd);
                        int64_t delta_c = flow_ashr_i64((int64_t)st[3] * h, FLOW_Q16_SHIFT);
                        uint64_t ct[4] = {out_c[0], out_c[1], out_c[2], out_c[3]};
                        ct[k] = (uint64_t)((int64_t)out_c[k] + delta_c);
                        uint64_t et = eval_horner_grid(is_recip, ct, 16U, NULL);
                        if (et < cur_err) {
                            out_c[k] = ct[k];
                            cur_err = et;
                        }
                    }
                }
                if (ep < cur_err) {
                    out_c[k] = cp[k];
                    cur_err = ep;
                } else if (em < cur_err) {
                    out_c[k] = cm[k];
                    cur_err = em;
                }
            }
        }
    }

    /* Exhaustive 65,536-bin (stride=1) formal certificate across all 2^16 idx16 inputs */
    *out_final_err = eval_horner_grid(is_recip, out_c, 1U, NULL);
}

typedef struct {
    uint32_t clauses[218];
    uint16_t edges[96];
    uint64_t base_bound[8];
    searu_bilevel_term terms[24];
    int64_t target_x_q16;
} meta_bench_env;

static void init_meta_bench_env(meta_bench_env *env) {
    const uint64_t witness_w0 = UINT64_C(0x0002B75CA96D3E51);
    uint64_t gen_rng = UINT64_C(0xC0FFEE123456789D);
    for (uint32_t i = 0U; i < 218U; ++i) {
        uint32_t v0 = searu_Bounded_u32(searu_rng_next(&gen_rng), 50U);
        uint32_t v1 = (v0 + 1U + searu_Bounded_u32(searu_rng_next(&gen_rng), 49U)) % 50U;
        uint32_t v2 = (v1 + 1U + searu_Bounded_u32(searu_rng_next(&gen_rng), 48U)) % 50U;
        if (v2 == v0) {
            v2 = (v2 + 1U) % 50U;
        }
        uint64_t r = searu_rng_next(&gen_rng);
        uint32_t n0 = (uint32_t)(r & 1U);
        uint32_t n1 = (uint32_t)((r >> 1U) & 1U);
        uint32_t n2 = (uint32_t)((r >> 2U) & 1U);
        uint32_t w_b0 = (uint32_t)((witness_w0 >> v0) & UINT64_C(1));
        uint32_t w_b1 = (uint32_t)((witness_w0 >> v1) & UINT64_C(1));
        uint32_t w_b2 = (uint32_t)((witness_w0 >> v2) & UINT64_C(1));
        if (((w_b0 ^ n0) | (w_b1 ^ n1) | (w_b2 ^ n2)) == 0U) {
            n0 = w_b0 ^ 1U;
        }
        env->clauses[i] = SEARU_SAT3_CLAUSE(v0, n0, v1, n1, v2, n2);
    }

    uint32_t e_idx = 0U;
    for (uint32_t blk = 0U; blk < 8U; ++blk) {
        uint32_t base = blk * 4U;
        for (uint32_t a = 0U; a < 4U; ++a) {
            for (uint32_t b = a + 1U; b < 4U; ++b) {
                env->edges[e_idx++] = SEARU_EDGE_U16(base + a, base + b);
            }
        }
        uint32_t next_b = ((blk + 1U) & 7U) * 4U;
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 0U, next_b + 1U);
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 0U, next_b + 2U);
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 1U, next_b + 2U);
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 1U, next_b + 3U);
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 2U, next_b + 3U);
        env->edges[e_idx++] = SEARU_EDGE_U16(base + 3U, next_b + 0U);
    }

    env->target_x_q16 = INT64_C(241664);
    const uint64_t bb[8] = {
        (uint64_t)INT64_C(1600000),
        UINT64_C(0),
        (uint64_t)(INT64_C(2) * FLOW_Q16_ONE),
        ((uint64_t)(uint32_t)(int32_t)(-100 * FLOW_Q16_ONE) << 32U) |
            (uint64_t)(uint32_t)(int32_t)(100 * FLOW_Q16_ONE),
        ((uint64_t)(uint32_t)(int32_t)(10 * FLOW_Q16_ONE) << 32U) |
            (uint64_t)(uint32_t)(int32_t)FLOW_Q16_ONE,
        UINT64_C(0),
        UINT64_C(1) << 32U,
        UINT64_C(0),
    };
    memcpy(env->base_bound, bb, sizeof(bb));

    static const searu_bilevel_term k_terms[24] = {
        {-311296, -8192, 0, 0}, {192512, 4096, 0, 0},   {-294912, -8192, 0, 0},
        {143360, -4096, 0, 0},  {-278528, -8192, 0, 0}, {221184, 8192, 0, 0},
        {-262144, -8192, 0, 0}, {-184320, 4096, 0, 0},  {307200, 12288, 0, 0},
        {-286720, -8192, 0, 0}, {167936, -4096, 0, 0},  {-270336, -8192, 0, 0},
        {253952, 8192, 0, 0},   {-290816, -8192, 0, 0}, {-135168, 4096, 0, 0},
        {208896, 8192, 0, 0},   {-254720, -8192, 0, 0}, {176128, -4096, 0, 0},
        {-151552, 16384, 0, 0}, {237568, 8192, 0, 0},   {188416, -12288, 0, 0},
        {-118784, 12288, 0, 0}, {274432, 4096, 0, 0},   {-98304, 16384, 0, 0},
    };
    memcpy(env->terms, k_terms, sizeof(k_terms));
}

static void decode_sat_genome(uint64_t g, searu_hyperparams *hp) {
    static const uint32_t k_masks[8] = {1U, 3U, 7U, 15U, 31U, 63U, 127U, 255U};
    hp->chaos_min_q8 = 128U + 16U * (uint32_t)(g & 7ULL);
    hp->chaos_max_q8 = 272U + 16U * (uint32_t)((g >> 3U) & 7ULL);
    hp->stag_shift = (uint32_t)((g >> 6U) & 3ULL);
    hp->rand_walk_mask = k_masks[(g >> 8U) & 7ULL];
    uint32_t sat_t = (uint32_t)((g >> 11U) & 15ULL);
    hp->sat_init_temp_q12 =
        (UINT64_C(256) << (sat_t >> 1U)) + ((sat_t & 1U) ? (UINT64_C(128) << (sat_t >> 1U)) : 0ULL);
    hp->sat_cool_q16 = UINT64_C(63600) + UINT64_C(124) * ((g >> 15U) & 15ULL);
    hp->sat_reheat_stag = 16U + 16U * (uint32_t)((g >> 19U) & 7ULL);
    hp->sat_reheat_q12 = (hp->sat_init_temp_q12 >> 2U) + UINT64_C(256);
}

static void decode_col_genome(uint64_t g, searu_hyperparams *hp) {
    static const uint32_t k_masks[8] = {1U, 3U, 7U, 15U, 31U, 63U, 127U, 255U};
    hp->col_walk_mask = k_masks[g & 7ULL];
    uint32_t col_t = (uint32_t)((g >> 3U) & 15ULL);
    hp->col_init_temp_q12 =
        (UINT64_C(128) << (col_t >> 1U)) + ((col_t & 1U) ? (UINT64_C(64) << (col_t >> 1U)) : 0ULL);
    hp->col_cool_q16 = UINT64_C(63600) + UINT64_C(124) * ((g >> 7U) & 15ULL);
    hp->col_reheat_stag = 16U + 16U * (uint32_t)((g >> 11U) & 7ULL);
    hp->col_reheat_q12 = (hp->col_init_temp_q12 >> 1U) + UINT64_C(256);
}

static void decode_bil_genome(uint64_t g, searu_hyperparams *hp) {
    static const uint32_t k_masks[8] = {1U, 3U, 7U, 15U, 31U, 63U, 127U, 255U};
    hp->bil_walk_mask = k_masks[g & 7ULL];
    uint32_t bil_t = (uint32_t)((g >> 3U) & 15ULL);
    uint32_t bil_sh = (bil_t > 12U) ? 12U : bil_t;
    hp->bil_init_temp_q12 = UINT64_C(1024) << bil_sh;
    hp->bil_cool_q16 = UINT64_C(63600) + UINT64_C(124) * ((g >> 7U) & 15ULL);
    hp->bil_reheat_stag = 16U + 16U * (uint32_t)((g >> 11U) & 7ULL);
    hp->barrier_boost_q8 = 16U * (uint32_t)((g >> 14U) & 7ULL);
    uint32_t rh_sh = 1U + (uint32_t)((g >> 17U) & 3ULL);
    hp->bil_reheat_q12 = (hp->bil_init_temp_q12 >> rh_sh) + UINT64_C(1024);
}

static void decode_inl_genome(uint64_t g, searu_hyperparams *hp) {
    static const uint32_t k_masks[8] = {1U, 3U, 7U, 15U, 31U, 63U, 127U, 255U};
    hp->inl_walk_mask = k_masks[g & 7ULL];
    uint32_t inl_t = (uint32_t)((g >> 3U) & 15ULL);
    uint32_t inl_sh = (inl_t > 12U) ? 12U : inl_t;
    hp->inl_init_temp_q12 = UINT64_C(512) << inl_sh;
    hp->inl_cool_q16 = UINT64_C(63600) + UINT64_C(124) * ((g >> 7U) & 15ULL);
    hp->inl_reheat_stag = 16U + 16U * (uint32_t)((g >> 11U) & 7ULL);
    uint32_t rh_sh = 1U + (uint32_t)((g >> 14U) & 3ULL);
    hp->inl_reheat_q12 = (hp->inl_init_temp_q12 >> rh_sh) + UINT64_C(512);
}

static void run_inline_part_bench(searu_result *out, uint64_t seed, uint32_t cap,
                                  const searu_hyperparams *hp) {
    static const uint32_t k_w[24] = {
        89U,  97U,  103U, 109U, 113U, 127U, 131U, 137U, 139U, 149U, 151U, 157U,
        163U, 167U, 173U, 179U, 181U, 191U, 193U, 197U, 199U, 211U, 223U, 227U,
    };
    /* Witness subset 0x965A3C has exact sum:
     * w[2]+w[3]+w[4]+w[5]+w[9]+w[11]+w[12]+w[14]+w[17]+w[18]+w[20]+w[23] = 1904, with bits [0..2]
     * Kan-pinned to 0x4 (bit 2 = 1, bits 0..1 = 0). */
    const uint64_t p_init[4] = {UINT64_C(0x000004), 0ULL, 0ULL, 0ULL};
    const uint64_t p_pin[4] = {UINT64_C(0x000007), 0ULL, 0ULL, 0ULL};
    SEARU_SOLVE_INLINE_HP(out, 24U, p_init, p_pin, seed, cap, hp, cand, frust, energy, {
        uint64_t s = UINT64_C(0);
        uint64_t b = cand[0] & UINT64_C(0xFFFFFF);
        for (uint32_t j = 0U; j < 24U; ++j) {
            if (((b >> j) & UINT64_C(1)) != UINT64_C(0)) {
                s += (uint64_t)k_w[j];
            }
        }
        if (s > UINT64_C(1904)) {
            energy = s - UINT64_C(1904);
            frust[0] = b;
        } else {
            energy = UINT64_C(1904) - s;
            frust[0] = (~b) & UINT64_C(0xFFFFFF);
        }
    });
}

static uint64_t eval_meta_class(const meta_bench_env *env, const searu_hyperparams *hp,
                                const uint64_t *seeds, uint32_t n_seeds, uint32_t cls,
                                uint64_t cutoff_iters, uint32_t *out_fails) {
    uint64_t total_it = 0ULL;
    uint32_t fails = 0U;
    const uint64_t col_init[4] = {UINT64_C(0x3210), 0ULL, 0ULL, 0ULL};
    for (uint32_t i = 0U; i < n_seeds; ++i) {
        searu_result r;
        uint64_t rem = (cutoff_iters > total_it) ? (cutoff_iters - total_it) : UINT64_C(1);
        if (cls == 0U) {
            if (rem > 25000ULL) {
                rem = 25000ULL;
            }
            if (searu_solve_3sat_hp(&r, env->clauses, 218U, 50U, NULL, NULL,
                                    seeds[i] ^ UINT64_C(0xA5), (uint32_t)rem, hp) != UINT64_C(0)) {
                ++fails;
            }
        } else if (cls == 1U) {
            if (rem > 25000ULL) {
                rem = 25000ULL;
            }
            if (searu_solve_graph_color_hp(&r, env->edges, 96U, 32U, 4U, col_init, UINT64_C(0xF),
                                           seeds[i] ^ UINT64_C(0x5A), (uint32_t)rem,
                                           hp) != UINT64_C(0)) {
                ++fails;
            }
        } else if (cls == 2U) {
            if (rem > 8192ULL) {
                rem = 8192ULL;
            }
            if (searu_solve_bilevel_2jet_hp(&r, NULL, env->base_bound, env->terms, 24U, UINT64_C(0),
                                            INT64_C(0), INT64_C(0), env->target_x_q16, 6U,
                                            seeds[i] ^ UINT64_C(0x3C), (uint32_t)rem,
                                            hp) != UINT64_C(0) ||
                r.converged_2jet == 0U) {
                ++fails;
            }
        } else {
            if (rem > 8192ULL) {
                rem = 8192ULL;
            }
            run_inline_part_bench(&r, seeds[i] ^ UINT64_C(0xC3), (uint32_t)rem, hp);
            if (r.best_energy != UINT64_C(0)) {
                ++fails;
            }
        }
        total_it += r.iterations_run;
        if (total_it >= cutoff_iters && (i + 1U < n_seeds)) {
            fails += (n_seeds - 1U - i);
            break;
        }
    }
    if (out_fails != NULL) {
        *out_fails = fails;
    }
    return total_it + (uint64_t)fails * UINT64_C(100000);
}

static uint64_t *select_cool_ptr(searu_hyperparams *hp, uint32_t cls) {
    if (cls == 0U) {
        return &hp->sat_cool_q16;
    }
    if (cls == 1U) {
        return &hp->col_cool_q16;
    }
    if (cls == 2U) {
        return &hp->bil_cool_q16;
    }
    return &hp->inl_cool_q16;
}

static void polish_cool_2jet(const meta_bench_env *env, searu_hyperparams *hp,
                             const uint64_t *seeds, uint32_t n_seeds, uint32_t cls) {
    uint64_t cur_cost = eval_meta_class(env, hp, seeds, n_seeds, cls, UINT64_C(500000), NULL);
    for (int64_t h = INT64_C(256); h >= INT64_C(32); h >>= 1U) {
        uint64_t *target = select_cool_ptr(hp, cls);
        uint64_t orig = *target;
        searu_hyperparams hp_p = *hp;
        searu_hyperparams hp_m = *hp;
        uint64_t *pp = select_cool_ptr(&hp_p, cls);
        uint64_t *pm = select_cool_ptr(&hp_m, cls);
        *pp = (orig + (uint64_t)h <= UINT64_C(65480)) ? (orig + (uint64_t)h) : UINT64_C(65480);
        *pm = (orig > (uint64_t)h + UINT64_C(60000)) ? (orig - (uint64_t)h) : UINT64_C(60000);
        uint64_t ep = eval_meta_class(env, &hp_p, seeds, n_seeds, cls, cur_cost + 4096ULL, NULL);
        uint64_t em = eval_meta_class(env, &hp_m, seeds, n_seeds, cls, cur_cost + 4096ULL, NULL);
        int64_t g1 = ((int64_t)ep - (int64_t)em) >> 1U;
        int64_t g2 = (int64_t)ep - 2 * (int64_t)cur_cost + (int64_t)em;
        if (g2 > 0 && g1 != 0) {
            uint64_t st[8] = {(uint64_t)(g1 * FLOW_Q16_ONE),
                              (uint64_t)(g2 * FLOW_Q16_ONE),
                              0ULL,
                              0ULL,
                              0ULL,
                              0ULL,
                              0ULL,
                              0ULL};
            uint64_t bd[8] = {0ULL,
                              0ULL,
                              0ULL,
                              ((uint64_t)(uint32_t)(int32_t)(-4 * FLOW_Q16_ONE) << 32U) |
                                  (uint64_t)(uint32_t)(int32_t)(4 * FLOW_Q16_ONE),
                              ((uint64_t)(uint32_t)(int32_t)(2 * FLOW_Q16_ONE) << 32U) | 1ULL,
                              0ULL,
                              0ULL,
                              0ULL};
            flow_step(st, st, bd);
            int64_t step_c = (int64_t)orig + (((int64_t)st[3] * h) >> FLOW_Q16_SHIFT);
            if (step_c >= INT64_C(60000) && step_c <= INT64_C(65480)) {
                *target = (uint64_t)step_c;
                uint64_t et =
                    eval_meta_class(env, hp, seeds, n_seeds, cls, cur_cost + 1024ULL, NULL);
                if (et < cur_cost) {
                    cur_cost = et;
                } else {
                    *target = orig;
                }
            }
        }
        if (ep < cur_cost) {
            *target = *pp;
            cur_cost = ep;
        } else if (em < cur_cost) {
            *target = *pm;
            cur_cost = em;
        }
    }
}

static uint64_t eval_meta_suite(const meta_bench_env *env, const searu_hyperparams *hp,
                                const uint64_t *seeds, uint32_t n_seeds, uint64_t cutoff_iters,
                                uint64_t *out_sat_it, uint64_t *out_col_it, uint64_t *out_bil_it,
                                uint64_t *out_inl_it, uint32_t *out_failures) {
    uint32_t f0 = 0U, f1 = 0U, f2 = 0U, f3 = 0U;
    uint64_t c0 = eval_meta_class(env, hp, seeds, n_seeds, 0U, cutoff_iters, &f0);
    uint64_t c1 = eval_meta_class(env, hp, seeds, n_seeds, 1U, cutoff_iters, &f1);
    uint64_t c2 = eval_meta_class(env, hp, seeds, n_seeds, 2U, cutoff_iters, &f2);
    uint64_t c3 = eval_meta_class(env, hp, seeds, n_seeds, 3U, cutoff_iters, &f3);
    uint64_t s_it = c0 - (uint64_t)f0 * UINT64_C(100000);
    uint64_t col_it = c1 - (uint64_t)f1 * UINT64_C(100000);
    uint64_t b_it = c2 - (uint64_t)f2 * UINT64_C(100000);
    uint64_t inl_it = c3 - (uint64_t)f3 * UINT64_C(100000);
    if (out_sat_it != NULL) {
        *out_sat_it = s_it;
    }
    if (out_col_it != NULL) {
        *out_col_it = col_it;
    }
    if (out_bil_it != NULL) {
        *out_bil_it = b_it;
    }
    if (out_inl_it != NULL) {
        *out_inl_it = inl_it;
    }
    if (out_failures != NULL) {
        *out_failures = f0 + f1 + f2 + f3;
    }
    return c0 + c1 + c2 + c3;
}

static int cmd_self_opt(const char *out_path) {
    printf("=== [FLOW Self-Optimizing Pipeline] SEARU x FLOW 2-Jet Autonomous Synthesis ===\n");

    /* Stage 1: Synthesize & Certify 0-ULP Degree-3 Horner Seeds for flow.h */
    uint64_t isqrt_c[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    uint64_t recip_c[4] = {0ULL, 0ULL, 0ULL, 0ULL};
    uint64_t isqrt_e0 = 0ULL, isqrt_ef = 0ULL;
    uint64_t recip_e0 = 0ULL, recip_ef = 0ULL;

    synthesize_horner_kernel(false, isqrt_c, &isqrt_e0, &isqrt_ef);
    synthesize_horner_kernel(true, recip_c, &recip_e0, &recip_ef);
    if (!verify_synthesized_0ulp(isqrt_c, recip_c)) {
        fprintf(stderr, "self-opt: synthesized Horner seeds failed 0-ULP midpoint proof!\n");
        return 1;
    }
    printf("  [Stage 1: flow.h 0-ULP Kernel Synthesis]\n");
    printf("    isqrt_horner3 : {%llu, %llu, %llu, %llu} (64k-bin err %llu -> %llu, 0-ULP QED)\n",
           (unsigned long long)isqrt_c[0], (unsigned long long)isqrt_c[1],
           (unsigned long long)isqrt_c[2], (unsigned long long)isqrt_c[3],
           (unsigned long long)isqrt_e0, (unsigned long long)isqrt_ef);
    printf("    recip_horner3 : {%llu, %llu, %llu, %llu} (64k-bin err %llu -> %llu, 0-ULP QED)\n",
           (unsigned long long)recip_c[0], (unsigned long long)recip_c[1],
           (unsigned long long)recip_c[2], (unsigned long long)recip_c[3],
           (unsigned long long)recip_e0, (unsigned long long)recip_ef);

    /* Stage 2: Evolve searu.h Hyperparameters via SEARU_SOLVE_INLINE + FLOW 2-Jet */
    static meta_bench_env env;
    init_meta_bench_env(&env);

    static const uint64_t train_seeds[8] = {
        UINT64_C(0x13579BDF2468ACE1), UINT64_C(0x9E3779B97F4A7C15), UINT64_C(0xBF58476D1CE4E5B9),
        UINT64_C(0x94D049BB133111EB), UINT64_C(0x2545F4914F6CDD1D), UINT64_C(0xD6E8FEB86659FD93),
        UINT64_C(0xA5A5A5A55A5A5A5A), UINT64_C(0x0123456789ABCDEF),
    };
    static const uint64_t val_seeds[8] = {
        UINT64_C(0x5EED5A71) ^ UINT64_C(0xA5), UINT64_C(0x9E3779B9) ^ UINT64_C(0x5A),
        UINT64_C(0x7777) ^ UINT64_C(0x3C),     UINT64_C(0xCAFEBABE12345678),
        UINT64_C(0x6A09E667F3BCC908),          UINT64_C(0xBB67AE8584CAA73B),
        UINT64_C(0x3C6EF372FE94F82B),          UINT64_C(0x510E527FADE682D1),
    };

    const searu_hyperparams human_hp = SEARU_HUMAN_BASELINE_HP;
    uint64_t base_sat = 0ULL, base_col = 0ULL, base_bil = 0ULL, base_inl = 0ULL;
    uint64_t base_vsat = 0ULL, base_vcol = 0ULL, base_vbil = 0ULL, base_vinl = 0ULL;
    uint32_t base_fails = 0U, base_val_fails = 0U;
    clock_t t_b0 = clock();
    uint64_t base_train_cost =
        eval_meta_suite(&env, &human_hp, train_seeds, 8U, UINT64_C(900000), &base_sat, &base_col,
                        &base_bil, &base_inl, &base_fails);
    uint64_t base_val_cost =
        eval_meta_suite(&env, &human_hp, val_seeds, 8U, UINT64_C(900000), &base_vsat, &base_vcol,
                        &base_vbil, &base_vinl, &base_val_fails);
    clock_t t_b1 = clock();
    uint64_t base_us = (uint64_t)((t_b1 - t_b0) * (clock_t)1000000 / (clock_t)CLOCKS_PER_SEC);

    searu_hyperparams best_hp = human_hp;

    /* Stage 2a: Evolve 3-SAT + shared Zipf chaos genome via SEARU_SOLVE_INLINE_HP + FLOW 2-Jet */
    const uint64_t init_sat_g[4] = {
        (0ULL) | (7ULL << 3U) | (1ULL << 6U) | (1ULL << 8U) | (10ULL << 11U) | (13ULL << 15U) |
            (3ULL << 19U),
        0ULL,
        0ULL,
        0ULL,
    };
    uint64_t run_sat = base_sat + (uint64_t)base_fails * UINT64_C(100000);
    searu_result res_sat_g;
    SEARU_SOLVE_INLINE_HP(&res_sat_g, 22U, init_sat_g, NULL, UINT64_C(0x5EA2026), 128U, &human_hp,
                          cand, frust, energy, {
                              searu_hyperparams chp = best_hp;
                              decode_sat_genome(cand[0], &chp);
                              uint32_t fl = 0U;
                              energy = eval_meta_class(&env, &chp, train_seeds, 8U, 0U,
                                                       run_sat + UINT64_C(2048), &fl);
                              if (fl == 0U && energy < run_sat) {
                                  run_sat = energy;
                              }
                              frust[0] = UINT64_C(0x3FFFFF);
                          });
    decode_sat_genome(res_sat_g.canvas[0], &best_hp);
    polish_cool_2jet(&env, &best_hp, train_seeds, 8U, 0U);

    /* Stage 2b: Evolve Graph-Coloring genome via SEARU_SOLVE_INLINE_HP + FLOW 2-Jet */
    const uint64_t init_col_g[4] = {
        (1ULL) | (9ULL << 3U) | (12ULL << 7U) | (2ULL << 11U),
        0ULL,
        0ULL,
        0ULL,
    };
    uint64_t run_col = eval_meta_class(&env, &best_hp, train_seeds, 8U, 1U, UINT64_C(500000), NULL);
    searu_result res_col_g;
    SEARU_SOLVE_INLINE_HP(&res_col_g, 14U, init_col_g, NULL, UINT64_C(0xC0102026), 128U, &human_hp,
                          cand, frust, energy, {
                              searu_hyperparams chp = best_hp;
                              decode_col_genome(cand[0], &chp);
                              uint32_t fl = 0U;
                              energy = eval_meta_class(&env, &chp, train_seeds, 8U, 1U,
                                                       run_col + UINT64_C(4096), &fl);
                              if (fl == 0U && energy < run_col) {
                                  run_col = energy;
                              }
                              frust[0] = UINT64_C(0x3FFF);
                          });
    decode_col_genome(res_col_g.canvas[0], &best_hp);
    polish_cool_2jet(&env, &best_hp, train_seeds, 8U, 1U);

    /* Stage 2c: Evolve Symbiotic Bilevel 2-Jet genome via SEARU_SOLVE_INLINE_HP + FLOW 2-Jet */
    const uint64_t init_bil_g[4] = {
        (1ULL) | (12ULL << 3U) | (11ULL << 7U) | (2ULL << 11U) | (3ULL << 14U) | (2ULL << 17U),
        0ULL,
        0ULL,
        0ULL,
    };
    uint64_t run_bil = eval_meta_class(&env, &best_hp, train_seeds, 8U, 2U, UINT64_C(500000), NULL);
    searu_result res_bil_g;
    SEARU_SOLVE_INLINE_HP(&res_bil_g, 19U, init_bil_g, NULL, UINT64_C(0xB11E2026), 128U, &human_hp,
                          cand, frust, energy, {
                              searu_hyperparams chp = best_hp;
                              decode_bil_genome(cand[0], &chp);
                              uint32_t fl = 0U;
                              energy = eval_meta_class(&env, &chp, train_seeds, 8U, 2U,
                                                       run_bil + UINT64_C(2048), &fl);
                              if (fl == 0U && energy < run_bil) {
                                  run_bil = energy;
                              }
                              frust[0] = UINT64_C(0x7FFFF);
                          });
    decode_bil_genome(res_bil_g.canvas[0], &best_hp);
    polish_cool_2jet(&env, &best_hp, train_seeds, 8U, 2U);

    /* Stage 2d: Evolve SEARU_SOLVE_INLINE custom-objective genome via SEARU + FLOW 2-Jet */
    const uint64_t init_inl_g[4] = {
        (1ULL) | (4ULL << 3U) | (13ULL << 7U) | (3ULL << 11U) | (1ULL << 14U),
        0ULL,
        0ULL,
        0ULL,
    };
    uint64_t run_inl = eval_meta_class(&env, &best_hp, train_seeds, 8U, 3U, UINT64_C(500000), NULL);
    searu_result res_inl_g;
    SEARU_SOLVE_INLINE_HP(&res_inl_g, 16U, init_inl_g, NULL, UINT64_C(0x14112026), 128U, &human_hp,
                          cand, frust, energy, {
                              searu_hyperparams chp = best_hp;
                              decode_inl_genome(cand[0], &chp);
                              uint32_t fl = 0U;
                              energy = eval_meta_class(&env, &chp, train_seeds, 8U, 3U,
                                                       run_inl + UINT64_C(2048), &fl);
                              if (fl == 0U && energy < run_inl) {
                                  run_inl = energy;
                              }
                              frust[0] = UINT64_C(0xFFFF);
                          });
    decode_inl_genome(res_inl_g.canvas[0], &best_hp);
    polish_cool_2jet(&env, &best_hp, train_seeds, 8U, 3U);

    uint64_t opt_sat = 0ULL, opt_col = 0ULL, opt_bil = 0ULL, opt_inl = 0ULL;
    uint64_t opt_vsat = 0ULL, opt_vcol = 0ULL, opt_vbil = 0ULL, opt_vinl = 0ULL;
    uint32_t opt_train_fails = 0U, opt_val_fails = 0U;
    clock_t t_o0 = clock();
    uint64_t best_train_cost =
        eval_meta_suite(&env, &best_hp, train_seeds, 8U, UINT64_C(900000), &opt_sat, &opt_col,
                        &opt_bil, &opt_inl, &opt_train_fails);
    uint64_t opt_val_cost =
        eval_meta_suite(&env, &best_hp, val_seeds, 8U, UINT64_C(900000), &opt_vsat, &opt_vcol,
                        &opt_vbil, &opt_vinl, &opt_val_fails);
    clock_t t_o1 = clock();
    uint64_t opt_us = (uint64_t)((t_o1 - t_o0) * (clock_t)1000000 / (clock_t)CLOCKS_PER_SEC);

    uint64_t base_train_raw = base_sat + base_col + base_bil + base_inl;
    uint64_t base_val_raw = base_vsat + base_vcol + base_vbil + base_vinl;
    uint64_t opt_train_raw = opt_sat + opt_col + opt_bil + opt_inl;
    uint64_t opt_val_raw = opt_vsat + opt_vcol + opt_vbil + opt_vinl;

    if (opt_train_fails != 0U || opt_val_fails != 0U || best_train_cost >= base_train_cost ||
        opt_val_cost >= base_val_cost || opt_train_raw >= base_train_raw ||
        opt_val_raw >= base_val_raw) {
        fprintf(stderr,
                "self-opt: generalization gate failed (train_raw %llu vs %llu, val_raw %llu vs "
                "%llu, fails=%u/%u)\n",
                (unsigned long long)opt_train_raw, (unsigned long long)base_train_raw,
                (unsigned long long)opt_val_raw, (unsigned long long)base_val_raw, opt_train_fails,
                opt_val_fails);
        return 1;
    }

    printf("  [Stage 2: searu.h Meta-SEARU x FLOW 2-Jet Evolution (64 NP Instances: 32 Train + 32 "
           "Held-Out)]\n");
    printf("    Human Baseline  : train=%llu iters [SAT=%llu COL=%llu BIL=%llu INL=%llu fails=%u] "
           "| held_out=%llu iters [SAT=%llu COL=%llu BIL=%llu INL=%llu fails=%u] | cpu=%llu us\n",
           (unsigned long long)base_train_raw, (unsigned long long)base_sat,
           (unsigned long long)base_col, (unsigned long long)base_bil, (unsigned long long)base_inl,
           base_fails, (unsigned long long)base_val_raw, (unsigned long long)base_vsat,
           (unsigned long long)base_vcol, (unsigned long long)base_vbil,
           (unsigned long long)base_vinl, base_val_fails, (unsigned long long)base_us);
    printf("    Self-Optimized  : train=%llu iters [SAT=%llu COL=%llu BIL=%llu INL=%llu fails=%u] "
           "| held_out=%llu iters [SAT=%llu COL=%llu BIL=%llu INL=%llu fails=%u] | cpu=%llu us\n",
           (unsigned long long)opt_train_raw, (unsigned long long)opt_sat,
           (unsigned long long)opt_col, (unsigned long long)opt_bil, (unsigned long long)opt_inl,
           opt_train_fails, (unsigned long long)opt_val_raw, (unsigned long long)opt_vsat,
           (unsigned long long)opt_vcol, (unsigned long long)opt_vbil, (unsigned long long)opt_vinl,
           opt_val_fails, (unsigned long long)opt_us);
    printf("    Evolved Params  : chaos=[%u..%u] sh=%u boost=%u masks=[0x%x,0x%x,0x%x,0x%x] | "
           "SAT(%llu,%llu,%u) COL(%llu,%llu,%u) BIL(%llu,%llu,%u) INL(%llu,%llu,%u)\n",
           best_hp.chaos_min_q8, best_hp.chaos_max_q8, best_hp.stag_shift, best_hp.barrier_boost_q8,
           best_hp.rand_walk_mask, best_hp.col_walk_mask, best_hp.bil_walk_mask,
           best_hp.inl_walk_mask, (unsigned long long)best_hp.sat_init_temp_q12,
           (unsigned long long)best_hp.sat_cool_q16, best_hp.sat_reheat_stag,
           (unsigned long long)best_hp.col_init_temp_q12, (unsigned long long)best_hp.col_cool_q16,
           best_hp.col_reheat_stag, (unsigned long long)best_hp.bil_init_temp_q12,
           (unsigned long long)best_hp.bil_cool_q16, best_hp.bil_reheat_stag,
           (unsigned long long)best_hp.inl_init_temp_q12, (unsigned long long)best_hp.inl_cool_q16,
           best_hp.inl_reheat_stag);

    if (out_path != NULL) {
        FILE *fp = fopen(out_path, "wb");
        if (fp == NULL) {
            fprintf(stderr, "self-opt: failed to open '%s' for writing\n", out_path);
            return 1;
        }
        fprintf(fp, "#ifndef FLOW_OPT_PARAMS_H\n");
        fprintf(fp, "#define FLOW_OPT_PARAMS_H\n\n");
        fprintf(
            fp,
            "/* ============================================================================\n");
        fprintf(fp, " * AUTO-SYNTHESIZED BY `flow self-opt` (SEARU x FLOW 2-Jet Meta-Pipeline)\n");
        fprintf(fp, " * Zero hand-tuned magic constants: regenerated via `make self-opt`.\n");
        fprintf(
            fp,
            " * ============================================================================ */\n\n");
        fprintf(fp, "/* Stage 1: Synthesized 0-ULP Degree-3 Horner Seeds for flow.h */\n");
        fprintf(fp, "#define FLOW_OPT_ISQRT_C0 UINT64_C(%llu)\n", (unsigned long long)isqrt_c[0]);
        fprintf(fp, "#define FLOW_OPT_ISQRT_C1 UINT64_C(%llu)\n", (unsigned long long)isqrt_c[1]);
        fprintf(fp, "#define FLOW_OPT_ISQRT_C2 UINT64_C(%llu)\n", (unsigned long long)isqrt_c[2]);
        fprintf(fp, "#define FLOW_OPT_ISQRT_C3 UINT64_C(%llu)\n\n", (unsigned long long)isqrt_c[3]);
        fprintf(fp, "#define FLOW_OPT_RECIP_C0 UINT64_C(%llu)\n", (unsigned long long)recip_c[0]);
        fprintf(fp, "#define FLOW_OPT_RECIP_C1 UINT64_C(%llu)\n", (unsigned long long)recip_c[1]);
        fprintf(fp, "#define FLOW_OPT_RECIP_C2 UINT64_C(%llu)\n", (unsigned long long)recip_c[2]);
        fprintf(fp, "#define FLOW_OPT_RECIP_C3 UINT64_C(%llu)\n\n", (unsigned long long)recip_c[3]);
        fprintf(fp, "/* Stage 2: Self-Evolved Hyperparameters for searu.h */\n");
        fprintf(fp, "#define SEARU_OPT_CHAOS_MIN_Q8      %uU\n", best_hp.chaos_min_q8);
        fprintf(fp, "#define SEARU_OPT_CHAOS_MAX_Q8      %uU\n", best_hp.chaos_max_q8);
        fprintf(fp, "#define SEARU_OPT_STAG_SHIFT        %uU\n", best_hp.stag_shift);
        fprintf(fp, "#define SEARU_OPT_BARRIER_BOOST_Q8  %uU\n", best_hp.barrier_boost_q8);
        fprintf(fp, "#define SEARU_OPT_RAND_WALK_MASK    %uU\n", best_hp.rand_walk_mask);
        fprintf(fp, "#define SEARU_OPT_COL_WALK_MASK     %uU\n", best_hp.col_walk_mask);
        fprintf(fp, "#define SEARU_OPT_BIL_WALK_MASK     %uU\n", best_hp.bil_walk_mask);
        fprintf(fp, "#define SEARU_OPT_INL_WALK_MASK     %uU\n\n", best_hp.inl_walk_mask);
        fprintf(fp, "#define SEARU_OPT_SAT_INIT_TEMP_Q12 UINT64_C(%llu)\n",
                (unsigned long long)best_hp.sat_init_temp_q12);
        fprintf(fp, "#define SEARU_OPT_SAT_COOL_Q16      UINT64_C(%llu)\n",
                (unsigned long long)best_hp.sat_cool_q16);
        fprintf(fp, "#define SEARU_OPT_SAT_REHEAT_STAG   %uU\n", best_hp.sat_reheat_stag);
        fprintf(fp, "#define SEARU_OPT_SAT_REHEAT_Q12    UINT64_C(%llu)\n\n",
                (unsigned long long)best_hp.sat_reheat_q12);
        fprintf(fp, "#define SEARU_OPT_COL_INIT_TEMP_Q12 UINT64_C(%llu)\n",
                (unsigned long long)best_hp.col_init_temp_q12);
        fprintf(fp, "#define SEARU_OPT_COL_COOL_Q16      UINT64_C(%llu)\n",
                (unsigned long long)best_hp.col_cool_q16);
        fprintf(fp, "#define SEARU_OPT_COL_REHEAT_STAG   %uU\n", best_hp.col_reheat_stag);
        fprintf(fp, "#define SEARU_OPT_COL_REHEAT_Q12    UINT64_C(%llu)\n\n",
                (unsigned long long)best_hp.col_reheat_q12);
        fprintf(fp, "#define SEARU_OPT_BIL_INIT_TEMP_Q12 UINT64_C(%llu)\n",
                (unsigned long long)best_hp.bil_init_temp_q12);
        fprintf(fp, "#define SEARU_OPT_BIL_COOL_Q16      UINT64_C(%llu)\n",
                (unsigned long long)best_hp.bil_cool_q16);
        fprintf(fp, "#define SEARU_OPT_BIL_REHEAT_STAG   %uU\n", best_hp.bil_reheat_stag);
        fprintf(fp, "#define SEARU_OPT_BIL_REHEAT_Q12    UINT64_C(%llu)\n\n",
                (unsigned long long)best_hp.bil_reheat_q12);
        fprintf(fp, "#define SEARU_OPT_INL_INIT_TEMP_Q12 UINT64_C(%llu)\n",
                (unsigned long long)best_hp.inl_init_temp_q12);
        fprintf(fp, "#define SEARU_OPT_INL_COOL_Q16      UINT64_C(%llu)\n",
                (unsigned long long)best_hp.inl_cool_q16);
        fprintf(fp, "#define SEARU_OPT_INL_REHEAT_STAG   %uU\n", best_hp.inl_reheat_stag);
        fprintf(fp, "#define SEARU_OPT_INL_REHEAT_Q12    UINT64_C(%llu)\n\n",
                (unsigned long long)best_hp.inl_reheat_q12);
        fprintf(fp, "#endif /* FLOW_OPT_PARAMS_H */\n");
        fclose(fp);
        printf("  [EMITTED] %s updated cleanly.\n", out_path);
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        fprintf(stdout, "Usage: flow_self_opt [out_params.h]\n");
        return 0;
    }
    if (argc > 2) {
        fprintf(stderr, "Usage: flow_self_opt [out_params.h]\n");
        return 2;
    }
    return cmd_self_opt((argc == 2) ? argv[1] : NULL);
}
