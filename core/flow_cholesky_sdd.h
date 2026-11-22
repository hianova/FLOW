#ifndef FLOW_CHOLESKY_SDD_H
#define FLOW_CHOLESKY_SDD_H

#include "flow.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_CHOLESKY_SDD — Layer 0 Zero-FP 128-Bit Integer Cholesky + SDD Verifier
 * ============================================================================
 * Pure-GPR C17 / C++20 clean header (zero host I/O, 0 FPU/SIMD, 0 udiv/sdiv,
 * 0 indirect calls, 0 heap). Formally backed by `Flow.CholeskySDD`.
 * ============================================================================ */

static inline int flow_verify_cholesky_sdd_i64(int n, int max_dim, const int64_t *A_sym,
                                               const int64_t *L_tri, int64_t mu_psd) {
    if (n <= 0 || max_dim <= 0 || n > max_dim || A_sym == NULL || L_tri == NULL) {
        return -1;
    }
    size_t nn = (size_t)n;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (A_sym[(size_t)i * nn + (size_t)j] != A_sym[(size_t)j * nn + (size_t)i]) {
                return -1;
            }
        }
    }
    for (int i = 0; i < n; ++i) {
        flow_i128 off = 0;
        flow_i128 diag = 0;
        for (int j = 0; j < n; ++j) {
            flow_i128 llt = 0;
            int kmax = (i < j) ? i : j;
            for (int k = 0; k <= kmax; ++k) {
                llt += (flow_i128)L_tri[(size_t)i * nn + (size_t)k] *
                       (flow_i128)L_tri[(size_t)j * nn + (size_t)k];
            }
            flow_i128 eij = (flow_i128)A_sym[(size_t)i * nn + (size_t)j] - llt;
            if (i == j) {
                diag = eij - (flow_i128)mu_psd;
            } else {
                off += (eij < 0) ? -eij : eij;
            }
        }
        if (diag < off) {
            return -1;
        }
    }
    return 0;
}

static inline int flow_cholesky_sdd_floor_i64(int n, int max_dim, const int64_t *A_sym,
                                              const int64_t *L_tri, int64_t *mu_psd_out) {
    if (n <= 0 || max_dim <= 0 || n > max_dim || A_sym == NULL || L_tri == NULL ||
        mu_psd_out == NULL) {
        return -1;
    }
    size_t nn = (size_t)n;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) {
            if (A_sym[(size_t)i * nn + (size_t)j] != A_sym[(size_t)j * nn + (size_t)i]) {
                return -1;
            }
        }
    }
    flow_i128 mu_best = 0;
    int first = 1;
    for (int i = 0; i < n; ++i) {
        flow_i128 off = 0;
        flow_i128 diag = 0;
        for (int j = 0; j < n; ++j) {
            flow_i128 llt = 0;
            int kmax = (i < j) ? i : j;
            for (int k = 0; k <= kmax; ++k) {
                llt += (flow_i128)L_tri[(size_t)i * nn + (size_t)k] *
                       (flow_i128)L_tri[(size_t)j * nn + (size_t)k];
            }
            flow_i128 eij = (flow_i128)A_sym[(size_t)i * nn + (size_t)j] - llt;
            if (i == j) {
                diag = eij;
            } else {
                off += (eij < 0) ? -eij : eij;
            }
        }
        flow_i128 row_floor = diag - off;
        if (first != 0 || row_floor < mu_best) {
            mu_best = row_floor;
            first = 0;
        }
    }
    if (mu_best > (flow_i128)INT64_MAX || mu_best < (flow_i128)INT64_MIN) {
        return -1;
    }
    int64_t mu_i64 = (int64_t)mu_best;
    *mu_psd_out = mu_i64;
    return flow_verify_cholesky_sdd_i64(n, max_dim, A_sym, L_tri, mu_i64);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_CHOLESKY_SDD_H */
