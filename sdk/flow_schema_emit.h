#ifndef FLOW_SCHEMA_EMIT_H
#define FLOW_SCHEMA_EMIT_H

#include "flow_schema.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    bool overflow;
} flow_schema_writer_t;

static inline void flow_schema_writer_init(flow_schema_writer_t *w, char *buf, size_t cap) {
    w->buf = buf;
    w->cap = cap;
    w->len = 0U;
    w->overflow = false;
    if (buf && cap > 0U) {
        buf[0] = '\0';
    }
}

static inline void flow_schema__putc(flow_schema_writer_t *w, char c) {
    if (w->overflow) {
        return;
    }
    if (w->len + 1U >= w->cap) {
        w->overflow = true;
        return;
    }
    w->buf[w->len++] = c;
    w->buf[w->len] = '\0';
}

static inline void flow_schema__puts(flow_schema_writer_t *w, const char *s) {
    if (!s) {
        return;
    }
    for (size_t i = 0U; s[i] != '\0'; i++) {
        flow_schema__putc(w, s[i]);
    }
}

static inline void flow_schema__puts_upper(flow_schema_writer_t *w, const char *s) {
    if (!s) {
        return;
    }
    for (size_t i = 0U; s[i] != '\0'; i++) {
        char c = s[i];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - ('a' - 'A'));
        }
        flow_schema__putc(w, c);
    }
}

static inline void flow_schema__put_u64_dec(flow_schema_writer_t *w, uint64_t v) {
    /* Power-of-10 subtraction loop avoids udiv/sdiv in freestanding Ring-0 code. */
    static const uint64_t pow10[20] = {10000000000000000000ULL,
                                       1000000000000000000ULL,
                                       100000000000000000ULL,
                                       10000000000000000ULL,
                                       1000000000000000ULL,
                                       100000000000000ULL,
                                       10000000000000ULL,
                                       1000000000000ULL,
                                       100000000000ULL,
                                       10000000000ULL,
                                       1000000000ULL,
                                       100000000ULL,
                                       10000000ULL,
                                       1000000ULL,
                                       100000ULL,
                                       10000ULL,
                                       1000ULL,
                                       100ULL,
                                       10ULL,
                                       1ULL};
    if (v == 0ULL) {
        flow_schema__putc(w, '0');
        return;
    }
    bool started = false;
    uint64_t rem = v;
    for (uint32_t i = 0U; i < 20U; i++) {
        uint64_t p = pow10[i];
        uint32_t d = 0U;
        while (rem >= p) {
            rem -= p;
            d++;
        }
        if (d > 0U || started) {
            flow_schema__putc(w, (char)('0' + d));
            started = true;
        }
    }
}

static inline void flow_schema__put_i64_dec(flow_schema_writer_t *w, int64_t v) {
    if (v < 0) {
        flow_schema__putc(w, '-');
        uint64_t mag = (v == INT64_MIN) ? 0x8000000000000000ULL : (uint64_t)(-v);
        flow_schema__put_u64_dec(w, mag);
    } else {
        flow_schema__put_u64_dec(w, (uint64_t)v);
    }
}

static inline void flow_schema__put_hex64(flow_schema_writer_t *w, uint64_t v) {
    static const char hex[] = "0123456789ABCDEF";
    flow_schema__puts(w, "0x");
    for (int32_t i = 60; i >= 0; i -= 4) {
        flow_schema__putc(w, hex[(v >> (uint32_t)i) & 0xFU]);
    }
}

static inline const char *flow_schema__c_type(flow_scalar_ty_t ty) {
    switch (ty) {
    case FLOW_SCALAR_U1:
    case FLOW_SCALAR_U8:
        return "uint8_t";
    case FLOW_SCALAR_I8:
        return "char";
    case FLOW_SCALAR_U16:
    case FLOW_SCALAR_F16_BITS:
        return "uint16_t";
    case FLOW_SCALAR_I16:
        return "int16_t";
    case FLOW_SCALAR_U32:
    case FLOW_SCALAR_F32_BITS:
        return "uint32_t";
    case FLOW_SCALAR_I32:
    case FLOW_SCALAR_Q16:
        return "int32_t";
    case FLOW_SCALAR_U64:
        return "uint64_t";
    case FLOW_SCALAR_I64:
        return "int64_t";
    }
    return "uint8_t";
}

static inline const char *flow_schema__lean_scalar(flow_scalar_ty_t ty) {
    switch (ty) {
    case FLOW_SCALAR_U1:
    case FLOW_SCALAR_U8:
        return ".u8";
    case FLOW_SCALAR_I8:
        return ".cchar";
    case FLOW_SCALAR_U16:
    case FLOW_SCALAR_F16_BITS:
        return ".u16";
    case FLOW_SCALAR_I16:
        return ".i16";
    case FLOW_SCALAR_U32:
    case FLOW_SCALAR_F32_BITS:
        return ".u32";
    case FLOW_SCALAR_I32:
    case FLOW_SCALAR_Q16:
        return ".i32";
    case FLOW_SCALAR_U64:
        return ".u64";
    case FLOW_SCALAR_I64:
        return ".i64";
    }
    return ".u8";
}

static inline uint64_t flow_schema__bitmask_width(uint32_t bw) {
    if (bw >= 64U) {
        return UINT64_MAX;
    }
    return (UINT64_C(1) << bw) - UINT64_C(1);
}

static inline void flow_schema__emit_byte_pack_lines(flow_schema_writer_t *w,
                                                     const flow_bit_slice_field_t *f, uint32_t idx,
                                                     bool has_idx) {
    uint32_t bw = flow_schema_scalar_bits(f->ty);
    uint32_t bit_pos = f->bit_offset + (idx * bw);
    uint32_t byte_pos = bit_pos >> 3U;
    uint32_t nbytes = bw >> 3U;
    flow_schema__puts(w, "  {\n    uint64_t v = ");
    if (f->ty == FLOW_SCALAR_I8 || f->ty == FLOW_SCALAR_I16 || f->ty == FLOW_SCALAR_I32 ||
        f->ty == FLOW_SCALAR_Q16 || f->ty == FLOW_SCALAR_I64) {
        const char *ut = (bw == 8U)    ? "uint8_t"
                         : (bw == 16U) ? "uint16_t"
                         : (bw == 32U) ? "uint32_t"
                                       : "uint64_t";
        flow_schema__puts(w, "(uint64_t)(");
        flow_schema__puts(w, ut);
        flow_schema__puts(w, ")s->");
    } else {
        flow_schema__puts(w, "(uint64_t)s->");
    }
    flow_schema__puts(w, f->name);
    if (has_idx) {
        flow_schema__putc(w, '[');
        flow_schema__put_u64_dec(w, idx);
        flow_schema__putc(w, ']');
    }
    flow_schema__puts(w, ";\n");
    for (uint32_t k = 0U; k < nbytes; k++) {
        flow_schema__puts(w, "    dst[");
        flow_schema__put_u64_dec(w, byte_pos + k);
        flow_schema__puts(w, "] = (uint8_t)((v >> ");
        flow_schema__put_u64_dec(w, k * 8U);
        flow_schema__puts(w, "U) & 0xFFU);\n");
    }
    flow_schema__puts(w, "  }\n");
}

static inline void flow_schema__emit_byte_unpack_lines(flow_schema_writer_t *w,
                                                       const flow_bit_slice_field_t *f,
                                                       uint32_t idx, bool has_idx) {
    uint32_t bw = flow_schema_scalar_bits(f->ty);
    uint32_t bit_pos = f->bit_offset + (idx * bw);
    uint32_t byte_pos = bit_pos >> 3U;
    uint32_t nbytes = bw >> 3U;
    flow_schema__puts(w, "  {\n    uint64_t u = ");
    for (uint32_t k = 0U; k < nbytes; k++) {
        if (k > 0U) {
            flow_schema__puts(w, " | ");
        }
        flow_schema__puts(w, "((uint64_t)src[");
        flow_schema__put_u64_dec(w, byte_pos + k);
        flow_schema__puts(w, "] << ");
        flow_schema__put_u64_dec(w, k * 8U);
        flow_schema__puts(w, "U)");
    }
    flow_schema__puts(w, ";\n    s->");
    flow_schema__puts(w, f->name);
    if (has_idx) {
        flow_schema__putc(w, '[');
        flow_schema__put_u64_dec(w, idx);
        flow_schema__putc(w, ']');
    }
    flow_schema__puts(w, " = ");
    if (f->ty == FLOW_SCALAR_I8) {
        flow_schema__puts(w, "flow_schema__u8_to_i8((uint8_t)u);\n");
    } else if (f->ty == FLOW_SCALAR_I16) {
        flow_schema__puts(w, "flow_schema__u16_to_i16((uint16_t)u);\n");
    } else if (f->ty == FLOW_SCALAR_I32 || f->ty == FLOW_SCALAR_Q16) {
        flow_schema__puts(w, "flow_schema__u32_to_i32((uint32_t)u);\n");
    } else if (f->ty == FLOW_SCALAR_I64) {
        flow_schema__puts(w, "flow_schema__u64_to_i64(u);\n");
    } else {
        flow_schema__putc(w, '(');
        flow_schema__puts(w, flow_schema__c_type(f->ty));
        flow_schema__puts(w, ")u;\n");
    }
    flow_schema__puts(w, "  }\n");
}

static inline void flow_schema__emit_word_pack_lines(flow_schema_writer_t *w,
                                                     const flow_bit_slice_field_t *f, uint32_t idx,
                                                     bool has_idx) {
    uint32_t bw = flow_schema_scalar_bits(f->ty);
    uint32_t bit_pos = f->bit_offset + (idx * bw);
    uint32_t lane = bit_pos >> 6U;
    uint32_t shift = bit_pos & 63U;
    flow_schema__puts(w, "  out_cell[");
    flow_schema__put_u64_dec(w, lane);
    flow_schema__puts(w, "] |= (");
    if (f->ty == FLOW_SCALAR_I8) {
        flow_schema__puts(w, "(uint64_t)(uint8_t)");
    } else if (f->ty == FLOW_SCALAR_I16) {
        flow_schema__puts(w, "(uint64_t)(uint16_t)");
    } else if (f->ty == FLOW_SCALAR_I32 || f->ty == FLOW_SCALAR_Q16) {
        flow_schema__puts(w, "(uint64_t)(uint32_t)");
    } else {
        flow_schema__puts(w, "(uint64_t)");
    }
    flow_schema__puts(w, "in->");
    flow_schema__puts(w, f->name);
    if (has_idx) {
        flow_schema__putc(w, '[');
        flow_schema__put_u64_dec(w, idx);
        flow_schema__putc(w, ']');
    }
    if (f->ty == FLOW_SCALAR_U1) {
        flow_schema__puts(w, " & UINT64_C(1))");
    } else {
        flow_schema__putc(w, ')');
    }
    if (shift > 0U) {
        flow_schema__puts(w, " << ");
        flow_schema__put_u64_dec(w, shift);
        flow_schema__putc(w, 'U');
    }
    flow_schema__puts(w, ";\n");
}

static inline void flow_schema__emit_word_unpack_lines(flow_schema_writer_t *w,
                                                       const flow_bit_slice_field_t *f,
                                                       uint32_t idx, bool has_idx) {
    uint32_t bw = flow_schema_scalar_bits(f->ty);
    uint32_t bit_pos = f->bit_offset + (idx * bw);
    uint32_t lane = bit_pos >> 6U;
    uint32_t shift = bit_pos & 63U;
    flow_schema__puts(w, "  out->");
    flow_schema__puts(w, f->name);
    if (has_idx) {
        flow_schema__putc(w, '[');
        flow_schema__put_u64_dec(w, idx);
        flow_schema__putc(w, ']');
    }
    flow_schema__puts(w, " = ");
    if (f->ty == FLOW_SCALAR_I8) {
        flow_schema__puts(w, "flow_schema__u8_to_cchar((uint8_t)((cell[");
    } else if (f->ty == FLOW_SCALAR_I16) {
        flow_schema__puts(w, "flow_schema__u16_to_i16((uint16_t)((cell[");
    } else if (f->ty == FLOW_SCALAR_I32 || f->ty == FLOW_SCALAR_Q16) {
        flow_schema__puts(w, "flow_schema__u32_to_i32((uint32_t)((cell[");
    } else if (f->ty == FLOW_SCALAR_I64) {
        flow_schema__puts(w, "flow_schema__u64_to_i64((cell[");
    } else {
        flow_schema__putc(w, '(');
        flow_schema__puts(w, flow_schema__c_type(f->ty));
        flow_schema__puts(w, ")((cell[");
    }
    flow_schema__put_u64_dec(w, lane);
    flow_schema__puts(w, "] >> ");
    flow_schema__put_u64_dec(w, shift);
    flow_schema__puts(w, "U)");
    if (bw < 64U) {
        flow_schema__puts(w, " & ");
        flow_schema__put_u64_dec(w, flow_schema__bitmask_width(bw));
        flow_schema__puts(w, "ULL");
    }
    if (f->ty == FLOW_SCALAR_I8 || f->ty == FLOW_SCALAR_I16 || f->ty == FLOW_SCALAR_I32 ||
        f->ty == FLOW_SCALAR_Q16) {
        flow_schema__puts(w, ")");
    }
    flow_schema__puts(w, ");\n");
}

static inline void flow_schema__emit_layout_c17(flow_schema_writer_t *w,
                                                const flow_arena_spec_t *arena,
                                                const flow_cell_layout_t *l) {
    flow_schema__puts(w, "typedef struct FLOW_SCHEMA_ALIGN64 {\n");
    if (l->field_count == 0U) {
        flow_schema__puts(w, "  uint8_t _reserved;\n");
    } else {
        for (uint32_t i = 0U; i < l->field_count; i++) {
            const flow_bit_slice_field_t *f = &l->fields[i];
            flow_schema__puts(w, "  ");
            flow_schema__puts(w, flow_schema__c_type(f->ty));
            flow_schema__putc(w, ' ');
            flow_schema__puts(w, f->name);
            if (f->count > 1U) {
                flow_schema__putc(w, '[');
                flow_schema__put_u64_dec(w, f->count);
                flow_schema__putc(w, ']');
            }
            flow_schema__puts(w, ";\n");
        }
    }
    flow_schema__puts(w, "} ");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w, ";\nFLOW_SCHEMA_STATIC_ASSERT64(");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w, ");\n\n");

    flow_schema__puts(w, "static inline void ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_pack(flow_cell out_cell, const ");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w,
                      " *in) {\n  for (size_t i = 0U; i < 8U; ++i) { out_cell[i] = UINT64_C(0); }\n"
                      "  if (!in) { return; }\n");
    for (uint32_t i = 0U; i < l->field_count; i++) {
        const flow_bit_slice_field_t *f = &l->fields[i];
        if (f->ty == FLOW_SCALAR_U8 && f->count >= 8U) {
            flow_schema__puts(w, "  for (size_t k = 0U; k < ");
            flow_schema__put_u64_dec(w, f->count);
            flow_schema__puts(w, "U; ++k) {\n    size_t bit = ");
            flow_schema__put_u64_dec(w, f->bit_offset);
            flow_schema__puts(w, "U + (k * 8U);\n    out_cell[bit >> 6U] |= ((uint64_t)in->");
            flow_schema__puts(w, f->name);
            flow_schema__puts(w, "[k]) << (bit & 63U);\n  }\n");
        } else {
            bool has_idx = (f->count > 1U);
            for (uint32_t k = 0U; k < f->count; k++) {
                flow_schema__emit_word_pack_lines(w, f, k, has_idx);
            }
        }
    }
    flow_schema__puts(w, "}\n\n");

    flow_schema__puts(w, "static inline void ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_unpack(const flow_cell cell, ");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w, " *out) {\n  if (!out) { return; }\n");
    for (uint32_t i = 0U; i < l->field_count; i++) {
        const flow_bit_slice_field_t *f = &l->fields[i];
        if (f->ty == FLOW_SCALAR_U8 && f->count >= 8U) {
            flow_schema__puts(w, "  for (size_t k = 0U; k < ");
            flow_schema__put_u64_dec(w, f->count);
            flow_schema__puts(w, "U; ++k) {\n    size_t bit = ");
            flow_schema__put_u64_dec(w, f->bit_offset);
            flow_schema__puts(w, "U + (k * 8U);\n    out->");
            flow_schema__puts(w, f->name);
            flow_schema__puts(w,
                              "[k] = (uint8_t)((cell[bit >> 6U] >> (bit & 63U)) & 255ULL);\n  }\n");
        } else {
            bool has_idx = (f->count > 1U);
            for (uint32_t k = 0U; k < f->count; k++) {
                flow_schema__emit_word_unpack_lines(w, f, k, has_idx);
            }
        }
    }
    flow_schema__puts(w, "}\n\n");

    flow_schema__puts(w, "static inline void ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_pack_bytes(uint8_t out_bytes[64], const ");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w, " *in) {\n  flow_cell tmp;\n  ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_pack(tmp, in);\n  flow_cell_to_bytes(tmp, out_bytes);\n}\n\n");

    flow_schema__puts(w, "static inline void ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_unpack_bytes(const uint8_t raw[64], ");
    flow_schema__puts(w, l->c_type_name);
    flow_schema__puts(w, " *out) {\n  flow_cell tmp;\n  flow_cell_from_bytes(tmp, raw);\n  ");
    flow_schema__puts(w, arena->c_prefix);
    flow_schema__putc(w, '_');
    flow_schema__puts(w, l->name);
    flow_schema__puts(w, "_unpack(tmp, out);\n}\n\n");
}

static inline flow_schema_err_t flow_schema_emit_arena_c17(const flow_arena_spec_t *arena,
                                                           char *buf, size_t cap, size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_arena_validate_fiber(arena);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_arena_hash(arena);

    flow_schema__puts(&w, "/* Generated by FLOW v10 freestanding schema compiler */\n");
    flow_schema__puts(&w, "#ifndef ");
    flow_schema__puts(&w, arena->header_guard);
    flow_schema__puts(&w, "\n#define ");
    flow_schema__puts(&w, arena->header_guard);
    flow_schema__puts(&w, "\n\n#include \"flow.h\"\n#include \"flow_schema_rt.h\"\n"
                          "#include <limits.h>\n#include <stdbool.h>\n"
                          "#include <stddef.h>\n#include <stdint.h>\n\n"
                          "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n");

    flow_schema__puts(&w, "#define ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_TOTAL_CELLS ");
    flow_schema__put_u64_dec(&w, arena->total_cells);
    flow_schema__puts(&w, "U\n#define ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_ARENA_BYTES ((size_t)");
    flow_schema__put_u64_dec(&w, arena->total_cells);
    flow_schema__puts(&w, "U * 64ULL)\n#define ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_SCHEMA_HASH UINT64_C(");
    flow_schema__put_hex64(&w, hash);
    flow_schema__puts(&w, ")\n\n");

    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        flow_schema__puts(&w, "#define ");
        flow_schema__puts_upper(&w, arena->c_prefix);
        flow_schema__puts(&w, "_SLOT_");
        flow_schema__puts_upper(&w, r->name);
        flow_schema__puts(&w, "_BASE ");
        flow_schema__put_u64_dec(&w, r->base_slot);
        flow_schema__puts(&w, "U\n#define ");
        flow_schema__puts_upper(&w, arena->c_prefix);
        flow_schema__puts(&w, "_SLOT_");
        flow_schema__puts_upper(&w, r->name);
        flow_schema__puts(&w, "_COUNT ");
        flow_schema__put_u64_dec(&w, r->count);
        flow_schema__puts(&w, "U\n");
        if (r->c_slot_macro[0] != '\0') {
            flow_schema__puts(&w, "#define ");
            flow_schema__puts(&w, r->c_slot_macro);
            flow_schema__putc(&w, ' ');
            flow_schema__put_u64_dec(&w, r->base_slot);
            flow_schema__puts(&w, "U\n");
        }
        if (r->c_count_macro[0] != '\0') {
            flow_schema__puts(&w, "#define ");
            flow_schema__puts(&w, r->c_count_macro);
            flow_schema__putc(&w, ' ');
            flow_schema__put_u64_dec(&w, r->count);
            flow_schema__puts(&w, "U\n");
        }
    }
    flow_schema__putc(&w, '\n');

    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        flow_schema__emit_layout_c17(&w, arena, &arena->layouts[i]);
    }

    flow_schema__puts(&w, "typedef union FLOW_SCHEMA_ALIGN64 {\n  uint8_t  bytes[64];\n"
                          "  uint32_t u32[16];\n  uint64_t u64[8];\n");
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        const char *um = (l->union_member[0] != '\0') ? l->union_member : l->name;
        flow_schema__puts(&w, "  ");
        flow_schema__puts(&w, l->c_type_name);
        flow_schema__putc(&w, ' ');
        flow_schema__puts(&w, um);
        flow_schema__puts(&w, ";\n");
    }
    flow_schema__puts(&w, "} ");
    flow_schema__puts(&w, arena->c_cell_union_name);
    flow_schema__puts(&w, ";\nFLOW_SCHEMA_STATIC_ASSERT64(");
    flow_schema__puts(&w, arena->c_cell_union_name);
    flow_schema__puts(&w, ");\n\n");

    flow_schema__puts(&w, "typedef struct FLOW_SCHEMA_ALIGN64 {\n");
    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        int32_t lid =
            (r->layout_name[0] != '\0') ? flow_schema_find_layout(arena, r->layout_name) : -1;
        flow_schema__puts(&w, "  ");
        if (lid >= 0) {
            flow_schema__puts(&w, arena->layouts[(uint32_t)lid].c_type_name);
            flow_schema__putc(&w, ' ');
            flow_schema__puts(&w, r->name);
            if (r->count > 1U) {
                flow_schema__putc(&w, '[');
                flow_schema__put_u64_dec(&w, r->count);
                flow_schema__putc(&w, ']');
            }
            flow_schema__puts(&w, ";\n");
        } else {
            flow_schema__puts(&w, "uint64_t ");
            flow_schema__puts(&w, r->name);
            flow_schema__putc(&w, '[');
            flow_schema__put_u64_dec(&w, r->count);
            flow_schema__puts(&w, "][8];\n");
        }
    }
    flow_schema__puts(&w, "} ");
    flow_schema__puts(&w, arena->c_arena_map_name);
    flow_schema__puts(&w, ";\nFLOW_SCHEMA_STATIC_ASSERT(sizeof(");
    flow_schema__puts(&w, arena->c_arena_map_name);
    flow_schema__puts(&w, ") == ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_ARENA_BYTES, \"arena map size mismatch\");\n\n");

    flow_schema__puts(&w, "typedef union FLOW_SCHEMA_ALIGN64 {\n  ");
    flow_schema__puts(&w, arena->c_cell_union_name);
    flow_schema__puts(&w, " cells[");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_TOTAL_CELLS];\n  ");
    flow_schema__puts(&w, arena->c_arena_map_name);
    flow_schema__puts(&w, " map;\n} ");
    flow_schema__puts(&w, arena->c_arena_union_name);
    flow_schema__puts(&w, ";\nFLOW_SCHEMA_STATIC_ASSERT(sizeof(");
    flow_schema__puts(&w, arena->c_arena_union_name);
    flow_schema__puts(&w, ") == ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_ARENA_BYTES, \"arena union size mismatch\");\n\n");

    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        flow_schema__puts(&w, "FLOW_SCHEMA_STATIC_ASSERT(offsetof(");
        flow_schema__puts(&w, arena->c_arena_map_name);
        flow_schema__puts(&w, ", ");
        flow_schema__puts(&w, r->name);
        flow_schema__puts(&w, ") == ");
        flow_schema__put_u64_dec(&w, (uint64_t)r->base_slot * 64ULL);
        flow_schema__puts(&w, "U, \"slot alignment\");\n");
    }
    flow_schema__puts(&w, "\n#ifdef __cplusplus\n}\n#endif\n\n#endif /* ");
    flow_schema__puts(&w, arena->header_guard);
    flow_schema__puts(&w, " */\n");

    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_spec_c17(const flow_bundle_spec_t *spec, char *buf,
                                                          size_t cap, size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_spec_validate_fiber(spec);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_spec_hash(spec);
    uint64_t chart_count = 1ULL << spec->k_exp;
    uint64_t bundle_bytes = (1ULL + chart_count) * 64ULL;

    flow_schema__puts(&w, "/* Generated by FLOW v10 freestanding spec compiler */\n");
    flow_schema__puts(&w, "#ifndef ");
    flow_schema__puts(&w, spec->header_guard);
    flow_schema__puts(&w, "\n#define ");
    flow_schema__puts(&w, spec->header_guard);
    flow_schema__puts(&w, "\n\n#include \"flow.h\"\n#include <stdbool.h>\n"
                          "#include <stddef.h>\n#include <stdint.h>\n\n"
                          "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n");

    flow_schema__puts(&w, "#define ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_K_EXP ");
    flow_schema__put_u64_dec(&w, spec->k_exp);
    flow_schema__puts(&w, "U\n#define ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_CHART_COUNT ");
    flow_schema__put_u64_dec(&w, chart_count);
    flow_schema__puts(&w, "U\n#define ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_BUNDLE_BYTES ");
    flow_schema__put_u64_dec(&w, bundle_bytes);
    flow_schema__puts(&w, "U\n#define ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_TAG_CHART ");
    flow_schema__put_u64_dec(&w, spec->tag_chart);
    flow_schema__puts(&w, "U\n#define ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_SCHEMA_HASH UINT64_C(");
    flow_schema__put_hex64(&w, hash);
    flow_schema__puts(&w, ")\n\n");

    flow_schema__puts(&w, "typedef struct {\n");
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        flow_schema__puts(&w, "  int64_t ");
        flow_schema__puts(&w, spec->fields[i].name);
        flow_schema__puts(&w, ";\n");
    }
    flow_schema__puts(&w, "} ");
    flow_schema__puts(&w, spec->c_prefix);
    flow_schema__puts(&w, "_t;\n\nstatic inline bool ");
    flow_schema__puts(&w, spec->c_prefix);
    flow_schema__puts(&w, "_unpack(const flow_cell *arena, size_t chart_count, ");
    flow_schema__puts(&w, spec->c_prefix);
    flow_schema__puts(&w, "_t *out) {\n  if (!arena || !out || chart_count < ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_CHART_COUNT) { return false; }\n  if (arena[");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_TAG_CHART][7] != ");
    flow_schema__puts_upper(&w, spec->c_prefix);
    flow_schema__puts(&w, "_SCHEMA_HASH) { return false; }\n");
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        const flow_spec_field_t *f = &spec->fields[i];
        flow_schema__puts(&w, "  out->");
        flow_schema__puts(&w, f->name);
        flow_schema__puts(&w, " = (int64_t)arena[");
        flow_schema__put_u64_dec(&w, f->chart_slot);
        flow_schema__puts(&w, "U][");
        flow_schema__put_u64_dec(&w, f->lane);
        flow_schema__puts(&w, "U];\n  if (out->");
        flow_schema__puts(&w, f->name);
        flow_schema__puts(&w, " < INT64_C(");
        flow_schema__put_i64_dec(&w, f->min_val);
        flow_schema__puts(&w, ") || out->");
        flow_schema__puts(&w, f->name);
        flow_schema__puts(&w, " > INT64_C(");
        flow_schema__put_i64_dec(&w, f->max_val);
        flow_schema__puts(&w, ")) { return false; }\n");
    }
    flow_schema__puts(&w, "  return true;\n}\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif /* ");
    flow_schema__puts(&w, spec->header_guard);
    flow_schema__puts(&w, " */\n");

    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_arena_wgsl(const flow_arena_spec_t *arena,
                                                            char *buf, size_t cap,
                                                            size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_arena_validate_fiber(arena);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    flow_schema__puts(&w, "// Generated by FLOW v10 freestanding schema compiler (WGSL 32-bit)\n");
    flow_schema__puts(&w, "const ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(&w, "_TOTAL_CELLS: u32 = ");
    flow_schema__put_u64_dec(&w, arena->total_cells);
    flow_schema__puts(&w, "u;\nconst ");
    flow_schema__puts_upper(&w, arena->c_prefix);
    flow_schema__puts(
        &w, "_CELL_WORDS: u32 = 16u;\n\nstruct FlowCell32 {\n  w: array<u32, 16>,\n};\n\n");

    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        flow_schema__puts(&w, "const ");
        flow_schema__puts_upper(&w, arena->c_prefix);
        flow_schema__puts(&w, "_SLOT_");
        flow_schema__puts_upper(&w, r->name);
        flow_schema__puts(&w, "_BASE: u32 = ");
        flow_schema__put_u64_dec(&w, r->base_slot);
        flow_schema__puts(&w, "u;\nconst ");
        flow_schema__puts_upper(&w, arena->c_prefix);
        flow_schema__puts(&w, "_SLOT_");
        flow_schema__puts_upper(&w, r->name);
        flow_schema__puts(&w, "_COUNT: u32 = ");
        flow_schema__put_u64_dec(&w, r->count);
        flow_schema__puts(&w, "u;\n");
    }

    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        for (uint32_t j = 0U; j < l->field_count; j++) {
            const flow_bit_slice_field_t *f = &l->fields[j];
            uint32_t bw = flow_schema_scalar_bits(f->ty);
            if (bw == 64U) {
                continue;
            }
            uint32_t word_idx = f->bit_offset >> 5U;
            uint32_t bit_in_word = f->bit_offset & 31U;
            flow_schema__puts(&w, "\nfn ");
            flow_schema__puts(&w, arena->c_prefix);
            flow_schema__putc(&w, '_');
            flow_schema__puts(&w, l->name);
            flow_schema__puts(&w, "_read_");
            flow_schema__puts(&w, f->name);
            flow_schema__puts(&w, "(c: FlowCell32");
            if (f->count > 1U) {
                flow_schema__puts(&w, ", idx: u32");
            }
            flow_schema__puts(&w, ") -> u32 {\n");
            if (f->count > 1U) {
                flow_schema__puts(&w, "  let b: u32 = ");
                flow_schema__put_u64_dec(&w, f->bit_offset);
                flow_schema__puts(&w, "u + idx * ");
                flow_schema__put_u64_dec(&w, bw);
                flow_schema__puts(
                    &w,
                    "u;\n  let wi: u32 = b >> 5u;\n  let sh: u32 = b & 31u;\n  return (c.w[wi] >> sh) & ");
                flow_schema__put_u64_dec(&w, flow_schema__bitmask_width(bw));
                flow_schema__puts(&w, "u;\n}\n");
            } else {
                flow_schema__puts(&w, "  return (c.w[");
                flow_schema__put_u64_dec(&w, word_idx);
                flow_schema__puts(&w, "u] >> ");
                flow_schema__put_u64_dec(&w, bit_in_word);
                flow_schema__puts(&w, "u) & ");
                flow_schema__put_u64_dec(&w, flow_schema__bitmask_width(bw));
                flow_schema__puts(&w, "u;\n}\n");
            }
        }
    }
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_arena_smt2(const flow_arena_spec_t *arena,
                                                            char *buf, size_t cap,
                                                            size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_arena_validate_fiber(arena);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    flow_schema__puts(&w, "; Generated by FLOW v10 SMT-LIB2 QF_LIA Arena Proof\n"
                          "(set-logic QF_LIA)\n");

    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        flow_schema__puts(&w, "(define-fun reg_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_base () Int ");
        flow_schema__put_u64_dec(&w, r->base_slot);
        flow_schema__puts(&w, ")\n(define-fun reg_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_end () Int ");
        flow_schema__put_u64_dec(&w, (uint64_t)r->base_slot + (uint64_t)r->count);
        flow_schema__puts(&w, ")\n");
    }
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        for (uint32_t j = 0U; j < l->field_count; j++) {
            const flow_bit_slice_field_t *f = &l->fields[j];
            uint32_t end_bit = f->bit_offset + (flow_schema_scalar_bits(f->ty) * f->count);
            flow_schema__puts(&w, "(define-fun f_");
            flow_schema__put_u64_dec(&w, i);
            flow_schema__putc(&w, '_');
            flow_schema__put_u64_dec(&w, j);
            flow_schema__puts(&w, "_lo () Int ");
            flow_schema__put_u64_dec(&w, f->bit_offset);
            flow_schema__puts(&w, ")\n(define-fun f_");
            flow_schema__put_u64_dec(&w, i);
            flow_schema__putc(&w, '_');
            flow_schema__put_u64_dec(&w, j);
            flow_schema__puts(&w, "_hi () Int ");
            flow_schema__put_u64_dec(&w, end_bit);
            flow_schema__puts(&w, ")\n");
        }
    }

    flow_schema__puts(&w, "(assert (not (and true");
    for (uint32_t i = 0U; i < arena->region_count; i++) {
        flow_schema__puts(&w, "\n  (< reg_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_base reg_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_end) (<= reg_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_end ");
        flow_schema__put_u64_dec(&w, arena->total_cells);
        flow_schema__putc(&w, ')');
        for (uint32_t j = 0U; j < i; j++) {
            flow_schema__puts(&w, "\n  (or (<= reg_");
            flow_schema__put_u64_dec(&w, i);
            flow_schema__puts(&w, "_end reg_");
            flow_schema__put_u64_dec(&w, j);
            flow_schema__puts(&w, "_base) (<= reg_");
            flow_schema__put_u64_dec(&w, j);
            flow_schema__puts(&w, "_end reg_");
            flow_schema__put_u64_dec(&w, i);
            flow_schema__puts(&w, "_base))");
        }
    }
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        for (uint32_t j = 0U; j < l->field_count; j++) {
            flow_schema__puts(&w, "\n  (<= f_");
            flow_schema__put_u64_dec(&w, i);
            flow_schema__putc(&w, '_');
            flow_schema__put_u64_dec(&w, j);
            flow_schema__puts(&w, "_hi 512)");
            for (uint32_t k = 0U; k < j; k++) {
                flow_schema__puts(&w, "\n  (or (<= f_");
                flow_schema__put_u64_dec(&w, i);
                flow_schema__putc(&w, '_');
                flow_schema__put_u64_dec(&w, j);
                flow_schema__puts(&w, "_hi f_");
                flow_schema__put_u64_dec(&w, i);
                flow_schema__putc(&w, '_');
                flow_schema__put_u64_dec(&w, k);
                flow_schema__puts(&w, "_lo) (<= f_");
                flow_schema__put_u64_dec(&w, i);
                flow_schema__putc(&w, '_');
                flow_schema__put_u64_dec(&w, k);
                flow_schema__puts(&w, "_hi f_");
                flow_schema__put_u64_dec(&w, i);
                flow_schema__putc(&w, '_');
                flow_schema__put_u64_dec(&w, j);
                flow_schema__puts(&w, "_lo))");
            }
        }
    }
    flow_schema__puts(&w, ")))\n(check-sat)\n");
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_spec_smt2(const flow_bundle_spec_t *spec,
                                                           char *buf, size_t cap, size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_spec_validate_fiber(spec);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    flow_schema__puts(&w,
                      "; Generated by FLOW v10 SMT-LIB2 QF_LIA Spec Proof\n(set-logic QF_LIA)\n");
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        const flow_spec_field_t *f = &spec->fields[i];
        flow_schema__puts(&w, "(define-fun sf_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_min () Int ");
        flow_schema__put_i64_dec(&w, f->min_val);
        flow_schema__puts(&w, ")\n(define-fun sf_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_max () Int ");
        flow_schema__put_i64_dec(&w, f->max_val);
        flow_schema__puts(&w, ")\n");
    }
    flow_schema__puts(&w, "(assert (not (and true");
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        flow_schema__puts(&w, " (<= sf_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_min sf_");
        flow_schema__put_u64_dec(&w, i);
        flow_schema__puts(&w, "_max)");
    }
    flow_schema__puts(&w, ")))\n(check-sat)\n");
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_arena_lean(const flow_arena_spec_t *arena,
                                                            char *buf, size_t cap,
                                                            size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_arena_validate_fiber(arena);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_arena_hash(arena);
    flow_schema__puts(&w, "-- Generated by FLOW v10 opt-in Lean certificate emitter\n"
                          "import Flow.Schema\n\nnamespace FlowGeneratedSchema\n\n"
                          "def generatedArena : Flow.Schema.ArenaSpec := {\n  headerGuard := \"");
    flow_schema__puts(&w, arena->header_guard);
    flow_schema__puts(&w, "\"\n  cPrefix := \"");
    flow_schema__puts(&w, arena->c_prefix);
    flow_schema__puts(&w, "\"\n  cCellUnionName := \"");
    flow_schema__puts(&w, arena->c_cell_union_name);
    flow_schema__puts(&w, "\"\n  cArenaMapName := \"");
    flow_schema__puts(&w, arena->c_arena_map_name);
    flow_schema__puts(&w, "\"\n  cArenaUnionName := \"");
    flow_schema__puts(&w, arena->c_arena_union_name);
    flow_schema__puts(&w, "\"\n  totalCells := ");
    flow_schema__put_u64_dec(&w, arena->total_cells);
    flow_schema__puts(&w, "\n  layouts := [\n");

    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        const char *um = (l->union_member[0] != '\0') ? l->union_member : l->name;
        flow_schema__puts(&w, "    { name := \"");
        flow_schema__puts(&w, l->name);
        flow_schema__puts(&w, "\", cTypeName := \"");
        flow_schema__puts(&w, l->c_type_name);
        flow_schema__puts(&w, "\", unionMember := \"");
        flow_schema__puts(&w, um);
        flow_schema__puts(&w, "\", fields := [\n");
        for (uint32_t j = 0U; j < l->field_count; j++) {
            const flow_bit_slice_field_t *f = &l->fields[j];
            flow_schema__puts(&w, "      { name := \"");
            flow_schema__puts(&w, f->name);
            flow_schema__puts(&w, "\", bitOffset := ");
            flow_schema__put_u64_dec(&w, f->bit_offset);
            flow_schema__puts(&w, ", ty := ");
            flow_schema__puts(&w, flow_schema__lean_scalar(f->ty));
            flow_schema__puts(&w, ", count := ");
            flow_schema__put_u64_dec(&w, f->count);
            flow_schema__puts(&w, (j + 1U < l->field_count) ? " },\n" : " }\n");
        }
        flow_schema__puts(&w, (i + 1U < arena->layout_count) ? "    ] },\n" : "    ] }\n");
    }

    flow_schema__puts(&w, "  ]\n  regions := [\n");
    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        int32_t lid =
            (r->layout_name[0] != '\0') ? flow_schema_find_layout(arena, r->layout_name) : -1;
        flow_schema__puts(&w, "    { name := \"");
        flow_schema__puts(&w, r->name);
        flow_schema__puts(&w, "\", baseSlot := ");
        flow_schema__put_u64_dec(&w, r->base_slot);
        flow_schema__puts(&w, ", count := ");
        flow_schema__put_u64_dec(&w, r->count);
        if (r->c_slot_macro[0] != '\0') {
            flow_schema__puts(&w, ", cSlotMacro := \"");
            flow_schema__puts(&w, r->c_slot_macro);
            flow_schema__putc(&w, '"');
        }
        if (r->c_count_macro[0] != '\0') {
            flow_schema__puts(&w, ", cCountMacro := \"");
            flow_schema__puts(&w, r->c_count_macro);
            flow_schema__putc(&w, '"');
        }
        flow_schema__puts(&w, ", mapDecl := \"");
        if (lid >= 0) {
            flow_schema__puts(&w, arena->layouts[(uint32_t)lid].c_type_name);
            flow_schema__putc(&w, ' ');
            flow_schema__puts(&w, r->name);
            if (r->count > 1U) {
                flow_schema__putc(&w, '[');
                flow_schema__put_u64_dec(&w, r->count);
                flow_schema__putc(&w, ']');
            }
            flow_schema__putc(&w, ';');
        } else {
            flow_schema__puts(&w, "uint64_t ");
            flow_schema__puts(&w, r->name);
            flow_schema__putc(&w, '[');
            flow_schema__put_u64_dec(&w, r->count);
            flow_schema__puts(&w, "][8];");
        }
        flow_schema__putc(&w, '"');
        flow_schema__puts(&w, (i + 1U < arena->region_count) ? " },\n" : " }\n");
    }

    flow_schema__puts(
        &w, "  ]\n}\n\ntheorem generatedArena_wf : generatedArena.wf = true := by decide\n"
            "#guard generatedArena.schemaHash == ");
    flow_schema__put_u64_dec(&w, hash);
    flow_schema__puts(&w, "\n\nend FlowGeneratedSchema\n");

    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_spec_lean(const flow_bundle_spec_t *spec,
                                                           char *buf, size_t cap, size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_spec_validate_fiber(spec);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_spec_hash(spec);

    flow_schema__puts(&w, "-- Generated by FLOW v10 opt-in Lean spec certificate\n"
                          "import Flow.Schema\n\nnamespace FlowGeneratedSpec\n\n"
                          "def generatedSpec : Flow.Schema.Spec := {\n  kExp := ");
    flow_schema__put_u64_dec(&w, spec->k_exp);
    flow_schema__puts(&w, "\n  tagChart := ");
    flow_schema__put_u64_dec(&w, spec->tag_chart);
    flow_schema__puts(&w, "\n  cPrefix := \"");
    flow_schema__puts(&w, spec->c_prefix);
    flow_schema__puts(&w, "\"\n  headerGuard := \"");
    flow_schema__puts(&w, spec->header_guard);
    flow_schema__puts(&w, "\"\n  fields := [\n");
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        const flow_spec_field_t *f = &spec->fields[i];
        flow_schema__puts(&w, "    { name := \"");
        flow_schema__puts(&w, f->name);
        flow_schema__puts(&w, "\", chartSlot := ");
        flow_schema__put_u64_dec(&w, f->chart_slot);
        flow_schema__puts(&w, ", lane := ");
        flow_schema__put_u64_dec(&w, f->lane);
        flow_schema__puts(&w, ", minVal := (");
        flow_schema__put_i64_dec(&w, f->min_val);
        flow_schema__puts(&w, "), maxVal := (");
        flow_schema__put_i64_dec(&w, f->max_val);
        flow_schema__puts(&w, (i + 1U < spec->field_count) ? ") },\n" : ") }\n");
    }
    flow_schema__puts(&w,
                      "  ]\n}\n\ntheorem generatedSpec_wf : generatedSpec.wf = true := by decide\n"
                      "#guard generatedSpec.schemaHash == ");
    flow_schema__put_u64_dec(&w, hash);
    flow_schema__puts(&w, "\n\nend FlowGeneratedSpec\n");
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline void flow_schema__put_contract_smt_pred(flow_schema_writer_t *w,
                                                      const flow_contract_pred_t *p) {
    const char *op = p->cmp_op;
    bool is_neq = false;
    if (flow_schema__streq(p->cmp_op, "==")) {
        op = "=";
    } else if (flow_schema__streq(p->cmp_op, "!=")) {
        op = "=";
        is_neq = true;
    }
    if (is_neq) {
        flow_schema__puts(w, "(not ");
    }
    flow_schema__putc(w, '(');
    flow_schema__puts(w, op);
    flow_schema__putc(w, ' ');
    flow_schema__puts(w, p->lhs);
    flow_schema__putc(w, ' ');
    if (p->has_arith) {
        flow_schema__putc(w, '(');
        flow_schema__puts(w, p->arith_op);
        flow_schema__putc(w, ' ');
        flow_schema__puts(w, p->rhs_a);
        flow_schema__putc(w, ' ');
        flow_schema__puts(w, p->rhs_b);
        flow_schema__putc(w, ')');
    } else {
        flow_schema__puts(w, p->rhs_a);
    }
    flow_schema__putc(w, ')');
    if (is_neq) {
        flow_schema__putc(w, ')');
    }
}

static inline flow_schema_err_t flow_schema_emit_contract_c17(const flow_contract_spec_t *c,
                                                              bool discharged, char *buf,
                                                              size_t cap, size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_contract_validate_fiber(c);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_contract_hash(c);

    flow_schema__puts(&w, "/* Generated by FLOW freestanding schema contract emitter */\n#ifndef FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_H\n#define FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_H\n\n#include <stdbool.h>\n#include <stdint.h>\n\n#define FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_HASH UINT64_C(");
    flow_schema__put_hex64(&w, hash);
    flow_schema__puts(&w, ")\n#define FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_MODE ");
    flow_schema__put_u64_dec(&w, (uint64_t)c->mode);
    flow_schema__puts(&w,
                      "U\n#ifdef __cplusplus\nstatic_assert(FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_MODE >= 2U, \"No-Ignore UB Safety Gate\");\n#else\n_Static_assert(FLOW_CONTRACT_");
    flow_schema__puts_upper(&w, c->name);
    flow_schema__puts(&w, "_MODE >= 2U, \"No-Ignore UB Safety Gate\");\n#endif\n\n");
    flow_schema__puts(&w,
                      "#if defined(__GNUC__) || defined(__clang__)\n__attribute__((unused))\n#endif\n"
                      "static inline bool flow_contract_");
    flow_schema__puts(&w, c->name);
    flow_schema__puts(&w, "_pre_holds(");
    for (uint32_t i = 0U; i < c->var_count; i++) {
        if (i > 0U) {
            flow_schema__puts(&w, ", ");
        }
        flow_schema__puts(&w, "int64_t ");
        flow_schema__puts(&w, c->vars[i].name);
    }
    flow_schema__puts(&w, ") {\n");
    if (discharged && c->mode == FLOW_CONTRACT_MODE_PROVED_STATIC) {
        for (uint32_t i = 0U; i < c->var_count; i++) {
            flow_schema__puts(&w, "    (void)");
            flow_schema__puts(&w, c->vars[i].name);
            flow_schema__puts(&w, ";\n");
        }
        flow_schema__puts(&w, "    return true;\n");
    } else {
        flow_schema__puts(&w, "    return true");
        for (uint32_t i = 0U; i < c->pred_count; i++) {
            const flow_contract_pred_t *p = &c->preds[i];
            if (p->kind == FLOW_CONTRACT_PRED_PRE) {
                flow_schema__puts(&w, " && (");
                flow_schema__puts(&w, p->lhs);
                flow_schema__putc(&w, ' ');
                flow_schema__puts(&w, p->cmp_op);
                flow_schema__putc(&w, ' ');
                if (p->has_arith) {
                    flow_schema__putc(&w, '(');
                    flow_schema__puts(&w, p->rhs_a);
                    flow_schema__putc(&w, ' ');
                    flow_schema__puts(&w, p->arith_op);
                    flow_schema__putc(&w, ' ');
                    flow_schema__puts(&w, p->rhs_b);
                    flow_schema__putc(&w, ')');
                } else {
                    flow_schema__puts(&w, p->rhs_a);
                }
                flow_schema__putc(&w, ')');
            }
        }
        flow_schema__puts(&w, ";\n");
    }
    flow_schema__puts(&w, "}\n\n#endif\n");
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_emit_contract_smt2(const flow_contract_spec_t *c,
                                                               char *buf, size_t cap,
                                                               size_t *out_len) {
    flow_schema_fiber_t vf = flow_schema_contract_validate_fiber(c);
    if (vf.code != FLOW_SCHEMA_OK) {
        return vf.code;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, buf, cap);
    uint64_t hash = flow_schema_contract_hash(c);

    flow_schema__puts(&w, "; Generated by FLOW QF_LIA contract verifier CONTRACT_HASH=");
    flow_schema__put_hex64(&w, hash);
    flow_schema__puts(&w, "\n(set-logic QF_LIA)\n");
    for (uint32_t i = 0U; i < c->var_count; i++) {
        flow_schema__puts(&w, "(declare-const ");
        flow_schema__puts(&w, c->vars[i].name);
        flow_schema__puts(&w, " Int)\n");
    }
    flow_schema__puts(&w, "(define-fun _bounds () Bool (and true");
    for (uint32_t i = 0U; i < c->var_count; i++) {
        flow_schema__puts(&w, " (<= ");
        flow_schema__put_i64_dec(&w, c->vars[i].min_val);
        flow_schema__putc(&w, ' ');
        flow_schema__puts(&w, c->vars[i].name);
        flow_schema__puts(&w, ") (<= ");
        flow_schema__puts(&w, c->vars[i].name);
        flow_schema__putc(&w, ' ');
        flow_schema__put_i64_dec(&w, c->vars[i].max_val);
        flow_schema__putc(&w, ')');
    }
    flow_schema__puts(&w, "))\n");

    for (uint32_t k = 0U; k < 3U; k++) {
        const char *fn = (k == 0U) ? "_pre" : ((k == 1U) ? "_post" : "_inv");
        flow_schema__puts(&w, "(define-fun ");
        flow_schema__puts(&w, fn);
        flow_schema__puts(&w, " () Bool (and true");
        for (uint32_t i = 0U; i < c->pred_count; i++) {
            if ((uint32_t)c->preds[i].kind == k) {
                flow_schema__putc(&w, ' ');
                flow_schema__put_contract_smt_pred(&w, &c->preds[i]);
            }
        }
        flow_schema__puts(&w, "))\n");
    }
    flow_schema__puts(&w, "\n; 1. Anti-vacuity: pre is satisfiable (expect SAT)\n"
                          "(push)\n(assert _bounds)\n(assert _pre)\n(check-sat)\n(pop)\n\n"
                          "; 2. Anti-triviality: not(pre) is satisfiable (expect SAT)\n"
                          "(push)\n(assert _bounds)\n(assert (not _pre))\n(check-sat)\n(pop)\n\n"
                          "; 3. Invariant closure: bounds & pre & post => inv (expect UNSAT)\n"
                          "(push)\n(assert _bounds)\n(assert _pre)\n(assert _post)\n"
                          "(assert (not _inv))\n(check-sat)\n(pop)\n");
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

static inline flow_schema_err_t flow_schema_fmt(const char *src, size_t src_len, char *dst,
                                                size_t dst_cap, size_t *out_len) {
    if (!src || !dst) {
        return FLOW_SCHEMA_ERR_NULL;
    }
    flow_schema_writer_t w;
    flow_schema_writer_init(&w, dst, dst_cap);
    size_t pos = 0U;
    bool emitted_any = false;
    bool pending_blank = false;

    while (pos < src_len) {
        size_t line_end = pos;
        while (line_end < src_len && src[line_end] != '\n') {
            line_end++;
        }
        size_t l = pos;
        size_t r = line_end;
        while (r > l && flow_schema__is_space(src[r - 1U])) {
            r--;
        }
        while (l < r && flow_schema__is_space(src[l])) {
            l++;
        }
        pos = (line_end < src_len) ? (line_end + 1U) : src_len;
        if (l == r) {
            if (emitted_any) {
                pending_blank = true;
            }
            continue;
        }
        if (pending_blank) {
            flow_schema__putc(&w, '\n');
            pending_blank = false;
        }
        if (src[l] == '#' || (src[l] == '-' && (l + 1U) < r && src[l + 1U] == '-')) {
            for (size_t i = l; i < r; i++) {
                flow_schema__putc(&w, src[i]);
            }
            flow_schema__putc(&w, '\n');
            emitted_any = true;
            continue;
        }
        size_t cmt = r;
        for (size_t i = l; i < r; i++) {
            if (src[i] == '#' || (src[i] == '-' && (i + 1U) < r && src[i + 1U] == '-')) {
                cmt = i;
                break;
            }
        }
        flow_schema_tok_t toks[12];
        uint32_t nt = flow_schema__tokenize_line(src + l, (uint32_t)(cmt - l), toks, 12U);
        if (nt > 0U) {
            bool top = flow_schema__streq_n(toks[0].ptr, toks[0].len, "arena") ||
                       flow_schema__streq_n(toks[0].ptr, toks[0].len, "spec") ||
                       flow_schema__streq_n(toks[0].ptr, toks[0].len, "layout") ||
                       flow_schema__streq_n(toks[0].ptr, toks[0].len, "region") ||
                       flow_schema__streq_n(toks[0].ptr, toks[0].len, "contract");
            if (!top) {
                flow_schema__puts(&w, "  ");
            }
            for (uint32_t ti = 0U; ti < nt; ti++) {
                if (ti > 0U) {
                    flow_schema__putc(&w, ' ');
                }
                for (uint32_t k = 0U; k < toks[ti].len; k++) {
                    flow_schema__putc(&w, toks[ti].ptr[k]);
                }
            }
            if (cmt < r) {
                flow_schema__putc(&w, ' ');
                for (size_t i = cmt; i < r; i++) {
                    flow_schema__putc(&w, src[i]);
                }
            }
            flow_schema__putc(&w, '\n');
            emitted_any = true;
        }
    }
    if (out_len) {
        *out_len = w.len;
    }
    return w.overflow ? FLOW_SCHEMA_ERR_OVERFLOW : FLOW_SCHEMA_OK;
}

#ifdef __cplusplus
}
#endif

#endif
