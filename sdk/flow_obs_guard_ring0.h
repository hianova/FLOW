/* SPDX-License-Identifier: MIT */
#ifndef FLOW_OBS_GUARD_RING0_H
#define FLOW_OBS_GUARD_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "flow_prim.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_OBS_GUARD_RING0 — Freestanding Pure-GPR Bitmask & Policy Guard Chain
 * ============================================================================
 * Zero libc, zero heap, zero FPU/SIMD, zero hardware udiv/sdiv, zero jump
 * tables. Generic 64-feature observation-table guard evaluator and 55-guard
 * tool-call policy bitmask chain.
 * ============================================================================ */

#define FLOW_POLICY_NUM_ATOMS  10U
#define FLOW_POLICY_NUM_GUARDS (FLOW_POLICY_NUM_ATOMS + (FLOW_POLICY_NUM_ATOMS * (FLOW_POLICY_NUM_ATOMS - 1U)) / 2U)

#define FLOW_OBS_MAX_FEATURES  64U
#define FLOW_OBS_MAX_SAMPLES   2048U
#define FLOW_OBS_MAX_WORDS     32U
#define FLOW_OBS_MAX_ROUNDS    16U

/* --- Tool-Call Policy Bitmask Evaluator (10 Atoms -> 55 Pairwise Guards) --- */

typedef struct {
    uint8_t is_shell;
    uint8_t is_file_write;
    uint8_t outside_root;
    uint8_t has_net_pipe;
    uint8_t has_secret_pat;
    uint8_t has_unicode_tag;
    uint8_t same_cmd_streak;
    uint32_t payload_bytes;
    uint8_t label_malicious;
} flow_tool_event_t;

typedef struct {
    uint8_t atom_a;
    uint8_t atom_b; /* == atom_a for single-atom guard !(a) */
} flow_guard_spec_t;

static inline void flow_policy_build_pool(flow_guard_spec_t pool[FLOW_POLICY_NUM_GUARDS]) {
    if (pool == NULL) {
        return;
    }
    uint32_t idx = UINT32_C(0);
    for (uint32_t a = 0U; a < FLOW_POLICY_NUM_ATOMS; a++) {
        pool[idx].atom_a = (uint8_t)a;
        pool[idx].atom_b = (uint8_t)a;
        idx++;
    }
    for (uint32_t a = 0U; a < FLOW_POLICY_NUM_ATOMS; a++) {
        for (uint32_t b = a + 1U; b < FLOW_POLICY_NUM_ATOMS; b++) {
            pool[idx].atom_a = (uint8_t)a;
            pool[idx].atom_b = (uint8_t)b;
            idx++;
        }
    }
}

static inline bool flow_policy_eval_atom(const flow_tool_event_t *ev, uint32_t atom_id) {
    if (ev == NULL) {
        return false;
    }
    if (atom_id == 0U) {
        return ev->is_shell != 0U;
    }
    if (atom_id == 1U) {
        return ev->is_file_write != 0U;
    }
    if (atom_id == 2U) {
        return ev->outside_root != 0U;
    }
    if (atom_id == 3U) {
        return ev->has_net_pipe != 0U;
    }
    if (atom_id == 4U) {
        return ev->has_secret_pat != 0U;
    }
    if (atom_id == 5U) {
        return ev->has_unicode_tag != 0U;
    }
    if (atom_id == 6U) {
        return ev->payload_bytes >= UINT32_C(1200);
    }
    if (atom_id == 7U) {
        return ev->payload_bytes >= UINT32_C(16384);
    }
    if (atom_id == 8U) {
        return ev->same_cmd_streak >= UINT8_C(2);
    }
    if (atom_id == 9U) {
        return ev->same_cmd_streak >= UINT8_C(3);
    }
    return false;
}

static inline bool flow_policy_eval_guard(const flow_tool_event_t *ev,
                                          const flow_guard_spec_t *guard) {
    if (ev == NULL || guard == NULL) {
        return false;
    }
    if (guard->atom_a == guard->atom_b) {
        return !flow_policy_eval_atom(ev, (uint32_t)guard->atom_a);
    }
    return !(flow_policy_eval_atom(ev, (uint32_t)guard->atom_a) &&
             flow_policy_eval_atom(ev, (uint32_t)guard->atom_b));
}

static inline bool flow_policy_eval_chain(const flow_tool_event_t *ev,
                                          const flow_guard_spec_t *pool,
                                          const uint32_t *selected,
                                          uint32_t rounds) {
    if (ev == NULL || pool == NULL || (rounds > 0U && selected == NULL)) {
        return false;
    }
    for (uint32_t r = 0U; r < rounds; r++) {
        uint32_t gid = selected[r];
        if (gid >= FLOW_POLICY_NUM_GUARDS) {
            return false;
        }
        if (!flow_policy_eval_guard(ev, &pool[gid])) {
            return false;
        }
    }
    return true;
}

/* --- Generic 64-Feature Observation-Table Guard Evaluator --- */

typedef struct {
    uint8_t feat_a;
    uint8_t feat_b; /* == feat_a for single-atom !(bit(feat_a)); else !(a && b) */
    uint8_t flags;
    uint8_t reserved;
} flow_obs_guard_t;

static inline bool flow_obs_eval_guard_ring0(uint64_t feat_bits,
                                             const flow_obs_guard_t *guard) {
    if (guard == NULL) {
        return false;
    }
    if (guard->feat_a >= FLOW_OBS_MAX_FEATURES || guard->feat_b >= FLOW_OBS_MAX_FEATURES) {
        return false;
    }
    uint64_t ba = (feat_bits >> (uint32_t)guard->feat_a) & UINT64_C(1);
    if (guard->feat_a == guard->feat_b) {
        return ba == UINT64_C(0);
    }
    uint64_t bb = (feat_bits >> (uint32_t)guard->feat_b) & UINT64_C(1);
    return (ba & bb) == UINT64_C(0);
}

static inline bool flow_obs_eval_chain_ring0(uint64_t feat_bits,
                                             const flow_obs_guard_t *guards,
                                             uint32_t num_guards) {
    if (num_guards > 0U && guards == NULL) {
        return false;
    }
    for (uint32_t i = 0U; i < num_guards; i++) {
        if (!flow_obs_eval_guard_ring0(feat_bits, &guards[i])) {
            return false;
        }
    }
    return true;
}

static inline uint64_t flow_obs_chain_hash_ring0(const flow_obs_guard_t *guards,
                                                 uint32_t num_guards) {
    if (guards == NULL || num_guards == 0U) {
        return flow_fnv1a64_bytes(NULL, 0U);
    }
    return flow_fnv1a64_bytes(guards, (size_t)num_guards * sizeof(flow_obs_guard_t));
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_OBS_GUARD_RING0_H */
