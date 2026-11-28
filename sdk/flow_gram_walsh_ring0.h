/* SPDX-License-Identifier: MIT */
#ifndef FLOW_GRAM_WALSH_RING0_H
#define FLOW_GRAM_WALSH_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_GRAM_WALSH_RING0 — Layer 1 Freestanding Pure-GPR Gram Congruence & FWHT
 * ============================================================================
 * Zero libc, zero heap, zero floats, zero hardware udiv/sdiv/blr/SIMD, zero UB.
 * ============================================================================ */

__extension__ typedef __int128 flow_gw_i128;
__extension__ typedef unsigned __int128 flow_gw_u128;

#define FLOW_GRAM_MAX_N 8U
#define FLOW_FWHT_MAX_N 6U

typedef struct {
    uint32_t n;
    uint32_t q_sym;
    uint32_t q_even;
    uint32_t g_sym;
    uint32_t g_even;
    uint32_t congruence_ok;
    int64_t lhs;
    int64_t rhs;
} flow_gram_res_t;

static inline int flow_gram_congruence_i128(uint32_t n, const int64_t *q, const int64_t *u,
                                            const int64_t *v, flow_gram_res_t *out) {
    if (q == NULL) {
        return -1;
    }
    if (u == NULL) {
        return -1;
    }
    if (v == NULL) {
        return -1;
    }
    if (out == NULL) {
        return -1;
    }
    if (n == 0U) {
        return -1;
    }
    if (n > FLOW_GRAM_MAX_N) {
        return -1;
    }

    out->n = n;
    out->q_sym = 0U;
    out->q_even = 0U;
    out->g_sym = 0U;
    out->g_even = 0U;
    out->congruence_ok = 0U;
    out->lhs = 0;
    out->rhs = 0;

    size_t nu = (size_t)n;
    uint32_t q_sym = 1U;
    uint32_t q_even = 1U;
    for (size_t i = 0U; i < nu; ++i) {
        if ((((uint64_t)q[i * nu + i]) & UINT64_C(1)) != UINT64_C(0)) {
            q_even = 0U;
        }
        for (size_t j = i + 1U; j < nu; ++j) {
            if (q[i * nu + j] != q[j * nu + i]) {
                q_sym = 0U;
            }
        }
    }

    flow_gw_i128 qu[FLOW_GRAM_MAX_N][FLOW_GRAM_MAX_N];
    flow_gw_i128 g[FLOW_GRAM_MAX_N][FLOW_GRAM_MAX_N];
    for (size_t i = 0U; i < nu; ++i) {
        for (size_t j = 0U; j < nu; ++j) {
            flow_gw_i128 acc = 0;
            for (size_t k = 0U; k < nu; ++k) {
                acc += (flow_gw_i128)q[i * nu + k] * (flow_gw_i128)u[k * nu + j];
            }
            qu[i][j] = acc;
        }
    }
    for (size_t a = 0U; a < nu; ++a) {
        for (size_t b = 0U; b < nu; ++b) {
            flow_gw_i128 acc = 0;
            for (size_t i = 0U; i < nu; ++i) {
                acc += (flow_gw_i128)u[i * nu + a] * qu[i][b];
            }
            g[a][b] = acc;
        }
    }

    uint32_t g_sym = 1U;
    uint32_t g_even = 1U;
    for (size_t a = 0U; a < nu; ++a) {
        if ((((flow_gw_u128)g[a][a]) & (flow_gw_u128)1) != (flow_gw_u128)0) {
            g_even = 0U;
        }
        for (size_t b = a + 1U; b < nu; ++b) {
            if (g[a][b] != g[b][a]) {
                g_sym = 0U;
            }
        }
    }

    flow_gw_i128 lhs = 0;
    for (size_t a = 0U; a < nu; ++a) {
        flow_gw_i128 gv = 0;
        for (size_t b = 0U; b < nu; ++b) {
            gv += g[a][b] * (flow_gw_i128)v[b];
        }
        lhs += (flow_gw_i128)v[a] * gv;
    }

    flow_gw_i128 uv[FLOW_GRAM_MAX_N];
    for (size_t i = 0U; i < nu; ++i) {
        flow_gw_i128 acc = 0;
        for (size_t j = 0U; j < nu; ++j) {
            acc += (flow_gw_i128)u[i * nu + j] * (flow_gw_i128)v[j];
        }
        uv[i] = acc;
    }
    flow_gw_i128 rhs = 0;
    for (size_t i = 0U; i < nu; ++i) {
        flow_gw_i128 q_uv = 0;
        for (size_t j = 0U; j < nu; ++j) {
            q_uv += (flow_gw_i128)q[i * nu + j] * uv[j];
        }
        rhs += uv[i] * q_uv;
    }

    if (lhs < (flow_gw_i128)INT64_MIN || lhs > (flow_gw_i128)INT64_MAX ||
        rhs < (flow_gw_i128)INT64_MIN || rhs > (flow_gw_i128)INT64_MAX) {
        return -1;
    }
    out->q_sym = q_sym;
    out->q_even = q_even;
    out->g_sym = g_sym;
    out->g_even = g_even;
    out->lhs = (int64_t)lhs;
    out->rhs = (int64_t)rhs;
    out->congruence_ok = (lhs == rhs) ? 1U : 0U;
    return 0;
}

static inline int flow_fwht_u64_tt(uint32_t n, uint64_t tt, int32_t *out_w, int32_t *max_abs_out,
                                   uint64_t *parseval_out, uint64_t *u2_sum_out) {
    if (out_w == NULL) {
        return -1;
    }
    if (n == 0U) {
        return -1;
    }
    if (n > FLOW_FWHT_MAX_N) {
        return -1;
    }

    uint32_t len = UINT32_C(1) << n;
    for (uint32_t x = 0U; x < len; ++x) {
        out_w[x] = (((tt >> x) & UINT64_C(1)) != UINT64_C(0)) ? -1 : 1;
    }
    for (uint32_t step = 1U; step < len; step <<= 1U) {
        uint32_t stride = step << 1U;
        for (uint32_t i = 0U; i < len; i += stride) {
            for (uint32_t j = 0U; j < step; ++j) {
                int32_t u = out_w[i + j];
                int32_t v = out_w[i + j + step];
                out_w[i + j] = (int32_t)((uint32_t)u + (uint32_t)v);
                out_w[i + j + step] = (int32_t)((uint32_t)u - (uint32_t)v);
            }
        }
    }

    uint32_t max_uav = UINT32_C(0);
    uint64_t parseval = UINT64_C(0);
    uint64_t u2 = UINT64_C(0);
    for (uint32_t a = 0U; a < len; ++a) {
        int32_t w = out_w[a];
        uint32_t uav = (w < 0) ? (UINT32_C(0) - (uint32_t)w) : (uint32_t)w;
        if (uav > max_uav) {
            max_uav = uav;
        }
        uint64_t w2 = (uint64_t)uav * (uint64_t)uav;
        parseval += w2;
        u2 += w2 * w2;
    }
    if (max_abs_out != NULL) {
        *max_abs_out = (int32_t)max_uav;
    }
    if (parseval_out != NULL) {
        *parseval_out = parseval;
    }
    if (u2_sum_out != NULL) {
        *u2_sum_out = u2;
    }
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_GRAM_WALSH_RING0_H */
