/* SPDX-License-Identifier: MIT */
#include "flow_pod.h"

#ifdef SYNTH_POD_ABI_HEADER
#include SYNTH_POD_ABI_HEADER
#endif

#include <stdio.h>
#include <string.h>

static flow_pod_spec_t g_spec;
static flow_pod_spec_t g_spec2;
static char g_emit_buf[32768];

static int expect_parse_err(const char *label, const char *src, flow_pod_err_t want) {
    flow_pod_status_t st = flow_pod_parse_lean(src, strlen(src), &g_spec);
    if (st.code != want) {
        fprintf(stderr, "FAIL [%s]: expected err=%u got err=%u at line %u\n", label,
                (unsigned)want, (unsigned)st.code, st.line);
        return 1;
    }
    return 0;
}

static int check_valid_and_emit(void) {
    const char *lean_src =
        "-- Valid Pure-Init POD fixture\n"
        "namespace SynthPod\n"
        "\n"
        "structure SynthHeader where\n"
        "  tag_u8 : UInt8\n"
        "  delta_i8 : Int8\n"
        "  flags_u16 : UInt16\n"
        "  bias_i16 : Int16\n"
        "  _pad0 : UInt16\n"
        "  seq_u32 : UInt32\n"
        "  val_i32 : Int32\n"
        "  ts_u64 : UInt64\n"
        "  signed_i64 : Int64\n"
        "  deriving Repr, DecidableEq\n"
        "\n"
        "structure SynthFrame where\n"
        "  samples : Vector Int32 8\n"
        "  weights : Vector UInt16 4\n"
        "  checksum : UInt64\n"
        "deriving Repr\n"
        "\n"
        "end SynthPod\n";

    flow_pod_status_t st = flow_pod_parse_lean(lean_src, strlen(lean_src), &g_spec);
    if (st.code != FLOW_POD_OK) {
        fprintf(stderr, "FAIL: valid parse failed err=%u line=%u\n", (unsigned)st.code, st.line);
        return 1;
    }
    if (g_spec.struct_count != 2U) {
        fprintf(stderr, "FAIL: expected 2 structs, got %u\n", g_spec.struct_count);
        return 1;
    }
    if (g_spec.structs[0].byte_size != 32U || g_spec.structs[0].max_align != 8U ||
        g_spec.structs[0].field_count != 9U) {
        fprintf(stderr, "FAIL: SynthHeader layout mismatch\n");
        return 1;
    }
    if (g_spec.structs[1].byte_size != 48U || g_spec.structs[1].max_align != 8U ||
        g_spec.structs[1].field_count != 3U || g_spec.structs[1].fields[0].array_len != 8U ||
        g_spec.structs[1].fields[1].offset != 32U || g_spec.structs[1].fields[2].offset != 40U) {
        fprintf(stderr, "FAIL: SynthFrame layout mismatch\n");
        return 1;
    }
    if (g_spec.abi_hash == 0ULL || g_spec.abi_hash_lo != (uint32_t)g_spec.abi_hash ||
        g_spec.abi_hash_hi != (uint32_t)(g_spec.abi_hash >> 32U)) {
        fprintf(stderr, "FAIL: ABI hash split mismatch\n");
        return 1;
    }

#ifdef SYNTH_POD_ABI_HEADER
    if (g_spec.abi_hash != SYNTH_POD_ABI_HASH || g_spec.abi_hash_lo != SYNTH_POD_ABI_HASH_LO ||
        g_spec.abi_hash_hi != SYNTH_POD_ABI_HASH_HI) {
        fprintf(stderr, "FAIL: emitted C17 header ABI hash mismatch\n");
        return 1;
    }
    if (sizeof(synth_header_t) != SYNTH_HEADER_SIZE || sizeof(synth_frame_t) != SYNTH_FRAME_SIZE) {
        fprintf(stderr, "FAIL: emitted C17 struct sizes mismatch\n");
        return 1;
    }
#endif

    size_t c_len = flow_pod_emit_c17(&g_spec, "SYNTH_POD", g_emit_buf, sizeof(g_emit_buf));
    if (c_len == 0U || !strstr(g_emit_buf, "#define SYNTH_POD_ABI_HASH UINT64_C(0x") ||
        !strstr(g_emit_buf, "typedef struct {") || !strstr(g_emit_buf, "} synth_header_t;") ||
        !strstr(g_emit_buf, "} synth_frame_t;") || !strstr(g_emit_buf, "int32_t samples[8];") ||
        !strstr(g_emit_buf, "_Static_assert")) {
        fprintf(stderr, "FAIL: C17 emit content check failed\n");
        return 1;
    }

    size_t js_len = flow_pod_emit_js(&g_spec, "SYNTH_POD", g_emit_buf, sizeof(g_emit_buf));
    if (js_len == 0U || !strstr(g_emit_buf, "export const SYNTH_POD_ABI_HASH_LO = 0x") ||
        !strstr(g_emit_buf, "export const SYNTH_POD_ABI_HASH_HI = 0x") ||
        !strstr(g_emit_buf, "export const SYNTH_POD_ABI_HASH_HEX = \"0x") ||
        !strstr(g_emit_buf, "export const SYNTH_HEADER_SIZE = 32;") ||
        !strstr(g_emit_buf, "export const SYNTH_HEADER_OFFSETS = Object.freeze({") ||
        !strstr(g_emit_buf, "export function createSynthHeaderView(buffer, byteOffset = 0)") ||
        !strstr(g_emit_buf, "export function createSynthFrameView(buffer, byteOffset = 0)") ||
        !strstr(g_emit_buf, "get_samples(i)") || !strstr(g_emit_buf, "set_samples(i, v)") ||
        !strstr(g_emit_buf, "getBigUint64(16, true)")) {
        fprintf(stderr, "FAIL: JS emit content check failed\n");
        return 1;
    }

    size_t ts_len = flow_pod_emit_ts(&g_spec, "ROBO_WASM_ABI", g_emit_buf, sizeof(g_emit_buf));
    if (ts_len == 0U || !strstr(g_emit_buf, "export const ROBO_WASM_ABI_HASH_LO = 0x") ||
        strstr(g_emit_buf, "ROBO_WASM_ABI_ABI_HASH") != NULL ||
        !strstr(g_emit_buf, "export interface SynthHeaderView") ||
        !strstr(g_emit_buf, "ts_u64: bigint;") ||
        !strstr(g_emit_buf, "createSynthHeaderView(buffer: ArrayBufferLike, byteOffset = 0)")) {
        fprintf(stderr, "FAIL: TS emit or _ABI prefix normalization check failed\n");
        return 1;
    }

    /* Bounded-buffer overflow must return 0 cleanly */
    char tiny[32];
    if (flow_pod_emit_c17(&g_spec, "SYNTH_POD", tiny, sizeof(tiny)) != 0U ||
        flow_pod_emit_js(&g_spec, "SYNTH_POD", tiny, sizeof(tiny)) != 0U ||
        flow_pod_emit_ts(&g_spec, "SYNTH_POD", tiny, sizeof(tiny)) != 0U) {
        fprintf(stderr, "FAIL: overflow did not return 0\n");
        return 1;
    }

    /* Hash sensitivity: renaming one field must change abi_hash */
    const char *mut_src =
        "structure SynthHeader where\n"
        "  tag_u8 : UInt8\n"
        "  delta_i8 : Int8\n"
        "  flags_u16 : UInt16\n"
        "  bias_i16 : Int16\n"
        "  _pad0 : UInt16\n"
        "  seq_u32 : UInt32\n"
        "  val_i32_renamed : Int32\n"
        "  ts_u64 : UInt64\n"
        "  signed_i64 : Int64\n"
        "structure SynthFrame where\n"
        "  samples : Vector Int32 8\n"
        "  weights : Vector UInt16 4\n"
        "  checksum : UInt64\n";
    st = flow_pod_parse_lean(mut_src, strlen(mut_src), &g_spec2);
    if (st.code != FLOW_POD_OK || g_spec2.abi_hash == g_spec.abi_hash) {
        fprintf(stderr, "FAIL: ABI hash did not change on field rename\n");
        return 1;
    }
    return 0;
}

static int check_fail_closed_matrix(void) {
    int fails = 0;

    /* 1. Unaligned field (UInt8 at 0 followed by UInt32 at 1) */
    fails += expect_parse_err("unaligned_field",
                              "structure BadAlign where\n"
                              "  a : UInt8\n"
                              "  b : UInt32\n",
                              FLOW_POD_ERR_UNALIGNED_FIELD);

    /* 2. Implicit trailing padding (UInt64 at 0 + UInt32 at 8 => size 12, align 8) */
    fails += expect_parse_err("implicit_tail_pad",
                              "structure BadTail where\n"
                              "  a : UInt64\n"
                              "  b : UInt32\n",
                              FLOW_POD_ERR_IMPLICIT_TAIL_PAD);

    /* 3. Unsupported types: Nat, Int, String, Float, Bool, nested struct, Vector 0 */
    fails += expect_parse_err("type_nat", "structure T where\n  x : Nat\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("type_int", "structure T where\n  x : Int\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("type_string", "structure T where\n  x : String\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("type_float", "structure T where\n  x : Float\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("type_bool", "structure T where\n  x : Bool\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("type_nested",
                              "structure A where\n  x : UInt32\n"
                              "structure B where\n  a : A\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("vector_zero", "structure T where\n  v : Vector Int32 0\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("vector_nat", "structure T where\n  v : Vector Nat 4\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);
    fails += expect_parse_err("option_type", "structure T where\n  x : Option UInt32\n",
                              FLOW_POD_ERR_UNSUPPORTED_TYPE);

    /* 4. Duplicate field and duplicate struct names */
    fails += expect_parse_err("dup_field",
                              "structure DupF where\n"
                              "  x : UInt32\n"
                              "  x : UInt32\n",
                              FLOW_POD_ERR_DUPLICATE);
    fails += expect_parse_err("dup_struct",
                              "structure DupS where\n  x : UInt32\n"
                              "structure DupS where\n  y : UInt32\n",
                              FLOW_POD_ERR_DUPLICATE);

    /* 5. Empty struct and empty file */
    fails += expect_parse_err("empty_struct", "structure Empty where\n", FLOW_POD_ERR_EMPTY);
    fails += expect_parse_err("empty_file", "-- only comments\n\n", FLOW_POD_ERR_EMPTY);

    /* 6. Forbidden imports / non-POD top-level syntax / lowercase struct */
    fails += expect_parse_err("import_stmt", "import Init\nstructure A where\n  x : UInt32\n",
                              FLOW_POD_ERR_SYNTAX);
    fails += expect_parse_err("def_stmt", "def k : Nat := 1\n", FLOW_POD_ERR_SYNTAX);
    fails += expect_parse_err("bad_end_ns", "namespace A\nstructure X where\n  x : UInt32\nend B\n",
                              FLOW_POD_ERR_SYNTAX);
    fails += expect_parse_err("lower_struct", "structure lower where\n  x : UInt32\n",
                              FLOW_POD_ERR_IDENT);

    return fails;
}

int main(void) {
    if (check_valid_and_emit() != 0) {
        return 1;
    }
    if (check_fail_closed_matrix() != 0) {
        return 1;
    }
    printf("  [FLOW-POD] test_flow_pod PASS (valid parse, C17/JS/TS emit, fail-closed matrix)\n");
    return 0;
}
