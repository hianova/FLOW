#include "flow_ir.h"
#include "flow_ir_asm.h"
#include "flow_ir_builder.h"
#include "flow_ir_emit.h"
#include "flow_ir_io.h"
#include "flow_schema.h"
#include "flow_schema_emit.h"
#include "synth_arena_abi.h"
#include "synth_bundle_abi.h"

#include <stdio.h>
#include <string.h>

#ifndef IR_GATE_DIR
#define IR_GATE_DIR "build/ir_gate"
#endif

static flow_ir_builder_ws_t g_ws;
static flow_ir_prog_t g_prog_a;
static flow_ir_prog_t g_prog_b;
static uint8_t g_wire[FLOW_IR_MAX_FILE_BYTES];
static char g_emit[65536];

static uint32_t emit_linmap_9(flow_ir_prog_t *p, uint32_t x) {
    uint32_t b0 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, x, 0U, "b0");
    uint32_t b8 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, x, 8U, "b8");
    uint32_t r0 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b0, b8, "r0");
    uint32_t hi8 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 8U, x, 1U, "hi8");
    uint32_t m1 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 9U, r0, hi8, "m1");
    return flow_ir_emit_op2(p, FLOW_IR_OP_AND_VEC, 9U, m1, x, "p");
}

static int write_synth_bundle_flow(const char *path) {
    uint8_t raw[SYNTH_BUNDLE_ABI_BUNDLE_BYTES];
    memset(raw, 0, sizeof(raw));
    flow_cell charts[SYNTH_BUNDLE_ABI_CHART_COUNT];
    memset(charts, 0, sizeof(charts));

    charts[0][1] = (uint64_t)FLOW_Q16_ONE;
    charts[0][3] = UINT64_C(0xFF9C000000640000);
    charts[0][4] = UINT64_C(0x000A000000010000);
    charts[0][6] = UINT64_C(0x0000000100000000);

    for (uint32_t i = 0U; i < 8U; ++i) {
        charts[1][i] = charts[0][i];
        charts[2][i] = charts[0][i];
        charts[3][i] = charts[0][i];
    }
    charts[1][0] = UINT64_C(42);
    charts[1][7] = SYNTH_BUNDLE_ABI_SCHEMA_HASH;
    charts[2][1] = (uint64_t)INT64_C(-123);
    charts[3][2] = UINT64_C(777);

    for (uint32_t c = 0U; c < SYNTH_BUNDLE_ABI_CHART_COUNT; ++c) {
        flow_cell_to_bytes(charts[c], raw + ((size_t)(c + 1U) * 64U));
    }
    FILE *fp = fopen(path, "wb");
    if (!fp || fwrite(raw, 1U, sizeof(raw), fp) != sizeof(raw)) {
        if (fp) {
            fclose(fp);
        }
        return 1;
    }
    fclose(fp);
    return 0;
}

static int gen_synth_cart(const char *path) {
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
    return flow_ir_save_file(p, path, g_wire, sizeof(g_wire)) ? 0 : 1;
}

static int gen_synth_linmap(const char *path) {
    flow_ir_builder_init(&g_ws, "synth_linmap");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->vals[0].width = 9U;
    p->inputs[0] = 0U;
    p->num_inputs = 1U;
    p->num_vals = 1U;
    memcpy(p->vals[0].name, "x", 1U);
    p->outputs[0] = emit_linmap_9(p, 0U);
    p->num_outputs = 1U;
    if (!flow_ir_builder_seal(&g_ws)) {
        return 1;
    }
    return flow_ir_save_file(&g_ws.ir_reloaded, path, g_wire, sizeof(g_wire)) ? 0 : 1;
}

static int gen_synth_quad_inv(const char *path) {
    /* Align GF2M_INV(4) at op index 23 to match synthQuadInvGraph deterministic SEARU seed. */
    flow_ir_builder_init(&g_ws, "synth_quad_inv");
    flow_ir_prog_t *p = &g_ws.ir_prog;
    p->vals[0].width = 8U;
    p->inputs[0] = 0U;
    p->num_inputs = 1U;
    p->num_vals = 1U;
    memcpy(p->vals[0].name, "x", 1U);

    uint32_t x0 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 4U, 0U, 0U, "x0"); /* op 0 */
    uint32_t x1 = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 4U, 0U, 4U, "x1"); /* op 1 */
    uint32_t b[8];
    for (uint32_t i = 0U; i < 8U; ++i) { /* ops 2..9 */
        b[i] = flow_ir_emit_op1(p, FLOW_IR_OP_SLICE, 1U, 0U, i, "b");
    }
    uint32_t b13 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[1], b[3], "b13"); /* op 10 */
    uint32_t c1 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[2], b13, "c1");    /* op 11 */
    uint32_t b02 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[0], b[2], "b02"); /* op 12 */
    uint32_t c3 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b02, b[3], "c3");    /* op 13 */
    uint32_t z1 = flow_ir_emit_const(p, 1U, 0ULL, "z1");                           /* op 14 */
    uint32_t c0 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[2], z1, "c0");     /* op 15 */
    uint32_t c2 = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 1U, b[1], z1, "c2");     /* op 16 */
    uint32_t lo2 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 2U, c0, c1, "lo2");      /* op 17 */
    uint32_t hi2 = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 2U, c2, c3, "hi2");      /* op 18 */
    uint32_t x0sq = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 4U, lo2, hi2, "x0sq");  /* op 19 */
    uint32_t sum = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 4U, x0, x1, "x01");     /* op 20 */

    uint32_t p01 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, x1, sum, "p01"); /* op 21 */
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t del = flow_ir_emit_op2(p, FLOW_IR_OP_XOR_VEC, 4U, p01, x0sq, "del");  /* op 22 */
    uint32_t inv = flow_ir_emit_op1(p, FLOW_IR_OP_GF2M_INV, 4U, del, 4ULL, "inv"); /* op 23 */
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t y0 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, sum, inv, "y0"); /* op 24 */
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    uint32_t y1 = flow_ir_emit_op2(p, FLOW_IR_OP_GF2M_MUL, 4U, x1, inv, "y1"); /* op 25 */
    p->ops[p->num_ops - 1U].p0 = 4ULL;
    p->ops[p->num_ops - 1U].p1 = 19ULL;

    p->outputs[0] = flow_ir_emit_op2(p, FLOW_IR_OP_CONCAT, 8U, y0, y1, "out"); /* op 26 */
    p->num_outputs = 1U;
    if (!flow_ir_builder_seal(&g_ws)) {
        return 1;
    }
    return flow_ir_save_file(&g_ws.ir_reloaded, path, g_wire, sizeof(g_wire)) ? 0 : 1;
}

static int verify_zero_lean_emitters(void) {
    if (SYNTH_ARENA_SCHEMA_HASH != UINT64_C(0x7DB7D6DEB252539D) ||
        SYNTH_BUNDLE_ABI_SCHEMA_HASH != UINT64_C(0xAFF4E97E27F9FB17)) {
        fprintf(stderr, "SCHEMA HASH MISMATCH!\n");
        return 1;
    }
    if (!flow_ir_load_file(&g_prog_a, IR_GATE_DIR "/synth_mul4.fir", g_wire, sizeof(g_wire))) {
        return 1;
    }
    size_t elen = 0U;
    if (!flow_ir_emit_c17(&g_prog_a, "mul4_kernel", g_emit, sizeof(g_emit), &elen) || elen == 0U) {
        return 1;
    }
    if (!flow_ir_emit_smt2(&g_prog_a, g_emit, sizeof(g_emit), &elen) || elen == 0U) {
        return 1;
    }
    if (!flow_ir_emit_lean(&g_prog_a, "SynthMul4", g_emit, sizeof(g_emit), &elen) || elen == 0U) {
        return 1;
    }
    (void)g_prog_b;
    return 0;
}

int main(void) {
    if (write_synth_bundle_flow(IR_GATE_DIR "/synth_bundle.flow") != 0) {
        return 1;
    }
    if (gen_synth_cart(IR_GATE_DIR "/synth_cart.fir") != 0) {
        return 2;
    }
    if (gen_synth_linmap(IR_GATE_DIR "/synth_linmap.fir") != 0) {
        return 3;
    }
    if (gen_synth_linmap(IR_GATE_DIR "/rt.fir") != 0) {
        return 4;
    }
    if (gen_synth_quad_inv(IR_GATE_DIR "/synth_quad_inv.fir") != 0) {
        return 5;
    }
    if (verify_zero_lean_emitters() != 0) {
        return 6;
    }
    printf("  [FLOW-ZERO-LEAN] generated C-only gate fixtures + verified ABI/IR emitters PASS\n");
    return 0;
}
