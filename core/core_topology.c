#include "core_inline.h"

/* ----------------------------------------------------------------------------
 * Internal Chain Nilpotence & Exact Integer Smith Normal Form Helpers
 * ---------------------------------------------------------------------------- */

typedef struct {
    uint64_t w[3];
} core_topo_u192_t;

static inline void core_topo_u192_add_u128(core_topo_u192_t *acc, uint64_t lo, uint64_t hi) {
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

static inline void core_topo_mul_u64_to_u128(uint64_t a, uint64_t b,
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

static inline uint64_t core_topo_abs_u64(int64_t x) {
    return (x < 0) ? (UINT64_C(0) - (uint64_t)x) : (uint64_t)x;
}

static inline bool core_topo_checked_add_i64(int64_t a, int64_t b, int64_t *out) {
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

static inline bool core_topo_checked_sub_i64(int64_t a, int64_t b, int64_t *out) {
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

static inline bool core_topo_checked_neg_i64(int64_t a, int64_t *out) {
    if (a == INT64_MIN) {
        return false;
    }
    *out = (int64_t)(UINT64_C(0) - (uint64_t)a);
    return true;
}

static inline bool core_topo_checked_mul_i64(int64_t a, int64_t b, int64_t *out) {
    if (a == 0 || b == 0) {
        *out = 0;
        return true;
    }
    bool neg = ((a < 0) != (b < 0));
    uint64_t ua = core_topo_abs_u64(a);
    uint64_t ub = core_topo_abs_u64(b);
    uint64_t lo = UINT64_C(0);
    uint64_t hi = UINT64_C(0);
    core_topo_mul_u64_to_u128(ua, ub, &lo, &hi);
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

static inline bool core_topo_chain_check_nilpotent(const core_mat_i64_t *d_prev,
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
            core_topo_u192_t pos = {{UINT64_C(0), UINT64_C(0), UINT64_C(0)}};
            core_topo_u192_t neg = {{UINT64_C(0), UINT64_C(0), UINT64_C(0)}};
            for (uint32_t k = UINT32_C(0); k < d_prev->cols; ++k) {
                int64_t a = d_prev->data[i][k];
                int64_t b = d_curr->data[k][j];
                if (a == 0 || b == 0) {
                    continue;
                }
                uint64_t lo = UINT64_C(0);
                uint64_t hi = UINT64_C(0);
                core_topo_mul_u64_to_u128(core_topo_abs_u64(a), core_topo_abs_u64(b),
                                            &lo, &hi);
                if ((a < 0) != (b < 0)) {
                    core_topo_u192_add_u128(&neg, lo, hi);
                } else {
                    core_topo_u192_add_u128(&pos, lo, hi);
                }
            }
            if (pos.w[0] != neg.w[0] || pos.w[1] != neg.w[1] || pos.w[2] != neg.w[2]) {
                return false;
            }
        }
    }
    return true;
}

static inline void core_topo_chain_build_triangle_boundary(core_mat_i64_t *out_d1,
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

static inline void core_topo_snf_swap_rows(core_mat_i64_t *m, uint32_t r1, uint32_t r2) {
    if (r1 == r2) {
        return;
    }
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        int64_t tmp = m->data[r1][c];
        m->data[r1][c] = m->data[r2][c];
        m->data[r2][c] = tmp;
    }
}

static inline void core_topo_snf_swap_cols(core_mat_i64_t *m, uint32_t c1, uint32_t c2) {
    if (c1 == c2) {
        return;
    }
    for (uint32_t r = UINT32_C(0); r < m->rows; ++r) {
        int64_t tmp = m->data[r][c1];
        m->data[r][c1] = m->data[r][c2];
        m->data[r][c2] = tmp;
    }
}

static inline bool core_topo_snf_negate_row(core_mat_i64_t *m, uint32_t r) {
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        if (!core_topo_checked_neg_i64(m->data[r][c], &m->data[r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_topo_snf_row_sub_mul(core_mat_i64_t *m, uint32_t dst_r,
                                               uint32_t src_r, int64_t q) {
    if (q == 0) {
        return true;
    }
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        int64_t prod = 0;
        if (!core_topo_checked_mul_i64(q, m->data[src_r][c], &prod)) {
            return false;
        }
        if (!core_topo_checked_sub_i64(m->data[dst_r][c], prod, &m->data[dst_r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_topo_snf_col_sub_mul(core_mat_i64_t *m, uint32_t dst_c,
                                               uint32_t src_c, int64_t q) {
    if (q == 0) {
        return true;
    }
    for (uint32_t r = UINT32_C(0); r < m->rows; ++r) {
        int64_t prod = 0;
        if (!core_topo_checked_mul_i64(q, m->data[r][src_c], &prod)) {
            return false;
        }
        if (!core_topo_checked_sub_i64(m->data[r][dst_c], prod, &m->data[r][dst_c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_topo_snf_row_add(core_mat_i64_t *m, uint32_t dst_r, uint32_t src_r) {
    for (uint32_t c = UINT32_C(0); c < m->cols; ++c) {
        if (!core_topo_checked_add_i64(m->data[dst_r][c], m->data[src_r][c],
                                         &m->data[dst_r][c])) {
            return false;
        }
    }
    return true;
}

static inline bool core_topo_snf_i64(const core_mat_i64_t *mat, core_snf_result_t *out) {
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
                uint64_t av = core_topo_abs_u64(v);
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

        core_topo_snf_swap_rows(m, k, best_r);
        core_topo_snf_swap_cols(m, k, best_c);
        if (m->data[k][k] < 0) {
            if (!core_topo_snf_negate_row(m, k)) {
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
            if (!core_topo_snf_row_sub_mul(m, r, k, dm.quot)) {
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
            if (!core_topo_snf_col_sub_mul(m, c, k, dm.quot)) {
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
                    if (!core_topo_snf_row_add(m, k, r)) {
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
 * Cech 1-Cochain Holonomy & Coboundary Witnesses over Z4 and Klein-V4
 * ---------------------------------------------------------------------------- */

uint8_t core_z4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02) {
    return core_inline_z4_cycle3(e01, e12, e02);
}

bool core_z4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02, uint8_t out_phi[3]) {
    return core_inline_z4_is_coboundary3(e01, e12, e02, out_phi);
}

uint8_t core_v4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02) {
    return core_inline_v4_cycle3(e01, e12, e02);
}

bool core_v4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02, uint8_t out_phi[3]) {
    return core_inline_v4_is_coboundary3(e01, e12, e02, out_phi);
}

/* ----------------------------------------------------------------------------
 * Simplicial Chain Boundary Nilpotence (d_{k-1} * d_k == 0)
 * ---------------------------------------------------------------------------- */

bool core_chain_check_nilpotent(const core_mat_i64_t *d_prev, const core_mat_i64_t *d_curr) {
    return core_topo_chain_check_nilpotent(d_prev, d_curr);
}

void core_chain_build_triangle_boundary(core_mat_i64_t *out_d1, core_mat_i64_t *out_d2) {
    core_topo_chain_build_triangle_boundary(out_d1, out_d2);
}

/* ----------------------------------------------------------------------------
 * Exact Integer Smith Normal Form (Zero sdiv/udiv via core_inline_divmod_i64)
 * ---------------------------------------------------------------------------- */

bool core_snf_i64(const core_mat_i64_t *mat, core_snf_result_t *out) {
    return core_topo_snf_i64(mat, out);
}
