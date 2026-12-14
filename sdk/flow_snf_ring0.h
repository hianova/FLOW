/* SPDX-License-Identifier: MIT */
#ifndef FLOW_SNF_RING0_H
#define FLOW_SNF_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_SNF_RING0 — Layer 1 Freestanding Pure-GPR Exact Integer / SNF / Homology
 * ============================================================================
 * Zero libc, zero heap, zero floats, zero hardware udiv/sdiv/blr/SIMD.
 * ============================================================================ */

__extension__ typedef unsigned __int128 flow_u128;
__extension__ typedef __int128 flow_i128;

#define FLOW_SNF_MAX_N   32U
#define FLOW_CX_MAX_DIMS 5U

typedef struct {
    flow_i128 w[FLOW_SNF_MAX_N][FLOW_SNF_MAX_N];
} flow_snf_scratch_t;

static inline void flow_ring0_memzero(void *dst, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < len; ++i) {
        p[i] = UINT8_C(0);
    }
}

static inline uint64_t flow_abs_i64_u64(int64_t v) {
    if (v < 0) {
        return UINT64_C(0) - (uint64_t)v;
    }
    return (uint64_t)v;
}

static inline flow_u128 flow_abs_i128_u128(flow_i128 v) {
    if (v < 0) {
        return (flow_u128)0 - (flow_u128)v;
    }
    return (flow_u128)v;
}

static inline uint64_t flow_udivmod_u64(uint64_t num, uint64_t den, uint64_t *rem_out) {
    if (den == UINT64_C(0)) {
        if (rem_out != NULL) {
            *rem_out = UINT64_C(0);
        }
        return UINT64_C(0);
    }
    uint64_t q = UINT64_C(0);
    uint64_t r = UINT64_C(0);
    for (uint32_t k = 0U; k < 64U; ++k) {
        uint32_t bit = 63U - k;
        r = (r << 1U) | ((num >> bit) & UINT64_C(1));
        if (r >= den) {
            r -= den;
            q |= (UINT64_C(1) << bit);
        }
    }
    if (rem_out != NULL) {
        *rem_out = r;
    }
    return q;
}

static inline int64_t flow_sdiv_i64(int64_t a, int64_t b) {
    if (b == 0) {
        return 0;
    }
    if (a == INT64_MIN && b == -1) {
        return INT64_MAX;
    }
    uint64_t ua = flow_abs_i64_u64(a);
    uint64_t ub = flow_abs_i64_u64(b);
    uint64_t uq = flow_udivmod_u64(ua, ub, NULL);
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    if (neg != 0) {
        return -(int64_t)uq;
    }
    return (int64_t)uq;
}

static inline flow_u128 flow_udivmod_u128(flow_u128 num, flow_u128 den, flow_u128 *rem_out) {
    if (den == (flow_u128)0) {
        if (rem_out != NULL) {
            *rem_out = (flow_u128)0;
        }
        return (flow_u128)0;
    }
    flow_u128 q = (flow_u128)0;
    flow_u128 r = (flow_u128)0;
    for (uint32_t k = 0U; k < 128U; ++k) {
        uint32_t bit = 127U - k;
        r = (r << 1U) | ((num >> bit) & (flow_u128)1);
        if (r >= den) {
            r -= den;
            q |= ((flow_u128)1 << bit);
        }
    }
    if (rem_out != NULL) {
        *rem_out = r;
    }
    return q;
}

static inline flow_i128 flow_sdiv_i128(flow_i128 a, flow_i128 b) {
    if (b == 0) {
        return 0;
    }
    flow_u128 ua = flow_abs_i128_u128(a);
    flow_u128 ub = flow_abs_i128_u128(b);
    flow_u128 uq = flow_udivmod_u128(ua, ub, NULL);
    int neg = ((a < 0) != (b < 0)) ? 1 : 0;
    if (neg != 0) {
        return -(flow_i128)uq;
    }
    return (flow_i128)uq;
}

static inline flow_i128 flow_smod_i128(flow_i128 a, flow_i128 b) {
    if (b == 0) {
        return 0;
    }
    flow_i128 q = flow_sdiv_i128(a, b);
    return a - q * b;
}

static inline uint64_t flow_gcd_u64(uint64_t a, uint64_t b) {
    while (b != UINT64_C(0)) {
        uint64_t r = UINT64_C(0);
        (void)flow_udivmod_u64(a, b, &r);
        a = b;
        b = r;
    }
    return a;
}

static inline flow_u128 flow_gcd_u128(flow_u128 a, flow_u128 b) {
    while (b != (flow_u128)0) {
        flow_u128 r = (flow_u128)0;
        (void)flow_udivmod_u128(a, b, &r);
        a = b;
        b = r;
    }
    return a;
}

static inline void flow_snf__swap_rows(flow_i128 w[FLOW_SNF_MAX_N][FLOW_SNF_MAX_N], uint32_t cols,
                                       uint32_t r1, uint32_t r2) {
    if (r1 == r2) {
        return;
    }
    for (uint32_t j = 0U; j < cols; ++j) {
        flow_i128 t = w[r1][j];
        w[r1][j] = w[r2][j];
        w[r2][j] = t;
    }
}

static inline void flow_snf__swap_cols(flow_i128 w[FLOW_SNF_MAX_N][FLOW_SNF_MAX_N], uint32_t rows,
                                       uint32_t c1, uint32_t c2) {
    if (c1 == c2) {
        return;
    }
    for (uint32_t i = 0U; i < rows; ++i) {
        flow_i128 t = w[i][c1];
        w[i][c1] = w[i][c2];
        w[i][c2] = t;
    }
}

static inline int flow_snf_i64_raw(const int64_t *mat, uint32_t rows, uint32_t cols, uint32_t max_n,
                                   uint32_t *out_rank, uint32_t *out_torsion_count,
                                   int64_t *out_inv_factors, uint64_t *out_torsion,
                                   flow_snf_scratch_t *scratch) {
    if (scratch == NULL || out_rank == NULL || out_torsion_count == NULL ||
        out_inv_factors == NULL || out_torsion == NULL || max_n == 0U ||
        max_n > FLOW_SNF_MAX_N || rows > max_n || cols > max_n) {
        return -1;
    }
    if ((rows > 0U && cols > 0U) && mat == NULL) {
        return -1;
    }
    *out_rank = 0U;
    *out_torsion_count = 0U;
    for (uint32_t i = 0U; i < max_n; ++i) {
        out_inv_factors[i] = 0;
        out_torsion[i] = UINT64_C(0);
    }
    if (rows == 0U || cols == 0U) {
        return 0;
    }

    flow_i128 (*w)[FLOW_SNF_MAX_N] = scratch->w;
    for (uint32_t i = 0U; i < rows; ++i) {
        for (uint32_t j = 0U; j < cols; ++j) {
            w[i][j] = (flow_i128)mat[(size_t)i * (size_t)cols + (size_t)j];
        }
    }

    uint32_t k = 0U;
    while (k < rows && k < cols) {
        uint32_t best_r = rows;
        uint32_t best_c = cols;
        flow_u128 best_abs = (flow_u128)0;
        for (uint32_t i = k; i < rows; ++i) {
            for (uint32_t j = k; j < cols; ++j) {
                if (w[i][j] != 0) {
                    flow_u128 av = flow_abs_i128_u128(w[i][j]);
                    if (best_r == rows || av < best_abs) {
                        best_r = i;
                        best_c = j;
                        best_abs = av;
                    }
                }
            }
        }
        if (best_r == rows) {
            break;
        }
        flow_snf__swap_rows(w, cols, k, best_r);
        flow_snf__swap_cols(w, rows, k, best_c);
        if (w[k][k] < 0) {
            for (uint32_t j = k; j < cols; ++j) {
                w[k][j] = -w[k][j];
            }
        }

        for (;;) {
            uint32_t progress = 0U;
            for (uint32_t i = k + 1U; i < rows; ++i) {
                if (w[i][k] != 0) {
                    flow_i128 q = flow_sdiv_i128(w[i][k], w[k][k]);
                    if (q != 0) {
                        for (uint32_t j = k; j < cols; ++j) {
                            w[i][j] -= q * w[k][j];
                        }
                    }
                    if (w[i][k] != 0) {
                        flow_snf__swap_rows(w, cols, k, i);
                        if (w[k][k] < 0) {
                            for (uint32_t j = k; j < cols; ++j) {
                                w[k][j] = -w[k][j];
                            }
                        }
                        progress = 1U;
                        break;
                    }
                }
            }
            if (progress != 0U) {
                continue;
            }
            for (uint32_t j = k + 1U; j < cols; ++j) {
                if (w[k][j] != 0) {
                    flow_i128 q = flow_sdiv_i128(w[k][j], w[k][k]);
                    if (q != 0) {
                        for (uint32_t i = k; i < rows; ++i) {
                            w[i][j] -= q * w[i][k];
                        }
                    }
                    if (w[k][j] != 0) {
                        flow_snf__swap_cols(w, rows, k, j);
                        if (w[k][k] < 0) {
                            for (uint32_t i = k; i < rows; ++i) {
                                w[i][k] = -w[i][k];
                            }
                        }
                        progress = 1U;
                        break;
                    }
                }
            }
            if (progress != 0U) {
                continue;
            }
            uint32_t bad_i = rows;
            for (uint32_t i = k + 1U; i < rows && bad_i == rows; ++i) {
                for (uint32_t j = k + 1U; j < cols; ++j) {
                    if (flow_smod_i128(w[i][j], w[k][k]) != 0) {
                        bad_i = i;
                        break;
                    }
                }
            }
            if (bad_i != rows) {
                for (uint32_t j = k; j < cols; ++j) {
                    w[k][j] += w[bad_i][j];
                }
                progress = 1U;
            }
            if (progress == 0U) {
                break;
            }
        }
        if (w[k][k] < 0) {
            w[k][k] = -w[k][k];
        }
        if (w[k][k] > (flow_i128)INT64_MAX) {
            return -1;
        }
        out_inv_factors[k] = (int64_t)w[k][k];
        if (out_inv_factors[k] > 1) {
            out_torsion[*out_torsion_count] = (uint64_t)out_inv_factors[k];
            (*out_torsion_count)++;
        }
        k++;
    }
    *out_rank = k;
    return 0;
}

static inline uint32_t flow_chain_pair_zero_i64(const int64_t *a, const int64_t *b, uint32_t m,
                                                uint32_t n, uint32_t p) {
    if (m == 0U || n == 0U || p == 0U) {
        return 1U;
    }
    if (a == NULL || b == NULL) {
        return 0U;
    }
    for (uint32_t i = 0U; i < m; ++i) {
        for (uint32_t j = 0U; j < p; ++j) {
            flow_i128 sum = 0;
            for (uint32_t r = 0U; r < n; ++r) {
                sum += (flow_i128)a[(size_t)i * (size_t)n + (size_t)r] *
                       (flow_i128)b[(size_t)r * (size_t)p + (size_t)j];
            }
            if (sum != 0) {
                return 0U;
            }
        }
    }
    return 1U;
}

static inline int flow_compute_homology_raw(
    uint32_t max_dim, uint32_t max_cx_f, uint32_t max_snf_n, const uint32_t f_cnt[FLOW_CX_MAX_DIMS],
    const int64_t *const d_ptrs[4], uint32_t *out_chain_sq_ok, uint32_t *out_euler_poincare_ok,
    uint32_t *out_torsion_count, int32_t *out_euler_f, int32_t *out_euler_b,
    uint32_t out_betti[FLOW_CX_MAX_DIMS], uint32_t *out_torsion_dim, uint64_t *out_torsion_order,
    flow_snf_scratch_t *scratch) {
    if (scratch == NULL || f_cnt == NULL || d_ptrs == NULL || out_chain_sq_ok == NULL ||
        out_euler_poincare_ok == NULL || out_torsion_count == NULL || out_euler_f == NULL ||
        out_euler_b == NULL || out_betti == NULL || out_torsion_dim == NULL ||
        out_torsion_order == NULL || max_dim >= FLOW_CX_MAX_DIMS || max_snf_n == 0U ||
        max_snf_n > FLOW_SNF_MAX_N || max_cx_f > max_snf_n) {
        return -1;
    }
    for (uint32_t d = 0U; d <= max_dim; ++d) {
        if (f_cnt[d] > max_cx_f) {
            return -1;
        }
        out_betti[d] = 0U;
    }
    for (uint32_t d = max_dim + 1U; d < FLOW_CX_MAX_DIMS; ++d) {
        out_betti[d] = 0U;
    }
    *out_torsion_count = 0U;
    for (uint32_t i = 0U; i < max_snf_n; ++i) {
        out_torsion_dim[i] = 0U;
        out_torsion_order[i] = UINT64_C(0);
    }

    *out_chain_sq_ok = 1U;
    for (uint32_t k = 1U; k < max_dim; ++k) {
        if (flow_chain_pair_zero_i64(d_ptrs[k - 1U], d_ptrs[k], f_cnt[k - 1U], f_cnt[k],
                                     f_cnt[k + 1U]) == 0U) {
            *out_chain_sq_ok = 0U;
        }
    }

    uint32_t ranks[FLOW_CX_MAX_DIMS + 1U] = {0U, 0U, 0U, 0U, 0U, 0U};
    for (uint32_t k = 1U; k <= max_dim; ++k) {
        uint32_t rank = 0U;
        uint32_t tcnt = 0U;
        int64_t inv_factors[FLOW_SNF_MAX_N];
        uint64_t torsion[FLOW_SNF_MAX_N];
        if (flow_snf_i64_raw(d_ptrs[k - 1U], f_cnt[k - 1U], f_cnt[k], max_snf_n, &rank, &tcnt,
                             inv_factors, torsion, scratch) != 0) {
            return -1;
        }
        ranks[k] = rank;
        for (uint32_t ti = 0U; ti < tcnt; ++ti) {
            if (*out_torsion_count < max_snf_n) {
                out_torsion_dim[*out_torsion_count] = k - 1U;
                out_torsion_order[*out_torsion_count] = torsion[ti];
                (*out_torsion_count)++;
            }
        }
    }

    int32_t ef = 0;
    int32_t eb = 0;
    for (uint32_t d = 0U; d <= max_dim; ++d) {
        int32_t bk = (int32_t)f_cnt[d] - (int32_t)ranks[d] - (int32_t)ranks[d + 1U];
        if (bk < 0) {
            return -1;
        }
        out_betti[d] = (uint32_t)bk;
        if ((d & 1U) == 0U) {
            ef += (int32_t)f_cnt[d];
            eb += bk;
        } else {
            ef -= (int32_t)f_cnt[d];
            eb -= bk;
        }
    }
    *out_euler_f = ef;
    *out_euler_b = eb;
    *out_euler_poincare_ok = (ef == eb) ? 1U : 0U;
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_SNF_RING0_H */
