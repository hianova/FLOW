/* SPDX-License-Identifier: MIT */
#ifndef FLOW_ARENA_COMMON_H
#define FLOW_ARENA_COMMON_H

#include "flow.h"
#include "flow_schema_rt.h"

#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_ARENA_COMMON — Layer 0 Shared 64-Byte Arena Cell & Cert Primitives
 * ============================================================================
 * Consolidates shared 64-byte cell manipulation, byte-packing wrappers,
 * header prefix validation, and canonical certificate cell layouts across
 * generated `*_flow_arena.h` schemas. Zero libc, zero stdio, zero heap.
 * ============================================================================ */

typedef union FLOW_SCHEMA_ALIGN64 {
    uint8_t bytes[64];
    uint32_t u32[16];
    uint64_t u64[8];
} flow_arena_cell64_t;
FLOW_SCHEMA_STATIC_ASSERT64(flow_arena_cell64_t);

static inline void flow_arena_cell_zero(flow_cell out_cell) {
    if (!out_cell) {
        return;
    }
    for (size_t i = 0U; i < 8U; ++i) {
        out_cell[i] = UINT64_C(0);
    }
}

static inline void flow_arena_cell_copy(flow_cell dst, const flow_cell src) {
    if (!dst || !src) {
        return;
    }
    for (size_t i = 0U; i < 8U; ++i) {
        dst[i] = src[i];
    }
}

static inline bool flow_arena_cell_eq(const flow_cell a, const flow_cell b) {
    if (!a || !b) {
        return false;
    }
    uint64_t diff = UINT64_C(0);
    for (size_t i = 0U; i < 8U; ++i) {
        diff |= (a[i] ^ b[i]);
    }
    return diff == UINT64_C(0);
}

static inline void flow_arena_cells_zero(flow_cell *cells, size_t count) {
    if (!cells) {
        return;
    }
    for (size_t i = 0U; i < count; ++i) {
        flow_arena_cell_zero(cells[i]);
    }
}

static inline uint16_t flow_arena_cell_get_u16(const flow_cell cell, uint32_t word_idx,
                                               uint32_t shift) {
    return (uint16_t)((cell[word_idx] >> shift) & UINT64_C(0xFFFF));
}

static inline uint32_t flow_arena_cell_get_u32(const flow_cell cell, uint32_t word_idx,
                                               uint32_t shift) {
    return (uint32_t)((cell[word_idx] >> shift) & UINT64_C(0xFFFFFFFF));
}

static inline int32_t flow_arena_cell_get_i32(const flow_cell cell, uint32_t word_idx,
                                              uint32_t shift) {
    return flow_schema__u32_to_i32(flow_arena_cell_get_u32(cell, word_idx, shift));
}

static inline int64_t flow_arena_cell_get_i64(const flow_cell cell, uint32_t word_idx) {
    return flow_schema__u64_to_i64(cell[word_idx]);
}

static inline void flow_arena_cell_set_u16(flow_cell cell, uint32_t word_idx, uint32_t shift,
                                           uint16_t v) {
    uint64_t mask = UINT64_C(0xFFFF) << shift;
    cell[word_idx] = (cell[word_idx] & ~mask) | (((uint64_t)v) << shift);
}

static inline void flow_arena_cell_set_u32(flow_cell cell, uint32_t word_idx, uint32_t shift,
                                           uint32_t v) {
    uint64_t mask = UINT64_C(0xFFFFFFFF) << shift;
    cell[word_idx] = (cell[word_idx] & ~mask) | (((uint64_t)v) << shift);
}

static inline void flow_arena_cell_set_u8_span(flow_cell cell, size_t start_bit,
                                               const uint8_t *src, size_t count) {
    if (!cell || !src) {
        return;
    }
    for (size_t k = 0U; k < count; ++k) {
        size_t bit = start_bit + (k * 8U);
        cell[bit >> 6U] |= ((uint64_t)src[k]) << (bit & 63U);
    }
}

static inline void flow_arena_cell_get_u8_span(const flow_cell cell, size_t start_bit,
                                               uint8_t *dst, size_t count) {
    if (!cell || !dst) {
        return;
    }
    for (size_t k = 0U; k < count; ++k) {
        size_t bit = start_bit + (k * 8U);
        dst[k] = (uint8_t)((cell[bit >> 6U] >> (bit & 63U)) & UINT64_C(0xFF));
    }
}

/* Generates `<fn_prefix>_pack_bytes` and `<fn_prefix>_unpack_bytes` from
 * `<fn_prefix>_pack` and `<fn_prefix>_unpack`. */
#define FLOW_ARENA_DEFINE_BYTES_WRAPPERS(fn_prefix, struct_type)                             \
    static inline void fn_prefix##_pack_bytes(uint8_t out_bytes[64], const struct_type *in) { \
        flow_cell tmp;                                                                       \
        fn_prefix##_pack(tmp, in);                                                           \
        flow_cell_to_bytes(tmp, out_bytes);                                                  \
    }                                                                                        \
    static inline void fn_prefix##_unpack_bytes(const uint8_t raw[64], struct_type *out) {   \
        flow_cell tmp;                                                                       \
        flow_cell_from_bytes(tmp, raw);                                                      \
        fn_prefix##_unpack(tmp, out);                                                        \
    }

/* Canonical 64-byte header prefix shared by arena headers (magic, version, schema_hash). */
typedef struct FLOW_SCHEMA_ALIGN64 {
    uint32_t magic_u32;
    uint32_t version_u32;
    uint64_t schema_hash;
    uint64_t words[6];
} flow_arena_hdr_cell_t;
FLOW_SCHEMA_STATIC_ASSERT64(flow_arena_hdr_cell_t);

static inline bool flow_arena_hdr_check_prefix(const flow_cell cell, uint32_t expected_magic,
                                               uint32_t expected_version,
                                               uint64_t expected_schema_hash) {
    if (!cell) {
        return false;
    }
    uint32_t magic = flow_arena_cell_get_u32(cell, 0U, 0U);
    uint32_t ver = flow_arena_cell_get_u32(cell, 0U, 32U);
    uint64_t sh = cell[1];
    return (magic == expected_magic) && (ver == expected_version) && (sh == expected_schema_hash);
}

/* Canonical 64-byte certificate cell shared across arena schemas. */
typedef struct FLOW_SCHEMA_ALIGN64 {
    uint64_t schema_hash;
    uint64_t digest_words[4];
    uint32_t as_of_ts;
    uint32_t quote_ts;
    uint32_t verdict_code;
    uint32_t record_seq;
    uint64_t flags_magic;
} flow_arena_cert_cell_t;
FLOW_SCHEMA_STATIC_ASSERT64(flow_arena_cert_cell_t);

static inline void flow_arena_cert_cell_pack(flow_cell out_cell,
                                             const flow_arena_cert_cell_t *in) {
    flow_arena_cell_zero(out_cell);
    if (!in) {
        return;
    }
    out_cell[0] = in->schema_hash;
    out_cell[1] = in->digest_words[0];
    out_cell[2] = in->digest_words[1];
    out_cell[3] = in->digest_words[2];
    out_cell[4] = in->digest_words[3];
    out_cell[5] = ((uint64_t)in->as_of_ts) | (((uint64_t)in->quote_ts) << 32U);
    out_cell[6] = ((uint64_t)in->verdict_code) | (((uint64_t)in->record_seq) << 32U);
    out_cell[7] = in->flags_magic;
}

static inline void flow_arena_cert_cell_unpack(const flow_cell cell,
                                               flow_arena_cert_cell_t *out) {
    if (!out || !cell) {
        return;
    }
    out->schema_hash = cell[0];
    out->digest_words[0] = cell[1];
    out->digest_words[1] = cell[2];
    out->digest_words[2] = cell[3];
    out->digest_words[3] = cell[4];
    out->as_of_ts = flow_arena_cell_get_u32(cell, 5U, 0U);
    out->quote_ts = flow_arena_cell_get_u32(cell, 5U, 32U);
    out->verdict_code = flow_arena_cell_get_u32(cell, 6U, 0U);
    out->record_seq = flow_arena_cell_get_u32(cell, 6U, 32U);
    out->flags_magic = cell[7];
}

FLOW_ARENA_DEFINE_BYTES_WRAPPERS(flow_arena_cert_cell, flow_arena_cert_cell_t)

#ifdef __cplusplus
}
#endif

#endif /* FLOW_ARENA_COMMON_H */
