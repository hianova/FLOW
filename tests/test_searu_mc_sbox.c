#include "searu_mc_gf2.h"

#include <stdio.h>

typedef struct {
    const char *name;
    uint32_t n_in;
    uint32_t n_out;
    uint32_t exp_and;
    uint32_t exp_depth;
    uint64_t tt[SEARU_MC_MAX_OUT];
    bool require_slp_strict_gain;
} mc_sbox_case_t;

static searu_mc_ws g_mc_ws;
static searu_mc_slp_ws g_slp_ws;

static int verify_slp_eval(const searu_mc_spec *spec, const searu_mc_plan *plan,
                           const searu_mc_slp_plan *slp) {
    if (slp->n_prim != 1U + spec->n_in || slp->num_and != plan->num_and ||
        slp->n_out != spec->n_out || slp->num_steps != slp->xor_slp ||
        slp->xor_slp > slp->xor_naive) {
        return 1;
    }

    uint32_t n_states = UINT32_C(1) << spec->n_in;
    uint64_t mask = (n_states < 64U) ? ((UINT64_C(1) << n_states) - UINT64_C(1)) : UINT64_MAX;
    uint64_t sig_tt[SEARU_MC_SLP_MAX_SIGS];
    uint16_t sig_stage[SEARU_MC_SLP_MAX_SIGS];

    sig_tt[0] = mask;
    sig_stage[0] = 0U;
    for (uint32_t i = 0U; i < spec->n_in; ++i) {
        uint64_t x = UINT64_C(0);
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (((s >> i) & 1U) != 0U) {
                x |= (UINT64_C(1) << s);
            }
        }
        sig_tt[1U + i] = x;
        sig_stage[1U + i] = 0U;
    }

    /* Stage-interleaved causal evaluation of XOR SLP steps and AND gates */
    uint32_t s_idx = 0U;
    uint32_t base = slp->n_prim + slp->num_and;
    for (uint32_t stage = 0U; stage <= slp->num_and; ++stage) {
        while (s_idx < slp->num_steps && slp->steps[s_idx].stage == stage) {
            uint16_t la = slp->steps[s_idx].lhs_sig;
            uint16_t rb = slp->steps[s_idx].rhs_sig;
            uint32_t nid = base + s_idx;
            if (la >= nid || rb >= nid || sig_stage[la] > stage || sig_stage[rb] > stage) {
                return 2;
            }
            sig_tt[nid] = (sig_tt[la] ^ sig_tt[rb]) & mask;
            sig_stage[nid] = (uint16_t)stage;
            ++s_idx;
        }
        if (stage < slp->num_and) {
            uint16_t ls = slp->and_lhs_sig[stage];
            uint16_t rs = slp->and_rhs_sig[stage];
            if (ls != SEARU_MC_SLP_SIG_ZERO && (ls >= base + s_idx || sig_stage[ls] > stage)) {
                return 3;
            }
            if (rs != SEARU_MC_SLP_SIG_ZERO && (rs >= base + s_idx || sig_stage[rs] > stage)) {
                return 4;
            }
            uint64_t lv = (ls == SEARU_MC_SLP_SIG_ZERO) ? UINT64_C(0) : sig_tt[ls];
            uint64_t rv = (rs == SEARU_MC_SLP_SIG_ZERO) ? UINT64_C(0) : sig_tt[rs];
            sig_tt[slp->n_prim + stage] = (lv & rv) & mask;
            sig_stage[slp->n_prim + stage] = (uint16_t)(stage + 1U);
        }
    }
    if (s_idx != slp->num_steps) {
        return 5;
    }

    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint16_t os = slp->out_sig[o];
        if (os != SEARU_MC_SLP_SIG_ZERO && os >= base + slp->num_steps) {
            return 6;
        }
        uint64_t ov = (os == SEARU_MC_SLP_SIG_ZERO) ? UINT64_C(0) : sig_tt[os];
        if ((ov & mask) != (spec->target_tt[o][0] & mask)) {
            return 7;
        }
    }
    return 0;
}

static int verify_direct_plan_tt(const searu_mc_spec *spec, const searu_mc_plan *plan) {
    uint32_t n_states = UINT32_C(1) << spec->n_in;
    uint64_t mask = (n_states < 64U) ? ((UINT64_C(1) << n_states) - UINT64_C(1)) : UINT64_MAX;
    uint64_t wires[SEARU_MC_MAX_BASIS];
    uint32_t n_prim = 1U + spec->n_in;

    wires[0] = mask;
    for (uint32_t i = 0U; i < spec->n_in; ++i) {
        uint64_t x = UINT64_C(0);
        for (uint32_t s = 0U; s < n_states; ++s) {
            if (((s >> i) & 1U) != 0U) {
                x |= (UINT64_C(1) << s);
            }
        }
        wires[1U + i] = x;
    }
    for (uint32_t k = 0U; k < plan->num_and; ++k) {
        uint64_t lv = UINT64_C(0);
        uint64_t rv = UINT64_C(0);
        for (uint32_t j = 0U; j < n_prim + k; ++j) {
            if (((plan->and_lhs_mask[k] >> j) & 1U) != 0U) {
                lv ^= wires[j];
            }
            if (((plan->and_rhs_mask[k] >> j) & 1U) != 0U) {
                rv ^= wires[j];
            }
        }
        wires[n_prim + k] = (lv & rv) & mask;
    }
    for (uint32_t o = 0U; o < spec->n_out; ++o) {
        uint64_t ov = UINT64_C(0);
        for (uint32_t j = 0U; j < n_prim + plan->num_and; ++j) {
            if (((plan->out_mask[o] >> j) & 1U) != 0U) {
                ov ^= wires[j];
            }
        }
        if ((ov & mask) != (spec->target_tt[o][0] & mask)) {
            return 1;
        }
    }
    return 0;
}

static int run_case(const mc_sbox_case_t *tc, uint32_t max_depth_arg) {
    searu_mc_spec spec;
    for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
        for (uint32_t w = 0U; w < 4U; ++w) {
            spec.target_tt[o][w] = UINT64_C(0);
        }
    }
    spec.n_in = tc->n_in;
    spec.n_in_port0 = 0U;
    spec.n_out = tc->n_out;
    spec.max_and = tc->exp_and;
    spec.max_depth = max_depth_arg;
    spec.budget_scale = 1U;
    spec.seed = UINT64_C(1);
    for (uint32_t o = 0U; o < tc->n_out; ++o) {
        spec.target_tt[o][0] = tc->tt[o];
    }

    searu_mc_plan plan;
    if (!searu_solve_mc_gf2(&plan, &spec, &g_mc_ws)) {
        fprintf(stderr, "FAIL [%s d=%u]: searu_solve_mc_gf2 returned false\n", tc->name,
                max_depth_arg);
        return 1;
    }
    if (!plan.exact || plan.num_and > tc->exp_and || plan.mult_depth > tc->exp_depth ||
        verify_direct_plan_tt(&spec, &plan) != 0) {
        fprintf(stderr, "FAIL [%s d=%u]: exact=%u and=%u (<=%u) depth=%u (<=%u)\n", tc->name,
                max_depth_arg, plan.exact ? 1U : 0U, plan.num_and, tc->exp_and, plan.mult_depth,
                tc->exp_depth);
        return 2;
    }

    searu_mc_slp_plan slp;
    if (!searu_mc_optimize_xor_slp(&slp, &spec, &plan, 64U, &g_slp_ws)) {
        fprintf(stderr, "FAIL [%s d=%u]: searu_mc_optimize_xor_slp returned false\n", tc->name,
                max_depth_arg);
        return 3;
    }
    int slp_rc = verify_slp_eval(&spec, &plan, &slp);
    if (slp_rc != 0) {
        fprintf(stderr, "FAIL [%s d=%u]: verify_slp_eval rc=%d\n", tc->name, max_depth_arg, slp_rc);
        return 4;
    }
    if (tc->require_slp_strict_gain && slp.xor_slp >= slp.xor_naive) {
        fprintf(stderr, "FAIL [%s d=%u]: expected SLP gain, naive=%u slp=%u\n", tc->name,
                max_depth_arg, slp.xor_naive, slp.xor_slp);
        return 5;
    }
    printf("  [PASS] %-16s (req_d=%u): AND=%u depth=%u xor_naive=%u -> xor_slp=%u\n", tc->name,
           max_depth_arg, plan.num_and, plan.mult_depth, slp.xor_naive, slp.xor_slp);
    return 0;
}

static int test_slp_synthetic_compression(void) {
    /* Construct a synthetic 6-in, 4-out plan with overlapping dense XOR masks */
    searu_mc_spec spec;
    searu_mc_plan plan;
    for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
        for (uint32_t w = 0U; w < 4U; ++w) {
            spec.target_tt[o][w] = UINT64_C(0);
        }
        plan.out_mask[o] = 0U;
    }
    for (uint32_t k = 0U; k < SEARU_MC_MAX_AND; ++k) {
        plan.and_lhs_mask[k] = 0U;
        plan.and_rhs_mask[k] = 0U;
    }
    spec.n_in = 6U;
    spec.n_in_port0 = 0U;
    spec.n_out = 4U;
    spec.max_and = 4U;
    spec.max_depth = 2U;
    spec.budget_scale = 1U;
    spec.seed = UINT64_C(0x12345);

    plan.num_and = 4U;
    plan.mult_depth = 2U;
    plan.and_lhs_mask[0] = 0x3EU; /* x0^x1^x2^x3^x4 */
    plan.and_rhs_mask[0] = 0x7CU; /* x1^x2^x3^x4^x5 */
    plan.and_lhs_mask[1] = 0x3FU; /* 1^x0^x1^x2^x3^x4 */
    plan.and_rhs_mask[1] = 0xFEU; /* x0^x1^x2^x3^x4^x5^g0 */
    plan.and_lhs_mask[2] = 0x13EU;
    plan.and_rhs_mask[2] = 0x17CU;
    plan.and_lhs_mask[3] = 0x33EU;
    plan.and_rhs_mask[3] = 0x37CU;
    plan.out_mask[0] = 0x43EU;
    plan.out_mask[1] = 0x53EU;
    plan.out_mask[2] = 0x67CU;
    plan.out_mask[3] = 0x77CU;

    uint32_t n_prim = 7U;
    uint64_t wires[16];
    wires[0] = UINT64_MAX;
    for (uint32_t i = 0U; i < 6U; ++i) {
        uint64_t x = UINT64_C(0);
        for (uint32_t s = 0U; s < 64U; ++s) {
            if (((s >> i) & 1U) != 0U) {
                x |= (UINT64_C(1) << s);
            }
        }
        wires[1U + i] = x;
    }
    for (uint32_t k = 0U; k < plan.num_and; ++k) {
        uint64_t lv = UINT64_C(0);
        uint64_t rv = UINT64_C(0);
        for (uint32_t j = 0U; j < n_prim + k; ++j) {
            if (((plan.and_lhs_mask[k] >> j) & 1U) != 0U) {
                lv ^= wires[j];
            }
            if (((plan.and_rhs_mask[k] >> j) & 1U) != 0U) {
                rv ^= wires[j];
            }
        }
        wires[n_prim + k] = lv & rv;
    }
    for (uint32_t o = 0U; o < spec.n_out; ++o) {
        uint64_t ov = UINT64_C(0);
        for (uint32_t j = 0U; j < n_prim + plan.num_and; ++j) {
            if (((plan.out_mask[o] >> j) & 1U) != 0U) {
                ov ^= wires[j];
            }
        }
        spec.target_tt[o][0] = ov;
    }

    searu_mc_slp_plan slp;
    if (!searu_mc_optimize_xor_slp(&slp, &spec, &plan, 64U, &g_slp_ws)) {
        fprintf(stderr, "FAIL [synthetic_slp]: optimize returned false\n");
        return 1;
    }
    int rc = verify_slp_eval(&spec, &plan, &slp);
    if (rc != 0 || slp.xor_slp >= slp.xor_naive) {
        fprintf(stderr, "FAIL [synthetic_slp]: rc=%d naive=%u slp=%u\n", rc, slp.xor_naive,
                slp.xor_slp);
        return 2;
    }
    printf("  [PASS] %-16s: xor_naive=%u -> xor_slp=%u\n", "synthetic_slp", slp.xor_naive,
           slp.xor_slp);
    return 0;
}

static int test_certified_mc4_sboxes(void) {
    typedef struct {
        const char *name;
        uint32_t depth;
        uint32_t lhs[4];
        uint32_t rhs[4];
        uint32_t out[4];
        uint64_t tt[4];
    } mc4_witness_t;

    static const mc4_witness_t k_wits[5] = {
        {"GIFT_4bit",
         3U,
         {2U, 16U, 62U, 38U},
         {10U, 38U, 66U, 116U},
         {0x11bU, 0x13cU, 0x1c8U, 0x42U},
         {UINT64_C(0x1ee1), UINT64_C(0x8d72), UINT64_C(0x9a3c), UINT64_C(0xc6aa)}},
        {"RECTANGLE_4bit",
         2U,
         {2U, 4U, 52U, 70U},
         {6U, 16U, 76U, 122U},
         {0x38U, 0x4fU, 0xffU, 0x114U},
         {UINT64_C(0x2dd2), UINT64_C(0xa569), UINT64_C(0x6867), UINT64_C(0x39ac)}},
        {"Piccolo_4bit",
         2U,
         {8U, 52U, 10U, 26U},
         {12U, 60U, 58U, 52U},
         {0x104U, 0x189U, 0x35U, 0x67U},
         {UINT64_C(0xcd94), UINT64_C(0x1e1d), UINT64_C(0xfc03), UINT64_C(0xaaa5)}},
        {"SKINNY64_4bit",
         2U,
         {8U, 52U, 10U, 26U},
         {12U, 60U, 58U, 52U},
         {0x104U, 0x188U, 0x35U, 0x67U},
         {UINT64_C(0xcd94), UINT64_C(0xe1e2), UINT64_C(0xfc03), UINT64_C(0xaaa5)}},
        {"Serpent_S0_4bit",
         2U,
         {18U, 16U, 84U, 28U},
         {20U, 18U, 120U, 54U},
         {0x17fU, 0x107U, 0x1c0U, 0x4eU},
         {UINT64_C(0x52cd), UINT64_C(0x19b5), UINT64_C(0x9764), UINT64_C(0xc396)}},
    };

    for (size_t i = 0U; i < 5U; ++i) {
        searu_mc_spec spec;
        searu_mc_plan plan;
        for (uint32_t o = 0U; o < SEARU_MC_MAX_OUT; ++o) {
            for (uint32_t w = 0U; w < 4U; ++w)
                spec.target_tt[o][w] = UINT64_C(0);
            plan.out_mask[o] = 0U;
        }
        for (uint32_t k = 0U; k < SEARU_MC_MAX_AND; ++k) {
            plan.and_lhs_mask[k] = 0U;
            plan.and_rhs_mask[k] = 0U;
        }
        spec.n_in = 4U;
        spec.n_in_port0 = 0U;
        spec.n_out = 4U;
        spec.max_and = 4U;
        spec.max_depth = k_wits[i].depth;
        spec.budget_scale = 1U;
        spec.seed = UINT64_C(0);
        plan.num_and = 4U;
        plan.mult_depth = k_wits[i].depth;
        for (uint32_t k = 0U; k < 4U; ++k) {
            plan.and_lhs_mask[k] = k_wits[i].lhs[k];
            plan.and_rhs_mask[k] = k_wits[i].rhs[k];
            plan.out_mask[k] = k_wits[i].out[k];
            spec.target_tt[k][0] = k_wits[i].tt[k];
        }
        if (verify_direct_plan_tt(&spec, &plan) != 0) {
            fprintf(stderr, "FAIL [%s]: direct TT mismatch\n", k_wits[i].name);
            return 1;
        }
        searu_mc_slp_plan slp;
        if (!searu_mc_optimize_xor_slp(&slp, &spec, &plan, 64U, &g_slp_ws)) {
            fprintf(stderr, "FAIL [%s]: SLP failed\n", k_wits[i].name);
            return 2;
        }
        if (verify_slp_eval(&spec, &plan, &slp) != 0) {
            fprintf(stderr, "FAIL [%s]: SLP eval mismatch\n", k_wits[i].name);
            return 3;
        }
        printf("  [CERT-MC4] %-15s: AND=4 depth=%u xor_naive=%u -> xor_slp=%u\n", k_wits[i].name,
               plan.mult_depth, slp.xor_naive, slp.xor_slp);
    }
    return 0;
}

int main(void) {
    static const mc_sbox_case_t k_cases[] = {
        {"C4_Bent", 6U, 1U, 5U, 2U, {UINT64_C(0x2a4ce9bc1970da80)}, false},
        {"n6_TH_3", 6U, 1U, 4U, 2U, {UINT64_C(0xfffefee8fee8e880)}, false},
        {"n6_TH_4", 6U, 1U, 4U, 2U, {UINT64_C(0xfee8e880e8808000)}, false},
        {"n6_MAJ_6_ge4", 6U, 1U, 4U, 2U, {UINT64_C(0xfee8e880e8808000)}, false},
        {"n6_sigma_4", 6U, 1U, 4U, 2U, {UINT64_C(0xfee8e880e8808000)}, false},
        {"n6_EXACT_5", 6U, 1U, 4U, 3U, {UINT64_C(0x6880800080000000)}, false},
        {"n6_sigma_5", 6U, 1U, 4U, 3U, {UINT64_C(0x6880800080000000)}, false},
        {"n6_TH_5", 6U, 1U, 5U, 3U, {UINT64_C(0xe880800080000000)}, false},
        {"n6_EXACT_4", 6U, 1U, 5U, 3U, {UINT64_C(0x1668688068808000)}, false},
        {"n6_EXACT_2", 6U, 1U, 5U, 3U, {UINT64_C(0x0001011601161668)}, false},
        {"PRESENT_4bit", 4U, 4U, 4U, 2U, {0x659aU, 0xa74cU, 0x3687U, 0xed9U}, true},
        {"Ascon_5bit",
         5U,
         5U,
         5U,
         1U,
         {0xcc663366U, 0xf00f6996U, 0xd22dd22dU, 0x6aa99556U, 0x99c3993cU},
         true},
        {"Keccak_chi_5bit",
         5U,
         5U,
         5U,
         1U,
         {0x9a9a9a9aU, 0xc3ccc3ccU, 0xf00ff0f0U, 0xff0055aaU, 0xbbbb4444U},
         false},
    };

    printf("=== [SEARU MC & XOR-SLP Regression Suite] ===\n");
    size_t n_cases = sizeof(k_cases) / sizeof(k_cases[0]);
    for (size_t i = 0U; i < n_cases; ++i) {
        if (run_case(&k_cases[i], k_cases[i].exp_depth) != 0) {
            return 1;
        }
        /* Also verify unconstrained depth polish (max_depth = 0) on key cases */
        if (k_cases[i].n_out > 1U || i == 0U || i == 1U || i == 2U || i == 5U || i == 7U ||
            i == 8U || i == 9U) {
            if (run_case(&k_cases[i], 0U) != 0) {
                return 1;
            }
        }
    }
    if (test_slp_synthetic_compression() != 0) {
        return 1;
    }
    if (test_certified_mc4_sboxes() != 0) {
        return 1;
    }
    printf("ALL 13 MC/SBOX TARGETS + 5 EXACT MC4 CERTS + DEPTH POLISH + XOR-SLP PASSED\n");
    return 0;
}
