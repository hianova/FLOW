#include "flow.h"
#include "searu.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static FLOW_ALIGN64 flow_cell g_arena[FLOW_ATLAS_MAX_CHARTS];

static uint64_t blind_searu_only_ablation(const uint64_t base_bound[8],
                                          const searu_bilevel_term *terms, uint32_t num_terms,
                                          int64_t target_x_q16, uint64_t seed, uint32_t max_iters) {
    /* Blind SEARU baseline: mutates both 24 discrete bits AND 32-bit Q16.16 coordinate `x`
     * directly via Zipf bit-flips WITHOUT FLOW 2-Jet's inner Citardauq curvature collapse. */
    uint64_t rng = seed | UINT64_C(1);
    uint64_t cur_bits = UINT64_C(0);
    int64_t cur_x = INT64_C(0);
    uint64_t best_e = ~UINT64_C(0);
    uint64_t cur_e = ~UINT64_C(0);
    uint64_t init_temp = UINT64_C(1) << 22U;
    uint64_t temp = init_temp;

    for (uint32_t it = 0U; it < max_iters; ++it) {
        uint64_t swan = UINT64_C(0);
        uint64_t jump = searu_zipf_jump(&rng, SEARU_CHAOS_DEFAULT_Q8, &swan);
        uint64_t r = searu_rng_next(&rng);

        uint64_t cand_bits = cur_bits;
        int64_t cand_x = cur_x;
        if ((r & UINT64_C(1)) != UINT64_C(0)) {
            uint32_t b = searu_Bounded_u32(r >> 8U, num_terms);
            cand_bits ^= UINT64_C(1) << b;
        } else {
            int64_t step = (int64_t)(jump & UINT64_C(0xFFFFF));
            cand_x = flow_clamp_sym(cur_x + (((r & UINT64_C(2)) != UINT64_C(0)) ? step : -step),
                                    FLOW_MAX_Q16);
        }

        int64_t b0 = (int64_t)base_bound[0];
        int64_t b1 = (int64_t)base_bound[1];
        int64_t b2 = (int64_t)base_bound[2];
        for (uint32_t i = 0U; i < num_terms; ++i) {
            if (((cand_bits >> i) & UINT64_C(1)) != UINT64_C(0)) {
                b0 += terms[i].db0_q16;
                b1 += terms[i].db1_q16;
                b2 += terms[i].db2_q16;
            }
        }
        b0 = flow_clamp_sym(b0, FLOW_MAX_Q16);
        b1 = flow_clamp_sym(b1, FLOW_MAX_Q16);
        b2 = flow_clamp_sym(b2, FLOW_MAX_Q16);

        flow_i128 g0 = flow_shl_i128((flow_i128)b0, 33U) +
                       flow_shl_i128((flow_i128)(b1 * cand_x), 17U) +
                       (flow_i128)b2 * (flow_i128)(cand_x * cand_x);
        int64_t j0_q16 = flow_sym_shr_i128(g0, 33U);
        bool conv = flow_abs_i128(g0) <= ((flow_u128)(uint64_t)FLOW_CONVERGE_EPS_Q16 << 33U);
        uint64_t cand_e = flow_abs_i64(j0_q16) + flow_abs_i64(cand_x - target_x_q16) +
                          (conv ? UINT64_C(0) : (UINT64_C(1) << 20U));

        bool epi = false;
        if (it == 0U ||
            searu_crucible_accept(cand_e, cur_e, best_e, &temp, init_temp, swan, &rng, &epi)) {
            cur_bits = cand_bits;
            cur_x = cand_x;
            cur_e = cand_e;
            if (cand_e < best_e) {
                best_e = cand_e;
            }
        }
        temp = (temp * UINT64_C(65000)) >> 16U;
    }
    return best_e;
}

static int cmd_searu_verify(void) {
    /* 1. Ring-0 Branchless CLZ Power-Law Tail, Deterministic Replay & KanLock Invariance */
    const uint64_t pin[4] = {
        UINT64_C(0xAA55AA55AA55AA55),
        UINT64_C(0xF0F0F0F0F0F0F0F0),
        UINT64_C(0x00FF00FF00FF00FF),
        UINT64_C(0x8000000000000001),
    };
    const uint64_t frust_zero[4] = {UINT64_C(0), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    const uint32_t levels[3] = {SEARU_CHAOS_MIN_Q8, SEARU_CHAOS_DEFAULT_Q8, SEARU_CHAOS_MAX_Q8};
    uint32_t swan_counts[3] = {0U, 0U, 0U};

    for (uint32_t lv = 0U; lv < 3U; ++lv) {
        uint64_t eng[8] = {
            pin[0],         pin[1],      pin[2], pin[3], UINT64_C(0), (uint64_t)levels[lv],
            UINT64_C(0x42), UINT64_C(0),
        };
        for (uint32_t s = 0U; s < 65536U; ++s) {
            (void)searu_ring0_step_1bit(eng, eng, pin, frust_zero);
            if (((eng[0] & pin[0]) != pin[0]) || ((eng[1] & pin[1]) != pin[1]) ||
                ((eng[2] & pin[2]) != pin[2]) || ((eng[3] & pin[3]) != pin[3])) {
                fprintf(stderr, "searu-verify: KanLock pin violated in Ring-0 step!\n");
                return 1;
            }
        }
        swan_counts[lv] = (uint32_t)(eng[5] >> 32U);
        if (lv == 2U) {
            uint64_t replay[8] = {
                pin[0],         pin[1],      pin[2], pin[3], UINT64_C(0), (uint64_t)levels[lv],
                UINT64_C(0x42), UINT64_C(0),
            };
            for (uint32_t s = 0U; s < 65536U; ++s) {
                (void)searu_ring0_step_1bit(replay, replay, pin, frust_zero);
            }
            for (uint32_t w = 0U; w < 8U; ++w) {
                if (replay[w] != eng[w]) {
                    fprintf(stderr, "searu-verify: non-deterministic Engram replay!\n");
                    return 1;
                }
            }
        }
    }
    if (!(swan_counts[0] < swan_counts[1] && swan_counts[1] < swan_counts[2] &&
          swan_counts[2] > 500U)) {
        fprintf(stderr, "searu-verify: CLZ Zipf tail failed monotonicity (%u, %u, %u)\n",
                swan_counts[0], swan_counts[1], swan_counts[2]);
        return 1;
    }

    /* 2. NP-Complete Phase-Transition 50-Var / 218-Clause 3-SAT & KanLock Syllogism */
    const uint64_t witness_w0 = UINT64_C(0x0002B75CA96D3E51); /* 50-bit hidden backbone */
    uint32_t clauses[218];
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
        /* Ensure hidden witness satisfies at least literal 0 while frustrating all-zero */
        uint32_t w_b0 = (uint32_t)((witness_w0 >> v0) & UINT64_C(1));
        uint32_t w_b1 = (uint32_t)((witness_w0 >> v1) & UINT64_C(1));
        uint32_t w_b2 = (uint32_t)((witness_w0 >> v2) & UINT64_C(1));
        if (((w_b0 ^ n0) | (w_b1 ^ n1) | (w_b2 ^ n2)) == 0U) {
            n0 = w_b0 ^ 1U;
        }
        clauses[i] = SEARU_SAT3_CLAUSE(v0, n0, v1, n1, v2, n2);
    }
    searu_result sat_res;
    if (searu_solve_3sat(&sat_res, clauses, 218U, 50U, NULL, NULL, UINT64_C(0x5EED5A71), 25000U) !=
            UINT64_C(0) ||
        sat_res.init_energy == UINT64_C(0)) {
        fprintf(stderr, "searu-verify: 50-var/218-clause 3-SAT failed (best=%llu, init=%llu)\n",
                (unsigned long long)sat_res.best_energy, (unsigned long long)sat_res.init_energy);
        return 1;
    }

    /* Syllogism with Kan-pinned axiom Socrates=1: (Socrates -> Man) & (Man -> Mortal) */
    const uint32_t syll_clauses[2] = {
        SEARU_SAT3_CLAUSE(0U, 1U, 1U, 0U, 1U, 0U),
        SEARU_SAT3_CLAUSE(1U, 1U, 2U, 0U, 2U, 0U),
    };
    const uint64_t syll_init[4] = {UINT64_C(1), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    const uint64_t syll_pin[4] = {UINT64_C(1), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    searu_result syll_res;
    if (searu_solve_3sat(&syll_res, syll_clauses, 2U, 3U, syll_init, syll_pin, UINT64_C(0x1111),
                         512U) != UINT64_C(0) ||
        (syll_res.canvas[0] & UINT64_C(7)) != UINT64_C(7)) {
        fprintf(stderr, "searu-verify: Kan-pinned syllogism deduction failed!\n");
        return 1;
    }

    /* 3. NP-Hard 32-Node / 96-Edge Chaitin Register-Interference 4-Coloring */
    uint16_t edges[96];
    uint32_t e_idx = 0U;
    for (uint32_t blk = 0U; blk < 8U; ++blk) {
        uint32_t base = blk * 4U;
        /* K4 clique inside each live-pressure quad (6 * 8 = 48 edges) */
        for (uint32_t a = 0U; a < 4U; ++a) {
            for (uint32_t b = a + 1U; b < 4U; ++b) {
                edges[e_idx++] = SEARU_EDGE_U16(base + a, base + b);
            }
        }
        /* Cross-quad interference bridges preserving 4-colorability (6 * 8 = 48 edges) */
        uint32_t next_b = ((blk + 1U) & 7U) * 4U;
        edges[e_idx++] = SEARU_EDGE_U16(base + 0U, next_b + 1U);
        edges[e_idx++] = SEARU_EDGE_U16(base + 0U, next_b + 2U);
        edges[e_idx++] = SEARU_EDGE_U16(base + 1U, next_b + 2U);
        edges[e_idx++] = SEARU_EDGE_U16(base + 1U, next_b + 3U);
        edges[e_idx++] = SEARU_EDGE_U16(base + 2U, next_b + 3U);
        edges[e_idx++] = SEARU_EDGE_U16(base + 3U, next_b + 0U);
    }
    uint64_t col_init[4] = {UINT64_C(0x3210), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    searu_result col_res;
    if (searu_solve_graph_color(&col_res, edges, 96U, 32U, 4U, col_init, UINT64_C(0xF),
                                UINT64_C(0x9E3779B9), 25000U) != UINT64_C(0) ||
        (col_res.canvas[0] & UINT64_C(0xFFFF)) != UINT64_C(0x3210)) {
        fprintf(stderr, "searu-verify: 32-node/96-edge 4-coloring failed (best=%llu)\n",
                (unsigned long long)col_res.best_energy);
        return 1;
    }

    /* 4. 2^56 Joint Discrete-Manifold Symbiotic Ablation (FLOW Alone vs SEARU Alone vs Co-Solver)
     */
    const int64_t target_x_q16 = INT64_C(241664); /* Exact Q16.16 = 3.6875 (59 / 16) */
    const uint64_t base_bound[8] = {
        (uint64_t)INT64_C(1600000), /* +24.414 Q16.16 -> Delta < 0 quadratic barrier at bits=0! */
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

    /* 24 discrete manifold-sculpting terms; hidden 8-bit subset sums to (-2249472, -65536, 0),
     * shifting (b0, b1, b2) -> (-649472, -65536, +131072) whose exact root is x* = 241664! */
    static const searu_bilevel_term terms[24] = {
        {-311296, -8192, 0, 0}, {192512, 4096, 0, 0},   {-294912, -8192, 0, 0},
        {143360, -4096, 0, 0},  {-278528, -8192, 0, 0}, {221184, 8192, 0, 0},
        {-262144, -8192, 0, 0}, {-184320, 4096, 0, 0},  {307200, 12288, 0, 0},
        {-286720, -8192, 0, 0}, {167936, -4096, 0, 0},  {-270336, -8192, 0, 0},
        {253952, 8192, 0, 0},   {-290816, -8192, 0, 0}, {-135168, 4096, 0, 0},
        {208896, 8192, 0, 0},   {-254720, -8192, 0, 0}, {176128, -4096, 0, 0},
        {-151552, 16384, 0, 0}, {237568, 8192, 0, 0},   {188416, -12288, 0, 0},
        {-118784, 12288, 0, 0}, {274432, 4096, 0, 0},   {-98304, 16384, 0, 0},
    };

    /* 4a. FLOW 2-Jet Alone (0 SEARU jumps) */
    uint64_t flow_chart[8];
    int64_t flow_only_x = INT64_C(0);
    uint32_t flow_only_conv = 0U;
    uint64_t dummy_frust = UINT64_C(0);
    uint64_t flow_only_e = searu_eval_bilevel_2jet(UINT64_C(0), base_bound, terms, 24U, INT64_C(0),
                                                   INT64_C(0), target_x_q16, 6U, flow_chart,
                                                   &flow_only_x, &flow_only_conv, &dummy_frust);

    /* 4b. Blind SEARU Alone (0 FLOW 2-Jet curvature steps, identical 8,192-eval budget) */
    uint64_t searu_only_e =
        blind_searu_only_ablation(base_bound, terms, 24U, target_x_q16, UINT64_C(0x7777), 8192U);

    /* 4c. Symbiotic SEARU x FLOW 2-Jet Co-Solver (identical max budget) + Live @swap Commit */
    searu_result co_res;
    uint64_t best_chart[8];
    uint64_t co_e =
        searu_solve_bilevel_2jet(&co_res, best_chart, base_bound, terms, 24U, UINT64_C(0),
                                 INT64_C(0), INT64_C(0), target_x_q16, 6U, UINT64_C(0x7777), 8192U);

    if (flow_only_conv != 0U || flow_only_e == UINT64_C(0) || searu_only_e == UINT64_C(0)) {
        fprintf(stderr, "searu-verify: single-solver baseline unexpectedly trivial!\n");
        return 1;
    }
    if (co_e != UINT64_C(0) || co_res.converged_2jet != 1U || co_res.best_x_q16 != target_x_q16) {
        fprintf(stderr,
                "searu-verify: symbiotic co-solver failed (e=%llu, conv=%u, x=%lld vs %lld)\n",
                (unsigned long long)co_e, co_res.converged_2jet, (long long)co_res.best_x_q16,
                (long long)target_x_q16);
        return 1;
    }

    /* Live @swap into g_arena[0] and verify closed-loop trajectory convergence */
    flow_arena_publish_bound(g_arena, UINT64_C(0), UINT64_C(0), 1U, base_bound);
    if (!searu_flow_commit_chart(g_arena, UINT64_C(0), UINT64_C(0), 2U, best_chart)) {
        fprintf(stderr, "searu-verify: live @swap chart commit rejected!\n");
        return 1;
    }
    FLOW_ALIGN64 flow_cell live_st = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    for (uint32_t s = 0U; s < 6U; ++s) {
        flow_step_atlas(live_st, live_st, (const flow_cell *)g_arena, UINT64_C(0), INT64_C(0), 0U);
    }
    if ((int64_t)live_st[3] != target_x_q16 || (int64_t)live_st[0] != INT64_C(0) ||
        (live_st[6] & (uint64_t)FLOW_STATUS_CONVERGED) == UINT64_C(0)) {
        fprintf(stderr, "searu-verify: post-@swap FLOW 2-Jet verification failed!\n");
        return 1;
    }

    /* 5. Self-Hosted 0-ULP Minimax-Newton Knife-Edge Check & App-Layer Dual-Solver Ergonomics */
    if (flow_isqrt_round_u128((flow_u128)0ULL) != UINT64_C(0) ||
        flow_sym_div128_clamped((flow_i128)1, (flow_i128)0, FLOW_MAX_Q16) != FLOW_MAX_Q16) {
        fprintf(stderr, "searu-verify: 0-ULP zero/div0 boundary check failed!\n");
        return 1;
    }
    for (uint32_t e = 1U; e <= 62U; ++e) {
        uint64_t r = (UINT64_C(1) << e) - UINT64_C(1) + (uint64_t)((e == 1U) ? 1U : 0U);
        flow_u128 mid_lo = (flow_u128)r * (flow_u128)(r + UINT64_C(1));
        if (flow_isqrt_round_u128(mid_lo) != r ||
            flow_isqrt_round_u128(mid_lo + (flow_u128)1ULL) != (r + UINT64_C(1))) {
            fprintf(stderr, "searu-verify: 0-ULP isqrt midpoint check failed at exp=%u!\n", e);
            return 1;
        }
        flow_i128 num = (flow_i128)((flow_u128)r * (flow_u128)UINT64_C(0x55555555));
        int64_t qp = flow_sym_div128_clamped(num, (flow_i128)r, FLOW_MAX_Q16);
        int64_t qn = flow_sym_div128_clamped(-num, (flow_i128)r, FLOW_MAX_Q16);
        if (qp != INT64_C(0x55555555) || qn != -qp) {
            fprintf(stderr, "searu-verify: 0-ULP sym_div128 check failed at exp=%u!\n", e);
            return 1;
        }
    }

    /* 5a. Phase-Gated `searu_heal_and_swap`: 0-interference during smooth descent, instant heal on
     * barrier */
    const uint64_t smooth_bound[8] = {
        UINT64_C(0),
        (uint64_t)FLOW_Q16_ONE,
        UINT64_C(0),
        ((uint64_t)(uint32_t)(int32_t)(-100 * FLOW_Q16_ONE) << 32U) |
            (uint64_t)(uint32_t)(int32_t)(100 * FLOW_Q16_ONE),
        ((uint64_t)(uint32_t)(int32_t)(2 * FLOW_Q16_ONE) << 32U) |
            (uint64_t)(uint32_t)(int32_t)FLOW_Q16_ONE,
        UINT64_C(0),
        UINT64_C(1) << 32U,
        UINT64_C(0),
    };
    flow_arena_publish_bound(g_arena, UINT64_C(0), UINT64_C(0), 1U, smooth_bound);
    FLOW_ALIGN64 flow_cell app_st = {0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL, 0ULL};
    uint64_t app_seed = UINT64_C(0x7777);
    uint32_t app_epoch = 1U;
    for (uint32_t s = 0U; s < 6U; ++s) {
        flow_step_atlas(app_st, app_st, (const flow_cell *)g_arena, UINT64_C(0),
                        INT64_C(6) * FLOW_Q16_ONE, 0U);
        if (searu_heal_and_swap(g_arena, UINT64_C(0), app_st, terms, 24U, UINT64_C(0), INT64_C(0),
                                target_x_q16, 6U, &app_seed, &app_epoch, 8192U, NULL)) {
            fprintf(stderr, "searu-verify: searu_heal_and_swap fired during smooth regime!\n");
            return 1;
        }
    }
    if (app_seed != UINT64_C(0x7777) || app_epoch != 1U) {
        fprintf(stderr, "searu-verify: searu_heal_and_swap mutated seed/epoch in smooth regime!\n");
        return 1;
    }

    /* Inject Delta < 0 barrier at slot 0: next step stalls (dt==0, !CONVERGED) -> phase gate wakes
     * SEARU! */
    flow_arena_publish_bound(g_arena, UINT64_C(0), UINT64_C(0), 2U, base_bound);
    app_st[3] = UINT64_C(0);
    flow_step_atlas(app_st, app_st, (const flow_cell *)g_arena, UINT64_C(0), INT64_C(0), 0U);
    searu_result heal_res;
    if (!searu_heal_and_swap(g_arena, UINT64_C(0), app_st, terms, 24U, UINT64_C(0), INT64_C(0),
                             target_x_q16, 6U, &app_seed, &app_epoch, 8192U, &heal_res) ||
        app_epoch != 3U) {
        fprintf(stderr, "searu-verify: searu_heal_and_swap failed to heal barrier!\n");
        return 1;
    }
    for (uint32_t s = 0U; s < 6U; ++s) {
        flow_step_atlas(app_st, app_st, (const flow_cell *)g_arena, UINT64_C(0), INT64_C(0), 0U);
    }
    if ((int64_t)app_st[3] != target_x_q16 ||
        (app_st[6] & (uint64_t)FLOW_STATUS_CONVERGED) == UINT64_C(0)) {
        fprintf(stderr, "searu-verify: post-heal trajectory failed to converge!\n");
        return 1;
    }

    /* 5b. Zero-`BLR` `SEARU_SOLVE_INLINE` Custom NP Subset-Partition with Kan Pins */
    static const uint32_t part_w[24] = {
        37U, 41U, 47U,  53U,  59U,  71U,  61U,  67U,  89U,  73U,  79U,  107U,
        83U, 97U, 131U, 101U, 103U, 149U, 113U, 167U, 137U, 191U, 145U, 211U,
    };
    const uint64_t part_init[4] = {UINT64_C(1), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    const uint64_t part_pin[4] = {UINT64_C(3), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    searu_result part_res;
    SEARU_SOLVE_INLINE(&part_res, 24U, part_init, part_pin, UINT64_C(0xC0FFEE), 8192U, cand, frust,
                       energy, {
                           uint64_t sum = UINT64_C(0);
                           uint64_t bits = cand[0] & UINT64_C(0xFFFFFF);
                           for (uint32_t i = 0U; i < 24U; ++i) {
                               if (((bits >> i) & UINT64_C(1)) != UINT64_C(0)) {
                                   sum += (uint64_t)part_w[i];
                               }
                           }
                           if (sum > UINT64_C(1206)) {
                               energy = sum - UINT64_C(1206);
                               frust[0] = bits;
                           } else {
                               energy = UINT64_C(1206) - sum;
                               frust[0] = (~bits) & UINT64_C(0xFFFFFF);
                           }
                       });
    if (part_res.best_energy != UINT64_C(0) || (part_res.canvas[0] & UINT64_C(3)) != UINT64_C(1)) {
        fprintf(stderr, "searu-verify: SEARU_SOLVE_INLINE partition failed (best=%llu)!\n",
                (unsigned long long)part_res.best_energy);
        return 1;
    }

    printf("[PASS] SEARU Pure-GPR Symbiotic Co-Solver Gate:\n");
    printf("  1. CLZ Zipf tail (65k Ring-0 steps) : swans=[%u, %u, %u], KanLock=0 leaks\n",
           swan_counts[0], swan_counts[1], swan_counts[2]);
    printf("  2. 50-Var / 218-Clause 3-SAT + Syll : unsat=%llu->0 in %u iters (QED)\n",
           (unsigned long long)sat_res.init_energy, sat_res.iterations_run);
    printf("  3. 32-Node / 96-Edge 4-Coloring     : conflicts=%llu->0 in %u iters (QED)\n",
           (unsigned long long)col_res.init_energy, col_res.iterations_run);
    printf("  4. 2^56 Bilevel Ablation + @swap    : FLOW_only=%llu (trapped) | SEARU_only=%llu "
           "(unconverged) | SEARU_x_FLOW=0 in %u iters (x=3.6875, @swap epoch=2 CONVERGED)\n",
           (unsigned long long)flow_only_e, (unsigned long long)searu_only_e,
           co_res.iterations_run);
    printf("  5. App Ergonomics + 0-ULP Newton    : searu_heal_and_swap (0 smooth noise, epoch=3 "
           "healed) | SEARU_SOLVE_INLINE (gap=%llu->0 in %u iters, 0 BLR)\n",
           (unsigned long long)part_res.init_energy, part_res.iterations_run);
    return 0;
}

int main(void) {
    return cmd_searu_verify();
}
