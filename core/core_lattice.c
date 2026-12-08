#include "core_inline.h"

/* ----------------------------------------------------------------------------
 * Belnap B4 4-Valued Logic
 * ---------------------------------------------------------------------------- */

core_b4_t core_b4_tmeet(core_b4_t a, core_b4_t b) {
    return core_inline_b4_tmeet(a, b);
}

core_b4_t core_b4_tjoin(core_b4_t a, core_b4_t b) {
    return core_inline_b4_tjoin(a, b);
}

core_b4_t core_b4_kmeet(core_b4_t a, core_b4_t b) {
    return core_inline_b4_kmeet(a, b);
}

core_b4_t core_b4_kjoin(core_b4_t a, core_b4_t b) {
    return core_inline_b4_kjoin(a, b);
}

core_b4_t core_b4_neg(core_b4_t a) {
    return core_inline_b4_neg(a);
}

core_b4_t core_b4_conf(core_b4_t a) {
    return core_inline_b4_conf(a);
}

bool core_b4_tle(core_b4_t a, core_b4_t b) {
    return core_inline_b4_tle(a, b);
}

bool core_b4_kle(core_b4_t a, core_b4_t b) {
    return core_inline_b4_kle(a, b);
}

/* ----------------------------------------------------------------------------
 * Klein-V4 Norm Symmetries
 * ---------------------------------------------------------------------------- */

core_hohfeld_t core_hohfeld_correlative(core_hohfeld_t r) {
    return core_inline_hohfeld_correlative(r);
}

core_hohfeld_t core_hohfeld_opposite(core_hohfeld_t r) {
    return core_inline_hohfeld_opposite(r);
}

core_hohfeld_t core_hohfeld_dual(core_hohfeld_t r) {
    return core_inline_hohfeld_dual(r);
}

uint8_t core_v4_add(uint8_t a, uint8_t b) {
    return core_inline_v4_add(a, b);
}

/* ----------------------------------------------------------------------------
 * Branchless Constant-Time & Saturating Arithmetic
 * ---------------------------------------------------------------------------- */

uint64_t core_ct_eq_u64(uint64_t a, uint64_t b) {
    return core_inline_ct_eq_u64(a, b);
}

uint64_t core_ct_select_u64(uint64_t cond, uint64_t a, uint64_t b) {
    return core_inline_ct_select_u64(cond, a, b);
}

uint64_t core_sat_add_u64(uint64_t a, uint64_t b) {
    return core_inline_sat_add_u64(a, b);
}

uint64_t core_sat_sub_u64(uint64_t a, uint64_t b) {
    return core_inline_sat_sub_u64(a, b);
}

int64_t core_sat_add_i64(int64_t a, int64_t b) {
    return core_inline_sat_add_i64(a, b);
}

int64_t core_sat_sub_i64(int64_t a, int64_t b) {
    return core_inline_sat_sub_i64(a, b);
}

int32_t core_q16_sat_add(int32_t a, int32_t b) {
    return core_inline_q16_sat_add(a, b);
}

int32_t core_q16_sat_sub(int32_t a, int32_t b) {
    return core_inline_q16_sat_sub(a, b);
}

int32_t core_q16_sat_mul(int32_t a, int32_t b) {
    return core_inline_q16_sat_mul(a, b);
}

/* ----------------------------------------------------------------------------
 * Pure Shift-Subtract Integer Division (Zero Hardware udiv/sdiv)
 * ---------------------------------------------------------------------------- */

bool core_divmod_u64(uint64_t num, uint64_t den, core_divmod_u64_t *out) {
    return core_inline_divmod_u64(num, den, out);
}

bool core_divmod_i64(int64_t num, int64_t den, core_divmod_i64_t *out) {
    return core_inline_divmod_i64(num, den, out);
}
