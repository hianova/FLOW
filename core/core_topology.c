#include "core_inline.h"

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
    return core_inline_chain_check_nilpotent(d_prev, d_curr);
}

void core_chain_build_triangle_boundary(core_mat_i64_t *out_d1, core_mat_i64_t *out_d2) {
    core_inline_chain_build_triangle_boundary(out_d1, out_d2);
}

/* ----------------------------------------------------------------------------
 * Exact Integer Smith Normal Form (Zero sdiv/udiv via core_inline_divmod_i64)
 * ---------------------------------------------------------------------------- */

bool core_snf_i64(const core_mat_i64_t *mat, core_snf_result_t *out) {
    return core_inline_snf_i64(mat, out);
}
