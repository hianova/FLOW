/* SPDX-License-Identifier: MIT */
#include "flow_lat4_holonomy_ring0.h"
#include "flow_prim.h"
#include "flow_vm_ring0.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static flow_vm_t g_vm;
static flow_vm_prog_t g_vm_prog;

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

static int check_vm_cases(void) {
    flow_vm_init(&g_vm, 64U);
    flow_vm__zero(&g_vm_prog, sizeof(g_vm_prog));
    if (!flow_vm_grant_cap(&g_vm, 0U, 1U, 0U, 16U, FLOW_CAP_R | FLOW_CAP_W | FLOW_CAP_G) ||
        !flow_vm_attenuate_cap(&g_vm, 1U, 0U, 4U, 4U, FLOW_CAP_R) ||
        flow_vm_attenuate_cap(&g_vm, 2U, 0U, 0U, 32U, FLOW_CAP_R) ||
        flow_vm_attenuate_cap(&g_vm, 2U, 1U, 4U, 2U, FLOW_CAP_R)) {
        return 63;
    }
    g_vm_prog.insns[0] = (flow_vm_insn_t){FLOW_OP_MOVI, 0U, 0U, 0U, UINT64_C(40)};
    g_vm_prog.insns[1] = (flow_vm_insn_t){FLOW_OP_MOVI, 1U, 0U, 0U, UINT64_C(2)};
    g_vm_prog.insns[2] = (flow_vm_insn_t){FLOW_OP_ADD, 0U, 0U, 1U, UINT64_C(0)};
    g_vm_prog.insns[3] = (flow_vm_insn_t){FLOW_OP_STORE_CAP, 0U, 0U, 0U, UINT64_C(4)};
    g_vm_prog.insns[4] = (flow_vm_insn_t){FLOW_OP_LOAD_CAP, 2U, 1U, 0U, UINT64_C(4)};
    g_vm_prog.insns[5] = (flow_vm_insn_t){FLOW_OP_EMIT, 0U, 2U, 0U, UINT64_C(0)};
    g_vm_prog.insns[6] = (flow_vm_insn_t){FLOW_OP_HALT, 0U, 0U, 0U, UINT64_C(0)};
    g_vm_prog.len = 7U;
    flow_vm_run(&g_vm, &g_vm_prog, 64U);
    if (g_vm.state.halted != 1U || g_vm.state.fault != FLOW_FAULT_NONE ||
        g_vm.state.emit_len != 1U || g_vm.state.emit_log[0] != UINT64_C(42)) {
        return 64;
    }
    flow_vm_init(&g_vm, 16U);
    flow_vm__zero(&g_vm_prog, sizeof(g_vm_prog));
    if (!flow_vm_grant_cap(&g_vm, 0U, 1U, 0U, 8U, FLOW_CAP_R)) {
        return 65;
    }
    g_vm_prog.insns[0] = (flow_vm_insn_t){FLOW_OP_STORE_CAP, 0U, 0U, 0U, UINT64_C(0)};
    g_vm_prog.len = 1U;
    flow_vm_run(&g_vm, &g_vm_prog, 16U);
    if (g_vm.state.halted != 1U || g_vm.state.fault != FLOW_FAULT_CAP) {
        return 66;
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
    int rc_vm = check_vm_cases();
    if (rc_vm != 0) {
        return rc_vm;
    }
    printf("  [VM-LAT4-TEST] FLOW C17 Prim LE/FNV1a/SplitMix64 + Lat4 Holonomy + Ring-0 VM PASS\n");
    return 0;
}
