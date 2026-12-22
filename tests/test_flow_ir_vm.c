/* SPDX-License-Identifier: MIT */
#include "flow_ir.h"
#include "flow_ir_builder.h"
#include "flow_ir_io.h"
#include "flow_lat4_holonomy_ring0.h"
#include "flow_vm_ring0.h"
#include "flow_wire_pack.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#ifndef IR_GATE_DIR
#define IR_GATE_DIR "build/ir_gate"
#endif

static flow_ir_builder_ws_t g_ws;
static flow_ir_prog_t g_p;
static flow_ir_prog_t g_q;
static flow_ir_prog_t g_bad;
static uint8_t g_buf[FLOW_IR_MAX_FILE_BYTES];
static flow_vm_t g_vm;
static flow_vm_prog_t g_vm_prog;

static uint32_t emit_linmap_9(flow_ir_prog_t *p, uint32_t x) {
    uint32_t b0 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, x, 0U, "b0");
    uint32_t b8 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, x, 8U, "b8");
    uint32_t r0 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b0, b8, "r0");
    uint32_t hi8 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 8U, x, 1U, "hi8");
    uint32_t m1 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 9U, r0, hi8, "m1");
    return flow_ir_emit_op2(p, FLOW_IR_OP_AND_VEC, 9U, m1, x, "p");
}

static bool build_synth_cart(flow_ir_prog_t *out) {
    flow_ir_builder_init(&g_ws, "synth_cart");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->mult = FLOW_IR_MULT_CARTESIAN;
    p->flags = 0U;
    p->vals[0].width = 512U;
    p->vals[0].is_classical = 1U;
    p->inputs[0] = 0U;
    p->num_inputs = 1U;
    p->num_vals = 1U;
    memcpy(p->vals[0].name, "state_in", 8U);
    uint32_t o = flow_ir_emit_op1(p, FLOW_IR_OP_STAGE_PIPE, 64U, 0U, 1ULL, "pipe0");
    p->vals[o].is_classical = 1U;
    p->ops[0].p1 = 2ULL;
    p->ops[0].p2 = 3ULL;
    p->ops[0].p3 = 0ULL;
    p->outputs[0] = o;
    p->num_outputs = 1U;
    size_t n = 0U;
    if (!flow_ir_encode_bytes(p, g_buf, sizeof(g_buf), &n)) {
        return false;
    }
    return flow_ir_load_bytes(out, g_buf, n);
}

static bool build_synth_lin(flow_ir_prog_t *out) {
    flow_ir_builder_init(&g_ws, "synth_lin");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->vals[0].width = 8U;
    p->vals[0].name[0] = 'x';
    p->vals[1].width = 8U;
    p->vals[1].name[0] = 'y';
    p->vals[2].width = 1U;
    p->vals[2].name[0] = 's';
    p->inputs[0] = 0U;
    p->inputs[1] = 1U;
    p->inputs[2] = 2U;
    p->num_inputs = 3U;
    p->num_vals = 3U;
    uint32_t inv = flow_ir_emit_op1(p, FLOW_IR_OP_GF2M_INV, 8U, 0U, 8ULL, "inv");
    p->ops[p->num_ops - 1U].p1 = 0x11BULL;
    uint32_t xored = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 8U, inv, 1U, "xo");
    uint32_t isz = flow_ir_emit_op1(p, FLOW_IR_OP_EQ_ZERO, 1U, 0U, 0ULL, "isz");
    uint32_t sel = flow_ir_emit_op2(p, FLOW_IR_OP_CTRL_SEL, 8U, isz, inv, "sel");
    p->ops[p->num_ops - 1U].num_ins = 3U;
    p->ops[p->num_ops - 1U].ins[2] = xored;
    p->outputs[0] = sel;
    p->num_outputs = 1U;
    if (!flow_ir_builder_seal(&g_ws)) {
        return false;
    }
    *out = g_ws.ir_reloaded;
    return true;
}

static bool build_synth_linmap(flow_ir_prog_t *out) {
    flow_ir_builder_init(&g_ws, "synth_linmap");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->vals[0].width = 9U;
    p->inputs[0] = 0U;
    p->num_inputs = 1U;
    p->num_vals = 1U;
    p->vals[0].name[0] = 'x';
    p->outputs[0] = emit_linmap_9(p, 0U);
    p->num_outputs = 1U;
    if (!flow_ir_builder_seal(&g_ws)) {
        return false;
    }
    *out = g_ws.ir_reloaded;
    return true;
}

static bool build_synth_quad_inv(flow_ir_prog_t *out) {
    flow_ir_builder_init(&g_ws, "synth_quad_inv");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->vals[0].width = 8U;
    p->inputs[0] = 0U;
    p->num_inputs = 1U;
    p->num_vals = 1U;
    p->vals[0].name[0] = 'x';

    uint32_t x0 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 4U, 0U, 0U, "x0");
    uint32_t x1 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 4U, 0U, 4U, "x1");
    uint32_t b[8];
    for (uint32_t i = 0U; i < 8U; ++i) {
        b[i] = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, 0U, i, "b");
    }
    uint32_t b13 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[1], b[3], "b13");
    uint32_t c1 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[2], b13, "c1");
    uint32_t b02 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[0], b[2], "b02");
    uint32_t c3 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b02, b[3], "c3");
    uint32_t z1 = flow_ir_emit_const(p, 1U, 0ULL, "z1");
    uint32_t c0 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[2], z1, "c0");
    uint32_t c2 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[1], z1, "c2");
    uint32_t lo2 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 2U, c0, c1, "lo2");
    uint32_t hi2 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 2U, c2, c3, "hi2");
    uint32_t x0sq = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 4U, lo2, hi2, "x0sq");
    uint32_t sum = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 4U, x0, x1, "x01");

    uint32_t p01 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, x1, sum, "p01");
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t del = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 4U, p01, x0sq, "del");
    uint32_t inv = flow_ir_emit_op1(p, FLOW_IR_OP_GF2M_INV, 4U, del, 4ULL, "inv");
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t y0 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, sum, inv, "y0");
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t y1 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, x1, inv, "y1");
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    p->outputs[0] = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 8U, y0, y1, "out");
    p->num_outputs = 1U;
    if (!flow_ir_builder_seal(&g_ws)) {
        return false;
    }
    *out = g_ws.ir_reloaded;
    return true;
}

static void init_min_valid_prog(flow_ir_prog_t *p) {
    flow_ir_wire_zero(p, sizeof(*p));
    flow_ir_wire_write_name24((uint8_t *)p->name, "neg_probe");
    p->mult = FLOW_IR_MULT_LINEAR;
    p->flags = FLOW_IR_FLAG_CLEAN;
    p->num_inputs = 3U;
    p->num_outputs = 1U;
    p->num_ops = 1U;
    p->num_vals = 4U;
    p->vals[0].width = 8U;
    p->vals[0].name[0] = 'a';
    p->vals[1].width = 8U;
    p->vals[1].name[0] = 'b';
    p->vals[2].width = 1U;
    p->vals[2].name[0] = 's';
    p->vals[3].width = 8U;
    p->vals[3].name[0] = 'y';
    p->inputs[0] = 0U;
    p->inputs[1] = 1U;
    p->inputs[2] = 2U;
    p->outputs[0] = 3U;
    p->ops[0].out_val = 3U;
    p->ops[0].ins[0] = 0U;
    p->ops[0].ins[1] = 1U;
    p->ops[0].ins[2] = 2U;
}

static int check_negative_validate_cases(void) {
    init_min_valid_prog(&g_bad);
    g_bad.ops[0].kind = FLOW_IR_OP_XOR_VEC;
    g_bad.ops[0].num_ins = 2U;
    if (!flow_ir_validate(&g_bad)) {
        return 1;
    }

    g_bad.ops[0].num_ins = 1U;
    if (flow_ir_validate(&g_bad)) {
        return 2;
    }

    g_bad.ops[0].kind = FLOW_IR_OP_GF2M_MUL;
    g_bad.ops[0].num_ins = 2U;
    g_bad.ops[0].p0 = UINT64_C(0);
    g_bad.ops[0].p1 = UINT64_C(0x11B);
    if (flow_ir_validate(&g_bad)) {
        return 3;
    }
    g_bad.ops[0].p0 = UINT64_C(8);
    if (!flow_ir_validate(&g_bad)) {
        return 4;
    }

    g_bad.ops[0].kind = FLOW_IR_OP_GF2M_INV;
    g_bad.ops[0].num_ins = 1U;
    g_bad.ops[0].p0 = UINT64_C(33);
    if (flow_ir_validate(&g_bad)) {
        return 5;
    }
    g_bad.ops[0].p0 = UINT64_C(8);
    if (!flow_ir_validate(&g_bad)) {
        return 6;
    }

    g_bad.ops[0].kind = FLOW_IR_OP_LUT_ROM;
    g_bad.ops[0].num_ins = 1U;
    g_bad.ops[0].p0 = UINT64_C(0);
    g_bad.ops[0].lut_len = 0U;
    if (flow_ir_validate(&g_bad)) {
        return 7;
    }

    g_bad.ops[0].kind = FLOW_IR_OP_CTRL_SEL;
    g_bad.ops[0].num_ins = 2U;
    if (flow_ir_validate(&g_bad)) {
        return 8;
    }
    g_bad.ops[0].num_ins = 3U;
    if (!flow_ir_validate(&g_bad)) {
        return 9;
    }
    return 0;
}

static int check_fiber_discrimination_cases(void) {
    static uint8_t fir_raw[4096];
    if (!build_synth_lin(&g_p)) {
        return 27;
    }
    size_t fir_sz = 0U;
    if (!flow_ir_encode_bytes(&g_p, fir_raw, sizeof(fir_raw), &fir_sz) ||
        fir_sz <= FLOW_IR_HEADER_BYTES + 8U) {
        return 28;
    }
    if (flow_ir_load_bytes_fiber(&g_p, fir_raw, fir_sz) != FLOW_IR_FIBER_COMMITTED) {
        return 29;
    }
    fir_raw[fir_sz - 1U] ^= UINT8_C(0x01);
    if (flow_ir_load_bytes_fiber(&g_p, fir_raw, fir_sz) != FLOW_IR_FIBER_FALLBACK_MAC) {
        return 30;
    }
    fir_raw[fir_sz - 1U] ^= UINT8_C(0x01);
    fir_raw[0] ^= UINT8_C(0x01);
    if (flow_ir_load_bytes_fiber(&g_p, fir_raw, fir_sz) != FLOW_IR_FIBER_FALLBACK_FORMAT) {
        return 31;
    }
    fir_raw[0] ^= UINT8_C(0x01);
    if (flow_ir_load_bytes_fiber(&g_p, fir_raw, fir_sz) != FLOW_IR_FIBER_COMMITTED) {
        return 32;
    }
    g_bad = g_p;
    g_bad.ops[0].kind = FLOW_IR_OP_STAGE_PIPE;
    g_bad.ops[0].num_ins = 2U;
    if (flow_ir_validate_fiber(&g_bad) != FLOW_IR_FIBER_FALLBACK_MULT) {
        return 33;
    }
    g_bad = g_p;
    g_bad.ops[0].num_ins = 5U;
    if (flow_ir_validate_fiber(&g_bad) != FLOW_IR_FIBER_FALLBACK_ARITY) {
        return 34;
    }
    g_bad = g_p;
    if (g_bad.num_ops > 0U && g_bad.ops[0].num_ins > 0U) {
        g_bad.ops[0].ins[0] = g_bad.ops[0].out_val;
        if (flow_ir_validate_fiber(&g_bad) != FLOW_IR_FIBER_FALLBACK_SSA) {
            return 35;
        }
    }
    return 0;
}

static int check_fir2_pack_prog(const flow_ir_prog_t *prog, bool require_4x_shrink) {
    static uint8_t orig_buf[FLOW_IR_MAX_FILE_BYTES];
    static uint8_t pk_buf[FLOW_IR_MAX_FILE_BYTES];
    static uint8_t rt_buf[FLOW_IR_MAX_FILE_BYTES];
    size_t orig_len = 0U;
    if (!flow_ir_encode_bytes(prog, orig_buf, sizeof(orig_buf), &orig_len) ||
        orig_len <= FLOW_IR_HEADER_BYTES + 8U) {
        return 2;
    }
    if (flow_ir_load_bytes_fiber(&g_p, orig_buf, orig_len) != FLOW_IR_FIBER_COMMITTED) {
        return 3;
    }
    size_t pk_len = 0U;
    if (!flow_ir_encode_packed_bytes(&g_p, pk_buf, sizeof(pk_buf), &pk_len) || pk_len == 0U) {
        return 4;
    }
    if (require_4x_shrink && pk_len * 4U >= orig_len) {
        return 5;
    }
    if (flow_ir_load_bytes_fiber(&g_q, pk_buf, pk_len) != FLOW_IR_FIBER_COMMITTED) {
        return 6;
    }
    size_t rt_len = 0U;
    if (!flow_ir_encode_bytes(&g_q, rt_buf, sizeof(rt_buf), &rt_len) || rt_len != orig_len) {
        return 7;
    }
    for (size_t i = 0U; i < orig_len; ++i) {
        if (rt_buf[i] != orig_buf[i]) {
            return 8;
        }
    }
    pk_buf[pk_len - 1U] ^= UINT8_C(0x01);
    if (flow_ir_load_bytes_fiber(&g_bad, pk_buf, pk_len) != FLOW_IR_FIBER_FALLBACK_MAC) {
        return 9;
    }
    pk_buf[pk_len - 1U] ^= UINT8_C(0x01);
    pk_buf[4] = UINT8_C(99);
    if (flow_ir_load_bytes_fiber(&g_bad, pk_buf, pk_len) != FLOW_IR_FIBER_FALLBACK_FORMAT) {
        return 10;
    }
    if (flow_ir_load_bytes_fiber(&g_bad, pk_buf, 10U) != FLOW_IR_FIBER_FALLBACK_BOUNDS) {
        return 11;
    }
    return 0;
}

static int check_fir2_pack_cases(void) {
    static flow_ir_prog_t tmp;
    if (!build_synth_quad_inv(&tmp) || check_fir2_pack_prog(&tmp, true) != 0) {
        return 1;
    }
    if (!build_synth_lin(&tmp) || check_fir2_pack_prog(&tmp, false) != 0) {
        return 2;
    }
    if (!build_synth_cart(&tmp) || check_fir2_pack_prog(&tmp, false) != 0) {
        return 3;
    }
    return 0;
}

static int check_flwa_arena_cases(void) {
    static FLOW_ALIGN64 flow_cell src[256];
    static FLOW_ALIGN64 flow_cell dst[256];
    static uint8_t wire[32768];
    flow_ir_wire_zero(src, sizeof(src));

    size_t zlen = 0U;
    uint32_t out_n = 0U;
    if (!flow_arena_pack_cells(src, 256U, wire, sizeof(wire), &zlen) || zlen != 24U) {
        return 1;
    }
    if (!flow_arena_unpack_cells(wire, zlen, dst, 256U, &out_n) || out_n != 256U) {
        return 2;
    }
    for (size_t c = 0U; c < 256U; ++c) {
        for (size_t w = 0U; w < 8U; ++w) {
            if (dst[c][w] != UINT64_C(0)) {
                return 3;
            }
        }
    }

    src[0][0] = UINT64_C(0);
    src[0][1] = UINT64_C(1);
    src[0][2] = UINT64_C(0xFF);
    src[0][3] = UINT64_C(0x100);
    src[0][4] = UINT64_C(0xFFFFFFFF);
    src[0][5] = UINT64_C(0x100000000);
    src[0][6] = UINT64_MAX;
    src[0][7] = UINT64_C(0xCAFEBABE12345678);
    src[7][3] = UINT64_C(42);
    src[255][7] = UINT64_C(0x9E3779B97F4A7C15);

    size_t slen = 0U;
    if (!flow_arena_pack_cells(src, 256U, wire, sizeof(wire), &slen) || slen >= 256U) {
        return 4;
    }
    if (!flow_arena_unpack_cells(wire, slen, dst, 256U, &out_n) || out_n != 256U) {
        return 5;
    }
    for (size_t c = 0U; c < 256U; ++c) {
        for (size_t w = 0U; w < 8U; ++w) {
            if (dst[c][w] != src[c][w]) {
                return 6;
            }
        }
    }

    wire[slen - 1U] ^= UINT8_C(0x01);
    if (flow_arena_unpack_cells(wire, slen, dst, 256U, &out_n)) {
        return 7;
    }
    wire[slen - 1U] ^= UINT8_C(0x01);
    if (flow_arena_unpack_cells(wire, slen - 1U, dst, 256U, &out_n)) {
        return 8;
    }
    if (flow_arena_unpack_cells(wire, slen, dst, 128U, &out_n)) {
        return 9;
    }
    size_t bad_len = 0U;
    if (flow_arena_pack_bytes((const uint8_t *)src, 63U, wire, sizeof(wire), &bad_len)) {
        return 10;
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
    if (!build_synth_cart(&g_p)) {
        return 6;
    }
    if (g_p.mult != FLOW_IR_MULT_CARTESIAN || flow_ir_admits_unitary(&g_p) || g_p.num_ops != 1U) {
        return 7;
    }
    if (!build_synth_lin(&g_p)) {
        return 8;
    }
    if (!flow_ir_admits_unitary(&g_p)) {
        return 9;
    }
    uint64_t inv_in[3] = {0x53ULL, 0x05ULL, 0ULL};
    uint64_t inv_out[1] = {0};
    if (!flow_ir_eval_u64(&g_p, inv_in, inv_out) ||
        flow_ir__gf2m_mul(inv_out[0], 0x53ULL, 8, 0x11B) != 1ULL) {
        return 10;
    }
    uint64_t zero_in[3] = {0ULL, 0x05ULL, 0ULL};
    uint64_t zero_out[1] = {0};
    if (!flow_ir_eval_u64(&g_p, zero_in, zero_out) || zero_out[0] != 0x05ULL) {
        return 11;
    }
    if (!build_synth_linmap(&g_p)) {
        return 13;
    }
    flow_ir_dag_stats_t dag_st;
    if (!flow_ir_analyze_dag(&g_p, &dag_st) || dag_st.mult_bits != 9U || dag_st.mult_depth != 1U ||
        dag_st.non_affine_ops != 1U) {
        return 14;
    }
    uint64_t lm_in[1] = {0x103ULL};
    uint64_t lm_out[1] = {0};
    if (!flow_ir_eval_u64(&g_p, lm_in, lm_out) || lm_out[0] != 0x102ULL) {
        return 15;
    }
    if (!flow_ir_save_file(&g_p, IR_GATE_DIR "/rt.fir", g_buf, sizeof(g_buf))) {
        return 16;
    }
    if (!flow_ir_load_file(&g_q, IR_GATE_DIR "/rt.fir", g_buf, sizeof(g_buf)) ||
        g_q.fnv1a != g_p.fnv1a) {
        return 17;
    }

    if (check_negative_validate_cases() != 0) {
        return 26;
    }
    int rc_fiber = check_fiber_discrimination_cases();
    if (rc_fiber != 0) {
        return rc_fiber;
    }
    if (check_fir2_pack_cases() != 0) {
        return 31;
    }
    if (check_flwa_arena_cases() != 0) {
        return 32;
    }

    {
        static const uint32_t k_rec_magic = UINT32_C(0x31434552);
        flow_wire_rec4_t rec = {2U,  7U, 0x05U, 0U, {-123456789LL, 0LL, 42LL, INT64_MIN + 1LL},
                                0ULL};
        uint64_t expected_tag = flow_wire_rec4_compute_tag(k_rec_magic, 1U, &rec);
        uint8_t rbuf[FLOW_WIRE_REC4_MAX_BYTES];
        size_t rlen = 0U;
        if (expected_tag == 0ULL ||
            !flow_wire_rec4_encode(k_rec_magic, 1U, &rec, rbuf, sizeof(rbuf), &rlen) ||
            rlen < FLOW_WIRE_REC4_MIN_BYTES) {
            return 33;
        }
        flow_wire_rec4_t dec = {0};
        if (!flow_wire_rec4_decode(k_rec_magic, 1U, rbuf, rlen, &dec) || dec.tag != expected_tag ||
            dec.kind != rec.kind || dec.preset_id != rec.preset_id ||
            dec.status_flags != rec.status_flags || dec.invariants[0] != rec.invariants[0] ||
            dec.invariants[3] != rec.invariants[3]) {
            return 34;
        }
        rbuf[0] ^= 1U;
        if (flow_wire_rec4_decode(k_rec_magic, 1U, rbuf, rlen, &dec)) {
            return 35;
        }
        rbuf[0] ^= 1U;
        rbuf[rlen - 1U] ^= 1U;
        if (flow_wire_rec4_decode(k_rec_magic, 1U, rbuf, rlen, &dec) ||
            flow_wire_rec4_decode(k_rec_magic, 1U, rbuf, rlen - 1U, &dec)) {
            return 36;
        }
    }

    int rc_lat4 = check_lat4_holonomy_cases();
    if (rc_lat4 != 0) {
        return rc_lat4;
    }
    int rc_vm = check_vm_cases();
    if (rc_vm != 0) {
        return rc_vm;
    }
    printf("  [IR-VM-TEST] FLOW C17 IR + Builder + FIR2 + FLWA + Lat4 + Ring-0 VM PASS\n");
    return 0;
}
