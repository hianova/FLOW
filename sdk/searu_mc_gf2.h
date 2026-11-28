#ifndef SEARU_MC_GF2_H
#define SEARU_MC_GF2_H

#include "searu.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * SEARU_MC_GF2 — Standalone GF(2) ANF-RREF & Multiplicative-Complexity Solver
 * ============================================================================
 * Split out of core/searu.h into sdk/ so Ring-0 kernel consumers remain free
 * of circuit-synthesis workspace structs and pass infrastructure.
 * ============================================================================ */

#define SEARU_MC_MAX_IN    8U
#define SEARU_MC_MAX_OUT   16U
#define SEARU_MC_MAX_AND   16U
#define SEARU_MC_MAX_BASIS (1U + SEARU_MC_MAX_IN + SEARU_MC_MAX_AND)

typedef struct {
    uint32_t n_in;
    uint32_t n_in_port0;
    uint32_t n_out;
    uint64_t target_tt[SEARU_MC_MAX_OUT][4];
    uint32_t max_and;
    uint32_t max_depth;
    uint32_t budget_scale;
    uint64_t seed;
} searu_mc_spec;

typedef struct {
    uint32_t num_and;
    uint32_t mult_depth;
    uint32_t iterations_run;
    uint32_t mode_used;
    uint32_t and_lhs_mask[SEARU_MC_MAX_AND];
    uint32_t and_rhs_mask[SEARU_MC_MAX_AND];
    uint32_t out_mask[SEARU_MC_MAX_OUT];
    bool exact;
} searu_mc_plan;

typedef struct {
    uint64_t x_tt[SEARU_MC_MAX_IN][4];
    uint64_t basis_tt[SEARU_MC_MAX_BASIS][4];
    uint64_t basis_anf[SEARU_MC_MAX_BASIS][4];
    uint64_t basis_deg_anf[SEARU_MC_MAX_BASIS][4];
    uint64_t target_anf[SEARU_MC_MAX_OUT][4];
    uint64_t target_deg_anf[SEARU_MC_MAX_OUT][4];
    uint64_t ech_vec[SEARU_MC_MAX_BASIS][4];
    uint32_t ech_lead[SEARU_MC_MAX_BASIS];
    uint32_t ech_comb[SEARU_MC_MAX_BASIS];
    uint64_t gray_comb[1024];
    uint64_t d2_piv[256][4];
    uint16_t d2_lead[256];
    uint8_t deg_pos[256];
    uint8_t deg_inv[256];
    uint8_t deg_of_pos[256];
    uint32_t deg2_end;
    uint32_t target_ls_codim;
    uint32_t target_d2_dim;
} searu_mc_ws;

#define SEARU_MC_SLP_MAX_TGTS 48U
#define SEARU_MC_SLP_MAX_SIGS 512U
#define SEARU_MC_SLP_WORDS    8U
#define SEARU_MC_SLP_SIG_ZERO UINT16_C(0xFFFF)

typedef struct {
    uint16_t lhs_sig;
    uint16_t rhs_sig;
    uint16_t stage;
} searu_mc_slp_xor;

typedef struct {
    uint64_t rem[SEARU_MC_SLP_MAX_TGTS][SEARU_MC_SLP_WORDS];
    uint32_t tgt_stage[SEARU_MC_SLP_MAX_TGTS];
    uint32_t sig_stage[SEARU_MC_SLP_MAX_SIGS];
    uint16_t step_lhs[SEARU_MC_SLP_MAX_SIGS];
    uint16_t step_rhs[SEARU_MC_SLP_MAX_SIGS];
    uint16_t step_stage[SEARU_MC_SLP_MAX_SIGS];
    uint16_t trial_lhs[SEARU_MC_SLP_MAX_SIGS];
    uint16_t trial_rhs[SEARU_MC_SLP_MAX_SIGS];
    uint16_t trial_stage[SEARU_MC_SLP_MAX_SIGS];
    uint16_t and_lhs_sig[SEARU_MC_MAX_AND];
    uint16_t and_rhs_sig[SEARU_MC_MAX_AND];
    uint16_t out_sig[SEARU_MC_MAX_OUT];
    uint16_t best_and_lhs[SEARU_MC_MAX_AND];
    uint16_t best_and_rhs[SEARU_MC_MAX_AND];
    uint16_t best_out_sig[SEARU_MC_MAX_OUT];
    uint32_t lhs_tgt[SEARU_MC_MAX_AND];
    uint32_t rhs_tgt[SEARU_MC_MAX_AND];
    uint32_t out_tgt[SEARU_MC_MAX_OUT];
} searu_mc_slp_ws;

typedef struct {
    uint32_t xor_naive;
    uint32_t xor_slp;
    uint32_t num_steps;
    uint32_t n_prim;
    uint32_t num_and;
    uint32_t n_out;
    searu_mc_slp_xor steps[SEARU_MC_SLP_MAX_SIGS];
    uint16_t and_lhs_sig[SEARU_MC_MAX_AND];
    uint16_t and_rhs_sig[SEARU_MC_MAX_AND];
    uint16_t out_sig[SEARU_MC_MAX_OUT];
} searu_mc_slp_plan;

#ifdef SEARU_EXPORT_MC_GF2
bool searu_solve_mc_gf2(searu_mc_plan *out, const searu_mc_spec *spec, searu_mc_ws *ws);
bool searu_mc_optimize_xor_slp(searu_mc_slp_plan *out_slp, const searu_mc_spec *spec,
                               const searu_mc_plan *plan, uint32_t trials, searu_mc_slp_ws *ws);
#define SEARU_MC_API
#else
#define SEARU_MC_API static inline
#endif

/* --- Layer 6: Pure-GPR F2 ANF-RREF & Bilinear Tensor Multiplicative-Complexity Synthesizer --- */

FLOW_FORCE_INL void searu__mc_active_mask(uint64_t mask[4], uint32_t n_in, uint32_t *out_nwords) {
    mask[0] = UINT64_C(0);
    mask[1] = UINT64_C(0);
    mask[2] = UINT64_C(0);
    mask[3] = UINT64_C(0);
    if (n_in < 6U) {
        uint32_t ns = UINT32_C(1) << n_in;
        mask[0] = (UINT64_C(1) << ns) - UINT64_C(1);
        *out_nwords = 1U;
    } else if (n_in == 6U) {
        mask[0] = UINT64_MAX;
        *out_nwords = 1U;
    } else if (n_in == 7U) {
        mask[0] = UINT64_MAX;
        mask[1] = UINT64_MAX;
        *out_nwords = 2U;
    } else {
        mask[0] = UINT64_MAX;
        mask[1] = UINT64_MAX;
        mask[2] = UINT64_MAX;
        mask[3] = UINT64_MAX;
        *out_nwords = 4U;
    }
}

FLOW_FORCE_INL void searu__mc_mobius256(uint64_t dst[4], const uint64_t src[4], uint32_t n_in,
                                        uint32_t n_words, const uint64_t mask[4]) {
    for (uint32_t w = 0U; w < 4U; ++w) {
        dst[w] = (w < n_words) ? (src[w] & mask[w]) : UINT64_C(0);
    }
    for (uint32_t w = 0U; w < n_words; ++w) {
        uint64_t v = dst[w];
        v ^= (v & UINT64_C(0x5555555555555555)) << 1U;
        if (n_in >= 2U) {
            v ^= (v & UINT64_C(0x3333333333333333)) << 2U;
        }
        if (n_in >= 3U) {
            v ^= (v & UINT64_C(0x0F0F0F0F0F0F0F0F)) << 4U;
        }
        if (n_in >= 4U) {
            v ^= (v & UINT64_C(0x00FF00FF00FF00FF)) << 8U;
        }
        if (n_in >= 5U) {
            v ^= (v & UINT64_C(0x0000FFFF0000FFFF)) << 16U;
        }
        if (n_in >= 6U) {
            v ^= (v & UINT64_C(0x00000000FFFFFFFF)) << 32U;
        }
        dst[w] = v;
    }
    if (n_in >= 7U) {
        dst[1] ^= dst[0];
        if (n_in >= 8U) {
            dst[3] ^= dst[2];
            dst[2] ^= dst[0];
            dst[3] ^= dst[1];
        }
    }
    for (uint32_t w = 0U; w < n_words; ++w) {
        dst[w] &= mask[w];
    }
}

FLOW_FORCE_INL uint32_t searu__mc_first_bit256(const uint64_t v[4], uint32_t n_words) {
    for (uint32_t w = 0U; w < n_words; ++w) {
        if (v[w] != UINT64_C(0)) {
            return (w << 6U) | searu_ctz64(v[w]);
        }
    }
    return 256U;
}

FLOW_FORCE_INL uint32_t searu__mc_last_bit256(const uint64_t v[4], uint32_t n_words) {
    for (int32_t w = (int32_t)n_words - 1; w >= 0; --w) {
        if (v[w] != UINT64_C(0)) {
            return ((uint32_t)w << 6U) | (63U - searu_clz64(v[w]));
        }
    }
    return 256U;
}

FLOW_FORCE_INL void searu__mc_init_deg_map(searu_mc_ws *ws, uint32_t n_in) {
    uint32_t n_states = UINT32_C(1) << n_in;
    uint32_t p = 0U;
    ws->deg2_end = 0U;
    for (uint32_t d = 0U; d <= n_in; ++d) {
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (searu_popcnt64((uint64_t)s) == d) {
                ws->deg_pos[s] = (uint8_t)p;
                ws->deg_inv[p] = (uint8_t)s;
                ws->deg_of_pos[p] = (uint8_t)d;
                ++p;
            }
        }
        if (d == 2U) {
            ws->deg2_end = p;
        }
    }
    if (n_in < 2U) {
        ws->deg2_end = p;
    }
}

FLOW_FORCE_INL void searu__mc_to_deg_anf(uint64_t dst[4], const uint64_t src[4],
                                         const searu_mc_ws *ws, uint32_t n_words) {
    for (uint32_t w = 0U; w < 4U; ++w) {
        dst[w] = UINT64_C(0);
    }
    for (uint32_t w = 0U; w < n_words; ++w) {
        uint64_t v = src[w];
        uint32_t base = w << 6U;
        while (v != UINT64_C(0)) {
            uint32_t b = searu_ctz64(v);
            uint32_t p = (uint32_t)ws->deg_pos[base + b];
            dst[p >> 6U] |= UINT64_C(1) << (p & 63U);
            v &= (v - UINT64_C(1));
        }
    }
}

FLOW_FORCE_INL void searu__mc_deg_to_anf(uint64_t dst[4], const uint64_t src[4],
                                         const searu_mc_ws *ws, uint32_t n_words) {
    for (uint32_t w = 0U; w < 4U; ++w) {
        dst[w] = UINT64_C(0);
    }
    for (uint32_t w = 0U; w < n_words; ++w) {
        uint64_t v = src[w];
        uint32_t base = w << 6U;
        while (v != UINT64_C(0)) {
            uint32_t b = searu_ctz64(v);
            uint32_t s = (uint32_t)ws->deg_inv[base + b];
            dst[s >> 6U] |= UINT64_C(1) << (s & 63U);
            v &= (v - UINT64_C(1));
        }
    }
}

FLOW_FORCE_INL bool searu__mc_is_quad_deg(const uint64_t deg_anf[4], uint32_t deg2_end,
                                          uint32_t n_words) {
    for (uint32_t w = 1U; w < n_words; ++w) {
        if (deg_anf[w] != UINT64_C(0)) {
            return false;
        }
    }
    return (deg_anf[0] >> deg2_end) == UINT64_C(0);
}

FLOW_FORCE_INL uint64_t searu__mc_shift64(uint64_t v, uint32_t a, uint32_t n_in) {
    if (n_in >= 1U) {
        uint64_t s =
            ((v & UINT64_C(0x5555555555555555)) << 1U) | ((v >> 1U) & UINT64_C(0x5555555555555555));
        v = flow_mux_u64(flow_mask_bool((a & 1U) != 0U), s, v);
    }
    if (n_in >= 2U) {
        uint64_t s =
            ((v & UINT64_C(0x3333333333333333)) << 2U) | ((v >> 2U) & UINT64_C(0x3333333333333333));
        v = flow_mux_u64(flow_mask_bool((a & 2U) != 0U), s, v);
    }
    if (n_in >= 3U) {
        uint64_t s =
            ((v & UINT64_C(0x0F0F0F0F0F0F0F0F)) << 4U) | ((v >> 4U) & UINT64_C(0x0F0F0F0F0F0F0F0F));
        v = flow_mux_u64(flow_mask_bool((a & 4U) != 0U), s, v);
    }
    if (n_in >= 4U) {
        uint64_t s =
            ((v & UINT64_C(0x00FF00FF00FF00FF)) << 8U) | ((v >> 8U) & UINT64_C(0x00FF00FF00FF00FF));
        v = flow_mux_u64(flow_mask_bool((a & 8U) != 0U), s, v);
    }
    if (n_in >= 5U) {
        uint64_t s = ((v & UINT64_C(0x0000FFFF0000FFFF)) << 16U) |
                     ((v >> 16U) & UINT64_C(0x0000FFFF0000FFFF));
        v = flow_mux_u64(flow_mask_bool((a & 16U) != 0U), s, v);
    }
    if (n_in >= 6U) {
        uint64_t s = ((v & UINT64_C(0x00000000FFFFFFFF)) << 32U) |
                     ((v >> 32U) & UINT64_C(0x00000000FFFFFFFF));
        v = flow_mux_u64(flow_mask_bool((a & 32U) != 0U), s, v);
    }
    return v;
}

FLOW_FORCE_INL void searu__mc_shift256(uint64_t dst[4], const uint64_t src[4], uint32_t a,
                                       uint32_t n_in, uint32_t n_words) {
    uint64_t t[4];
    for (uint32_t w = 0U; w < 4U; ++w) {
        t[w] = (w < n_words) ? searu__mc_shift64(src[w], a, (n_in < 6U) ? n_in : 6U) : UINT64_C(0);
    }
    if (n_in >= 7U && ((a & 64U) != 0U)) {
        uint64_t tmp0 = t[0];
        t[0] = t[1];
        t[1] = tmp0;
        if (n_in >= 8U) {
            uint64_t tmp2 = t[2];
            t[2] = t[3];
            t[3] = tmp2;
        }
    }
    if (n_in >= 8U && ((a & 128U) != 0U)) {
        uint64_t tmp0 = t[0];
        uint64_t tmp1 = t[1];
        t[0] = t[2];
        t[1] = t[3];
        t[2] = tmp0;
        t[3] = tmp1;
    }
    for (uint32_t w = 0U; w < 4U; ++w) {
        dst[w] = t[w];
    }
}

/* Exact Pure-GPR Linear-Structure Codimension (ls_codim) and 2nd-Derivative Span Dim (d2_span_dim).
 * Uses the exact identity Span{D_a D_b f} = Span{D_a D_{e_i} f : (a & 2^i) == 0}. */
FLOW_FORCE_INL void searu__mc_invariants64(uint64_t tt, uint32_t n_in, uint64_t active_m,
                                           uint32_t *out_ls_codim, uint32_t *out_d2_dim) {
    uint32_t n_states = UINT32_C(1) << n_in;
    uint64_t f = tt & active_m;
    uint32_t ls_count = 1U;
    for (uint32_t a = 1U; a < n_states; ++a) {
        uint64_t d = (f ^ searu__mc_shift64(f, a, n_in)) & active_m;
        if (d == UINT64_C(0) || d == active_m) {
            ++ls_count;
        }
    }
    uint32_t ls_dim = searu_ctz64((uint64_t)ls_count);
    *out_ls_codim = (n_in >= ls_dim) ? (n_in - ls_dim) : 0U;

    uint64_t piv_at[64];
    uint64_t has_piv = UINT64_C(0);
    uint32_t rank = 0U;
    for (uint32_t i = 0U; i < n_in; ++i) {
        uint64_t di = (f ^ searu__mc_shift64(f, UINT32_C(1) << i, n_in)) & active_m;
        if (di == UINT64_C(0) || di == active_m) {
            continue;
        }
        for (uint32_t a = 1U; a < n_states; ++a) {
            if (((a >> i) & 1U) != 0U) {
                continue;
            }
            uint64_t v = (di ^ searu__mc_shift64(di, a, n_in)) & active_m;
            while (v != UINT64_C(0)) {
                uint32_t lb = searu_ctz64(v);
                if (((has_piv >> lb) & UINT64_C(1)) != UINT64_C(0)) {
                    v ^= piv_at[lb];
                } else {
                    piv_at[lb] = v;
                    has_piv |= (UINT64_C(1) << lb);
                    ++rank;
                    if (rank >= 64U) {
                        *out_d2_dim = rank;
                        return;
                    }
                    break;
                }
            }
        }
    }
    *out_d2_dim = rank;
}

FLOW_FORCE_INL void searu__mc_invariants256(searu_mc_ws *ws, const uint64_t tt[4], uint32_t n_in,
                                            uint32_t n_words, const uint64_t active_mask[4],
                                            uint32_t *out_ls_codim, uint32_t *out_d2_dim) {
    if (n_words == 1U) {
        searu__mc_invariants64(tt[0], n_in, active_mask[0], out_ls_codim, out_d2_dim);
        return;
    }
    uint32_t n_states = UINT32_C(1) << n_in;
    uint32_t ls_count = 1U;
    for (uint32_t a = 1U; a < n_states; ++a) {
        uint64_t sh[4];
        searu__mc_shift256(sh, tt, a, n_in, n_words);
        bool all_z = true;
        bool all_o = true;
        for (uint32_t w = 0U; w < n_words; ++w) {
            uint64_t d = (tt[w] ^ sh[w]) & active_mask[w];
            if (d != UINT64_C(0)) {
                all_z = false;
            }
            if (d != active_mask[w]) {
                all_o = false;
            }
        }
        if (all_z || all_o) {
            ++ls_count;
        }
    }
    uint32_t ls_dim = searu_ctz64((uint64_t)ls_count);
    *out_ls_codim = (n_in >= ls_dim) ? (n_in - ls_dim) : 0U;

    uint32_t rank = 0U;
    for (uint32_t i = 0U; i < n_in; ++i) {
        uint64_t sh_i[4];
        uint64_t di[4];
        searu__mc_shift256(sh_i, tt, UINT32_C(1) << i, n_in, n_words);
        bool dz = true;
        bool do1 = true;
        for (uint32_t w = 0U; w < n_words; ++w) {
            di[w] = (tt[w] ^ sh_i[w]) & active_mask[w];
            if (di[w] != UINT64_C(0)) {
                dz = false;
            }
            if (di[w] != active_mask[w]) {
                do1 = false;
            }
        }
        if (dz || do1) {
            continue;
        }
        for (uint32_t a = 1U; a < n_states; ++a) {
            if (((a >> i) & 1U) != 0U) {
                continue;
            }
            uint64_t sh_a[4];
            uint64_t v[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
            searu__mc_shift256(sh_a, di, a, n_in, n_words);
            for (uint32_t w = 0U; w < n_words; ++w) {
                v[w] = (di[w] ^ sh_a[w]) & active_mask[w];
            }
            for (uint32_t q = 0U; q < rank; ++q) {
                uint32_t lb = (uint32_t)ws->d2_lead[q];
                if (((v[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                    for (uint32_t w = 0U; w < n_words; ++w) {
                        v[w] ^= ws->d2_piv[q][w];
                    }
                }
            }
            uint32_t lead = searu__mc_first_bit256(v, n_words);
            if (lead < 256U) {
                for (uint32_t w = 0U; w < 4U; ++w) {
                    ws->d2_piv[rank][w] = v[w];
                }
                ws->d2_lead[rank] = (uint16_t)lead;
                ++rank;
                if (rank >= 256U) {
                    *out_d2_dim = rank;
                    return;
                }
            }
        }
    }
    *out_d2_dim = rank;
}

FLOW_FORCE_INL uint32_t searu__mc_dickson_quad(const uint64_t anf[4], uint32_t n_in,
                                               uint32_t *opt_lhs, uint32_t *opt_rhs) {
    uint8_t adj[SEARU_MC_MAX_IN];
    for (uint32_t i = 0U; i < SEARU_MC_MAX_IN; ++i) {
        adj[i] = 0U;
    }
    for (uint32_t p = 0U; p < n_in; ++p) {
        for (uint32_t q = p + 1U; q < n_in; ++q) {
            uint32_t s = (UINT32_C(1) << p) | (UINT32_C(1) << q);
            if (((anf[s >> 6U] >> (s & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                adj[p] = (uint8_t)(adj[p] | (UINT8_C(1) << q));
                adj[q] = (uint8_t)(adj[q] | (UINT8_C(1) << p));
            }
        }
    }

    uint32_t r = 0U;
    for (uint32_t step = 0U; step < (SEARU_MC_MAX_IN >> 1U); ++step) {
        uint32_t p = n_in;
        for (uint32_t i = 0U; i < n_in; ++i) {
            if (adj[i] != 0U) {
                p = i;
                break;
            }
        }
        if (p >= n_in) {
            break;
        }
        uint32_t q = searu_ctz64((uint64_t)adj[p]);
        uint32_t u = (uint32_t)adj[p] & ~(UINT32_C(1) << q);
        uint32_t v = (uint32_t)adj[q] & ~(UINT32_C(1) << p);

        if (opt_lhs != NULL && opt_rhs != NULL) {
            opt_lhs[r] = (UINT32_C(1) << (1U + p)) ^ (v << 1U);
            opt_rhs[r] = (UINT32_C(1) << (1U + q)) ^ (u << 1U);
        }
        ++r;

        adj[p] = 0U;
        adj[q] = 0U;
        for (uint32_t a = 0U; a < n_in; ++a) {
            if (a == p || a == q) {
                continue;
            }
            adj[a] = (uint8_t)(adj[a] & ~((UINT8_C(1) << p) | (UINT8_C(1) << q)));
            uint32_t va = (v >> a) & 1U;
            uint32_t ua = (u >> a) & 1U;
            for (uint32_t b = a + 1U; b < n_in; ++b) {
                if (b == p || b == q) {
                    continue;
                }
                uint32_t vb = (v >> b) & 1U;
                uint32_t ub = (u >> b) & 1U;
                uint32_t flip = (va & ub) ^ (vb & ua);
                if (flip != 0U) {
                    adj[a] = (uint8_t)(adj[a] ^ (UINT8_C(1) << b));
                    adj[b] = (uint8_t)(adj[b] ^ (UINT8_C(1) << a));
                }
            }
        }
    }
    return r;
}

/* Exact F2 rank of 1-variable partial derivatives {d(f4)/dx_i} of the homogeneous degree-4 part.
 * Any K=3 degree-4 circuit has f4 = u0*v0*l1*l2 (<= 4 linear forms), so rank >= 5 proves MC >= 4.
 */
FLOW_FORCE_INL uint32_t searu__mc_deg4_deriv_rank(const uint64_t anf[4], uint32_t n_in,
                                                  uint32_t n_words) {
    uint64_t f4[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    uint32_t n_states = UINT32_C(1) << n_in;
    for (uint32_t s = 0U; s < n_states; ++s) {
        if (searu_popcnt64((uint64_t)s) == 4U &&
            ((anf[s >> 6U] >> (s & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
            f4[s >> 6U] |= UINT64_C(1) << (s & 63U);
        }
    }
    uint64_t piv[SEARU_MC_MAX_IN][4];
    uint32_t piv_lead[SEARU_MC_MAX_IN];
    uint32_t rank = 0U;
    for (uint32_t i = 0U; i < n_in; ++i) {
        uint64_t df[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint32_t bi = UINT32_C(1) << i;
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (((s & bi) != 0U) && (((f4[s >> 6U] >> (s & 63U)) & UINT64_C(1)) != UINT64_C(0))) {
                uint32_t sub = s ^ bi;
                df[sub >> 6U] |= UINT64_C(1) << (sub & 63U);
            }
        }
        for (uint32_t q = 0U; q < rank; ++q) {
            uint32_t lb = piv_lead[q];
            if (((df[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                for (uint32_t w = 0U; w < n_words; ++w) {
                    df[w] ^= piv[q][w];
                }
            }
        }
        uint32_t lead = searu__mc_first_bit256(df, n_words);
        if (lead < 256U) {
            for (uint32_t w = 0U; w < 4U; ++w) {
                piv[rank][w] = df[w];
            }
            piv_lead[rank] = lead;
            ++rank;
        }
    }
    return rank;
}

FLOW_FORCE_INL uint32_t searu__mc_anf_rref_deg(const searu_mc_spec *spec, searu_mc_ws *ws,
                                               uint32_t K, uint32_t n_words,
                                               uint32_t out_mask[SEARU_MC_MAX_OUT],
                                               uint32_t *out_dep_gates, uint32_t *out_uncov,
                                               uint64_t *out_w_err, uint32_t *out_max_rem_deg,
                                               uint64_t out_rem_deg0[4], uint32_t *out_prefix_k,
                                               uint32_t *out_prefix_dr, uint32_t *dl_out,
                                               uint32_t *dr_out, uint32_t max_depth) {
    uint32_t n_ech = 0U;
    uint32_t dep_g = 0U;
    uint32_t n_prim = 1U + spec->n_in;
    uint64_t prim_mask = (UINT64_C(1) << n_prim) - UINT64_C(1);

    if (out_prefix_k != NULL) {
        *out_prefix_k = K;
    }

    for (uint32_t k = 0U; k < K; ++k) {
        uint32_t idx = n_prim + k;
        uint64_t cur[4];
        for (uint32_t w = 0U; w < 4U; ++w) {
            cur[w] = (w < n_words) ? ws->basis_deg_anf[idx][w] : UINT64_C(0);
        }
        uint32_t comb = (UINT32_C(1) << idx) ^ (uint32_t)(cur[0] & prim_mask);
        cur[0] &= ~prim_mask;

        for (uint32_t q = 0U; q < n_ech; ++q) {
            uint32_t lb = ws->ech_lead[q];
            if (((cur[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                for (uint32_t w = 0U; w < n_words; ++w) {
                    cur[w] ^= ws->ech_vec[q][w];
                }
                comb ^= ws->ech_comb[q];
            }
        }
        uint32_t lead = searu__mc_last_bit256(cur, n_words);
        if (lead >= 256U) {
            dep_g |= (UINT32_C(1) << k);
        } else {
            uint32_t lw = lead >> 6U;
            uint32_t lb = lead & 63U;
            for (uint32_t q = 0U; q < n_ech; ++q) {
                if (((ws->ech_vec[q][lw] >> lb) & UINT64_C(1)) != UINT64_C(0)) {
                    for (uint32_t w = 0U; w < n_words; ++w) {
                        ws->ech_vec[q][w] ^= cur[w];
                    }
                    ws->ech_comb[q] ^= comb;
                }
            }
            for (uint32_t w = 0U; w < 4U; ++w) {
                ws->ech_vec[n_ech][w] = cur[w];
            }
            ws->ech_lead[n_ech] = lead;
            ws->ech_comb[n_ech] = comb;
            ++n_ech;
        }

        /* Prefix Quadratic-Residual Dickson Tail-Close check (single-output) */
        if (out_prefix_k != NULL && spec->n_out == 1U && max_depth >= 1U && (k + 1U) < K) {
            uint64_t prem[4];
            for (uint32_t w = 0U; w < 4U; ++w) {
                prem[w] = (w < n_words) ? ws->target_deg_anf[0][w] : UINT64_C(0);
            }
            prem[0] &= ~prim_mask;
            for (uint32_t q = 0U; q < n_ech; ++q) {
                uint32_t plb = ws->ech_lead[q];
                if (((prem[plb >> 6U] >> (plb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                    for (uint32_t w = 0U; w < n_words; ++w) {
                        prem[w] ^= ws->ech_vec[q][w];
                    }
                }
            }
            if (searu__mc_is_quad_deg(prem, ws->deg2_end, n_words)) {
                uint64_t nat[4];
                searu__mc_deg_to_anf(nat, prem, ws, n_words);
                uint32_t dr = searu__mc_dickson_quad(nat, spec->n_in, dl_out, dr_out);
                if (dr <= (K - (k + 1U))) {
                    *out_prefix_k = k + 1U;
                    *out_prefix_dr = dr;
                    return 0U;
                }
            }
        }
    }

    uint32_t err = 0U;
    uint64_t w_err = UINT64_C(0);
    uint32_t max_rem_deg = 0U;
    uint64_t uncov_v[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint64_t rem[4];
        for (uint32_t w = 0U; w < 4U; ++w) {
            rem[w] = (w < n_words) ? ws->target_deg_anf[o][w] : UINT64_C(0);
        }
        uint32_t om = (uint32_t)(rem[0] & prim_mask);
        rem[0] &= ~prim_mask;
        for (uint32_t q = 0U; q < n_ech; ++q) {
            uint32_t lb = ws->ech_lead[q];
            if (((rem[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                for (uint32_t w = 0U; w < n_words; ++w) {
                    rem[w] ^= ws->ech_vec[q][w];
                }
                om ^= ws->ech_comb[q];
            }
        }
        out_mask[o] = om;
        if (o == 0U && out_rem_deg0 != NULL) {
            for (uint32_t w = 0U; w < 4U; ++w) {
                out_rem_deg0[w] = rem[w];
            }
        }
        for (uint32_t w = 0U; w < n_words; ++w) {
            uint64_t rw = rem[w];
            err += searu_popcnt64(rw);
            uncov_v[w] |= rw;
            uint32_t base = w << 6U;
            while (rw != UINT64_C(0)) {
                uint32_t b = searu_ctz64(rw);
                uint32_t d = (uint32_t)ws->deg_of_pos[base + b];
                if (d > max_rem_deg) {
                    max_rem_deg = d;
                }
                if (d >= 2U) {
                    w_err += ((uint64_t)d * (uint64_t)(d - 1U)) >> 1U;
                }
                rw &= (rw - UINT64_C(1));
            }
        }
    }
    uint32_t uncov = 0U;
    for (uint32_t w = 0U; w < n_words; ++w) {
        uncov += searu_popcnt64(uncov_v[w]);
    }
    if (out_dep_gates != NULL) {
        *out_dep_gates = dep_g;
    }
    if (out_uncov != NULL) {
        *out_uncov = uncov;
    }
    if (out_w_err != NULL) {
        *out_w_err = w_err;
    }
    if (out_max_rem_deg != NULL) {
        *out_max_rem_deg = max_rem_deg;
    }
    return err;
}

FLOW_FORCE_INL bool searu__mc_try_active_tail_close(const searu_mc_spec *spec, searu_mc_ws *ws,
                                                    uint32_t K, uint32_t max_depth,
                                                    uint32_t n_words, uint32_t dep_gates,
                                                    uint32_t L_io[], uint32_t R_io[]) {
    if (spec->n_out != 1U || max_depth < 1U || K <= 1U) {
        return false;
    }
    uint32_t n_prim = 1U + spec->n_in;
    uint64_t prim_mask = (UINT64_C(1) << n_prim) - UINT64_C(1);

    bool keep[SEARU_MC_MAX_AND];
    for (uint32_t k = 0U; k < K; ++k) {
        bool is_high = !searu__mc_is_quad_deg(ws->basis_deg_anf[n_prim + k], ws->deg2_end, n_words);
        bool is_dep = ((dep_gates >> k) & 1U) != 0U;
        keep[k] = is_high && !is_dep;
    }
    for (int32_t k = (int32_t)K - 1; k >= 0; --k) {
        if (keep[k]) {
            uint32_t sub = (L_io[k] | R_io[k]) >> n_prim;
            for (uint32_t j = 0U; j < (uint32_t)k; ++j) {
                if (((sub >> j) & 1U) != 0U) {
                    keep[j] = true;
                }
            }
        }
    }
    uint32_t n_keep = 0U;
    for (uint32_t k = 0U; k < K; ++k) {
        if (keep[k]) {
            ++n_keep;
        }
    }
    if (n_keep == 0U || n_keep >= K) {
        return false;
    }

    uint32_t n_ech = 0U;
    for (uint32_t k = 0U; k < K; ++k) {
        if (!keep[k]) {
            continue;
        }
        uint64_t cur[4];
        for (uint32_t w = 0U; w < 4U; ++w) {
            cur[w] = (w < n_words) ? ws->basis_deg_anf[n_prim + k][w] : UINT64_C(0);
        }
        cur[0] &= ~prim_mask;
        for (uint32_t q = 0U; q < n_ech; ++q) {
            uint32_t lb = ws->ech_lead[q];
            if (((cur[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                for (uint32_t w = 0U; w < n_words; ++w) {
                    cur[w] ^= ws->ech_vec[q][w];
                }
            }
        }
        uint32_t lead = searu__mc_last_bit256(cur, n_words);
        if (lead < 256U) {
            uint32_t lw = lead >> 6U;
            uint32_t lb = lead & 63U;
            for (uint32_t q = 0U; q < n_ech; ++q) {
                if (((ws->ech_vec[q][lw] >> lb) & UINT64_C(1)) != UINT64_C(0)) {
                    for (uint32_t w = 0U; w < n_words; ++w) {
                        ws->ech_vec[q][w] ^= cur[w];
                    }
                }
            }
            for (uint32_t w = 0U; w < 4U; ++w) {
                ws->ech_vec[n_ech][w] = cur[w];
            }
            ws->ech_lead[n_ech] = lead;
            ++n_ech;
        }
    }

    uint64_t rem[4];
    for (uint32_t w = 0U; w < 4U; ++w) {
        rem[w] = (w < n_words) ? ws->target_deg_anf[0][w] : UINT64_C(0);
    }
    rem[0] &= ~prim_mask;
    for (uint32_t q = 0U; q < n_ech; ++q) {
        uint32_t lb = ws->ech_lead[q];
        if (((rem[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
            for (uint32_t w = 0U; w < n_words; ++w) {
                rem[w] ^= ws->ech_vec[q][w];
            }
        }
    }
    if (!searu__mc_is_quad_deg(rem, ws->deg2_end, n_words)) {
        return false;
    }

    uint64_t nat[4];
    searu__mc_deg_to_anf(nat, rem, ws, n_words);
    uint32_t dl[SEARU_MC_MAX_AND];
    uint32_t dr[SEARU_MC_MAX_AND];
    uint32_t r = searu__mc_dickson_quad(nat, spec->n_in, dl, dr);
    if (r > (K - n_keep)) {
        return false;
    }

    /* Compact kept gates + append closed-form Dickson gates */
    uint32_t remap[SEARU_MC_MAX_AND];
    uint32_t nk = 0U;
    uint32_t newL[SEARU_MC_MAX_AND];
    uint32_t newR[SEARU_MC_MAX_AND];
    uint32_t pmask32 = (UINT32_C(1) << n_prim) - UINT32_C(1);
    for (uint32_t k = 0U; k < K; ++k) {
        if (!keep[k]) {
            remap[k] = 0U;
            continue;
        }
        uint32_t lm = L_io[k] & pmask32;
        uint32_t rm = R_io[k] & pmask32;
        for (uint32_t j = 0U; j < k; ++j) {
            if (!keep[j]) {
                continue;
            }
            if (((L_io[k] >> (n_prim + j)) & 1U) != 0U) {
                lm |= UINT32_C(1) << (n_prim + remap[j]);
            }
            if (((R_io[k] >> (n_prim + j)) & 1U) != 0U) {
                rm |= UINT32_C(1) << (n_prim + remap[j]);
            }
        }
        newL[nk] = lm;
        newR[nk] = rm;
        remap[k] = nk++;
    }
    for (uint32_t j = 0U; j < r; ++j) {
        newL[nk] = dl[j];
        newR[nk] = dr[j];
        ++nk;
    }
    for (uint32_t k = nk; k < K; ++k) {
        newL[k] = 0U;
        newR[k] = 0U;
    }
    for (uint32_t k = 0U; k < K; ++k) {
        L_io[k] = newL[k];
        R_io[k] = newR[k];
    }
    return true;
}

FLOW_FORCE_INL uint64_t searu__mc_eval_inc(
    const searu_mc_spec *spec, searu_mc_ws *ws, uint32_t K, uint32_t max_depth, uint32_t n_words,
    const uint64_t active_mask[4], uint32_t max_tgt_deg, uint32_t lhs_m[], uint32_t rhs_m[],
    bool allow_tail_close, uint32_t dirty_k, uint32_t depths_io[SEARU_MC_MAX_BASIS],
    uint32_t eff_l_io[SEARU_MC_MAX_AND], uint32_t eff_r_io[SEARU_MC_MAX_AND], uint32_t out_mask[],
    uint32_t *out_dead_gates, uint32_t *out_err, uint32_t *out_dmax) {
    uint32_t n_prim = 1U + spec->n_in;
    for (uint32_t i = 0U; i < n_prim; ++i) {
        depths_io[i] = 0U;
    }
    uint32_t dmax = 0U;
    for (uint32_t k = 0U; k < dirty_k && k < K; ++k) {
        if (depths_io[n_prim + k] > dmax) {
            dmax = depths_io[n_prim + k];
        }
    }
    for (uint32_t k = dirty_k; k < K; ++k) {
        uint32_t avail = (UINT32_C(1) << n_prim) - UINT32_C(1);
        for (uint32_t r = 0U; r < k; ++r) {
            if (depths_io[n_prim + r] < max_depth) {
                avail |= (UINT32_C(1) << (n_prim + r));
            }
        }
        uint32_t lm = lhs_m[k] & avail;
        uint32_t rm = rhs_m[k] & avail;
        eff_l_io[k] = lm;
        eff_r_io[k] = rm;

        uint64_t lv[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint64_t rv[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint32_t md = 0U;
        uint32_t m = lm;
        while (m != 0U) {
            uint32_t idx = searu_ctz64((uint64_t)m);
            for (uint32_t w = 0U; w < n_words; ++w) {
                lv[w] ^= ws->basis_tt[idx][w];
            }
            if (depths_io[idx] > md) {
                md = depths_io[idx];
            }
            m &= (m - 1U);
        }
        m = rm;
        while (m != 0U) {
            uint32_t idx = searu_ctz64((uint64_t)m);
            for (uint32_t w = 0U; w < n_words; ++w) {
                rv[w] ^= ws->basis_tt[idx][w];
            }
            if (depths_io[idx] > md) {
                md = depths_io[idx];
            }
            m &= (m - 1U);
        }
        uint32_t bid = n_prim + k;
        for (uint32_t w = 0U; w < n_words; ++w) {
            ws->basis_tt[bid][w] = (lv[w] & rv[w]) & active_mask[w];
        }
        searu__mc_mobius256(ws->basis_anf[bid], ws->basis_tt[bid], spec->n_in, n_words,
                            active_mask);
        searu__mc_to_deg_anf(ws->basis_deg_anf[bid], ws->basis_anf[bid], ws, n_words);
        uint32_t kd = (lm != 0U && rm != 0U) ? (md + 1U) : 0U;
        depths_io[bid] = kd;
        if (kd > dmax) {
            dmax = kd;
        }
    }

    uint32_t max_bdeg = 1U;
    uint32_t hi_ex = 0U;
    if (spec->n_out == 1U) {
        for (uint32_t k = 0U; k < K; ++k) {
            uint32_t lb = searu__mc_last_bit256(ws->basis_deg_anf[n_prim + k], n_words);
            if (lb < 256U) {
                uint32_t bd = (uint32_t)ws->deg_of_pos[lb];
                if (bd <= max_tgt_deg && bd > max_bdeg) {
                    max_bdeg = bd;
                }
                if (bd > max_tgt_deg) {
                    ++hi_ex;
                }
            }
        }
    }

    uint32_t dep_gates = 0U;
    uint32_t uncov = 0U;
    uint64_t w_err = UINT64_C(0);
    uint32_t max_rem_deg = 0U;
    uint64_t rem_deg0[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    uint32_t prefix_k = K;
    uint32_t prefix_dr = 0U;
    uint32_t dl_tail[SEARU_MC_MAX_AND];
    uint32_t dr_tail[SEARU_MC_MAX_AND];
    bool try_prefix = allow_tail_close && (max_tgt_deg <= 4U);

    uint32_t err = searu__mc_anf_rref_deg(
        spec, ws, K, n_words, out_mask, &dep_gates, &uncov, &w_err, &max_rem_deg, rem_deg0,
        try_prefix ? &prefix_k : NULL, &prefix_dr, dl_tail, dr_tail, max_depth);

    if (try_prefix && prefix_k < K) {
        for (uint32_t k = 0U; k < prefix_k; ++k) {
            lhs_m[k] = eff_l_io[k];
            rhs_m[k] = eff_r_io[k];
        }
        for (uint32_t j = 0U; j < prefix_dr; ++j) {
            lhs_m[prefix_k + j] = dl_tail[j];
            rhs_m[prefix_k + j] = dr_tail[j];
        }
        for (uint32_t k = prefix_k + prefix_dr; k < K; ++k) {
            lhs_m[k] = 0U;
            rhs_m[k] = 0U;
        }
        *out_dead_gates = 0U;
        *out_err = 0U;
        *out_dmax = dmax;
        return UINT64_C(0);
    }

    if (allow_tail_close && err > 0U && spec->n_out == 1U && (max_rem_deg <= 3U || err <= 8U)) {
        for (uint32_t k = 0U; k < K; ++k) {
            lhs_m[k] = eff_l_io[k];
            rhs_m[k] = eff_r_io[k];
        }
        if (searu__mc_try_active_tail_close(spec, ws, K, max_depth, n_words, dep_gates, lhs_m,
                                            rhs_m)) {
            *out_dead_gates = 0U;
            *out_err = 0U;
            *out_dmax = dmax;
            return UINT64_C(0);
        }
    }

    uint32_t dead_g = dep_gates;
    for (uint32_t k = 0U; k < K; ++k) {
        if (eff_l_io[k] <= 1U || eff_r_io[k] <= 1U || eff_l_io[k] == eff_r_io[k] ||
            (eff_l_io[k] ^ eff_r_io[k]) == 1U) {
            dead_g |= (UINT32_C(1) << k);
        }
    }
    *out_dead_gates = dead_g;
    *out_err = err;
    *out_dmax = dmax;
    if (err == 0U) {
        return UINT64_C(0);
    }

    if (spec->n_out == 1U) {
        if (max_rem_deg <= 2U) {
            uint64_t nat[4];
            searu__mc_deg_to_anf(nat, rem_deg0, ws, n_words);
            uint32_t drank = searu__mc_dickson_quad(nat, spec->n_in, NULL, NULL);
            return ((uint64_t)drank << 10U) + (w_err << 6U) +
                   ((uint64_t)searu_popcnt64(dep_gates) << 1U);
        }
        uint64_t deg_def =
            (max_rem_deg > max_bdeg) ? (uint64_t)(max_rem_deg - max_bdeg) : UINT64_C(0);
        return UINT64_C(65536) + (w_err << 10U) + (deg_def << 9U) + ((uint64_t)hi_ex << 7U) +
               ((uint64_t)uncov << 5U) + ((uint64_t)err << 2U) + (uint64_t)searu_popcnt64(dead_g);
    }

    return (w_err << 10U) + ((uint64_t)uncov << 5U) + ((uint64_t)err << 2U) +
           (uint64_t)searu_popcnt64(dead_g);
}

FLOW_FORCE_INL uint64_t searu__mc_eval_general(const searu_mc_spec *spec, searu_mc_ws *ws,
                                               uint32_t K, uint32_t max_depth, uint32_t n_words,
                                               const uint64_t active_mask[4], uint32_t lhs_m[],
                                               uint32_t rhs_m[], bool allow_tail_close,
                                               uint32_t *opt_eff_l, uint32_t *opt_eff_r,
                                               uint32_t out_mask[], uint32_t *out_dead_gates,
                                               uint32_t *out_err, uint32_t *out_dmax) {
    uint32_t depths[SEARU_MC_MAX_BASIS];
    uint32_t eff_l[SEARU_MC_MAX_AND];
    uint32_t eff_r[SEARU_MC_MAX_AND];
    uint64_t sc = searu__mc_eval_inc(spec, ws, K, max_depth, n_words, active_mask, spec->n_in,
                                     lhs_m, rhs_m, allow_tail_close, 0U, depths, eff_l, eff_r,
                                     out_mask, out_dead_gates, out_err, out_dmax);
    if (opt_eff_l != NULL && opt_eff_r != NULL) {
        for (uint32_t k = 0U; k < K; ++k) {
            opt_eff_l[k] = eff_l[k];
            opt_eff_r[k] = eff_r[k];
        }
    }
    return sc;
}

FLOW_FORCE_INL bool searu__mc_verify_plan(const searu_mc_spec *spec, searu_mc_ws *ws,
                                          const searu_mc_plan *plan, uint32_t n_words,
                                          const uint64_t active_mask[4], uint32_t *out_depth) {
    uint32_t depths[SEARU_MC_MAX_BASIS];
    for (uint32_t i = 0U; i < 1U + spec->n_in; ++i) {
        depths[i] = 0U;
    }
    for (uint32_t w = 0U; w < n_words; ++w) {
        ws->basis_tt[0][w] = active_mask[w];
    }
    for (uint32_t i = 0U; i < spec->n_in; ++i) {
        for (uint32_t w = 0U; w < n_words; ++w) {
            ws->basis_tt[1U + i][w] = ws->x_tt[i][w] & active_mask[w];
        }
    }
    uint32_t max_d = 0U;
    for (uint32_t k = 0U; k < plan->num_and; ++k) {
        uint32_t base = 1U + spec->n_in + k;
        uint32_t lm = plan->and_lhs_mask[k] & ((UINT32_C(1) << base) - UINT32_C(1));
        uint32_t rm = plan->and_rhs_mask[k] & ((UINT32_C(1) << base) - UINT32_C(1));
        uint64_t lv[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint64_t rv[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint32_t md = 0U;
        uint32_t m = lm;
        while (m != 0U) {
            uint32_t idx = searu_ctz64((uint64_t)m);
            for (uint32_t w = 0U; w < n_words; ++w) {
                lv[w] ^= ws->basis_tt[idx][w];
            }
            if (depths[idx] > md) {
                md = depths[idx];
            }
            m &= (m - 1U);
        }
        m = rm;
        while (m != 0U) {
            uint32_t idx = searu_ctz64((uint64_t)m);
            for (uint32_t w = 0U; w < n_words; ++w) {
                rv[w] ^= ws->basis_tt[idx][w];
            }
            if (depths[idx] > md) {
                md = depths[idx];
            }
            m &= (m - 1U);
        }
        for (uint32_t w = 0U; w < n_words; ++w) {
            ws->basis_tt[base][w] = (lv[w] & rv[w]) & active_mask[w];
        }
        depths[base] = (lm != 0U && rm != 0U) ? (md + 1U) : 0U;
        if (depths[base] > max_d) {
            max_d = depths[base];
        }
    }
    if (out_depth != NULL) {
        *out_depth = max_d;
    }
    uint32_t n_b = 1U + spec->n_in + plan->num_and;
    uint32_t valid_b = (UINT32_C(1) << n_b) - UINT32_C(1);
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint64_t acc[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        uint32_t m = plan->out_mask[o] & valid_b;
        while (m != 0U) {
            uint32_t idx = searu_ctz64((uint64_t)m);
            for (uint32_t w = 0U; w < n_words; ++w) {
                acc[w] ^= ws->basis_tt[idx][w];
            }
            m &= (m - 1U);
        }
        for (uint32_t w = 0U; w < n_words; ++w) {
            if ((acc[w] ^ spec->target_tt[o][w]) & active_mask[w]) {
                return false;
            }
        }
    }
    return true;
}

FLOW_FORCE_INL uint32_t searu__mc_u64_rref(const uint64_t *vecs, uint32_t n_vecs,
                                           const uint64_t *targets, uint32_t n_targets,
                                           uint32_t out_comb[SEARU_MC_MAX_OUT],
                                           uint32_t *out_dep_mask) {
    uint64_t ev[16];
    uint32_t el[16];
    uint32_t ec[16];
    uint32_t ne = 0U;
    uint32_t dep = 0U;
    for (uint32_t i = 0U; i < n_vecs && i < 16U; ++i) {
        uint64_t c = vecs[i];
        uint32_t cb = UINT32_C(1) << i;
        for (uint32_t q = 0U; q < ne; ++q) {
            if (((c >> el[q]) & UINT64_C(1)) != UINT64_C(0)) {
                c ^= ev[q];
                cb ^= ec[q];
            }
        }
        if (c == UINT64_C(0)) {
            dep |= (UINT32_C(1) << i);
        } else {
            uint32_t lead = searu_ctz64(c);
            for (uint32_t q = 0U; q < ne; ++q) {
                if (((ev[q] >> lead) & UINT64_C(1)) != UINT64_C(0)) {
                    ev[q] ^= c;
                    ec[q] ^= cb;
                }
            }
            ev[ne] = c;
            el[ne] = lead;
            ec[ne] = cb;
            ++ne;
        }
    }
    uint32_t err = 0U;
    for (uint32_t t = 0U; t < n_targets; ++t) {
        uint64_t rem = targets[t];
        uint32_t om = 0U;
        for (uint32_t q = 0U; q < ne; ++q) {
            if (((rem >> el[q]) & UINT64_C(1)) != UINT64_C(0)) {
                rem ^= ev[q];
                om ^= ec[q];
            }
        }
        if (out_comb != NULL) {
            out_comb[t] = om;
        }
        err += searu_popcnt64(rem);
    }
    if (out_dep_mask != NULL) {
        *out_dep_mask = dep;
    }
    return err;
}

FLOW_FORCE_INL uint64_t searu__mc_outer64(uint32_t a_mask, uint32_t b_mask, uint32_t n0,
                                          uint32_t n1_stride) {
    uint64_t r = UINT64_C(0);
    for (uint32_t i = 0U; i < n0; ++i) {
        if (((a_mask >> i) & 1U) != 0U) {
            r |= ((uint64_t)b_mask) << (i * n1_stride);
        }
    }
    return r;
}

FLOW_FORCE_INL uint32_t searu__mc_gray_span(const uint64_t *b, uint32_t K, const uint64_t *targets,
                                            uint32_t n_targets, searu_mc_ws *ws,
                                            uint32_t out_masks[], uint32_t *out_used) {
    uint32_t n_sub = UINT32_C(1) << K;
    ws->gray_comb[0] = UINT64_C(0);
    uint64_t cur = UINT64_C(0);
    for (uint32_t s = 1U; s < n_sub; ++s) {
        uint32_t g_prev = (s - 1U) ^ ((s - 1U) >> 1U);
        uint32_t g_cur = s ^ (s >> 1U);
        uint32_t bit = searu_ctz64((uint64_t)(g_cur ^ g_prev));
        cur ^= b[bit];
        ws->gray_comb[s] = cur;
    }
    uint32_t err = 0U;
    uint32_t used = 0U;
    for (uint32_t t = 0U; t < n_targets; ++t) {
        uint64_t tv = targets[t];
        uint32_t bw = 99U;
        uint32_t bm = 0U;
        for (uint32_t s = 0U; s < n_sub; ++s) {
            uint32_t w = searu_popcnt64(tv ^ ws->gray_comb[s]);
            if (w < bw) {
                bw = w;
                bm = s ^ (s >> 1U);
                if (w == 0U) {
                    break;
                }
            }
        }
        out_masks[t] = bm;
        used |= bm;
        err += bw;
    }
    *out_used = used;
    return err;
}

FLOW_FORCE_INL void searu__mc_prune_dead_and(const searu_mc_spec *spec, searu_mc_plan *plan) {
    uint32_t K = plan->num_and;
    if (K == 0U) {
        return;
    }
    uint32_t live_and = 0U;
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        live_and |= (plan->out_mask[o] >> (1U + spec->n_in));
    }
    live_and &= (K < 32U) ? ((UINT32_C(1) << K) - UINT32_C(1)) : UINT32_MAX;
    for (int32_t k = (int32_t)K - 1; k >= 0; --k) {
        if (((live_and >> (uint32_t)k) & 1U) != 0U) {
            uint32_t used_sub =
                (plan->and_lhs_mask[k] | plan->and_rhs_mask[k]) >> (1U + spec->n_in);
            live_and |= used_sub;
        }
    }
    uint32_t remap[SEARU_MC_MAX_AND];
    uint32_t new_k = 0U;
    for (uint32_t k = 0U; k < K; ++k) {
        if (((live_and >> k) & 1U) != 0U) {
            remap[k] = new_k++;
        } else {
            remap[k] = 0U;
        }
    }
    if (new_k == K) {
        return;
    }
    uint32_t prim_mask = (UINT32_C(1) << (1U + spec->n_in)) - UINT32_C(1);
    for (uint32_t k = 0U; k < K; ++k) {
        if (((live_and >> k) & 1U) == 0U) {
            continue;
        }
        uint32_t nk = remap[k];
        uint32_t lm = plan->and_lhs_mask[k] & prim_mask;
        uint32_t rm = plan->and_rhs_mask[k] & prim_mask;
        for (uint32_t r = 0U; r < k; ++r) {
            if (((live_and >> r) & 1U) == 0U) {
                continue;
            }
            if (((plan->and_lhs_mask[k] >> (1U + spec->n_in + r)) & 1U) != 0U) {
                lm |= UINT32_C(1) << (1U + spec->n_in + remap[r]);
            }
            if (((plan->and_rhs_mask[k] >> (1U + spec->n_in + r)) & 1U) != 0U) {
                rm |= UINT32_C(1) << (1U + spec->n_in + remap[r]);
            }
        }
        plan->and_lhs_mask[nk] = lm;
        plan->and_rhs_mask[nk] = rm;
    }
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint32_t om = plan->out_mask[o] & prim_mask;
        for (uint32_t r = 0U; r < K; ++r) {
            if (((live_and >> r) & 1U) != 0U &&
                ((plan->out_mask[o] >> (1U + spec->n_in + r)) & 1U) != 0U) {
                om |= UINT32_C(1) << (1U + spec->n_in + remap[r]);
            }
        }
        plan->out_mask[o] = om;
    }
    plan->num_and = new_k;
}

FLOW_FORCE_INL bool searu__mc_is_symmetric(const uint64_t tt[4], uint32_t n_in) {
    uint32_t n_states = UINT32_C(1) << n_in;
    uint8_t wval[SEARU_MC_MAX_IN + 1U];
    for (uint32_t w = 0U; w <= n_in; ++w) {
        uint32_t canon = (w < 32U) ? ((UINT32_C(1) << w) - UINT32_C(1)) : UINT32_MAX;
        wval[w] = (uint8_t)((tt[canon >> 6U] >> (canon & 63U)) & UINT64_C(1));
    }
    for (uint32_t s = 0U; s < n_states; ++s) {
        uint32_t wt = searu_popcnt64((uint64_t)s);
        uint32_t bit = (uint32_t)((tt[s >> 6U] >> (s & 63U)) & UINT64_C(1));
        if (bit != (uint32_t)wval[wt]) {
            return false;
        }
    }
    return true;
}

FLOW_FORCE_INL void searu__mc_complement_tt(uint64_t dst[4], const uint64_t src[4], uint32_t n_in,
                                            uint32_t n_words) {
    uint32_t n_states = UINT32_C(1) << n_in;
    uint32_t flip_m = n_states - 1U;
    for (uint32_t w = 0U; w < 4U; ++w) {
        dst[w] = UINT64_C(0);
    }
    for (uint32_t s = 0U; s < n_states; ++s) {
        uint32_t cs = s ^ flip_m;
        if (((src[cs >> 6U] >> (cs & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
            dst[s >> 6U] |= (UINT64_C(1) << (s & 63U));
        }
    }
    (void)n_words;
}

FLOW_FORCE_INL void searu__mc_uncomplement_plan(searu_mc_plan *plan, uint32_t n_in,
                                                uint32_t n_out) {
    uint32_t var_m = ((UINT32_C(1) << n_in) - UINT32_C(1)) << 1U;
    for (uint32_t k = 0U; k < plan->num_and; ++k) {
        if ((searu_popcnt64((uint64_t)(plan->and_lhs_mask[k] & var_m)) & 1U) != 0U) {
            plan->and_lhs_mask[k] ^= UINT32_C(1);
        }
        if ((searu_popcnt64((uint64_t)(plan->and_rhs_mask[k] & var_m)) & 1U) != 0U) {
            plan->and_rhs_mask[k] ^= UINT32_C(1);
        }
    }
    for (uint32_t o = 0U; o < n_out; ++o) {
        if ((searu_popcnt64((uint64_t)(plan->out_mask[o] & var_m)) & 1U) != 0U) {
            plan->out_mask[o] ^= UINT32_C(1);
        }
    }
}

FLOW_FORCE_INL uint32_t searu__mc_pick_masked(uint64_t rv, const uint32_t *bits, uint32_t n_bits,
                                              uint32_t min_val) {
    uint32_t m = 0U;
    for (uint32_t i = 0U; i < n_bits; ++i) {
        if (((rv >> (i & 31U)) & UINT64_C(1)) != UINT64_C(0)) {
            m |= UINT32_C(1) << bits[i];
        }
    }
    if (m <= min_val && n_bits > 0U) {
        uint32_t start = (n_bits > 1U && bits[0] == 0U) ? 1U : 0U;
        m |= UINT32_C(1) << bits[start + searu_Bounded_u32(rv >> 32U, n_bits - start)];
    }
    return m;
}

FLOW_FORCE_INL bool searu__mc_search_k_depth(
    const searu_mc_spec *spec, searu_mc_ws *ws, uint32_t K, uint32_t eff_max_d, uint32_t n_words,
    const uint64_t active_mask[4], uint32_t nl_var_mask, uint32_t alg_deg, bool is_sym,
    const uint32_t pair_l[], const uint32_t pair_r[], uint32_t n_pairs, uint32_t seed_k,
    const uint32_t *seed_l, const uint32_t *seed_r, bool lock_seed, uint32_t n_res, uint32_t n_it,
    uint64_t *rng_io, uint32_t *total_iters_io, searu_mc_plan *out_plan) {
    uint64_t rng = *rng_io;
    uint32_t total_iters = *total_iters_io;
    bool solved_k = false;

    uint32_t full_var_mask =
        (spec->n_in < 32U) ? ((UINT32_C(1) << spec->n_in) - UINT32_C(1)) : UINT32_MAX;
    bool all_vars_nl = (nl_var_mask == full_var_mask);
    uint32_t var_bits[1U + SEARU_MC_MAX_IN];
    uint32_t n_var_bits = 0U;
    var_bits[n_var_bits++] = 0U; /* constant 1 */
    for (uint32_t i = 0U; i < spec->n_in; ++i) {
        if (((nl_var_mask >> i) & 1U) != 0U) {
            var_bits[n_var_bits++] = 1U + i;
        }
    }
    if (n_var_bits <= 1U) {
        all_vars_nl = true;
        for (uint32_t i = 0U; i < spec->n_in; ++i) {
            var_bits[n_var_bits++] = 1U + i;
        }
    }

    uint32_t sk = (seed_k <= K) ? seed_k : K;
    bool use_seed = (sk > 0U && seed_l != NULL && seed_r != NULL);

    for (uint32_t rs = 0U; rs < n_res && !solved_k; ++rs) {
        uint32_t L[SEARU_MC_MAX_AND];
        uint32_t R[SEARU_MC_MAX_AND];
        uint32_t bL[SEARU_MC_MAX_AND];
        uint32_t bR[SEARU_MC_MAX_AND];
        uint32_t om[SEARU_MC_MAX_OUT];
        uint32_t depths[SEARU_MC_MAX_BASIS];
        uint32_t eff_l[SEARU_MC_MAX_AND];
        uint32_t eff_r[SEARU_MC_MAX_AND];
        uint32_t cap_g[SEARU_MC_MAX_AND];

        bool sym_hw_seed = !use_seed && is_sym && (spec->n_in == 5U || spec->n_in == 6U) &&
                           (K >= 4U) && (eff_max_d >= 2U) && ((rs & 7U) == 0U) && (alg_deg != 5U);
        bool sym_hw_lock = sym_hw_seed && (rs == 0U) && (K >= 5U);
        bool sym_d3_seed = !use_seed && is_sym && (spec->n_in == 6U) && (K == 4U) &&
                           (eff_max_d >= 3U) && (alg_deg == 5U) && ((rs & 3U) != 3U);
        bool sym_d3_lock = sym_d3_seed && ((rs & 1U) == 0U);
        bool d2_mode = !use_seed && !sym_hw_seed && !sym_d3_seed && all_vars_nl &&
                       (spec->n_in >= 5U) && (spec->n_out == 1U) && (eff_max_d == 2U) && (K >= 3U);
        bool no_const_bit = sym_d3_lock || (d2_mode && ((rs & 1U) == 0U));
        uint32_t d2_k1 = (K >= 4U && ((rs & 1U) != 0U)) ? (K - 2U) : (K - 1U);
        if (d2_mode && K >= 5U && (rs & 3U) == 3U) {
            d2_k1 = K - 3U;
        }
        bool d3_mode = !use_seed && !sym_hw_seed && (spec->n_in >= 5U) && (spec->n_out == 1U) &&
                       (K == 4U) &&
                       ((sym_d3_seed && eff_max_d >= 3U) || (eff_max_d == 3U && (rs & 3U) != 3U));
        bool stage_mode = !use_seed && (spec->n_out > 1U) && (eff_max_d >= 2U) && ((rs & 3U) == 1U);

        uint32_t n_prim = 1U + spec->n_in;
        uint32_t hw_basis[4U + SEARU_MC_MAX_AND];
        hw_basis[0] = UINT32_C(1);
        hw_basis[1] = (spec->n_in == 6U) ? UINT32_C(0x7e) : UINT32_C(0x3e);
        hw_basis[2] = (spec->n_in == 6U) ? (UINT32_C(0x12) | (UINT32_C(7) << n_prim))
                                         : (UINT32_C(0x02) | (UINT32_C(7) << n_prim));
        hw_basis[3] = UINT32_C(0x02) | (UINT32_C(1) << n_prim) | (UINT32_C(1) << (n_prim + 3U));
        for (uint32_t g = 4U; g < K; ++g) {
            hw_basis[g] = UINT32_C(1) << (n_prim + g);
        }

        for (uint32_t k = 0U; k < K; ++k) {
            if (d2_mode) {
                cap_g[k] = (k < d2_k1) ? 0U : d2_k1;
            } else if (d3_mode) {
                if (k == 0U) {
                    cap_g[k] = 0U;
                } else if (k < K - 1U) {
                    cap_g[k] = 1U;
                } else {
                    cap_g[k] = k;
                }
            } else if (stage_mode && k >= (K >> 1U)) {
                cap_g[k] = K >> 1U;
            } else {
                cap_g[k] = k;
            }
            if (eff_max_d < 2U) {
                cap_g[k] = 0U;
            }
        }

        for (uint32_t k = 0U; k < K; ++k) {
            if (use_seed && k < sk) {
                L[k] = seed_l[k];
                R[k] = seed_r[k];
                if (!lock_seed && rs > 0U && ((rs & 1U) == 0U) && k == (rs % sk)) {
                    uint32_t nb = n_prim + cap_g[k];
                    if (nb > 1U) {
                        uint32_t bit = UINT32_C(1)
                                       << (1U + searu_Bounded_u32(searu_rng_next(&rng), nb - 1U));
                        if ((searu_rng_next(&rng) & 1U) == 0U) {
                            L[k] ^= bit;
                        } else {
                            R[k] ^= bit;
                        }
                    }
                }
            } else if (sym_hw_seed && k < 4U) {
                /* Boyar-Peralta Full-Adder Hamming-Weight basis (y0, y1, y2) */
                if (spec->n_in == 6U) {
                    if (k == 0U) {
                        L[k] = UINT32_C(0x06);
                        R[k] = UINT32_C(0x0a);
                    } else if (k == 1U) {
                        L[k] = UINT32_C(0x30);
                        R[k] = UINT32_C(0x50);
                    } else if (k == 2U) {
                        L[k] = UINT32_C(0x0e);
                        R[k] = UINT32_C(0x70);
                    } else {
                        L[k] = UINT32_C(0x12) | (UINT32_C(1) << (n_prim + 0U)) |
                               (UINT32_C(1) << (n_prim + 1U));
                        R[k] = UINT32_C(0x02) | (UINT32_C(1) << (n_prim + 0U)) |
                               (UINT32_C(1) << (n_prim + 2U));
                    }
                } else {
                    if (k == 0U) {
                        L[k] = UINT32_C(0x06);
                        R[k] = UINT32_C(0x0a);
                    } else if (k == 1U) {
                        L[k] = UINT32_C(0x10);
                        R[k] = UINT32_C(0x20);
                    } else if (k == 2U) {
                        L[k] = UINT32_C(0x0e);
                        R[k] = UINT32_C(0x30);
                    } else {
                        L[k] = UINT32_C(0x02) | (UINT32_C(1) << (n_prim + 0U)) |
                               (UINT32_C(1) << (n_prim + 1U));
                        R[k] = UINT32_C(0x02) | (UINT32_C(1) << (n_prim + 0U)) |
                               (UINT32_C(1) << (n_prim + 2U));
                    }
                }
            } else if (sym_hw_lock && k >= 4U) {
                uint64_t r1 = searu_rng_next(&rng);
                uint64_t r2 = searu_rng_next(&rng);
                uint32_t ml = 0U, mr = 0U;
                for (uint32_t j = 0U; j < k; ++j) {
                    if (((r1 >> j) & UINT64_C(1)) != UINT64_C(0)) {
                        ml ^= hw_basis[j];
                    }
                    if (((r2 >> j) & UINT64_C(1)) != UINT64_C(0)) {
                        mr ^= hw_basis[j];
                    }
                }
                L[k] = ml;
                R[k] = mr;
            } else if (sym_d3_seed && k < 2U) {
                /* Boyar-Peralta depth-2 symmetric cascade prefix (k=0 MAJ3 + k=1 cubic extension)
                 */
                if (k == 0U) {
                    L[k] = UINT32_C(0x06);
                    R[k] = UINT32_C(0x0a);
                } else {
                    L[k] = UINT32_C(46);
                    R[k] = UINT32_C(226);
                }
            } else if (all_vars_nl) {
                uint32_t nb = n_prim + cap_g[k];
                uint32_t full_k = (UINT32_C(1) << nb) - UINT32_C(1);
                if (rs == 0U && n_pairs > 0U && alg_deg <= 3U && !d2_mode) {
                    uint32_t pidx =
                        (k < n_pairs) ? k : searu_Bounded_u32(searu_rng_next(&rng), n_pairs);
                    L[k] = pair_l[pidx];
                    R[k] = pair_r[pidx];
                    if (k > 0U && alg_deg >= 3U && cap_g[k] > 0U) {
                        uint32_t gbit = UINT32_C(1)
                                        << (n_prim + ((k - 1U < cap_g[k]) ? (k - 1U) : 0U));
                        if ((k & 1U) != 0U) {
                            L[k] ^= gbit;
                        } else {
                            R[k] ^= gbit;
                        }
                    }
                } else {
                    L[k] = 2U + searu_Bounded_u32(searu_rng_next(&rng), full_k - 1U);
                    R[k] = 2U + searu_Bounded_u32(searu_rng_next(&rng), full_k - 1U);
                    if (no_const_bit) {
                        L[k] &= ~UINT32_C(1);
                        R[k] &= ~UINT32_C(1);
                        if (L[k] == 0U) {
                            L[k] = UINT32_C(2)
                                   << searu_Bounded_u32(searu_rng_next(&rng), spec->n_in);
                        }
                        if (R[k] == 0U) {
                            R[k] = UINT32_C(2)
                                   << searu_Bounded_u32(searu_rng_next(&rng), spec->n_in);
                        }
                    }
                    if (d2_mode && k >= d2_k1 && alg_deg >= 3U && d2_k1 > 0U) {
                        uint32_t gpick = searu_Bounded_u32(searu_rng_next(&rng), d2_k1);
                        if ((searu_rng_next(&rng) & 1U) == 0U) {
                            L[k] |= UINT32_C(1) << (n_prim + gpick);
                        } else {
                            R[k] |= UINT32_C(1) << (n_prim + gpick);
                        }
                    }
                }
            } else {
                uint32_t allowed[SEARU_MC_MAX_BASIS];
                uint32_t n_all = 0U;
                for (uint32_t j = 0U; j < n_var_bits; ++j) {
                    allowed[n_all++] = var_bits[j];
                }
                for (uint32_t g = 0U; g < cap_g[k]; ++g) {
                    allowed[n_all++] = n_prim + g;
                }
                if (rs == 0U && n_pairs > 0U) {
                    uint32_t pidx =
                        (k < n_pairs) ? k : searu_Bounded_u32(searu_rng_next(&rng), n_pairs);
                    L[k] = pair_l[pidx];
                    R[k] = pair_r[pidx];
                    if (k > 0U && alg_deg >= 3U && cap_g[k] > 0U) {
                        uint32_t gbit = UINT32_C(1)
                                        << (n_prim + ((k - 1U < cap_g[k]) ? (k - 1U) : 0U));
                        if ((k & 1U) != 0U) {
                            L[k] ^= gbit;
                        } else {
                            R[k] ^= gbit;
                        }
                    }
                } else {
                    L[k] = searu__mc_pick_masked(searu_rng_next(&rng), allowed, n_all, 1U);
                    R[k] = searu__mc_pick_masked(searu_rng_next(&rng), allowed, n_all, 1U);
                }
            }
            bL[k] = L[k];
            bR[k] = R[k];
        }

        uint32_t min_mut_k = 0U;
        if (use_seed && lock_seed && sk < K) {
            min_mut_k = sk;
        } else if (sym_d3_lock && K > 2U) {
            min_mut_k = 2U;
        }

        uint32_t dead_g = 0U, cur_err = 0U, cur_dm = 0U;
        uint64_t cur_sc =
            searu__mc_eval_inc(spec, ws, K, eff_max_d, n_words, active_mask, alg_deg, L, R, true,
                               0U, depths, eff_l, eff_r, om, &dead_g, &cur_err, &cur_dm);
        uint64_t best_sc = cur_sc;
        uint32_t stag = 0U;
        uint32_t valid_upto = K;
        uint32_t tabu_move[8] = {0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U};
        uint32_t tabu_pos = 0U;

        for (uint32_t it = 0U; it < n_it; ++it) {
            if (cur_err == 0U) {
                solved_k = true;
                break;
            }
            ++total_iters;
            uint32_t Lc[SEARU_MC_MAX_AND];
            uint32_t Rc[SEARU_MC_MAX_AND];
            for (uint32_t k = 0U; k < K; ++k) {
                Lc[k] = L[k];
                Rc[k] = R[k];
            }
            uint32_t nm = (stag < 100U) ? 1U : (1U + (uint32_t)(searu_rng_next(&rng) & 3U));
            uint32_t last_mv = 0U;
            uint32_t min_k = K;
            for (uint32_t m_i = 0U; m_i < nm; ++m_i) {
                uint64_t rv = searu_rng_next(&rng);
                uint32_t k = 0U;
                if (sym_hw_lock) {
                    k = 4U + searu_Bounded_u32(rv >> 8U, K - 4U);
                    uint32_t j1 = searu_Bounded_u32(rv >> 16U, k);
                    if (((rv >> 20U) & 1U) == 0U) {
                        Lc[k] ^= hw_basis[j1];
                    } else {
                        Rc[k] ^= hw_basis[j1];
                    }
                    if (k < min_k) {
                        min_k = k;
                    }
                    continue;
                }
                if (min_mut_k == 0U && dead_g != 0U && ((rv & 3U) != 0U)) {
                    uint32_t pick = searu_Bounded_u32(rv >> 4U, K);
                    uint32_t rot_d = ((dead_g >> pick) | (dead_g << ((K - pick) & 31U))) &
                                     ((UINT32_C(1) << K) - UINT32_C(1));
                    uint32_t off = (rot_d != 0U) ? searu_ctz64((uint64_t)rot_d) : 0U;
                    k = pick + off;
                    if (k >= K) {
                        k -= K;
                    }
                } else {
                    k = min_mut_k + searu_Bounded_u32(rv >> 8U, K - min_mut_k);
                }
                if (k < min_k) {
                    min_k = k;
                }
                if (all_vars_nl) {
                    uint32_t nb = n_prim + cap_g[k];
                    uint32_t full_k = (UINT32_C(1) << nb) - UINT32_C(1);
                    if (((rv >> 16U) & 7U) == 0U && !d2_mode && !sym_d3_lock) {
                        if (((rv >> 20U) & 1U) == 0U) {
                            Lc[k] = 2U + searu_Bounded_u32(searu_rng_next(&rng), full_k - 1U);
                        } else {
                            Rc[k] = 2U + searu_Bounded_u32(searu_rng_next(&rng), full_k - 1U);
                        }
                        last_mv = 0U;
                    } else {
                        uint32_t side = (uint32_t)((rv >> 20U) & 1U);
                        uint32_t lo = no_const_bit ? 1U : 0U;
                        uint32_t bit_idx = lo;
                        for (uint32_t tr = 0U; tr < 3U; ++tr) {
                            uint64_t rv2 = (tr == 0U) ? rv : searu_rng_next(&rng);
                            bit_idx = lo + searu_Bounded_u32(rv2 >> 24U, nb - lo);
                            uint32_t mv = (k << 8U) | (side << 7U) | bit_idx | UINT32_C(0x8000);
                            bool is_tabu = false;
                            if (nm == 1U) {
                                for (uint32_t tb = 0U; tb < 8U; ++tb) {
                                    if (tabu_move[tb] == mv) {
                                        is_tabu = true;
                                        break;
                                    }
                                }
                            }
                            if (!is_tabu) {
                                last_mv = mv;
                                break;
                            }
                            last_mv = mv;
                        }
                        uint32_t bit = UINT32_C(1) << bit_idx;
                        if (side == 0U) {
                            Lc[k] ^= bit;
                        } else {
                            Rc[k] ^= bit;
                        }
                    }
                    if (Lc[k] == 0U) {
                        Lc[k] = UINT32_C(2) << searu_Bounded_u32(searu_rng_next(&rng), spec->n_in);
                    }
                    if (Rc[k] == 0U) {
                        Rc[k] = UINT32_C(2) << searu_Bounded_u32(searu_rng_next(&rng), spec->n_in);
                    }
                } else {
                    uint32_t allowed[SEARU_MC_MAX_BASIS];
                    uint32_t n_all = 0U;
                    for (uint32_t j = 0U; j < n_var_bits; ++j) {
                        allowed[n_all++] = var_bits[j];
                    }
                    for (uint32_t g = 0U; g < cap_g[k]; ++g) {
                        allowed[n_all++] = n_prim + g;
                    }
                    if (((rv >> 16U) & 7U) == 0U) {
                        if (((rv >> 20U) & 1U) == 0U) {
                            Lc[k] = searu__mc_pick_masked(searu_rng_next(&rng), allowed, n_all, 1U);
                        } else {
                            Rc[k] = searu__mc_pick_masked(searu_rng_next(&rng), allowed, n_all, 1U);
                        }
                    } else {
                        uint32_t bit = UINT32_C(1) << allowed[searu_Bounded_u32(rv >> 24U, n_all)];
                        if (((rv >> 20U) & 1U) == 0U) {
                            Lc[k] ^= bit;
                        } else {
                            Rc[k] ^= bit;
                        }
                    }
                }
            }
            uint32_t start_k = (min_k < valid_upto) ? min_k : valid_upto;
            uint32_t ndead = 0U, nerr = 0U, ndm = 0U;
            uint64_t nsc =
                searu__mc_eval_inc(spec, ws, K, eff_max_d, n_words, active_mask, alg_deg, Lc, Rc,
                                   true, start_k, depths, eff_l, eff_r, om, &ndead, &nerr, &ndm);
            if (nerr == 0U) {
                for (uint32_t k = 0U; k < K; ++k) {
                    L[k] = Lc[k];
                    R[k] = Rc[k];
                }
                cur_err = 0U;
                solved_k = true;
                break;
            }
            bool acc = (nsc <= cur_sc);
            uint64_t sa_tol = (spec->n_out == 1U) ? UINT64_C(2048) : UINT64_C(1024);
            if (!acc && stag > 64U && nsc <= cur_sc + sa_tol &&
                (searu_rng_next(&rng) & 15U) == 0U) {
                acc = true;
            }
            if (acc) {
                stag = (nsc < cur_sc) ? 0U : (stag + 1U);
                cur_sc = nsc;
                dead_g = ndead;
                for (uint32_t k = 0U; k < K; ++k) {
                    L[k] = Lc[k];
                    R[k] = Rc[k];
                }
                valid_upto = K;
                if (last_mv != 0U) {
                    tabu_move[tabu_pos & 7U] = last_mv;
                    ++tabu_pos;
                }
                if (nsc < best_sc) {
                    best_sc = nsc;
                    for (uint32_t k = 0U; k < K; ++k) {
                        bL[k] = Lc[k];
                        bR[k] = Rc[k];
                    }
                }
            } else {
                if (start_k < valid_upto) {
                    valid_upto = start_k;
                }
                ++stag;
                if (stag > 400U) {
                    for (uint32_t k = 0U; k < K; ++k) {
                        L[k] = bL[k];
                        R[k] = bR[k];
                    }
                    if (sym_hw_lock) {
                        uint32_t kk = 4U + searu_Bounded_u32(searu_rng_next(&rng), K - 4U);
                        L[kk] ^= hw_basis[searu_Bounded_u32(searu_rng_next(&rng), kk)];
                        R[kk] ^= hw_basis[searu_Bounded_u32(searu_rng_next(&rng), kk)];
                    } else {
                        uint32_t kk =
                            min_mut_k + searu_Bounded_u32(searu_rng_next(&rng), K - min_mut_k);
                        if (all_vars_nl) {
                            uint32_t nb = n_prim + cap_g[kk];
                            uint32_t lo = no_const_bit ? 1U : 0U;
                            L[kk] ^= UINT32_C(1)
                                     << (lo + searu_Bounded_u32(searu_rng_next(&rng), nb - lo));
                            R[kk] ^= UINT32_C(1)
                                     << (lo + searu_Bounded_u32(searu_rng_next(&rng), nb - lo));
                        } else {
                            uint32_t allowed[SEARU_MC_MAX_BASIS];
                            uint32_t n_all = 0U;
                            for (uint32_t j = 0U; j < n_var_bits; ++j) {
                                allowed[n_all++] = var_bits[j];
                            }
                            for (uint32_t g = 0U; g < cap_g[kk]; ++g) {
                                allowed[n_all++] = n_prim + g;
                            }
                            L[kk] ^= UINT32_C(1)
                                     << allowed[searu_Bounded_u32(searu_rng_next(&rng), n_all)];
                            R[kk] ^= UINT32_C(1)
                                     << allowed[searu_Bounded_u32(searu_rng_next(&rng), n_all)];
                        }
                    }
                    cur_sc = searu__mc_eval_inc(spec, ws, K, eff_max_d, n_words, active_mask,
                                                alg_deg, L, R, true, 0U, depths, eff_l, eff_r, om,
                                                &dead_g, &cur_err, &cur_dm);
                    valid_upto = K;
                    stag = 0U;
                }
            }
        }

        if (solved_k) {
            searu_mc_plan cand_plan;
            for (uint32_t k = 0U; k < SEARU_MC_MAX_AND; ++k) {
                cand_plan.and_lhs_mask[k] = 0U;
                cand_plan.and_rhs_mask[k] = 0U;
            }
            for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
                cand_plan.out_mask[o] = 0U;
            }
            cand_plan.num_and = K;
            cand_plan.iterations_run = total_iters;
            cand_plan.mode_used = 2U;
            cand_plan.exact = true;
            (void)searu__mc_eval_general(spec, ws, K, eff_max_d, n_words, active_mask, L, R, false,
                                         cand_plan.and_lhs_mask, cand_plan.and_rhs_mask,
                                         cand_plan.out_mask, &dead_g, &cur_err,
                                         &cand_plan.mult_depth);
            searu__mc_prune_dead_and(spec, &cand_plan);
            if (!searu__mc_verify_plan(spec, ws, &cand_plan, n_words, active_mask,
                                       &cand_plan.mult_depth) ||
                cand_plan.mult_depth > eff_max_d) {
                solved_k = false;
            } else {
                *out_plan = cand_plan;
            }
        }
    }
    *rng_io = rng;
    *total_iters_io = total_iters;
    return solved_k;
}

/* Gate-Drop Compressor: drops each gate sorted by lowest residual error upon removal, then repairs
 * at K-1 via seeded depth-bounded SA/tabu search (ported from mc_sbox_synth.c). */
FLOW_FORCE_INL bool searu__mc_gate_drop_compress(
    const searu_mc_spec *spec, searu_mc_ws *ws, searu_mc_plan *plan, uint32_t min_k,
    uint32_t eff_max_d, uint32_t n_words, const uint64_t active_mask[4], uint32_t nl_var_mask,
    uint32_t alg_deg, bool is_sym, const uint32_t pair_l[], const uint32_t pair_r[],
    uint32_t n_pairs, uint32_t n_res, uint32_t n_it, uint64_t *rng_io, uint32_t *total_iters_io) {
    uint32_t n_prim = 1U + spec->n_in;
    uint32_t pmask = (UINT32_C(1) << n_prim) - UINT32_C(1);
    bool any_improved = false;

    while (plan->num_and > min_k && plan->num_and > 1U) {
        uint32_t cK = plan->num_and;
        uint32_t drop_order[SEARU_MC_MAX_AND];
        uint64_t drop_sc[SEARU_MC_MAX_AND];

        for (uint32_t d_i = 0U; d_i < cK; ++d_i) {
            uint32_t sl[SEARU_MC_MAX_AND];
            uint32_t sr[SEARU_MC_MAX_AND];
            uint32_t om[SEARU_MC_MAX_OUT];
            uint32_t idx = 0U;
            for (uint32_t k = 0U; k < cK; ++k) {
                if (k == d_i) {
                    continue;
                }
                uint32_t lm = plan->and_lhs_mask[k] & pmask;
                uint32_t rm = plan->and_rhs_mask[k] & pmask;
                for (uint32_t j = 0U; j < k; ++j) {
                    if (j == d_i) {
                        continue;
                    }
                    uint32_t nj = (j < d_i) ? j : (j - 1U);
                    if (((plan->and_lhs_mask[k] >> (n_prim + j)) & 1U) != 0U) {
                        lm |= UINT32_C(1) << (n_prim + nj);
                    }
                    if (((plan->and_rhs_mask[k] >> (n_prim + j)) & 1U) != 0U) {
                        rm |= UINT32_C(1) << (n_prim + nj);
                    }
                }
                sl[idx] = lm;
                sr[idx] = rm;
                ++idx;
            }
            uint32_t terr = 0U, tdead = 0U, tdm = 0U;
            uint32_t cdm = (eff_max_d == 0U || eff_max_d > cK - 1U) ? (cK - 1U) : eff_max_d;
            drop_order[d_i] = d_i;
            drop_sc[d_i] = searu__mc_eval_general(spec, ws, cK - 1U, cdm, n_words, active_mask, sl,
                                                  sr, true, NULL, NULL, om, &tdead, &terr, &tdm);
        }

        for (uint32_t i = 0U; i < cK; ++i) {
            for (uint32_t j = i + 1U; j < cK; ++j) {
                if (drop_sc[j] < drop_sc[i]) {
                    uint64_t ts = drop_sc[i];
                    drop_sc[i] = drop_sc[j];
                    drop_sc[j] = ts;
                    uint32_t to = drop_order[i];
                    drop_order[i] = drop_order[j];
                    drop_order[j] = to;
                }
            }
        }

        bool dropped = false;
        for (uint32_t di = 0U; di < cK; ++di) {
            uint32_t drop = drop_order[di];
            uint32_t sl[SEARU_MC_MAX_AND];
            uint32_t sr[SEARU_MC_MAX_AND];
            uint32_t idx = 0U;
            for (uint32_t k = 0U; k < cK; ++k) {
                if (k == drop) {
                    continue;
                }
                uint32_t lm = plan->and_lhs_mask[k] & pmask;
                uint32_t rm = plan->and_rhs_mask[k] & pmask;
                for (uint32_t j = 0U; j < k; ++j) {
                    if (j == drop) {
                        continue;
                    }
                    uint32_t nj = (j < drop) ? j : (j - 1U);
                    if (((plan->and_lhs_mask[k] >> (n_prim + j)) & 1U) != 0U) {
                        lm |= UINT32_C(1) << (n_prim + nj);
                    }
                    if (((plan->and_rhs_mask[k] >> (n_prim + j)) & 1U) != 0U) {
                        rm |= UINT32_C(1) << (n_prim + nj);
                    }
                }
                sl[idx] = lm;
                sr[idx] = rm;
                ++idx;
            }
            searu_mc_plan cand;
            uint32_t cdm = (eff_max_d == 0U || eff_max_d > cK - 1U) ? (cK - 1U) : eff_max_d;
            uint32_t try_res = (di < 6U) ? n_res : (n_res >> 1U);
            if (try_res < 8U) {
                try_res = 8U;
            }
            if (searu__mc_search_k_depth(spec, ws, cK - 1U, cdm, n_words, active_mask, nl_var_mask,
                                         alg_deg, is_sym, pair_l, pair_r, n_pairs, cK - 1U, sl, sr,
                                         false, try_res, n_it, rng_io, total_iters_io, &cand)) {
                *plan = cand;
                dropped = true;
                any_improved = true;
                break;
            }
        }
        if (!dropped) {
            break;
        }
    }
    return any_improved;
}

/* Incremental Multi-Output Shared-AND Synthesizer (ported from mc_sbox_synth.c) */
FLOW_FORCE_INL bool searu__mc_incremental_sbox(const searu_mc_spec *spec, searu_mc_ws *ws,
                                               uint32_t max_k, uint32_t max_d, uint32_t n_words,
                                               const uint64_t active_mask[4], uint32_t nl_var_mask,
                                               uint32_t alg_deg, const uint32_t pair_l[],
                                               const uint32_t pair_r[], uint32_t n_pairs,
                                               uint32_t scale, uint64_t *rng_io,
                                               uint32_t *total_iters_io, searu_mc_plan *out_plan) {
    if (spec->n_out < 4U) {
        return false;
    }
    searu_mc_spec sub = *spec;
    uint32_t start_o = 3U;
    sub.n_out = start_o;
    searu_mc_plan cur_plan;
    bool ok = false;
    for (uint32_t k = start_o; k <= max_k && !ok; ++k) {
        uint32_t dm = (max_d > 0U) ? max_d : k;
        ok = searu__mc_search_k_depth(&sub, ws, k, dm, n_words, active_mask, nl_var_mask, alg_deg,
                                      false, pair_l, pair_r, n_pairs, 0U, NULL, NULL, false,
                                      32U * scale, 4096U, rng_io, total_iters_io, &cur_plan);
    }
    if (!ok) {
        return false;
    }
    for (uint32_t o = start_o; o < spec->n_out; ++o) {
        sub.n_out = o + 1U;
        if (searu__mc_verify_plan(&sub, ws, &cur_plan, n_words, active_mask,
                                  &cur_plan.mult_depth) &&
            (max_d == 0U || cur_plan.mult_depth <= max_d)) {
            continue;
        }
        bool solved_o = false;
        for (uint32_t add = 0U; add <= 6U && !solved_o; ++add) {
            uint32_t Kt = cur_plan.num_and + add;
            if (Kt > max_k) {
                break;
            }
            uint32_t cdm = (max_d > 0U) ? max_d : Kt;
            searu_mc_plan next_p;
            if (searu__mc_search_k_depth(&sub, ws, Kt, cdm, n_words, active_mask, nl_var_mask,
                                         alg_deg, false, pair_l, pair_r, n_pairs, cur_plan.num_and,
                                         cur_plan.and_lhs_mask, cur_plan.and_rhs_mask, true,
                                         24U * scale, 4096U, rng_io, total_iters_io, &next_p)) {
                cur_plan = next_p;
                solved_o = true;
            }
        }
        if (!solved_o) {
            return false;
        }
    }
    uint32_t fdm = (max_d > 0U) ? max_d : cur_plan.num_and;
    (void)searu__mc_gate_drop_compress(spec, ws, &cur_plan, 1U, fdm, n_words, active_mask,
                                       nl_var_mask, alg_deg, false, pair_l, pair_r, n_pairs,
                                       24U * scale, 4096U, rng_io, total_iters_io);
    if (searu__mc_verify_plan(spec, ws, &cur_plan, n_words, active_mask, &cur_plan.mult_depth) &&
        cur_plan.num_and <= max_k && (max_d == 0U || cur_plan.mult_depth <= max_d)) {
        *out_plan = cur_plan;
        return true;
    }
    return false;
}

SEARU_MC_API bool searu_solve_mc_gf2(searu_mc_plan *out, const searu_mc_spec *spec,
                                     searu_mc_ws *ws) {
    if (out == NULL || spec == NULL || ws == NULL) {
        return false;
    }
    for (uint32_t i = 0U; i < SEARU_MC_MAX_AND; ++i) {
        out->and_lhs_mask[i] = 0U;
        out->and_rhs_mask[i] = 0U;
    }
    for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
        out->out_mask[o] = 0U;
    }
    out->num_and = 0U;
    out->mult_depth = 0U;
    out->iterations_run = 0U;
    out->mode_used = 0U;
    out->exact = false;

    if (spec->n_in == 0U || spec->n_in > SEARU_MC_MAX_IN || spec->n_out == 0U ||
        spec->n_out > SEARU_MC_MAX_OUT || spec->max_and > SEARU_MC_MAX_AND) {
        return false;
    }

    uint32_t n_words = 1U;
    uint64_t active_mask[4];
    searu__mc_active_mask(active_mask, spec->n_in, &n_words);
    uint32_t n_states = UINT32_C(1) << spec->n_in;
    searu__mc_init_deg_map(ws, spec->n_in);

    for (uint32_t i = 0U; i < spec->n_in; ++i) {
        for (uint32_t w = 0U; w < 4U; ++w) {
            ws->x_tt[i][w] = UINT64_C(0);
        }
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (((s >> i) & 1U) != 0U) {
                ws->x_tt[i][s >> 6U] |= (UINT64_C(1) << (s & 63U));
            }
        }
        for (uint32_t w = 0U; w < n_words; ++w) {
            ws->basis_tt[1U + i][w] = ws->x_tt[i][w] & active_mask[w];
        }
        searu__mc_mobius256(ws->basis_anf[1U + i], ws->basis_tt[1U + i], spec->n_in, n_words,
                            active_mask);
        searu__mc_to_deg_anf(ws->basis_deg_anf[1U + i], ws->basis_anf[1U + i], ws, n_words);
    }
    for (uint32_t w = 0U; w < 4U; ++w) {
        ws->basis_tt[0][w] = active_mask[w];
    }
    searu__mc_mobius256(ws->basis_anf[0], ws->basis_tt[0], spec->n_in, n_words, active_mask);
    searu__mc_to_deg_anf(ws->basis_deg_anf[0], ws->basis_anf[0], ws, n_words);

    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        searu__mc_mobius256(ws->target_anf[o], spec->target_tt[o], spec->n_in, n_words,
                            active_mask);
        searu__mc_to_deg_anf(ws->target_deg_anf[o], ws->target_anf[o], ws, n_words);
    }

    /* Tier 0: Exact K=0 GF(2)-Affine check */
    uint32_t err0 = searu__mc_anf_rref_deg(spec, ws, 0U, n_words, out->out_mask, NULL, NULL, NULL,
                                           NULL, NULL, NULL, NULL, NULL, NULL, 0U);
    if (err0 == 0U &&
        searu__mc_verify_plan(spec, ws, out, n_words, active_mask, &out->mult_depth)) {
        out->exact = true;
        out->mode_used = 0U;
        return true;
    }
    if (spec->max_and == 0U) {
        return false;
    }

    uint32_t scale = (spec->budget_scale > 0U) ? spec->budget_scale : 1U;
    uint32_t total_iters = 0U;
    uint64_t rng = spec->seed | UINT64_C(0x9E3779B97F4A7C15);

    /*Tier 1: Auto-Detected Two-Port Bilinear Tensor Decomposition (mult_depth == 1) */
    uint32_t n0 = spec->n_in_port0;
    uint32_t n1 = (n0 > 0U && n0 < spec->n_in) ? (spec->n_in - n0) : 0U;
    if (n0 > 0U && n0 <= 6U && n1 <= 6U && (n0 * n1) <= 64U) {
        bool is_bil = true;
        uint32_t p0_mask = (UINT32_C(1) << n0) - UINT32_C(1);
        uint32_t p1_mask = (UINT32_C(1) << n1) - UINT32_C(1);
        uint64_t T_o[SEARU_MC_MAX_OUT];
        uint32_t aff_o[SEARU_MC_MAX_OUT];
        for (uint32_t o = 0U; o < spec->n_out; ++o) {
            T_o[o] = UINT64_C(0);
            aff_o[o] = 0U;
            for (uint32_t s = 0U; s < n_states; ++s) {
                if (((ws->target_anf[o][s >> 6U] >> (s & 63U)) & UINT64_C(1)) == UINT64_C(0)) {
                    continue;
                }
                uint32_t wt = searu_popcnt64((uint64_t)s);
                if (wt == 0U) {
                    aff_o[o] |= UINT32_C(1);
                } else if (wt == 1U) {
                    aff_o[o] |= UINT32_C(1) << (1U + searu_ctz64((uint64_t)s));
                } else {
                    uint32_t w0 = searu_popcnt64((uint64_t)(s & p0_mask));
                    uint32_t w1 = searu_popcnt64((uint64_t)((s >> n0) & p1_mask));
                    if (w0 != 1U || w1 != 1U || wt != 2U) {
                        is_bil = false;
                        break;
                    }
                    uint32_t bi = searu_ctz64((uint64_t)(s & p0_mask));
                    uint32_t bj = searu_ctz64((uint64_t)((s >> n0) & p1_mask));
                    T_o[o] |= UINT64_C(1) << (bi * n1 + bj);
                }
            }
            if (!is_bil) {
                break;
            }
        }
        if (is_bil) {
            bool is_sym = (n0 == n1);
            for (uint32_t o = 0U; o < spec->n_out && is_sym; ++o) {
                for (uint32_t i = 0U; i < n0 && is_sym; ++i) {
                    for (uint32_t j = i + 1U; j < n1; ++j) {
                        uint32_t b_ij = (uint32_t)((T_o[o] >> (i * n1 + j)) & UINT64_C(1));
                        uint32_t b_ji = (uint32_t)((T_o[o] >> (j * n0 + i)) & UINT64_C(1));
                        if (b_ij != b_ji) {
                            is_sym = false;
                        }
                    }
                }
            }
            /* Compute slice F2 rank lower bound */
            uint64_t piv[SEARU_MC_MAX_OUT];
            uint32_t npiv = 0U;
            for (uint32_t o = 0U; o < spec->n_out; ++o) {
                uint64_t c = T_o[o];
                for (uint32_t q = 0U; q < npiv; ++q) {
                    uint32_t lb = searu_ctz64(piv[q]);
                    if (((c >> lb) & UINT64_C(1)) != UINT64_C(0)) {
                        c ^= piv[q];
                    }
                }
                if (c != UINT64_C(0)) {
                    piv[npiv++] = c;
                }
            }
            uint32_t k_lb = (npiv > 0U) ? npiv : 1U;
            uint32_t k_hi = (spec->max_and < 12U) ? spec->max_and : 12U;
            bool allow_3way = ((n0 * spec->n_out) <= 64U) && ((n1 * spec->n_out) <= 64U);
            uint64_t T_i[8];
            uint64_t T_j[8];
            for (uint32_t x = 0U; x < 8U; ++x) {
                T_i[x] = UINT64_C(0);
                T_j[x] = UINT64_C(0);
            }
            if (allow_3way) {
                for (uint32_t o = 0U; o < spec->n_out; ++o) {
                    for (uint32_t bi = 0U; bi < n0; ++bi) {
                        for (uint32_t bj = 0U; bj < n1; ++bj) {
                            if (((T_o[o] >> (bi * n1 + bj)) & UINT64_C(1)) != UINT64_C(0)) {
                                T_i[bi] |= UINT64_C(1) << (bj * spec->n_out + o);
                                T_j[bj] |= UINT64_C(1) << (bi * spec->n_out + o);
                            }
                        }
                    }
                }
            }

            for (uint32_t K = k_lb; K <= k_hi; ++K) {
                bool use_gray = (K <= 10U);
                uint32_t bil_passes = is_sym ? 2U : 1U;
                for (uint32_t pass = 0U; pass < bil_passes; ++pass) {
                    bool sym_mode = is_sym && (pass == 0U);
                    uint32_t n_res = sym_mode ? (12U * scale) : (20U * scale);
                    uint32_t n_it = sym_mode ? 2400U : 1600U;
                    for (uint32_t rs = 0U; rs < n_res; ++rs) {
                        uint32_t U[16];
                        uint32_t V[16];
                        uint32_t W[16];
                        uint32_t Uc[16];
                        uint32_t Vc[16];
                        uint32_t Wc[16];
                        uint64_t bv[16];
                        uint32_t wm[SEARU_MC_MAX_OUT];
                        uint32_t nwm[SEARU_MC_MAX_OUT];
                        uint32_t used = 0U;
                        uint32_t nused = 0U;
                        for (uint32_t k = 0U; k < K; ++k) {
                            U[k] = 1U + searu_Bounded_u32(searu_rng_next(&rng), p0_mask);
                            V[k] = sym_mode
                                       ? U[k]
                                       : (1U + searu_Bounded_u32(searu_rng_next(&rng), p1_mask));
                            W[k] = 0U;
                            bv[k] = searu__mc_outer64(U[k], V[k], n0, n1);
                        }
                        uint32_t dep_u = 0U;
                        uint32_t ce =
                            use_gray ? searu__mc_gray_span(bv, K, T_o, spec->n_out, ws, wm, &used)
                                     : searu__mc_u64_rref(bv, K, T_o, spec->n_out, wm, &dep_u);
                        if (!use_gray) {
                            used = ((UINT32_C(1) << K) - UINT32_C(1)) & ~dep_u;
                        }
                        for (uint32_t k = 0U; k < K; ++k) {
                            uint32_t wk = 0U;
                            for (uint32_t o = 0U; o < spec->n_out; ++o) {
                                if (((wm[o] >> k) & 1U) != 0U) {
                                    wk |= (UINT32_C(1) << o);
                                }
                            }
                            W[k] = wk;
                        }
                        uint32_t stag = 0U;
                        for (uint32_t it = 0U; it < n_it; ++it) {
                            if (ce == 0U) {
                                break;
                            }
                            ++total_iters;
                            for (uint32_t k = 0U; k < K; ++k) {
                                Uc[k] = U[k];
                                Vc[k] = V[k];
                                Wc[k] = W[k];
                            }
                            uint32_t nf = (stag < 32U) ? 1U : 2U;
                            uint32_t dead_b = (((UINT32_C(1) << K) - UINT32_C(1)) & ~used);
                            for (uint32_t f = 0U; f < nf; ++f) {
                                uint32_t k = 0U;
                                uint64_t rv = searu_rng_next(&rng);
                                if (dead_b != 0U && (rv & 3U) != 0U) {
                                    k = searu_ctz64((uint64_t)dead_b);
                                } else {
                                    k = searu_Bounded_u32(rv >> 8U, K);
                                }
                                if (sym_mode) {
                                    if (dead_b != 0U && ((rv >> 16U) & 3U) == 0U) {
                                        Uc[k] =
                                            1U + searu_Bounded_u32(searu_rng_next(&rng), p0_mask);
                                    } else {
                                        Uc[k] ^= UINT32_C(1) << searu_Bounded_u32(rv >> 24U, n0);
                                        if (Uc[k] == 0U) {
                                            Uc[k] = 1U;
                                        }
                                    }
                                    Vc[k] = Uc[k];
                                } else if ((rv & 1U) == 0U) {
                                    Uc[k] = 1U + searu_Bounded_u32(searu_rng_next(&rng), p0_mask);
                                    Vc[k] = 1U + searu_Bounded_u32(searu_rng_next(&rng), p1_mask);
                                } else if ((rv & 2U) == 0U) {
                                    Uc[k] ^= UINT32_C(1) << searu_Bounded_u32(rv >> 24U, n0);
                                    if (Uc[k] == 0U) {
                                        Uc[k] = 1U;
                                    }
                                } else {
                                    Vc[k] ^= UINT32_C(1) << searu_Bounded_u32(rv >> 24U, n1);
                                    if (Vc[k] == 0U) {
                                        Vc[k] = 1U;
                                    }
                                }
                            }
                            uint32_t ne = 0U;
                            if (!sym_mode && use_gray && allow_3way) {
                                for (uint32_t als = 0U; als < 2U; ++als) {
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        bv[k] = searu__mc_outer64(Uc[k], Vc[k], n0, n1);
                                    }
                                    ne = searu__mc_gray_span(bv, K, T_o, spec->n_out, ws, nwm,
                                                             &nused);
                                    if (ne == 0U) {
                                        break;
                                    }
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        uint32_t wk = 0U;
                                        for (uint32_t o = 0U; o < spec->n_out; ++o) {
                                            if (((nwm[o] >> k) & 1U) != 0U) {
                                                wk |= (UINT32_C(1) << o);
                                            }
                                        }
                                        Wc[k] = wk;
                                    }
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        bv[k] = searu__mc_outer64(Vc[k], Wc[k], n1, spec->n_out);
                                    }
                                    uint32_t um[8];
                                    uint32_t u_used = 0U;
                                    uint32_t ne_u =
                                        searu__mc_gray_span(bv, K, T_i, n0, ws, um, &u_used);
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        uint32_t uk = 0U;
                                        for (uint32_t bi = 0U; bi < n0; ++bi) {
                                            if (((um[bi] >> k) & 1U) != 0U) {
                                                uk |= (UINT32_C(1) << bi);
                                            }
                                        }
                                        Uc[k] = uk;
                                    }
                                    if (ne_u == 0U) {
                                        for (uint32_t k = 0U; k < K; ++k) {
                                            bv[k] = searu__mc_outer64(Uc[k], Vc[k], n0, n1);
                                        }
                                        ne = searu__mc_gray_span(bv, K, T_o, spec->n_out, ws, nwm,
                                                                 &nused);
                                        break;
                                    }
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        bv[k] = searu__mc_outer64(Uc[k], Wc[k], n0, spec->n_out);
                                    }
                                    uint32_t vm[8];
                                    uint32_t v_used = 0U;
                                    (void)searu__mc_gray_span(bv, K, T_j, n1, ws, vm, &v_used);
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        uint32_t vk = 0U;
                                        for (uint32_t bj = 0U; bj < n1; ++bj) {
                                            if (((vm[bj] >> k) & 1U) != 0U) {
                                                vk |= (UINT32_C(1) << bj);
                                            }
                                        }
                                        Vc[k] = vk;
                                    }
                                    for (uint32_t k = 0U; k < K; ++k) {
                                        bv[k] = searu__mc_outer64(Uc[k], Vc[k], n0, n1);
                                    }
                                    ne = searu__mc_gray_span(bv, K, T_o, spec->n_out, ws, nwm,
                                                             &nused);
                                    if (ne == 0U) {
                                        break;
                                    }
                                }
                            } else {
                                for (uint32_t k = 0U; k < K; ++k) {
                                    bv[k] = searu__mc_outer64(Uc[k], Vc[k], n0, n1);
                                }
                                if (use_gray) {
                                    ne = searu__mc_gray_span(bv, K, T_o, spec->n_out, ws, nwm,
                                                             &nused);
                                } else {
                                    uint32_t ndep = 0U;
                                    ne = searu__mc_u64_rref(bv, K, T_o, spec->n_out, nwm, &ndep);
                                    nused = ((UINT32_C(1) << K) - UINT32_C(1)) & ~ndep;
                                }
                            }

                            bool acc = (ne <= ce);
                            if (!acc && stag > 40U && ne <= ce + 1U &&
                                (searu_rng_next(&rng) & 15U) == 0U) {
                                acc = true;
                            }
                            if (acc) {
                                stag = (ne < ce) ? 0U : (stag + 1U);
                                ce = ne;
                                used = nused;
                                for (uint32_t k = 0U; k < K; ++k) {
                                    U[k] = Uc[k];
                                    V[k] = Vc[k];
                                    W[k] = Wc[k];
                                }
                                for (uint32_t o = 0U; o < spec->n_out; ++o) {
                                    wm[o] = nwm[o];
                                }
                            } else {
                                ++stag;
                            }
                        }
                        if (ce == 0U) {
                            out->num_and = K;
                            out->iterations_run = total_iters;
                            out->mode_used = 1U;
                            for (uint32_t k = 0U; k < K; ++k) {
                                out->and_lhs_mask[k] = U[k] << 1U;
                                out->and_rhs_mask[k] = V[k] << (1U + n0);
                            }
                            for (uint32_t o = 0U; o < spec->n_out; ++o) {
                                out->out_mask[o] = aff_o[o] | (wm[o] << (1U + spec->n_in));
                            }
                            searu__mc_prune_dead_and(spec, out);
                            if (searu__mc_verify_plan(spec, ws, out, n_words, active_mask,
                                                      &out->mult_depth)) {
                                out->exact = true;
                                return true;
                            }
                        }
                    }
                }
            }
        }
    }

    /* Tier 2: General Multi-Depth SEARU x ANF-RREF + Kyle/Dickson Algebraic Synthesis */
    uint32_t alg_deg = 0U;
    uint32_t nl_vecs = 0U;
    uint32_t nl_var_mask = 0U;
    uint32_t pair_score[8][8];
    for (uint32_t a = 0U; a < 8U; ++a) {
        for (uint32_t b = 0U; b < 8U; ++b) {
            pair_score[a][b] = 0U;
        }
    }
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint64_t nl[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (((ws->target_anf[o][s >> 6U] >> (s & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                uint32_t d = searu_popcnt64((uint64_t)s);
                if (d > alg_deg) {
                    alg_deg = d;
                }
                if (d >= 2U) {
                    nl[s >> 6U] |= (UINT64_C(1) << (s & 63U));
                    nl_var_mask |= s;
                    for (uint32_t a = 0U; a < spec->n_in; ++a) {
                        if (((s >> a) & 1U) == 0U) {
                            continue;
                        }
                        for (uint32_t b = a + 1U; b < spec->n_in; ++b) {
                            if (((s >> b) & 1U) != 0U) {
                                pair_score[a][b] += d;
                            }
                        }
                    }
                }
            }
        }
        /* Store nonlinear residual rows in ech_vec temporarily to compute exact F2 quotient rank */
        for (uint32_t q = 0U; q < nl_vecs; ++q) {
            uint32_t lb = ws->ech_lead[q];
            if (((nl[lb >> 6U] >> (lb & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                for (uint32_t u = 0U; u < n_words; ++u) {
                    nl[u] ^= ws->ech_vec[q][u];
                }
            }
        }
        uint32_t lead = searu__mc_first_bit256(nl, n_words);
        if (lead < 256U && nl_vecs < SEARU_MC_MAX_BASIS) {
            for (uint32_t u = 0U; u < n_words; ++u) {
                ws->ech_vec[nl_vecs][u] = nl[u];
            }
            ws->ech_lead[nl_vecs] = lead;
            ++nl_vecs;
        }
    }
    if (nl_var_mask == 0U) {
        nl_var_mask = (UINT32_C(1) << spec->n_in) - UINT32_C(1);
    }

    uint32_t min_req_d = 0U;
    if (alg_deg >= 2U) {
        uint32_t span = 1U;
        while (span < alg_deg) {
            span <<= 1U;
            ++min_req_d;
        }
    }
    if (spec->max_depth > 0U && spec->max_depth < min_req_d) {
        return false;
    }

    /* Tier 1b: Exact Closed-Form Dickson Alternating Congruence for Single-Output Quadratic
     * Functions */
    if (alg_deg == 2U && spec->n_out == 1U) {
        uint32_t dl[SEARU_MC_MAX_AND];
        uint32_t dr[SEARU_MC_MAX_AND];
        uint32_t r = searu__mc_dickson_quad(ws->target_anf[0], spec->n_in, dl, dr);
        if (r > 0U && r <= spec->max_and) {
            uint32_t dummy_dead = 0U, derr = 0U, dmax = 0U;
            searu_mc_plan qplan;
            for (uint32_t i = 0U; i < SEARU_MC_MAX_AND; ++i) {
                qplan.and_lhs_mask[i] = 0U;
                qplan.and_rhs_mask[i] = 0U;
            }
            for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
                qplan.out_mask[o] = 0U;
            }
            qplan.num_and = r;
            qplan.mult_depth = 1U;
            qplan.iterations_run = 0U;
            qplan.mode_used = 3U;
            qplan.exact = false;
            (void)searu__mc_eval_general(spec, ws, r, 1U, n_words, active_mask, dl, dr, false,
                                         qplan.and_lhs_mask, qplan.and_rhs_mask, qplan.out_mask,
                                         &dummy_dead, &derr, &dmax);
            if (derr == 0U) {
                searu__mc_prune_dead_and(spec, &qplan);
                if (searu__mc_verify_plan(spec, ws, &qplan, n_words, active_mask,
                                          &qplan.mult_depth)) {
                    qplan.exact = true;
                    *out = qplan;
                    return true;
                }
            }
        }
    }

    /* Extract top coupled variable pairs from nonlinear ANF support for Tier-2 seeding */
    uint32_t pair_l[SEARU_MC_MAX_AND];
    uint32_t pair_r[SEARU_MC_MAX_AND];
    uint32_t n_pairs = 0U;
    uint32_t pair_used_a[28];
    uint32_t pair_used_b[28];
    uint32_t pair_used_sc[28];
    uint32_t n_cand_pairs = 0U;
    for (uint32_t a = 0U; a < spec->n_in; ++a) {
        for (uint32_t b = a + 1U; b < spec->n_in; ++b) {
            if (pair_score[a][b] > 0U && n_cand_pairs < 28U) {
                pair_used_a[n_cand_pairs] = a;
                pair_used_b[n_cand_pairs] = b;
                pair_used_sc[n_cand_pairs] = pair_score[a][b];
                ++n_cand_pairs;
            }
        }
    }
    for (uint32_t k = 0U; k < n_cand_pairs && k < SEARU_MC_MAX_AND; ++k) {
        uint32_t best_idx = k;
        for (uint32_t j = k + 1U; j < n_cand_pairs; ++j) {
            if (pair_used_sc[j] > pair_used_sc[best_idx]) {
                best_idx = j;
            }
        }
        if (best_idx != k) {
            uint32_t ta = pair_used_a[k];
            uint32_t tb = pair_used_b[k];
            uint32_t ts = pair_used_sc[k];
            pair_used_a[k] = pair_used_a[best_idx];
            pair_used_b[k] = pair_used_b[best_idx];
            pair_used_sc[k] = pair_used_sc[best_idx];
            pair_used_a[best_idx] = ta;
            pair_used_b[best_idx] = tb;
            pair_used_sc[best_idx] = ts;
        }
        pair_l[n_pairs] = UINT32_C(1) << (1U + pair_used_a[k]);
        pair_r[n_pairs] = UINT32_C(1) << (1U + pair_used_b[k]);
        ++n_pairs;
    }

    /* Universal Sound Lower Bounds: quotient rank, Schnorr-Boyar degree bound (deg-1), Dickson
     * bound, linear-structure codimension (ls_codim <= 2*K), and 2nd-derivative span (d2 > 4 => K
     * >= 3) */
    ws->target_ls_codim = 0U;
    ws->target_d2_dim = 0U;
    if (spec->n_out == 1U) {
        searu__mc_invariants256(ws, spec->target_tt[0], spec->n_in, n_words, active_mask,
                                &ws->target_ls_codim, &ws->target_d2_dim);
    } else {
        for (uint32_t o = 0U; o < spec->n_out; ++o) {
            uint32_t lsc = 0U, d2d = 0U;
            searu__mc_invariants256(ws, spec->target_tt[o], spec->n_in, n_words, active_mask, &lsc,
                                    &d2d);
            if (lsc > ws->target_ls_codim) {
                ws->target_ls_codim = lsc;
            }
            if (d2d > ws->target_d2_dim) {
                ws->target_d2_dim = d2d;
            }
        }
    }

    uint32_t k_lb = (nl_vecs > 0U) ? nl_vecs : 1U;
    if (alg_deg >= 2U && (alg_deg - 1U) > k_lb) {
        k_lb = alg_deg - 1U;
    }
    uint32_t ls_lb = (ws->target_ls_codim + 1U) >> 1U;
    if (ls_lb > k_lb) {
        k_lb = ls_lb;
    }
    if (ws->target_d2_dim > 4U && k_lb < 3U) {
        k_lb = 3U;
    }
    if (alg_deg == 2U) {
        for (uint32_t o = 0U; o < spec->n_out; ++o) {
            uint32_t ro = searu__mc_dickson_quad(ws->target_anf[o], spec->n_in, NULL, NULL);
            if (ro > k_lb) {
                k_lb = ro;
            }
        }
    }
    if (alg_deg == 4U && spec->n_out == 1U) {
        if (searu__mc_deg4_deriv_rank(ws->target_anf[0], spec->n_in, n_words) >= 5U && k_lb < 4U) {
            k_lb = 4U;
        }
    }
    if (k_lb > spec->max_and) {
        return false;
    }

    bool is_sym = (spec->n_out == 1U) && searu__mc_is_symmetric(spec->target_tt[0], spec->n_in);
    uint32_t orig_pop = 0U;
    if (spec->n_out == 1U) {
        for (uint32_t w = 0U; w < n_words; ++w) {
            orig_pop += searu_popcnt64(ws->target_anf[0][w]);
        }
    }

    searu_mc_plan best_plan;
    bool has_best = false;
    uint32_t scout_restarts = 64U * scale;
    uint32_t scout_iters = 6144U;
    uint32_t tight_restarts =
        (spec->n_in <= 4U || spec->n_out > 1U) ? (128U * scale) : (64U * scale);
    uint32_t tight_iters = 6144U;

    uint32_t K = k_lb;
    uint32_t last_failed_k = 0U;
    bool tightening = false;
    while (K <= spec->max_and) {
        uint32_t eff_max_d = (spec->max_depth > 0U) ? spec->max_depth : K;
        if (eff_max_d < min_req_d) {
            if (spec->max_depth > 0U) {
                break;
            }
            K = min_req_d;
            continue;
        }
        uint32_t k_scout_res = scout_restarts;
        uint32_t k_scout_it = scout_iters;
        if (spec->n_in >= 6U && spec->n_out == 1U && !is_sym && eff_max_d == 2U) {
            k_scout_res = 192U * scale;
            k_scout_it = 12288U;
        } else if (spec->n_in >= 6U && spec->n_out == 1U && is_sym && alg_deg == 5U) {
            k_scout_res = 160U * scale;
            k_scout_it = 4096U;
        }
        uint32_t n_res = tightening ? ((K == last_failed_k && spec->n_in >= 5U && spec->n_out == 1U)
                                           ? (16U * scale)
                                           : tight_restarts)
                                    : k_scout_res;
        uint32_t n_it = tightening ? tight_iters : k_scout_it;
        bool solved_k = searu__mc_search_k_depth(
            spec, ws, K, eff_max_d, n_words, active_mask, nl_var_mask, alg_deg, is_sym, pair_l,
            pair_r, n_pairs, 0U, NULL, NULL, false, n_res, n_it, &rng, &total_iters, &best_plan);
        if (solved_k) {
            has_best = true;
            if (best_plan.num_and <= k_lb) {
                break;
            }
            K = best_plan.num_and - 1U;
            tightening = true;
        } else {
            if (tightening) {
                break;
            }
            last_failed_k = K;
            ++K;
        }
    }

    /* Input-Complement Dual-Basis (x -> x ^ 1) search when n >= 5 and either unsolved or above k_lb
     */
    if (spec->n_out == 1U && spec->n_in >= 5U && (!has_best || best_plan.num_and > k_lb)) {
        searu_mc_spec cspec = *spec;
        searu__mc_complement_tt(cspec.target_tt[0], spec->target_tt[0], spec->n_in, n_words);
        searu__mc_mobius256(ws->target_anf[0], cspec.target_tt[0], cspec.n_in, n_words,
                            active_mask);
        searu__mc_to_deg_anf(ws->target_deg_anf[0], ws->target_anf[0], ws, n_words);
        uint32_t c_pop = 0U;
        for (uint32_t w = 0U; w < n_words; ++w) {
            c_pop += searu_popcnt64(ws->target_anf[0][w]);
        }
        bool skip_dual = (is_sym && alg_deg == 5U && c_pop > 2U * orig_pop);
        uint32_t c_cap = has_best ? (best_plan.num_and - 1U) : spec->max_and;
        uint32_t c_deg = 0U;
        for (uint32_t s = 1U; s < n_states; ++s) {
            if (((ws->target_anf[0][s >> 6U] >> (s & 63U)) & UINT64_C(1)) != UINT64_C(0)) {
                uint32_t d = searu_popcnt64((uint64_t)s);
                if (d > c_deg) {
                    c_deg = d;
                }
            }
        }
        uint32_t c_min_d = 0U;
        if (c_deg >= 2U) {
            uint32_t span = 1U;
            while (span < c_deg) {
                span <<= 1U;
                ++c_min_d;
            }
        }
        uint32_t cK = has_best ? (best_plan.num_and - 1U) : k_lb;
        bool c_tight = has_best;
        while (!skip_dual && cK <= c_cap && cK >= k_lb) {
            uint32_t eff_max_d = (spec->max_depth > 0U) ? spec->max_depth : cK;
            if (eff_max_d < c_min_d) {
                if (spec->max_depth > 0U) {
                    break;
                }
                cK = c_min_d;
                continue;
            }
            searu_mc_plan cplan;
            uint32_t c_scout_res =
                (spec->n_in >= 6U && !is_sym && eff_max_d == 2U) ? (128U * scale) : scout_restarts;
            uint32_t c_scout_it =
                (spec->n_in >= 6U && !is_sym && eff_max_d == 2U) ? 8192U : scout_iters;
            uint32_t n_res = c_tight ? (24U * scale) : c_scout_res;
            uint32_t n_it = c_tight ? 4096U : c_scout_it;
            if (searu__mc_search_k_depth(&cspec, ws, cK, eff_max_d, n_words, active_mask,
                                         (UINT32_C(1) << spec->n_in) - UINT32_C(1), c_deg, is_sym,
                                         pair_l, pair_r, n_pairs, 0U, NULL, NULL, false, n_res,
                                         n_it, &rng, &total_iters, &cplan)) {
                searu__mc_uncomplement_plan(&cplan, spec->n_in, spec->n_out);
                uint32_t vd = 0U;
                if (searu__mc_verify_plan(spec, ws, &cplan, n_words, active_mask, &vd) &&
                    (spec->max_depth == 0U || vd <= spec->max_depth)) {
                    cplan.mult_depth = vd;
                    if (!has_best || cplan.num_and < best_plan.num_and ||
                        (cplan.num_and == best_plan.num_and &&
                         cplan.mult_depth < best_plan.mult_depth)) {
                        best_plan = cplan;
                        has_best = true;
                    }
                    if (best_plan.num_and <= k_lb) {
                        break;
                    }
                    c_cap = best_plan.num_and - 1U;
                    cK = c_cap;
                    c_tight = true;
                } else {
                    break;
                }
            } else {
                if (c_tight) {
                    break;
                }
                ++cK;
            }
        }
        /* Restore original target_anf / target_deg_anf for final verification & depth polish */
        searu__mc_mobius256(ws->target_anf[0], spec->target_tt[0], spec->n_in, n_words,
                            active_mask);
        searu__mc_to_deg_anf(ws->target_deg_anf[0], ws->target_anf[0], ws, n_words);
    }

    /* Multi-output incremental shared-AND fallback + gate-drop compression */
    if (!has_best && spec->n_out >= 4U && spec->max_and >= 4U) {
        uint32_t inc_cap =
            ((spec->max_and + 2U) <= SEARU_MC_MAX_AND) ? (spec->max_and + 2U) : spec->max_and;
        searu_mc_plan sbox_plan;
        if (searu__mc_incremental_sbox(spec, ws, inc_cap, spec->max_depth, n_words, active_mask,
                                       nl_var_mask, alg_deg, pair_l, pair_r, n_pairs, scale, &rng,
                                       &total_iters, &sbox_plan) &&
            sbox_plan.num_and <= spec->max_and) {
            best_plan = sbox_plan;
            has_best = true;
        }
    }

    /* Over-target (K = max_and + 1) + gate-drop compression fallback */
    if (!has_best && spec->max_and < SEARU_MC_MAX_AND && spec->max_and >= 4U) {
        uint32_t over_k = spec->max_and + 1U;
        uint32_t eff_max_d = (spec->max_depth > 0U) ? spec->max_depth : over_k;
        if (eff_max_d >= min_req_d) {
            searu_mc_plan over_plan;
            if (searu__mc_search_k_depth(spec, ws, over_k, eff_max_d, n_words, active_mask,
                                         nl_var_mask, alg_deg, is_sym, pair_l, pair_r, n_pairs, 0U,
                                         NULL, NULL, false, 64U * scale, 6144U, &rng, &total_iters,
                                         &over_plan) &&
                searu__mc_gate_drop_compress(spec, ws, &over_plan, k_lb, eff_max_d, n_words,
                                             active_mask, nl_var_mask, alg_deg, is_sym, pair_l,
                                             pair_r, n_pairs, 96U * scale, 6144U, &rng,
                                             &total_iters) &&
                over_plan.num_and <= spec->max_and) {
                best_plan = over_plan;
                has_best = true;
            }
        }
    }

    if (!has_best) {
        return false;
    }

    /* Gate-drop polish if best_plan.num_and > k_lb */
    if (best_plan.num_and > k_lb) {
        uint32_t gd_dm = (spec->max_depth > 0U) ? spec->max_depth : best_plan.num_and;
        (void)searu__mc_gate_drop_compress(spec, ws, &best_plan, k_lb, gd_dm, n_words, active_mask,
                                           nl_var_mask, alg_deg, is_sym, pair_l, pair_r, n_pairs,
                                           64U * scale, 6144U, &rng, &total_iters);
    }

    /* Depth-Compression Polish when max_depth was unconstrained */
    if (spec->max_depth == 0U) {
        while (best_plan.mult_depth > min_req_d) {
            uint32_t d_cap = best_plan.mult_depth - 1U;
            searu_mc_plan d_plan;
            if (searu__mc_search_k_depth(spec, ws, best_plan.num_and, d_cap, n_words, active_mask,
                                         nl_var_mask, alg_deg, is_sym, pair_l, pair_r, n_pairs, 0U,
                                         NULL, NULL, false, 128U * scale, 6144U, &rng, &total_iters,
                                         &d_plan)) {
                best_plan = d_plan;
            } else {
                break;
            }
        }
    }

    /* Final zero-error affine fan-in & depth polish */
    uint32_t best_pop = 0U;
    for (uint32_t k = 0U; k < best_plan.num_and; ++k) {
        best_pop +=
            searu_popcnt64(best_plan.and_lhs_mask[k]) + searu_popcnt64(best_plan.and_rhs_mask[k]);
    }
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        best_pop += searu_popcnt64(best_plan.out_mask[o]);
    }
    for (uint32_t pol = 0U; pol < 512U && best_plan.num_and > 0U; ++pol) {
        searu_mc_plan cand = best_plan;
        uint64_t rv = searu_rng_next(&rng);
        uint32_t k = searu_Bounded_u32(rv, cand.num_and);
        uint32_t *target_m = ((rv & 1U) != 0U) ? &cand.and_lhs_mask[k] : &cand.and_rhs_mask[k];
        if (*target_m != 0U) {
            uint32_t bit = UINT32_C(1) << searu_Bounded_u32(rv >> 16U, 1U + spec->n_in + k);
            *target_m &= ~bit;
            uint32_t cd = 0U;
            if (searu__mc_verify_plan(spec, ws, &cand, n_words, active_mask, &cd) &&
                (spec->max_depth == 0U || cd <= spec->max_depth)) {
                uint32_t cpop = 0U;
                for (uint32_t j = 0U; j < cand.num_and; ++j) {
                    cpop +=
                        searu_popcnt64(cand.and_lhs_mask[j]) + searu_popcnt64(cand.and_rhs_mask[j]);
                }
                for (uint32_t o = 0U; o < spec->n_out; ++o) {
                    cpop += searu_popcnt64(cand.out_mask[o]);
                }
                if (cd < best_plan.mult_depth || (cd == best_plan.mult_depth && cpop < best_pop)) {
                    cand.mult_depth = cd;
                    best_plan = cand;
                    best_pop = cpop;
                }
            }
        }
    }

    best_plan.iterations_run = total_iters;
    *out = best_plan;
    out->exact = searu__mc_verify_plan(spec, ws, out, n_words, active_mask, &out->mult_depth);
    return out->exact;
}

FLOW_FORCE_INL uint16_t searu__mc_slp_extract_sig(uint32_t orig_mask, uint32_t tgt_idx,
                                                  const searu_mc_slp_ws *ws) {
    if (orig_mask == 0U) {
        return SEARU_MC_SLP_SIG_ZERO;
    }
    if (tgt_idx == UINT32_MAX) {
        return (uint16_t)searu_ctz64((uint64_t)orig_mask);
    }
    for (uint32_t w = 0U; w < SEARU_MC_SLP_WORDS; ++w) {
        if (ws->rem[tgt_idx][w] != UINT64_C(0)) {
            return (uint16_t)((w << 6U) | searu_ctz64(ws->rem[tgt_idx][w]));
        }
    }
    return SEARU_MC_SLP_SIG_ZERO;
}

FLOW_FORCE_INL bool searu__mc_slp_trial(uint32_t n_prim, uint32_t K, uint32_t n_out,
                                        const searu_mc_plan *plan, searu_mc_slp_ws *ws,
                                        uint64_t *rng, uint32_t *out_steps) {
    uint32_t total_wires = n_prim + K;
    uint32_t n_tgts = 0U;

    for (uint32_t k = 0U; k < K; ++k) {
        uint32_t lm = plan->and_lhs_mask[k];
        if (searu_popcnt64((uint64_t)lm) >= 2U) {
            for (uint32_t w = 0U; w < SEARU_MC_SLP_WORDS; ++w) {
                ws->rem[n_tgts][w] = UINT64_C(0);
            }
            ws->rem[n_tgts][0] = (uint64_t)lm;
            ws->tgt_stage[n_tgts] = k;
            ws->lhs_tgt[k] = n_tgts;
            ++n_tgts;
        } else {
            ws->lhs_tgt[k] = UINT32_MAX;
        }
        uint32_t rm = plan->and_rhs_mask[k];
        if (searu_popcnt64((uint64_t)rm) >= 2U) {
            for (uint32_t w = 0U; w < SEARU_MC_SLP_WORDS; ++w) {
                ws->rem[n_tgts][w] = UINT64_C(0);
            }
            ws->rem[n_tgts][0] = (uint64_t)rm;
            ws->tgt_stage[n_tgts] = k;
            ws->rhs_tgt[k] = n_tgts;
            ++n_tgts;
        } else {
            ws->rhs_tgt[k] = UINT32_MAX;
        }
    }
    for (uint32_t o = 0U; o < n_out; ++o) {
        uint32_t om = plan->out_mask[o];
        if (searu_popcnt64((uint64_t)om) >= 2U) {
            for (uint32_t w = 0U; w < SEARU_MC_SLP_WORDS; ++w) {
                ws->rem[n_tgts][w] = UINT64_C(0);
            }
            ws->rem[n_tgts][0] = (uint64_t)om;
            ws->tgt_stage[n_tgts] = K;
            ws->out_tgt[o] = n_tgts;
            ++n_tgts;
        } else {
            ws->out_tgt[o] = UINT32_MAX;
        }
    }

    for (uint32_t i = 0U; i < n_prim; ++i) {
        ws->sig_stage[i] = 0U;
    }
    for (uint32_t k = 0U; k < K; ++k) {
        ws->sig_stage[n_prim + k] = k + 1U;
    }

    uint32_t n_sigs = total_wires;
    uint32_t xor_count = 0U;
    while (n_sigs < SEARU_MC_SLP_MAX_SIGS) {
        uint32_t max_w = (n_sigs + 63U) >> 6U;
        bool any_rem = false;
        for (uint32_t t = 0U; t < n_tgts; ++t) {
            uint32_t wt = 0U;
            for (uint32_t w = 0U; w < max_w; ++w) {
                wt += searu_popcnt64(ws->rem[t][w]);
            }
            if (wt >= 2U) {
                any_rem = true;
                break;
            }
        }
        if (!any_rem) {
            break;
        }

        uint32_t best_a = 0U;
        uint32_t best_b = 0U;
        uint32_t best_stage = 0U;
        uint32_t best_hits = 0U;
        uint32_t n_ties = 0U;
        for (uint32_t a = 0U; a < n_sigs; ++a) {
            uint32_t wa = a >> 6U;
            uint64_t ba = UINT64_C(1) << (a & 63U);
            for (uint32_t b = a + 1U; b < n_sigs; ++b) {
                uint32_t st =
                    (ws->sig_stage[a] > ws->sig_stage[b]) ? ws->sig_stage[a] : ws->sig_stage[b];
                uint32_t wb = b >> 6U;
                uint64_t bb = UINT64_C(1) << (b & 63U);
                uint32_t hits = 0U;
                for (uint32_t t = 0U; t < n_tgts; ++t) {
                    if (ws->tgt_stage[t] >= st && ((ws->rem[t][wa] & ba) != UINT64_C(0)) &&
                        ((ws->rem[t][wb] & bb) != UINT64_C(0))) {
                        ++hits;
                    }
                }
                if (hits > best_hits) {
                    best_hits = hits;
                    best_a = a;
                    best_b = b;
                    best_stage = st;
                    n_ties = 1U;
                } else if (hits == best_hits && hits > 0U) {
                    if (st < best_stage) {
                        best_a = a;
                        best_b = b;
                        best_stage = st;
                        n_ties = 1U;
                    } else if (st == best_stage && rng != NULL) {
                        ++n_ties;
                        if (searu_Bounded_u32(searu_rng_next(rng), n_ties) == 0U) {
                            best_a = a;
                            best_b = b;
                        }
                    }
                }
            }
        }
        if (best_hits == 0U) {
            break;
        }
        ws->trial_lhs[xor_count] = (uint16_t)best_a;
        ws->trial_rhs[xor_count] = (uint16_t)best_b;
        ws->trial_stage[xor_count] = (uint16_t)best_stage;
        uint32_t nid = n_sigs++;
        ws->sig_stage[nid] = best_stage;
        ++xor_count;

        uint32_t wa = best_a >> 6U;
        uint32_t wb = best_b >> 6U;
        uint32_t wn = nid >> 6U;
        uint64_t ba = UINT64_C(1) << (best_a & 63U);
        uint64_t bb = UINT64_C(1) << (best_b & 63U);
        uint64_t bn = UINT64_C(1) << (nid & 63U);
        for (uint32_t t = 0U; t < n_tgts; ++t) {
            if (ws->tgt_stage[t] >= best_stage && ((ws->rem[t][wa] & ba) != UINT64_C(0)) &&
                ((ws->rem[t][wb] & bb) != UINT64_C(0))) {
                ws->rem[t][wa] &= ~ba;
                ws->rem[t][wb] &= ~bb;
                ws->rem[t][wn] |= bn;
            }
        }
    }

    for (uint32_t t = 0U; t < n_tgts; ++t) {
        uint32_t wt = 0U;
        for (uint32_t w = 0U; w < SEARU_MC_SLP_WORDS; ++w) {
            wt += searu_popcnt64(ws->rem[t][w]);
        }
        if (wt != 1U) {
            return false;
        }
    }

    for (uint32_t k = 0U; k < K; ++k) {
        ws->and_lhs_sig[k] = searu__mc_slp_extract_sig(plan->and_lhs_mask[k], ws->lhs_tgt[k], ws);
        ws->and_rhs_sig[k] = searu__mc_slp_extract_sig(plan->and_rhs_mask[k], ws->rhs_tgt[k], ws);
    }
    for (uint32_t o = 0U; o < n_out; ++o) {
        ws->out_sig[o] = searu__mc_slp_extract_sig(plan->out_mask[o], ws->out_tgt[o], ws);
    }
    *out_steps = xor_count;
    return true;
}

SEARU_MC_API bool searu_mc_optimize_xor_slp(searu_mc_slp_plan *out_slp, const searu_mc_spec *spec,
                                            const searu_mc_plan *plan, uint32_t trials,
                                            searu_mc_slp_ws *ws) {
    if (out_slp == NULL || spec == NULL || plan == NULL || ws == NULL) {
        return false;
    }
    out_slp->xor_naive = 0U;
    out_slp->xor_slp = 0U;
    out_slp->num_steps = 0U;
    out_slp->n_prim = 0U;
    out_slp->num_and = 0U;
    out_slp->n_out = 0U;
    for (uint32_t s = 0U; s < SEARU_MC_SLP_MAX_SIGS; ++s) {
        out_slp->steps[s].lhs_sig = 0U;
        out_slp->steps[s].rhs_sig = 0U;
        out_slp->steps[s].stage = 0U;
    }
    for (uint32_t k = 0U; k < SEARU_MC_MAX_AND; ++k) {
        out_slp->and_lhs_sig[k] = SEARU_MC_SLP_SIG_ZERO;
        out_slp->and_rhs_sig[k] = SEARU_MC_SLP_SIG_ZERO;
    }
    for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
        out_slp->out_sig[o] = SEARU_MC_SLP_SIG_ZERO;
    }

    if (spec->n_in == 0U || spec->n_in > SEARU_MC_MAX_IN || spec->n_out == 0U ||
        spec->n_out > SEARU_MC_MAX_OUT || plan->num_and > SEARU_MC_MAX_AND) {
        return false;
    }

    uint32_t n_prim = 1U + spec->n_in;
    uint32_t K = plan->num_and;
    uint32_t xor_naive = 0U;
    for (uint32_t k = 0U; k < K; ++k) {
        uint32_t allow_k = (uint32_t)((UINT64_C(1) << (n_prim + k)) - UINT64_C(1));
        if ((plan->and_lhs_mask[k] & ~allow_k) != 0U || (plan->and_rhs_mask[k] & ~allow_k) != 0U) {
            return false;
        }
        uint32_t pl = searu_popcnt64((uint64_t)plan->and_lhs_mask[k]);
        uint32_t pr = searu_popcnt64((uint64_t)plan->and_rhs_mask[k]);
        if (pl >= 2U) {
            xor_naive += (pl - 1U);
        }
        if (pr >= 2U) {
            xor_naive += (pr - 1U);
        }
    }
    uint32_t allow_out = (uint32_t)((UINT64_C(1) << (n_prim + K)) - UINT64_C(1));
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        if ((plan->out_mask[o] & ~allow_out) != 0U) {
            return false;
        }
        uint32_t po = searu_popcnt64((uint64_t)plan->out_mask[o]);
        if (po >= 2U) {
            xor_naive += (po - 1U);
        }
    }

    bool has_best = false;
    uint32_t best_steps = UINT32_MAX;
    uint32_t cur_steps = 0U;
    if (searu__mc_slp_trial(n_prim, K, spec->n_out, plan, ws, NULL, &cur_steps)) {
        has_best = true;
        best_steps = cur_steps;
        for (uint32_t s = 0U; s < cur_steps; ++s) {
            ws->step_lhs[s] = ws->trial_lhs[s];
            ws->step_rhs[s] = ws->trial_rhs[s];
            ws->step_stage[s] = ws->trial_stage[s];
        }
        for (uint32_t k = 0U; k < K; ++k) {
            ws->best_and_lhs[k] = ws->and_lhs_sig[k];
            ws->best_and_rhs[k] = ws->and_rhs_sig[k];
        }
        for (uint32_t o = 0U; o < spec->n_out; ++o) {
            ws->best_out_sig[o] = ws->out_sig[o];
        }
    }

    uint64_t rng = spec->seed ^ UINT64_C(0xCAFEBABEDEADBEEF);
    for (uint32_t tr = 0U; tr < trials; ++tr) {
        if (searu__mc_slp_trial(n_prim, K, spec->n_out, plan, ws, &rng, &cur_steps)) {
            if (!has_best || cur_steps < best_steps) {
                has_best = true;
                best_steps = cur_steps;
                for (uint32_t s = 0U; s < cur_steps; ++s) {
                    ws->step_lhs[s] = ws->trial_lhs[s];
                    ws->step_rhs[s] = ws->trial_rhs[s];
                    ws->step_stage[s] = ws->trial_stage[s];
                }
                for (uint32_t k = 0U; k < K; ++k) {
                    ws->best_and_lhs[k] = ws->and_lhs_sig[k];
                    ws->best_and_rhs[k] = ws->and_rhs_sig[k];
                }
                for (uint32_t o = 0U; o < spec->n_out; ++o) {
                    ws->best_out_sig[o] = ws->out_sig[o];
                }
            }
        }
    }

    if (!has_best) {
        return false;
    }

    /* Canonically reorder steps stably by (stage, creation_order) for single-pass causal eval */
    uint32_t base = n_prim + K;
    for (uint32_t i = 0U; i < base; ++i) {
        ws->sig_stage[i] = i;
    }
    uint32_t emit_idx = 0U;
    for (uint32_t st = 0U; st <= K; ++st) {
        for (uint32_t s = 0U; s < best_steps; ++s) {
            if (ws->step_stage[s] == st) {
                ws->sig_stage[base + s] = base + emit_idx;
                ws->trial_lhs[emit_idx] = (uint16_t)ws->sig_stage[ws->step_lhs[s]];
                ws->trial_rhs[emit_idx] = (uint16_t)ws->sig_stage[ws->step_rhs[s]];
                ws->trial_stage[emit_idx] = (uint16_t)st;
                ++emit_idx;
            }
        }
    }

    out_slp->xor_naive = xor_naive;
    out_slp->xor_slp = best_steps;
    out_slp->num_steps = best_steps;
    out_slp->n_prim = n_prim;
    out_slp->num_and = K;
    out_slp->n_out = spec->n_out;
    for (uint32_t s = 0U; s < best_steps; ++s) {
        out_slp->steps[s].lhs_sig = ws->trial_lhs[s];
        out_slp->steps[s].rhs_sig = ws->trial_rhs[s];
        out_slp->steps[s].stage = ws->trial_stage[s];
    }
    for (uint32_t k = 0U; k < K; ++k) {
        uint16_t ls = ws->best_and_lhs[k];
        uint16_t rs = ws->best_and_rhs[k];
        out_slp->and_lhs_sig[k] = (ls == SEARU_MC_SLP_SIG_ZERO) ? ls : (uint16_t)ws->sig_stage[ls];
        out_slp->and_rhs_sig[k] = (rs == SEARU_MC_SLP_SIG_ZERO) ? rs : (uint16_t)ws->sig_stage[rs];
    }
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint16_t os = ws->best_out_sig[o];
        out_slp->out_sig[o] = (os == SEARU_MC_SLP_SIG_ZERO) ? os : (uint16_t)ws->sig_stage[os];
    }
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* SEARU_MC_GF2_H */
