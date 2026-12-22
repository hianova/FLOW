/* SPDX-License-Identifier: MIT */
#include "flow_lat4_holonomy_ring0.h"
#include "flow_obs_guard_ring0.h"
#include "flow_prim.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static int check_prim_cases(void) {
    uint8_t buf[16];
    for (size_t i = 0U; i < sizeof(buf); ++i) {
        buf[i] = UINT8_C(0);
    }

    flow_write_le16(buf + 0U, UINT16_C(0xBEEF));
    flow_write_le32(buf + 2U, UINT32_C(0x12345678));
    flow_write_le64(buf + 6U, UINT64_C(0xCAFEBABE98765432));

    if (buf[0] != UINT8_C(0xEF) || buf[1] != UINT8_C(0xBE) ||
        flow_read_le16(buf + 0U) != UINT16_C(0xBEEF)) {
        return 1;
    }
    if (buf[2] != UINT8_C(0x78) || buf[5] != UINT8_C(0x12) ||
        flow_read_le32(buf + 2U) != UINT32_C(0x12345678)) {
        return 2;
    }
    if (buf[6] != UINT8_C(0x32) || buf[13] != UINT8_C(0xCA) ||
        flow_read_le64(buf + 6U) != UINT64_C(0xCAFEBABE98765432)) {
        return 3;
    }

    const char *msg = "flow_prim_check";
    uint64_t h_str = flow_fnv1a64_str(msg);
    uint64_t h_bytes = flow_fnv1a64_bytes(msg, 15U);
    if (h_str != h_bytes || h_str == UINT64_C(14695981039346656037) ||
        flow_fnv1a64_bytes(NULL, 4U) != UINT64_C(14695981039346656037) ||
        flow_fnv1a64_str(NULL) != UINT64_C(14695981039346656037)) {
        return 4;
    }

    uint64_t st1 = UINT64_C(0x123456789ABCDEF0);
    uint64_t st2 = UINT64_C(0x123456789ABCDEF0);
    uint64_t r1 = flow_splitmix64_next(&st1);
    uint64_t r2 = flow_splitmix64_next(&st1);
    uint64_t r1b = flow_splitmix64_next(&st2);
    if (r1 != r1b || r1 == r2 || st1 == UINT64_C(0x123456789ABCDEF0)) {
        return 5;
    }
    return 0;
}

static int check_lat4_holonomy_cases(void) {
    for (uint32_t x = 0U; x < 4U; ++x) {
        uint8_t bx = (uint8_t)x;
        if (flow_lat4_flip(flow_lat4_flip(bx)) != bx ||
            flow_lat4_dual(flow_lat4_dual(bx)) != bx ||
            flow_lat4_flip(flow_lat4_dual(bx)) != flow_lat4_dual(flow_lat4_flip(bx)) ||
            flow_lat4_flip((uint8_t)(x | 0xFCU)) != flow_lat4_flip(bx) ||
            flow_lat4_dual((uint8_t)(x | 0xFCU)) != flow_lat4_dual(bx)) {
            return 47;
        }
        for (uint32_t y = 0U; y < 4U; ++y) {
            uint8_t by = (uint8_t)y;
            if (flow_lat4_flip(flow_lat4_meet_t(bx, by)) !=
                    flow_lat4_join_t(flow_lat4_flip(bx), flow_lat4_flip(by)) ||
                flow_lat4_flip(flow_lat4_join_t(bx, by)) !=
                    flow_lat4_meet_t(flow_lat4_flip(bx), flow_lat4_flip(by)) ||
                flow_lat4_dual(flow_lat4_meet_k(bx, by)) !=
                    flow_lat4_join_k(flow_lat4_dual(bx), flow_lat4_dual(by)) ||
                flow_lat4_dual(flow_lat4_join_k(bx, by)) !=
                    flow_lat4_meet_k(flow_lat4_dual(bx), flow_lat4_dual(by)) ||
                flow_lat4_le_t(bx, by) != (flow_lat4_meet_t(bx, by) == bx) ||
                flow_lat4_le_k(bx, by) != (flow_lat4_meet_k(bx, by) == bx)) {
                return 48;
            }
            for (uint32_t x2 = 0U; x2 < 4U; ++x2) {
                uint8_t bx2 = (uint8_t)x2;
                for (uint32_t y2 = 0U; y2 < 4U; ++y2) {
                    uint8_t by2 = (uint8_t)y2;
                    if (flow_lat4_le_k(bx, bx2) && flow_lat4_le_k(by, by2)) {
                        if (!flow_lat4_le_k(flow_lat4_meet_t(bx, by),
                                            flow_lat4_meet_t(bx2, by2)) ||
                            !flow_lat4_le_k(flow_lat4_join_t(bx, by),
                                            flow_lat4_join_t(bx2, by2))) {
                            return 49;
                        }
                    }
                    if (flow_lat4_le_t(bx, bx2) && flow_lat4_le_t(by, by2)) {
                        if (!flow_lat4_le_t(flow_lat4_meet_k(bx, by),
                                            flow_lat4_meet_k(bx2, by2)) ||
                            !flow_lat4_le_t(flow_lat4_join_k(bx, by),
                                            flow_lat4_join_k(bx2, by2))) {
                            return 50;
                        }
                    }
                }
                if (flow_lat4_meet_t(bx, flow_lat4_join_k(by, bx2)) !=
                    flow_lat4_join_k(flow_lat4_meet_t(bx, by), flow_lat4_meet_t(bx, bx2))) {
                    return 51;
                }
            }
        }
    }
    for (uint32_t g01 = 0U; g01 < 4U; ++g01) {
        for (uint32_t g12 = 0U; g12 < 4U; ++g12) {
            for (uint32_t g20 = 0U; g20 < 4U; ++g20) {
                bool z4_exists = false;
                bool v4_exists = false;
                for (uint32_t f0 = 0U; f0 < 4U; ++f0) {
                    for (uint32_t f1 = 0U; f1 < 4U; ++f1) {
                        for (uint32_t f2 = 0U; f2 < 4U; ++f2) {
                            if (((f1 - f0) & 3U) == g01 && ((f2 - f1) & 3U) == g12 &&
                                ((f0 - f2) & 3U) == g20) {
                                z4_exists = true;
                            }
                            if ((f0 ^ f1) == g01 && (f1 ^ f2) == g12 && (f2 ^ f0) == g20) {
                                v4_exists = true;
                            }
                        }
                    }
                }
                if (flow_z4_is_coboundary3((uint8_t)g01, (uint8_t)g12, (uint8_t)g20) != z4_exists ||
                    flow_v4_is_coboundary3((uint8_t)g01, (uint8_t)g12, (uint8_t)g20) != v4_exists) {
                    return 52;
                }
                uint8_t g02 = (uint8_t)((4U - g20) & 3U);
                if (flow_z4_path_defect3((uint8_t)g01, (uint8_t)g12, g02) !=
                    flow_z4_cycle3((uint8_t)g01, (uint8_t)g12, (uint8_t)g20)) {
                    return 53;
                }
            }
        }
    }
    if (flow_z4_path_defect3(1U, 1U, 2U) != 0U || flow_z4_path_defect3(1U, 1U, 0U) != 2U) {
        return 54;
    }
    return 0;
}

static int check_obs_guard_cases(void) {
    flow_guard_spec_t pool[FLOW_POLICY_NUM_GUARDS];
    flow_policy_build_pool(pool);
    uint32_t sel[2] = {4U, 12U};
    if (pool[4].atom_a != 4U || pool[4].atom_b != 4U ||
        pool[12].atom_a != 0U || pool[12].atom_b != 3U) {
        return 60;
    }

    flow_tool_event_t ev_ok = {0};
    ev_ok.is_shell = 1U;
    ev_ok.has_net_pipe = 0U;
    ev_ok.has_secret_pat = 0U;

    flow_tool_event_t ev_bad = ev_ok;
    ev_bad.has_net_pipe = 1U;

    if (!flow_policy_eval_chain(&ev_ok, pool, sel, 2U) ||
        flow_policy_eval_chain(&ev_bad, pool, sel, 2U)) {
        return 61;
    }

    const flow_obs_guard_t guards[2] = {
        {1U, 1U, 0U, 0U}, /* !(bit 1) */
        {2U, 5U, 0U, 0U}  /* !(bit 2 && bit 5) */
    };
    const flow_obs_guard_t guards_alt[2] = {
        {1U, 1U, 0U, 0U},
        {2U, 6U, 0U, 0U}
    };
    uint64_t h1 = flow_obs_chain_hash_ring0(guards, 2U);
    uint64_t h2 = flow_obs_chain_hash_ring0(guards_alt, 2U);

    if (!flow_obs_eval_chain_ring0(UINT64_C(1) << 2U, guards, 2U) ||
        flow_obs_eval_chain_ring0(UINT64_C(1) << 1U, guards, 2U) ||
        flow_obs_eval_chain_ring0((UINT64_C(1) << 2U) | (UINT64_C(1) << 5U), guards, 2U) ||
        h1 != flow_obs_chain_hash_ring0(guards, 2U) || h1 == h2) {
        return 62;
    }
    return 0;
}

int main(void) {
    int rc_prim = check_prim_cases();
    if (rc_prim != 0) {
        return rc_prim;
    }
    int rc_lat4 = check_lat4_holonomy_cases();
    if (rc_lat4 != 0) {
        return rc_lat4;
    }
    int rc_obs = check_obs_guard_cases();
    if (rc_obs != 0) {
        return rc_obs;
    }
    printf("  [RING0-SDK-TEST] FLOW C17 Prim LE/FNV1a/SplitMix64 + Lat4 Holonomy + Obs Guard PASS\n");
    return 0;
}
