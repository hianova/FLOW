#ifndef FLOW_IR_ASM_H
#define FLOW_IR_ASM_H

#include "flow_ir.h"
#include "flow_ir_wire.h"
#include "flow_schema.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FLOW_IR_ASM_MAX_LUTS 16U
#define FLOW_IR_ASM_MAX_NAME 24U

typedef enum {
    FLOW_IR_ASM_OK = 0,
    FLOW_IR_ASM_ERR_NULL = 1,
    FLOW_IR_ASM_ERR_SYNTAX = 2,
    FLOW_IR_ASM_ERR_OVERFLOW = 3,
    FLOW_IR_ASM_ERR_UNKNOWN_SYM = 4,
    FLOW_IR_ASM_ERR_DUP_SYM = 5,
    FLOW_IR_ASM_ERR_VALIDATE = 6,
    FLOW_IR_ASM_ERR_ENCODE = 7
} flow_ir_asm_err_t;

typedef struct {
    flow_ir_asm_err_t code;
    uint32_t line;
    flow_ir_fiber_t fiber;
} flow_ir_asm_status_t;

typedef struct {
    char name[FLOW_IR_ASM_MAX_NAME];
    uint32_t off;
    uint32_t len;
} flow_ir_asm_lut_t;

typedef struct {
    char val_names[FLOW_IR_MAX_VALS][FLOW_IR_ASM_MAX_NAME];
    flow_ir_asm_lut_t luts[FLOW_IR_ASM_MAX_LUTS];
    uint32_t num_luts;
    bool seen_ops;
} flow_ir_asm_ctx_t;

static inline bool flow_ir_asm__copy_name(char dst[FLOW_IR_ASM_MAX_NAME], const char *src,
                                          uint32_t len) {
    flow_ir_wire_zero(dst, FLOW_IR_ASM_MAX_NAME);
    if (!src || len == 0U || len >= FLOW_IR_ASM_MAX_NAME) {
        return false;
    }
    for (uint32_t i = 0U; i < len; i++) {
        dst[i] = src[i];
    }
    return true;
}

static inline bool flow_ir_asm__parse_u64(const char *s, uint32_t len, uint64_t *out) {
    if (!s || len == 0U) {
        return false;
    }
    uint64_t val = 0ULL;
    if (len > 2U && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (uint32_t i = 2U; i < len; i++) {
            uint64_t d = 0ULL;
            char c = s[i];
            if (c >= '0' && c <= '9') {
                d = (uint64_t)(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                d = (uint64_t)(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                d = (uint64_t)(c - 'A' + 10);
            } else {
                return false;
            }
            if (val > 0x0FFFFFFFFFFFFFFFULL) {
                return false;
            }
            val = (val << 4U) | d;
        }
    } else {
        for (uint32_t i = 0U; i < len; i++) {
            char c = s[i];
            if (c < '0' || c > '9') {
                return false;
            }
            uint64_t next = (val * 10ULL) + (uint64_t)(c - '0');
            if (val > 1844674407370955161ULL || next < val) {
                return false;
            }
            val = next;
        }
    }
    *out = val;
    return true;
}

static inline int32_t flow_ir_asm__find_val(const flow_ir_asm_ctx_t *ctx, const flow_ir_prog_t *p,
                                            const char *tok, uint32_t len) {
    for (uint32_t i = 0U; i < p->num_vals; i++) {
        if (flow_schema__streq_n(tok, len, ctx->val_names[i])) {
            return (int32_t)i;
        }
    }
    return -1;
}

static inline int32_t flow_ir_asm__find_lut(const flow_ir_asm_ctx_t *ctx, const char *tok,
                                            uint32_t len) {
    for (uint32_t i = 0U; i < ctx->num_luts; i++) {
        if (flow_schema__streq_n(tok, len, ctx->luts[i].name)) {
            return (int32_t)i;
        }
    }
    return -1;
}

static inline bool flow_ir_asm__parse_lhs(const char *tok, uint32_t len,
                                          char out_name[FLOW_IR_ASM_MAX_NAME], uint16_t *out_w) {
    uint32_t colon = len;
    for (uint32_t i = 0U; i < len; i++) {
        if (tok[i] == ':') {
            colon = i;
            break;
        }
    }
    if (colon == 0U || colon + 1U >= len) {
        return false;
    }
    uint64_t w64 = 0ULL;
    if (!flow_ir_asm__copy_name(out_name, tok, colon) ||
        !flow_ir_asm__parse_u64(tok + colon + 1U, len - colon - 1U, &w64) || w64 == 0ULL ||
        w64 > 512ULL) {
        return false;
    }
    *out_w = (uint16_t)w64;
    return true;
}

static inline uint16_t flow_ir_asm__parse_op_kind(const char *tok, uint32_t len) {
    if (flow_schema__streq_n(tok, len, "CONST") || flow_schema__streq_n(tok, len, "CONST_U64")) {
        return FLOW_IR_OP_CONST_U64;
    }
    if (flow_schema__streq_n(tok, len, "SLICE")) {
        return FLOW_IR_OP_SLICE;
    }
    if (flow_schema__streq_n(tok, len, "CONCAT")) {
        return FLOW_IR_OP_CONCAT;
    }
    if (flow_schema__streq_n(tok, len, "XOR") || flow_schema__streq_n(tok, len, "XOR_VEC")) {
        return FLOW_IR_OP_XOR_VEC;
    }
    if (flow_schema__streq_n(tok, len, "AND") || flow_schema__streq_n(tok, len, "AND_VEC")) {
        return FLOW_IR_OP_AND_VEC;
    }
    if (flow_schema__streq_n(tok, len, "NOT") || flow_schema__streq_n(tok, len, "NOT_VEC")) {
        return FLOW_IR_OP_NOT_VEC;
    }
    if (flow_schema__streq_n(tok, len, "OR_REDUCE")) {
        return FLOW_IR_OP_OR_REDUCE;
    }
    if (flow_schema__streq_n(tok, len, "ADD")) {
        return FLOW_IR_OP_ADD;
    }
    if (flow_schema__streq_n(tok, len, "SUB")) {
        return FLOW_IR_OP_SUB;
    }
    if (flow_schema__streq_n(tok, len, "MUL_FXP")) {
        return FLOW_IR_OP_MUL_FXP;
    }
    if (flow_schema__streq_n(tok, len, "SQR_FXP")) {
        return FLOW_IR_OP_SQR_FXP;
    }
    if (flow_schema__streq_n(tok, len, "GF2M_MUL")) {
        return FLOW_IR_OP_GF2M_MUL;
    }
    if (flow_schema__streq_n(tok, len, "GF2M_INV")) {
        return FLOW_IR_OP_GF2M_INV;
    }
    if (flow_schema__streq_n(tok, len, "LUT") || flow_schema__streq_n(tok, len, "LUT_ROM")) {
        return FLOW_IR_OP_LUT_ROM;
    }
    if (flow_schema__streq_n(tok, len, "SEL") || flow_schema__streq_n(tok, len, "CTRL_SEL")) {
        return FLOW_IR_OP_CTRL_SEL;
    }
    if (flow_schema__streq_n(tok, len, "SHL") || flow_schema__streq_n(tok, len, "SHL_VAR")) {
        return FLOW_IR_OP_SHL_VAR;
    }
    if (flow_schema__streq_n(tok, len, "SHR") || flow_schema__streq_n(tok, len, "SHR_VAR")) {
        return FLOW_IR_OP_SHR_VAR;
    }
    if (flow_schema__streq_n(tok, len, "EQ_ZERO")) {
        return FLOW_IR_OP_EQ_ZERO;
    }
    if (flow_schema__streq_n(tok, len, "STAGE") || flow_schema__streq_n(tok, len, "STAGE_PIPE")) {
        return FLOW_IR_OP_STAGE_PIPE;
    }
    return 0U;
}

static inline flow_ir_asm_status_t flow_ir_asm__parse_op_line(flow_ir_asm_ctx_t *ctx,
                                                              flow_ir_prog_t *p,
                                                              const flow_schema_tok_t *toks,
                                                              uint32_t nt, uint32_t line_no) {
    flow_ir_asm_status_t st = {FLOW_IR_ASM_OK, line_no, FLOW_IR_FIBER_COMMITTED};
    if (nt < 4U || !flow_schema__streq_n(toks[1].ptr, toks[1].len, "=")) {
        st.code = FLOW_IR_ASM_ERR_SYNTAX;
        return st;
    }
    if (p->num_vals >= FLOW_IR_MAX_VALS || p->num_ops >= FLOW_IR_MAX_OPS) {
        st.code = FLOW_IR_ASM_ERR_OVERFLOW;
        return st;
    }
    char lhs_name[FLOW_IR_ASM_MAX_NAME];
    uint16_t width = 0U;
    if (!flow_ir_asm__parse_lhs(toks[0].ptr, toks[0].len, lhs_name, &width)) {
        st.code = FLOW_IR_ASM_ERR_SYNTAX;
        return st;
    }
    if (flow_ir_asm__find_val(ctx, p, toks[0].ptr, (uint32_t)flow_schema__cstrlen(lhs_name)) >= 0) {
        st.code = FLOW_IR_ASM_ERR_DUP_SYM;
        return st;
    }
    uint16_t kind = flow_ir_asm__parse_op_kind(toks[2].ptr, toks[2].len);
    if (kind == 0U) {
        st.code = FLOW_IR_ASM_ERR_SYNTAX;
        return st;
    }

    uint32_t vid = p->num_vals;
    uint32_t opid = p->num_ops;
    flow_ir_op_t *op = &p->ops[opid];
    flow_ir_wire_zero(op, sizeof(*op));
    flow_ir_wire_zero(&p->vals[vid], sizeof(p->vals[vid]));
    flow_ir_asm__copy_name(ctx->val_names[vid], lhs_name, flow_schema__cstrlen(lhs_name));
    flow_ir_asm__copy_name(p->vals[vid].name, lhs_name, flow_schema__cstrlen(lhs_name));
    p->vals[vid].width = width;
    p->vals[vid].is_classical = (p->mult == FLOW_IR_MULT_CARTESIAN) ? 1U : 0U;
    op->kind = kind;
    op->out_val = vid;

    const uint32_t arg_start = 3U;
    uint32_t nargs = nt - arg_start;
    if (kind == FLOW_IR_OP_CONST_U64) {
        if (nargs < 1U || nargs > 4U ||
            !flow_ir_asm__parse_u64(toks[arg_start].ptr, toks[arg_start].len, &op->p0)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        if (nargs >= 2U &&
            !flow_ir_asm__parse_u64(toks[arg_start + 1U].ptr, toks[arg_start + 1U].len, &op->p1)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        if (nargs >= 3U &&
            !flow_ir_asm__parse_u64(toks[arg_start + 2U].ptr, toks[arg_start + 2U].len, &op->p2)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        if (nargs >= 4U &&
            !flow_ir_asm__parse_u64(toks[arg_start + 3U].ptr, toks[arg_start + 3U].len, &op->p3)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 0U;
    } else if (kind == FLOW_IR_OP_SLICE) {
        if (nargs != 2U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        if (v0 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        if (!flow_ir_asm__parse_u64(toks[arg_start + 1U].ptr, toks[arg_start + 1U].len, &op->p0)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 1U;
        op->ins[0] = (uint32_t)v0;
    } else if (kind == FLOW_IR_OP_CONCAT) {
        if (nargs == 0U || nargs > FLOW_IR_MAX_INS) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        for (uint32_t k = 0U; k < nargs; k++) {
            int32_t vk =
                flow_ir_asm__find_val(ctx, p, toks[arg_start + k].ptr, toks[arg_start + k].len);
            if (vk < 0) {
                st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
                return st;
            }
            op->ins[k] = (uint32_t)vk;
        }
        op->num_ins = (uint16_t)nargs;
    } else if (kind == FLOW_IR_OP_NOT_VEC || kind == FLOW_IR_OP_OR_REDUCE ||
               kind == FLOW_IR_OP_EQ_ZERO || kind == FLOW_IR_OP_STAGE_PIPE) {
        if (nargs != 1U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        if (v0 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        op->num_ins = 1U;
        op->ins[0] = (uint32_t)v0;
    } else if (kind == FLOW_IR_OP_XOR_VEC || kind == FLOW_IR_OP_AND_VEC || kind == FLOW_IR_OP_ADD ||
               kind == FLOW_IR_OP_SUB || kind == FLOW_IR_OP_SHL_VAR || kind == FLOW_IR_OP_SHR_VAR) {
        if (nargs != 2U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        int32_t v1 =
            flow_ir_asm__find_val(ctx, p, toks[arg_start + 1U].ptr, toks[arg_start + 1U].len);
        if (v0 < 0 || v1 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        op->num_ins = 2U;
        op->ins[0] = (uint32_t)v0;
        op->ins[1] = (uint32_t)v1;
    } else if (kind == FLOW_IR_OP_MUL_FXP) {
        if (nargs != 5U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        int32_t v1 =
            flow_ir_asm__find_val(ctx, p, toks[arg_start + 1U].ptr, toks[arg_start + 1U].len);
        if (v0 < 0 || v1 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        if (!flow_ir_asm__parse_u64(toks[arg_start + 2U].ptr, toks[arg_start + 2U].len, &op->p0) ||
            !flow_ir_asm__parse_u64(toks[arg_start + 3U].ptr, toks[arg_start + 3U].len, &op->p1) ||
            !flow_ir_asm__parse_u64(toks[arg_start + 4U].ptr, toks[arg_start + 4U].len, &op->p2)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 2U;
        op->ins[0] = (uint32_t)v0;
        op->ins[1] = (uint32_t)v1;
    } else if (kind == FLOW_IR_OP_SQR_FXP) {
        if (nargs != 3U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        if (v0 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        if (!flow_ir_asm__parse_u64(toks[arg_start + 1U].ptr, toks[arg_start + 1U].len, &op->p0) ||
            !flow_ir_asm__parse_u64(toks[arg_start + 2U].ptr, toks[arg_start + 2U].len, &op->p2)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 1U;
        op->ins[0] = (uint32_t)v0;
    } else if (kind == FLOW_IR_OP_GF2M_MUL) {
        if (nargs != 4U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        int32_t v1 =
            flow_ir_asm__find_val(ctx, p, toks[arg_start + 1U].ptr, toks[arg_start + 1U].len);
        if (v0 < 0 || v1 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        if (!flow_ir_asm__parse_u64(toks[arg_start + 2U].ptr, toks[arg_start + 2U].len, &op->p0) ||
            !flow_ir_asm__parse_u64(toks[arg_start + 3U].ptr, toks[arg_start + 3U].len, &op->p1)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 2U;
        op->ins[0] = (uint32_t)v0;
        op->ins[1] = (uint32_t)v1;
    } else if (kind == FLOW_IR_OP_GF2M_INV) {
        if (nargs != 3U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        if (v0 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        if (!flow_ir_asm__parse_u64(toks[arg_start + 1U].ptr, toks[arg_start + 1U].len, &op->p0) ||
            !flow_ir_asm__parse_u64(toks[arg_start + 2U].ptr, toks[arg_start + 2U].len, &op->p1)) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        op->num_ins = 1U;
        op->ins[0] = (uint32_t)v0;
    } else if (kind == FLOW_IR_OP_LUT_ROM) {
        if (nargs != 2U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        int32_t lid =
            flow_ir_asm__find_lut(ctx, toks[arg_start + 1U].ptr, toks[arg_start + 1U].len);
        if (v0 < 0 || lid < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        op->num_ins = 1U;
        op->ins[0] = (uint32_t)v0;
        op->lut_off = ctx->luts[(uint32_t)lid].off;
        op->lut_len = ctx->luts[(uint32_t)lid].len;
    } else if (kind == FLOW_IR_OP_CTRL_SEL) {
        if (nargs != 3U) {
            st.code = FLOW_IR_ASM_ERR_SYNTAX;
            return st;
        }
        int32_t v0 = flow_ir_asm__find_val(ctx, p, toks[arg_start].ptr, toks[arg_start].len);
        int32_t v1 =
            flow_ir_asm__find_val(ctx, p, toks[arg_start + 1U].ptr, toks[arg_start + 1U].len);
        int32_t v2 =
            flow_ir_asm__find_val(ctx, p, toks[arg_start + 2U].ptr, toks[arg_start + 2U].len);
        if (v0 < 0 || v1 < 0 || v2 < 0) {
            st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
            return st;
        }
        op->num_ins = 3U;
        op->ins[0] = (uint32_t)v0;
        op->ins[1] = (uint32_t)v1;
        op->ins[2] = (uint32_t)v2;
    }

    p->num_vals++;
    p->num_ops++;
    ctx->seen_ops = true;
    return st;
}

static inline flow_ir_asm_status_t
flow_ir_asm_parse(const char *text, size_t len, flow_ir_prog_t *out_prog, flow_ir_asm_ctx_t *ctx) {
    flow_ir_asm_status_t st = {FLOW_IR_ASM_OK, 0U, FLOW_IR_FIBER_COMMITTED};
    if (!text || !out_prog || !ctx) {
        st.code = FLOW_IR_ASM_ERR_NULL;
        return st;
    }
    flow_ir_wire_zero(out_prog, sizeof(*out_prog));
    flow_ir_wire_zero(ctx, sizeof(*ctx));
    out_prog->mult = FLOW_IR_MULT_LINEAR;
    out_prog->flags = FLOW_IR_FLAG_CLEAN;

    size_t pos = 0U;
    uint32_t line_no = 0U;
    int32_t cur_lut = -1;

    while (pos < len) {
        line_no++;
        size_t line_end = pos;
        while (line_end < len && text[line_end] != '\n') {
            line_end++;
        }
        flow_schema_tok_t toks[40];
        uint32_t nt = flow_schema__tokenize_line(text + pos, (uint32_t)(line_end - pos), toks, 40U);
        pos = (line_end < len) ? (line_end + 1U) : len;
        if (nt == 0U) {
            continue;
        }
        if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "module")) {
            if (nt != 2U || !flow_ir_asm__copy_name(out_prog->name, toks[1].ptr, toks[1].len)) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            cur_lut = -1;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "mult")) {
            if (nt != 2U) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            if (flow_schema__streq_n(toks[1].ptr, toks[1].len, "linear")) {
                out_prog->mult = FLOW_IR_MULT_LINEAR;
            } else if (flow_schema__streq_n(toks[1].ptr, toks[1].len, "cartesian")) {
                out_prog->mult = FLOW_IR_MULT_CARTESIAN;
            } else {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            cur_lut = -1;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "flags")) {
            uint64_t f = 0ULL;
            if (nt != 2U || !flow_ir_asm__parse_u64(toks[1].ptr, toks[1].len, &f)) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            out_prog->flags = (uint16_t)f;
            cur_lut = -1;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "input")) {
            uint64_t w64 = 0ULL;
            if (ctx->seen_ops || nt != 3U ||
                !flow_ir_asm__parse_u64(toks[2].ptr, toks[2].len, &w64) || w64 == 0ULL ||
                w64 > 512ULL) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            if (out_prog->num_inputs >= FLOW_IR_MAX_IO || out_prog->num_vals >= FLOW_IR_MAX_VALS) {
                st.code = FLOW_IR_ASM_ERR_OVERFLOW;
                st.line = line_no;
                return st;
            }
            if (flow_ir_asm__find_val(ctx, out_prog, toks[1].ptr, toks[1].len) >= 0) {
                st.code = FLOW_IR_ASM_ERR_DUP_SYM;
                st.line = line_no;
                return st;
            }
            uint32_t vid = out_prog->num_vals;
            flow_ir_wire_zero(&out_prog->vals[vid], sizeof(out_prog->vals[vid]));
            if (!flow_ir_asm__copy_name(ctx->val_names[vid], toks[1].ptr, toks[1].len) ||
                !flow_ir_asm__copy_name(out_prog->vals[vid].name, toks[1].ptr, toks[1].len)) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            out_prog->vals[vid].width = (uint16_t)w64;
            out_prog->vals[vid].is_classical = (out_prog->mult == FLOW_IR_MULT_CARTESIAN) ? 1U : 0U;
            out_prog->inputs[out_prog->num_inputs++] = vid;
            out_prog->num_vals++;
            cur_lut = -1;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "lut")) {
            if (nt < 2U || ctx->num_luts >= FLOW_IR_ASM_MAX_LUTS) {
                st.code = FLOW_IR_ASM_ERR_OVERFLOW;
                st.line = line_no;
                return st;
            }
            if (flow_ir_asm__find_lut(ctx, toks[1].ptr, toks[1].len) >= 0) {
                st.code = FLOW_IR_ASM_ERR_DUP_SYM;
                st.line = line_no;
                return st;
            }
            flow_ir_asm_lut_t *l = &ctx->luts[ctx->num_luts];
            if (!flow_ir_asm__copy_name(l->name, toks[1].ptr, toks[1].len)) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            l->off = out_prog->num_lut_u64;
            l->len = 0U;
            for (uint32_t k = 2U; k < nt; k++) {
                uint64_t val = 0ULL;
                if (out_prog->num_lut_u64 >= FLOW_IR_MAX_LUT_U64) {
                    st.code = FLOW_IR_ASM_ERR_OVERFLOW;
                    st.line = line_no;
                    return st;
                }
                if (!flow_ir_asm__parse_u64(toks[k].ptr, toks[k].len, &val)) {
                    st.code = FLOW_IR_ASM_ERR_SYNTAX;
                    st.line = line_no;
                    return st;
                }
                out_prog->lut_pool[out_prog->num_lut_u64++] = val;
                l->len++;
            }
            cur_lut = (int32_t)ctx->num_luts;
            ctx->num_luts++;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "lut_data")) {
            if (cur_lut < 0 || nt < 2U) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            flow_ir_asm_lut_t *l = &ctx->luts[(uint32_t)cur_lut];
            for (uint32_t k = 1U; k < nt; k++) {
                uint64_t val = 0ULL;
                if (out_prog->num_lut_u64 >= FLOW_IR_MAX_LUT_U64) {
                    st.code = FLOW_IR_ASM_ERR_OVERFLOW;
                    st.line = line_no;
                    return st;
                }
                if (!flow_ir_asm__parse_u64(toks[k].ptr, toks[k].len, &val)) {
                    st.code = FLOW_IR_ASM_ERR_SYNTAX;
                    st.line = line_no;
                    return st;
                }
                out_prog->lut_pool[out_prog->num_lut_u64++] = val;
                l->len++;
            }
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "output")) {
            if (nt != 2U) {
                st.code = FLOW_IR_ASM_ERR_SYNTAX;
                st.line = line_no;
                return st;
            }
            if (out_prog->num_outputs >= FLOW_IR_MAX_IO) {
                st.code = FLOW_IR_ASM_ERR_OVERFLOW;
                st.line = line_no;
                return st;
            }
            int32_t vid = flow_ir_asm__find_val(ctx, out_prog, toks[1].ptr, toks[1].len);
            if (vid < 0) {
                st.code = FLOW_IR_ASM_ERR_UNKNOWN_SYM;
                st.line = line_no;
                return st;
            }
            out_prog->outputs[out_prog->num_outputs++] = (uint32_t)vid;
            cur_lut = -1;
        } else {
            cur_lut = -1;
            flow_ir_asm_status_t ost = flow_ir_asm__parse_op_line(ctx, out_prog, toks, nt, line_no);
            if (ost.code != FLOW_IR_ASM_OK) {
                return ost;
            }
        }
    }

    st.fiber = flow_ir_validate_fiber(out_prog);
    if (st.fiber != FLOW_IR_FIBER_COMMITTED) {
        st.code = FLOW_IR_ASM_ERR_VALIDATE;
    }
    return st;
}

static inline flow_ir_asm_status_t flow_ir_asm_assemble_bytes(const char *text, size_t len,
                                                              flow_ir_prog_t *prog_ws,
                                                              flow_ir_asm_ctx_t *ctx_ws,
                                                              uint8_t *out_wire, size_t out_cap,
                                                              size_t *out_len) {
    flow_ir_asm_status_t st = flow_ir_asm_parse(text, len, prog_ws, ctx_ws);
    if (st.code != FLOW_IR_ASM_OK) {
        return st;
    }
    if (!flow_ir_encode_bytes(prog_ws, out_wire, out_cap, out_len)) {
        st.code = FLOW_IR_ASM_ERR_ENCODE;
        return st;
    }
    st.fiber = flow_ir_load_bytes_fiber(prog_ws, out_wire, *out_len);
    if (st.fiber != FLOW_IR_FIBER_COMMITTED) {
        st.code = FLOW_IR_ASM_ERR_VALIDATE;
    }
    return st;
}

#ifdef __cplusplus
}
#endif

#endif
