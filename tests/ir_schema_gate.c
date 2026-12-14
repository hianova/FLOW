#include "flow_gram_walsh_ring0.h"
#include "flow_ir.h"
#include "flow_ir_asm.h"
#include "flow_ir_emit.h"
#include "flow_ir_io.h"
#include "flow_lat4_holonomy_ring0.h"
#include "flow_ledger_ring0.h"
#include "flow_schema.h"
#include "flow_schema_emit.h"
#include "flow_snf_ring0.h"
#include "flow_wire_pack.h"
#include "synth_arena_abi.h"
#include "synth_bundle_abi.h"

#include <limits.h>
#include <stdio.h>

#ifndef IR_GATE_DIR
#define IR_GATE_DIR "build/ir_gate"
#endif

static flow_ir_prog_t g_p;
static flow_ir_prog_t g_q;
static flow_ir_prog_t g_bad;
static uint8_t g_buf[FLOW_IR_MAX_FILE_BYTES];
static uint8_t g_raw[SYNTH_BUNDLE_ABI_BUNDLE_BYTES];
static flow_cell g_arena[SYNTH_BUNDLE_ABI_CHART_COUNT];
static flow_snf_scratch_t g_snf_scratch;
static flow_wal_t g_ledger_wal;
static flow_vm_t g_ledger_vm;
static flow_vm_prog_t g_ledger_prog;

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
    FILE *fp2 = fopen(IR_GATE_DIR "/synth_lin.fir", "rb");
    if (!fp2) {
        return 27;
    }
    size_t fir_sz = fread(fir_raw, 1U, sizeof(fir_raw), fp2);
    fclose(fp2);
    if (fir_sz <= FLOW_IR_HEADER_BYTES + 8U) {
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

static int check_fir2_pack_one(const char *path, bool require_4x_shrink) {
    static uint8_t orig_buf[FLOW_IR_MAX_FILE_BYTES];
    static uint8_t pk_buf[FLOW_IR_MAX_FILE_BYTES];
    static uint8_t rt_buf[FLOW_IR_MAX_FILE_BYTES];
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return 1;
    }
    size_t orig_len = fread(orig_buf, 1U, sizeof(orig_buf), fp);
    int extra = fgetc(fp);
    fclose(fp);
    if (extra != EOF || orig_len <= FLOW_IR_HEADER_BYTES + 8U) {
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
    /* Negative FIR2 fiber discrimination checks */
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
    if (check_fir2_pack_one(IR_GATE_DIR "/synth_quad_inv.fir", true) != 0) {
        return 1;
    }
    if (check_fir2_pack_one(IR_GATE_DIR "/synth_lut5.fir", false) != 0) {
        return 2;
    }
    if (check_fir2_pack_one(IR_GATE_DIR "/synth_lin.fir", false) != 0) {
        return 3;
    }
    if (check_fir2_pack_one(IR_GATE_DIR "/synth_cart.fir", false) != 0) {
        return 4;
    }
    return 0;
}

static int check_flwa_arena_cases(void) {
    static FLOW_ALIGN64 flow_cell src[256];
    static FLOW_ALIGN64 flow_cell dst[256];
    static uint8_t wire[32768];
    flow_ir_wire_zero(src, sizeof(src));

    /* All-zero 256-cell arena packs to exact 16B header + 8B FNV-1a trailer = 24B. */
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

    /* Sparse edge-value cells (0, 7, 255) spanning 0B/1B/4B/8B word encodings. */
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

    /* Negative FLWA validation checks. */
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

int main(void) {
    synth_pkt_t pkt_in = {0xABU,
                          0x01U,
                          0x1234U,
                          0xCAFEBABEU,
                          -424242,
                          0U,
                          {UINT64_C(0x0123456789ABCDEF), 2ULL, 3ULL, 4ULL},
                          {-9876543210LL, -1LL}};
    uint8_t wire[64];
    synth_arena_pkt_pack_bytes(wire, &pkt_in);
    synth_pkt_t pkt_out = {0};
    synth_arena_pkt_unpack_bytes(wire, &pkt_out);
    if (pkt_out.tag_u8 != pkt_in.tag_u8 || pkt_out.flag_u16 != pkt_in.flag_u16 ||
        pkt_out.len_u32 != pkt_in.len_u32 || pkt_out.val_i32 != pkt_in.val_i32 ||
        pkt_out.seq_u64[0] != pkt_in.seq_u64[0] || pkt_out.acc_i64[1] != pkt_in.acc_i64[1]) {
        return 1;
    }

    synth_pkt_p_t pp_in = {
        {65, 66, 67, 68}, {-10, 20, -30, 40}, {1U, 2U, 3U, 4U}, 0U, {10ULL, 20ULL, 30ULL, 40ULL}};
    synth_arena_pkt_p_pack_bytes(wire, &pp_in);
    synth_pkt_p_t pp_out = {0};
    synth_arena_pkt_p_unpack_bytes(wire, &pp_out);
    if (pp_out.vals_i16[2] != -30 || pp_out.acc_u64[3] != 40ULL) {
        return 12;
    }

    FILE *fp = fopen(IR_GATE_DIR "/synth_bundle.flow", "rb");
    if (!fp || fread(g_raw, 1, sizeof(g_raw), fp) != sizeof(g_raw)) {
        return 2;
    }
    fclose(fp);
    for (size_t i = 0; i < SYNTH_BUNDLE_ABI_CHART_COUNT; ++i) {
        flow_cell_from_bytes(g_arena[i], g_raw + (i + 1) * 64U);
    }
    synth_bundle_abi_t b_out;
    if (!synth_bundle_abi_unpack((const flow_cell *)g_arena, SYNTH_BUNDLE_ABI_CHART_COUNT,
                                 &b_out)) {
        return 3;
    }
    if (b_out.alpha != 42 || b_out.beta != -123 || b_out.gamma != 777) {
        return 4;
    }
    g_arena[SYNTH_BUNDLE_ABI_TAG_CHART][7] ^= 1ULL;
    if (synth_bundle_abi_unpack((const flow_cell *)g_arena, SYNTH_BUNDLE_ABI_CHART_COUNT, &b_out)) {
        return 5;
    }
    if (!flow_ir_load_file(&g_p, IR_GATE_DIR "/synth_cart.fir", g_buf, sizeof(g_buf))) {
        return 6;
    }
    if (g_p.mult != FLOW_IR_MULT_CARTESIAN || flow_ir_admits_unitary(&g_p) || g_p.num_ops != 1U) {
        return 7;
    }
    if (!flow_ir_load_file(&g_p, IR_GATE_DIR "/synth_lin.fir", g_buf, sizeof(g_buf))) {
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
    if (!flow_ir_load_file(&g_p, IR_GATE_DIR "/synth_linmap.fir", g_buf, sizeof(g_buf))) {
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

    /* Check 24: Extreme signed-value round-trips without <string.h> / memcpy */
    synth_pkt_t pkt_ext_in = {0xFFU,
                              0x7FU,
                              0xFFFFU,
                              UINT32_MAX,
                              INT32_MIN,
                              UINT32_MAX,
                              {UINT64_MAX, 0ULL, 1ULL, UINT64_MAX},
                              {INT64_MIN, INT64_MAX}};
    synth_arena_pkt_pack_bytes(wire, &pkt_ext_in);
    synth_pkt_t pkt_ext_out = {0};
    synth_arena_pkt_unpack_bytes(wire, &pkt_ext_out);
    if (pkt_ext_out.val_i32 != INT32_MIN || pkt_ext_out.acc_i64[0] != INT64_MIN ||
        pkt_ext_out.acc_i64[1] != INT64_MAX) {
        return 24;
    }

    synth_pkt_p_t pp_ext_in = {{(char)CHAR_MIN, (char)-1, (char)0, (char)CHAR_MAX},
                               {INT16_MIN, -1, 0, INT16_MAX},
                               {1U, 2U, 3U, UINT32_MAX},
                               0xDEADBEEFU,
                               {0ULL, 1ULL, 2ULL, UINT64_MAX}};
    synth_arena_pkt_p_pack_bytes(wire, &pp_ext_in);
    synth_pkt_p_t pp_ext_out = {0};
    synth_arena_pkt_p_unpack_bytes(wire, &pp_ext_out);
    if (pp_ext_out.tag_ch[0] != (char)CHAR_MIN || pp_ext_out.tag_ch[1] != (char)-1 ||
        pp_ext_out.tag_ch[3] != (char)CHAR_MAX || pp_ext_out.vals_i16[0] != INT16_MIN ||
        pp_ext_out.vals_i16[1] != -1 || pp_ext_out.vals_i16[3] != INT16_MAX) {
        return 25;
    }

    /* Check 25: Negative flow_ir_validate arity & gf2m range enforcement */
    if (check_negative_validate_cases() != 0) {
        return 26;
    }

    /* Check 26: HoTT Fallback Fiber discrimination (flow_ir_load_bytes_fiber & validate_fiber) */
    int rc_fiber = check_fiber_discrimination_cases();
    if (rc_fiber != 0) {
        return rc_fiber;
    }

    /* Check 27: Freestanding v10 .fspec/.fasm parser, schema hash & C17 IR emitter */
    {
        static const char *fspec = "spec 2 1 synth_bundle_abi SYNTH_BUNDLE_ABI_H\n"
                                   "field alpha 1 0 1 10000\n"
                                   "field beta 2 1 -5000 5000\n"
                                   "field gamma 3 2 0 65535\n";
        flow_bundle_spec_t sp;
        flow_schema_fiber_t sf = flow_schema_parse_spec(fspec, flow_schema__cstrlen(fspec), &sp);
        if (sf.code != FLOW_SCHEMA_OK ||
            flow_schema_spec_hash(&sp) != SYNTH_BUNDLE_ABI_SCHEMA_HASH) {
            return 28;
        }
        static const char *fasm = "module g27\nmult linear\ninput x 4\ny:4 = NOT x\noutput y\n";
        static flow_ir_asm_ctx_t actx;
        flow_ir_asm_status_t ast = flow_ir_asm_parse(fasm, flow_schema__cstrlen(fasm), &g_p, &actx);
        if (ast.code != FLOW_IR_ASM_OK) {
            return 29;
        }
        static char c17[4096];
        size_t clen = 0U;
        if (!flow_ir_emit_c17(&g_p, "g27_k", c17, sizeof(c17), &clen) || clen == 0U) {
            return 30;
        }
    }

    /* Check 28: Freestanding "FIR2" Packed-IR roundtrip, >=4x shrink & fiber checks */
    if (check_fir2_pack_cases() != 0) {
        return 31;
    }

    /* Check 29: Freestanding "FLWA" Sparse 64B Arena pack/unpack roundtrip & MAC checks */
    if (check_flwa_arena_cases() != 0) {
        return 32;
    }

    /* Check 30: Compact "rec4" wire record + Ring-0 SNF/homology (RP^2 Z/2Z torsion & broken d^2)
     */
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

        const int64_t rp2_d1[1] = {0};
        const int64_t rp2_d2[1] = {2};
        const uint32_t f_cnt[FLOW_CX_MAX_DIMS] = {1U, 1U, 1U, 0U, 0U};
        const int64_t *const d_ptrs[4] = {rp2_d1, rp2_d2, NULL, NULL};
        uint32_t csq = 0U, ep = 0U, tcnt = 0U;
        int32_t ef = 0, eb = 0;
        uint32_t betti[FLOW_CX_MAX_DIMS] = {0};
        uint32_t tdim[FLOW_SNF_MAX_N] = {0};
        uint64_t tord[FLOW_SNF_MAX_N] = {0};
        if (flow_compute_homology_raw(2U, 16U, 16U, f_cnt, d_ptrs, &csq, &ep, &tcnt, &ef, &eb,
                                      betti, tdim, tord, &g_snf_scratch) != 0 ||
            csq != 1U || ep != 1U || ef != 1 || betti[0] != 1U || betti[1] != 0U ||
            betti[2] != 0U || tcnt != 1U || tdim[0] != 1U || tord[0] != 2ULL) {
            return 37;
        }
        const int64_t bad_d1[4] = {-1, 1, 1, -1};
        const int64_t bad_d2[2] = {1, 0};
        const uint32_t bad_f[FLOW_CX_MAX_DIMS] = {2U, 2U, 1U, 0U, 0U};
        const int64_t *const bad_ptrs[4] = {bad_d1, bad_d2, NULL, NULL};
        if (flow_compute_homology_raw(2U, 16U, 16U, bad_f, bad_ptrs, &csq, &ep, &tcnt, &ef, &eb,
                                      betti, tdim, tord, &g_snf_scratch) != 0 ||
            csq != 0U) {
            return 38;
        }
    }

    /* Check 31: Pure-GPR Gram congruence (U^T Q U) & FWHT (bent 0x0356, parity 0x6996, n=1..6) */
    {
        static const int64_t q3[9] = {2, -2, 0, -2, 4, 2, 0, 2, 6};
        static const int64_t u3[9] = {1, 2, -1, 0, 1, 3, -2, 1, 1};
        static const int64_t v3[3] = {3, -2, 5};
        flow_gram_res_t gr;
        if (flow_gram_congruence_i128(3U, q3, u3, v3, &gr) != 0 || gr.n != 3U || gr.q_sym != 1U ||
            gr.q_even != 1U || gr.g_sym != 1U || gr.g_even != 1U || gr.congruence_ok != 1U ||
            gr.lhs != gr.rhs || gr.lhs == 0) {
            return 39;
        }
        static const int64_t q_odd_asym[4] = {1, 2, 0, 2};
        static const int64_t u_id2[4] = {1, 0, 0, 1};
        static const int64_t v2[2] = {1, 2};
        if (flow_gram_congruence_i128(2U, q_odd_asym, u_id2, v2, &gr) != 0 || gr.q_sym != 0U ||
            gr.q_even != 0U || gr.g_sym != 0U || gr.g_even != 0U || gr.congruence_ok != 1U ||
            gr.lhs != gr.rhs) {
            return 40;
        }
        if (flow_gram_congruence_i128(0U, q3, u3, v3, &gr) == 0 ||
            flow_gram_congruence_i128(FLOW_GRAM_MAX_N + 1U, q3, u3, v3, &gr) == 0 ||
            flow_gram_congruence_i128(3U, NULL, u3, v3, &gr) == 0) {
            return 41;
        }

        int32_t bw[16], pw[16], w6[64];
        int32_t bmax = 0, pmax = 0, max6 = 0;
        uint64_t bpars = 0ULL, bu2 = 0ULL, ppars = 0ULL, pu2 = 0ULL, pars6 = 0ULL, u2_6 = 0ULL;
        if (flow_fwht_u64_tt(4U, UINT64_C(0x0356), bw, &bmax, &bpars, &bu2) != 0 || bmax != 4 ||
            bpars != UINT64_C(256) || bu2 != UINT64_C(4096)) {
            return 42;
        }
        for (uint32_t i = 0U; i < 16U; ++i) {
            int32_t av = (bw[i] < 0) ? -bw[i] : bw[i];
            if (av != 4) {
                return 43;
            }
        }
        if (flow_fwht_u64_tt(4U, UINT64_C(0x6996), pw, &pmax, &ppars, &pu2) != 0 || pmax != 16 ||
            ppars != UINT64_C(256) || pu2 != UINT64_C(65536) || pw[15] != 16) {
            return 44;
        }
        if (flow_fwht_u64_tt(6U, UINT64_C(0x8777788878887888), w6, &max6, &pars6, &u2_6) != 0 ||
            max6 != 8 || pars6 != UINT64_C(4096) || u2_6 != UINT64_C(262144)) {
            return 45;
        }
        if (flow_fwht_u64_tt(0U, UINT64_C(0), w6, &max6, &pars6, &u2_6) == 0 ||
            flow_fwht_u64_tt(7U, UINT64_C(0), w6, &max6, &pars6, &u2_6) == 0 ||
            flow_fwht_u64_tt(4U, UINT64_C(0), NULL, &max6, &pars6, &u2_6) == 0) {
            return 46;
        }
    }

    /* Check 32: Freestanding Lat4 & Z4/V4 holonomy/coboundary + schema_rt & compact u8[N] emit */
    {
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
                    if (flow_z4_is_coboundary3((uint8_t)g01, (uint8_t)g12, (uint8_t)g20) !=
                            z4_exists ||
                        flow_v4_is_coboundary3((uint8_t)g01, (uint8_t)g12, (uint8_t)g20) !=
                            v4_exists) {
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

        static const char *arr_fspec = "arena 2 arr_arena ARR_ARENA_H arr_cell64_t arr_map_t "
                                       "arr_union_t\nlayout raw arr_raw_t\n  field payload 0 u8 "
                                       "64\nregion r0 0 2 raw ARR_SLOT_R0 -\n";
        flow_arena_spec_t arr_spec;
        flow_schema_fiber_t af =
            flow_schema_parse_arena(arr_fspec, flow_schema__cstrlen(arr_fspec), &arr_spec);
        static char arr_hdr[8192];
        size_t arr_len = 0U;
        if (af.code != FLOW_SCHEMA_OK ||
            flow_schema_emit_arena_c17(&arr_spec, arr_hdr, sizeof(arr_hdr), &arr_len) !=
                FLOW_SCHEMA_OK ||
            arr_len == 0U) {
            return 55;
        }
        bool has_rt_inc = false;
        bool has_loop = false;
        bool has_inline_align = false;
        const char *needle_rt = "#include \"flow_arena_common.h\"";
        const char *needle_loop = "for (size_t k = 0U;";
        const char *needle_align = "#ifndef FLOW_SCHEMA_ALIGN64";
        size_t len_rt = flow_schema__cstrlen(needle_rt);
        size_t len_loop = flow_schema__cstrlen(needle_loop);
        size_t len_align = flow_schema__cstrlen(needle_align);
        for (size_t i = 0U; i < arr_len; ++i) {
            if (i + len_rt <= arr_len) {
                bool eq = true;
                for (size_t j = 0U; j < len_rt; ++j) {
                    if (arr_hdr[i + j] != needle_rt[j]) {
                        eq = false;
                        break;
                    }
                }
                if (eq) {
                    has_rt_inc = true;
                }
            }
            if (i + len_loop <= arr_len) {
                bool eq = true;
                for (size_t j = 0U; j < len_loop; ++j) {
                    if (arr_hdr[i + j] != needle_loop[j]) {
                        eq = false;
                        break;
                    }
                }
                if (eq) {
                    has_loop = true;
                }
            }
            if (i + len_align <= arr_len) {
                bool eq = true;
                for (size_t j = 0U; j < len_align; ++j) {
                    if (arr_hdr[i + j] != needle_align[j]) {
                        eq = false;
                        break;
                    }
                }
                if (eq) {
                    has_inline_align = true;
                }
            }
        }
        if (!has_rt_inc || !has_loop || has_inline_align) {
            return 56;
        }
    }

    /* Check 40: Pure-GPR Anti-Replay Wire, WAL/Merkle & Capability Micro-VM */
    {
        uint64_t sk = flow_session_derive_key(UINT64_C(0x1122334455667788), 1U, 2U, UINT64_C(0xA1),
                                              UINT64_C(0xB2), 1U, UINT8_C(1), UINT8_C(1));
        flow_replay_win_t tx_win, rx_win;
        flow_replay_win_init(&rx_win, 1U);
        (void)tx_win;
        uint8_t payload[4] = {UINT8_C(0xDE), UINT8_C(0xAD), UINT8_C(0xBE), UINT8_C(0xEF)};
        uint8_t frame[FLOW_LEDGER_WIRE_HDR_BYTES + 16U];
        uint8_t out_p[16];
        size_t out_len = 0U;
        uint64_t seq_out = UINT64_C(0);
        size_t flen = flow_wire_frame_encode(sk, 1U, UINT64_C(1), UINT8_C(1), UINT8_C(1), payload,
                                             4U, frame, sizeof(frame));
        if (flen != FLOW_LEDGER_WIRE_HDR_BYTES + 4U ||
            !flow_wire_frame_decode_verify(sk, &rx_win, frame, flen, out_p, sizeof(out_p),
                                           &out_len, &seq_out) ||
            out_len != 4U || seq_out != UINT64_C(1) || out_p[0] != UINT8_C(0xDE) ||
            flow_wire_frame_decode_verify(sk, &rx_win, frame, flen, out_p, sizeof(out_p),
                                          &out_len, &seq_out)) {
            return 57;
        }
        frame[FLOW_LEDGER_WIRE_HDR_BYTES - 1U] ^= UINT8_C(1);
        if (flow_wire_frame_decode_verify(sk, &rx_win, frame, flen, out_p, sizeof(out_p), &out_len,
                                          &seq_out)) {
            return 58;
        }

        flow_wal_init(&g_ledger_wal);
        if (!flow_wal_append_data(&g_ledger_wal, 1U, 3U, UINT64_C(999)) ||
            !flow_wal_append_commit(&g_ledger_wal, 1U) ||
            !flow_wal_append_data(&g_ledger_wal, 2U, 3U, UINT64_C(777))) {
            return 59;
        }
        uint64_t pages[FLOW_WAL_PAGE_COUNT];
        uint32_t rec_txs = 0U;
        uint64_t root64 = UINT64_C(0);
        if (flow_wal_recover(&g_ledger_wal, g_ledger_wal.len, UINT32_MAX, UINT64_C(0), pages,
                             &rec_txs, &root64) != 3U ||
            rec_txs != 1U || pages[3] != UINT64_C(999)) {
            return 60;
        }
        uint8_t mroot[32];
        flow_merkle_proof_t mproof;
        flow_merkle_root64(pages, mroot);
        if (!flow_merkle_proof64(pages, 3U, &mproof) ||
            !flow_merkle_verify_proof64(&mproof, mroot)) {
            return 61;
        }
        mproof.leaf_val ^= UINT64_C(1);
        if (flow_merkle_verify_proof64(&mproof, mroot)) {
            return 62;
        }

        flow_vm_init(&g_ledger_vm, 64U);
        flow_ledger__zero(&g_ledger_prog, sizeof(g_ledger_prog));
        if (!flow_vm_grant_cap(&g_ledger_vm, 0U, 1U, 0U, 16U, FLOW_CAP_R | FLOW_CAP_W)) {
            return 63;
        }
        g_ledger_prog.insns[0] = (flow_vm_insn_t){FLOW_OP_MOVI, 0U, 0U, 0U, UINT64_C(40)};
        g_ledger_prog.insns[1] = (flow_vm_insn_t){FLOW_OP_MOVI, 1U, 0U, 0U, UINT64_C(2)};
        g_ledger_prog.insns[2] = (flow_vm_insn_t){FLOW_OP_ADD, 0U, 0U, 1U, UINT64_C(0)};
        g_ledger_prog.insns[3] = (flow_vm_insn_t){FLOW_OP_STORE_CAP, 0U, 0U, 0U, UINT64_C(4)};
        g_ledger_prog.insns[4] = (flow_vm_insn_t){FLOW_OP_EMIT, 0U, 0U, 0U, UINT64_C(0)};
        g_ledger_prog.insns[5] = (flow_vm_insn_t){FLOW_OP_HALT, 0U, 0U, 0U, UINT64_C(0)};
        g_ledger_prog.len = 6U;
        flow_vm_run(&g_ledger_vm, &g_ledger_prog, 64U);
        if (g_ledger_vm.state.halted != 1U || g_ledger_vm.state.fault != FLOW_FAULT_NONE ||
            g_ledger_vm.state.emit_len != 1U || g_ledger_vm.state.emit_log[0] != UINT64_C(42)) {
            return 64;
        }
    }
    return 0;
}
