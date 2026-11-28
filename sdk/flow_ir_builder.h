#ifndef FLOW_IR_BUILDER_H
#define FLOW_IR_BUILDER_H

#include "flow_ir.h"
#include "flow_ir_wire.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_IR_BUILDER — Layer 1 Freestanding Pure-GPR "FIR1" Witness Builder
 * ============================================================================
 * Zero host I/O, zero snprintf, zero heap, zero floats, zero udiv/sdiv.
 * ============================================================================ */

typedef struct {
    flow_ir_prog_t ir_prog;
    flow_ir_prog_t ir_reloaded;
    uint8_t wire_buf[FLOW_IR_MAX_FILE_BYTES];
    size_t wire_len;
    uint32_t mult_bits;
    uint32_t mult_depth;
    bool ir_linear_ok;
    bool ir_unitary_ok;
    bool ir_eval_ok;
} flow_ir_builder_ws_t;

static inline void flow_ir_builder__copy_name24(char dst[24], const char *src) {
    flow_ir_wire_zero(dst, 24U);
    if (!src) {
        return;
    }
    for (size_t i = 0U; i < 23U && src[i] != '\0'; ++i) {
        dst[i] = src[i];
    }
}

static inline void flow_ir_builder_init(flow_ir_builder_ws_t *ws, const char *name) {
    if (!ws) {
        return;
    }
    flow_ir_wire_zero(ws, sizeof(*ws));
    flow_ir_builder__copy_name24(ws->ir_prog.name, name);
    ws->ir_prog.mult = FLOW_IR_MULT_LINEAR;
    ws->ir_prog.flags = FLOW_IR_FLAG_CLEAN;
}

static inline uint32_t flow_ir_emit_const(flow_ir_prog_t *p, uint16_t width, uint64_t val,
                                          const char *name) {
    if (!p || p->num_vals >= FLOW_IR_MAX_VALS || p->num_ops >= FLOW_IR_MAX_OPS) {
        return UINT32_MAX;
    }
    uint32_t vid = p->num_vals;
    uint32_t opid = p->num_ops;
    p->vals[vid].width = width;
    p->vals[vid].is_classical = 0U;
    flow_ir_builder__copy_name24(p->vals[vid].name, name);
    p->ops[opid].kind = FLOW_IR_OP_CONST_U64;
    p->ops[opid].num_ins = 0U;
    p->ops[opid].out_val = vid;
    p->ops[opid].p0 = val;
    p->num_vals++;
    p->num_ops++;
    return vid;
}

static inline uint32_t flow_ir_emit_op1(flow_ir_prog_t *p, uint16_t kind, uint16_t width,
                                        uint32_t in0, uint64_t p0, const char *name) {
    if (!p || p->num_vals >= FLOW_IR_MAX_VALS || p->num_ops >= FLOW_IR_MAX_OPS ||
        in0 == UINT32_MAX) {
        return UINT32_MAX;
    }
    uint32_t vid = p->num_vals;
    uint32_t opid = p->num_ops;
    p->vals[vid].width = width;
    p->vals[vid].is_classical = 0U;
    flow_ir_builder__copy_name24(p->vals[vid].name, name);
    p->ops[opid].kind = kind;
    p->ops[opid].num_ins = 1U;
    p->ops[opid].out_val = vid;
    p->ops[opid].ins[0] = in0;
    p->ops[opid].p0 = p0;
    p->num_vals++;
    p->num_ops++;
    return vid;
}

static inline uint32_t flow_ir_emit_op2(flow_ir_prog_t *p, uint16_t kind, uint16_t width,
                                        uint32_t lhs, uint32_t rhs, const char *name) {
    if (!p || p->num_vals >= FLOW_IR_MAX_VALS || p->num_ops >= FLOW_IR_MAX_OPS ||
        lhs == UINT32_MAX || rhs == UINT32_MAX) {
        return UINT32_MAX;
    }
    uint32_t vid = p->num_vals;
    uint32_t opid = p->num_ops;
    p->vals[vid].width = width;
    p->vals[vid].is_classical = 0U;
    flow_ir_builder__copy_name24(p->vals[vid].name, name);
    p->ops[opid].kind = kind;
    p->ops[opid].num_ins = 2U;
    p->ops[opid].out_val = vid;
    p->ops[opid].ins[0] = lhs;
    p->ops[opid].ins[1] = rhs;
    p->num_vals++;
    p->num_ops++;
    return vid;
}

static inline uint32_t flow_ir_emit_sel(flow_ir_prog_t *p, uint16_t width, uint32_t sel,
                                        uint32_t vf, uint32_t vt, const char *name) {
    if (!p || p->num_vals >= FLOW_IR_MAX_VALS || p->num_ops >= FLOW_IR_MAX_OPS ||
        sel == UINT32_MAX || vf == UINT32_MAX || vt == UINT32_MAX) {
        return UINT32_MAX;
    }
    uint32_t vid = p->num_vals;
    uint32_t opid = p->num_ops;
    p->vals[vid].width = width;
    p->vals[vid].is_classical = 0U;
    flow_ir_builder__copy_name24(p->vals[vid].name, name);
    p->ops[opid].kind = FLOW_IR_OP_CTRL_SEL;
    p->ops[opid].num_ins = 3U;
    p->ops[opid].out_val = vid;
    p->ops[opid].ins[0] = sel;
    p->ops[opid].ins[1] = vf;
    p->ops[opid].ins[2] = vt;
    p->num_vals++;
    p->num_ops++;
    return vid;
}

static inline bool flow_ir_builder__seal_mode(flow_ir_builder_ws_t *ws, bool packed) {
    if (!ws) {
        return false;
    }
    flow_ir_dag_stats_t dag;
    bool ok = packed ? flow_ir_encode_packed_bytes(&ws->ir_prog, ws->wire_buf, sizeof(ws->wire_buf),
                                                   &ws->wire_len)
                     : flow_ir_encode_bytes(&ws->ir_prog, ws->wire_buf, sizeof(ws->wire_buf),
                                            &ws->wire_len);
    if (!ok) {
        return false;
    }
    if (flow_ir_load_bytes_fiber(&ws->ir_reloaded, ws->wire_buf, ws->wire_len) !=
        FLOW_IR_FIBER_COMMITTED) {
        return false;
    }
    ws->ir_linear_ok = (ws->ir_reloaded.mult == FLOW_IR_MULT_LINEAR);
    ws->ir_unitary_ok = flow_ir_admits_unitary(&ws->ir_reloaded);
    if (!ws->ir_linear_ok || !ws->ir_unitary_ok || !flow_ir_analyze_dag(&ws->ir_reloaded, &dag)) {
        return false;
    }
    ws->mult_bits = dag.mult_bits;
    ws->mult_depth = dag.mult_depth;
    return true;
}

static inline bool flow_ir_builder_seal(flow_ir_builder_ws_t *ws) {
    return flow_ir_builder__seal_mode(ws, false);
}

static inline bool flow_ir_builder_seal_packed(flow_ir_builder_ws_t *ws) {
    return flow_ir_builder__seal_mode(ws, true);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_IR_BUILDER_H */
