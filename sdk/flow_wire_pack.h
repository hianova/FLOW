#ifndef FLOW_WIRE_PACK_H
#define FLOW_WIRE_PACK_H

#include "flow_ir_wire.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_WIRE_PACK — Freestanding Zero-Heap Canonical Varint & Sparse Arena Codec
 * ============================================================================
 * Decouples 64-byte hardware-aligned RAM representation from compact disk/wire
 * representation without losing bit-exactness, determinism, or Ring-0 purity:
 *   - "FIR2" magic/version constants & canonical ULEB128 varint primitives
 *   - "FLWA" Sparse 64-Byte Cell Arena wire format (delta idx + 2b/word tag)
 *
 * Zero heap, zero stdio, zero string.h, zero division, zero FPU/SIMD,
 * zero indirect calls (blr/br), zero jump tables, C17 & C++20 clean.
 * ============================================================================ */

#define FLOW_IR_PACK_MAGIC        UINT32_C(0x32524946) /* "FIR2" */
#define FLOW_IR_PACK_VERSION      UINT8_C(2)
#define FLOW_ARENA_PACK_MAGIC     UINT32_C(0x41574C46) /* "FLWA" */
#define FLOW_ARENA_PACK_VERSION   UINT32_C(1)
#define FLOW_ARENA_PACK_HDR_B     16U
#define FLOW_ARENA_PACK_CELL_B    64U
#define FLOW_ARENA_PACK_MAX_CELLS UINT32_C(65536)

/* --- Canonical ULEB128 & Byte Stream Primitives --- */

static inline bool flow_wire_put_u8(uint8_t *buf, size_t cap, size_t *pos, uint8_t v) {
    if (!buf || !pos || *pos >= cap) {
        return false;
    }
    buf[*pos] = v;
    *pos += 1U;
    return true;
}

static inline bool flow_wire_get_u8(const uint8_t *buf, size_t end, size_t *pos, uint8_t *out) {
    if (!buf || !pos || !out || *pos >= end) {
        return false;
    }
    *out = buf[*pos];
    *pos += 1U;
    return true;
}

static inline bool flow_wire_put_varu64(uint8_t *buf, size_t cap, size_t *pos, uint64_t v) {
    if (!buf || !pos) {
        return false;
    }
    size_t p = *pos;
    for (uint32_t i = 0U; i < 10U; ++i) {
        if (p >= cap) {
            return false;
        }
        uint8_t lo = (uint8_t)(v & UINT64_C(0x7F));
        v >>= 7U;
        if (v == UINT64_C(0)) {
            buf[p] = lo;
            *pos = p + 1U;
            return true;
        }
        buf[p] = (uint8_t)(lo | UINT8_C(0x80));
        p += 1U;
    }
    return false;
}

static inline bool flow_wire_get_varu64(const uint8_t *buf, size_t end, size_t *pos,
                                        uint64_t *out) {
    if (!buf || !pos || !out) {
        return false;
    }
    size_t p = *pos;
    uint64_t acc = UINT64_C(0);
    uint32_t shift = 0U;
    for (uint32_t i = 0U; i < 10U; ++i) {
        if (p >= end) {
            return false;
        }
        uint8_t b = buf[p];
        p += 1U;
        if (i == 9U) {
            /* 10th byte may carry only bit 63 (val == 1) in canonical ULEB128. */
            if (b != UINT8_C(1)) {
                return false;
            }
            acc |= UINT64_C(1) << 63U;
            *pos = p;
            *out = acc;
            return true;
        }
        uint64_t payload = (uint64_t)(b & UINT8_C(0x7F));
        /* Reject non-canonical trailing zero high byte when i > 0 and byte terminates. */
        if (i > 0U && b == UINT8_C(0)) {
            return false;
        }
        acc |= payload << shift;
        if ((b & UINT8_C(0x80)) == UINT8_C(0)) {
            *pos = p;
            *out = acc;
            return true;
        }
        shift += 7U;
    }
    return false;
}

static inline bool flow_wire_put_varu32(uint8_t *buf, size_t cap, size_t *pos, uint32_t v) {
    return flow_wire_put_varu64(buf, cap, pos, (uint64_t)v);
}

static inline bool flow_wire_get_varu32(const uint8_t *buf, size_t end, size_t *pos,
                                        uint32_t *out) {
    if (!out) {
        return false;
    }
    uint64_t v = UINT64_C(0);
    if (!flow_wire_get_varu64(buf, end, pos, &v) || v > (uint64_t)UINT32_MAX) {
        return false;
    }
    *out = (uint32_t)v;
    return true;
}

static inline bool flow_wire_put_u64_tagged(uint8_t *buf, size_t cap, size_t *pos, uint64_t v,
                                            uint32_t tag) {
    if (tag == 0U) {
        return true;
    }
    if (tag == 1U) {
        return flow_wire_put_u8(buf, cap, pos, (uint8_t)(v & UINT64_C(0xFF)));
    }
    if (tag == 2U) {
        if (*pos + 4U > cap) {
            return false;
        }
        flow_ir_wire_write_le32(buf + *pos, (uint32_t)(v & UINT64_C(0xFFFFFFFF)));
        *pos += 4U;
        return true;
    }
    if (*pos + 8U > cap) {
        return false;
    }
    flow_ir_wire_write_le64(buf + *pos, v);
    *pos += 8U;
    return true;
}

static inline bool flow_wire_get_u64_tagged(const uint8_t *buf, size_t end, size_t *pos,
                                            uint32_t tag, uint64_t *out) {
    if (!out) {
        return false;
    }
    if (tag == 0U) {
        *out = UINT64_C(0);
        return true;
    }
    if (tag == 1U) {
        uint8_t b = 0U;
        if (!flow_wire_get_u8(buf, end, pos, &b)) {
            return false;
        }
        *out = (uint64_t)b;
        return true;
    }
    if (tag == 2U) {
        if (*pos + 4U > end) {
            return false;
        }
        *out = (uint64_t)flow_ir_wire_read_le32(buf + *pos);
        *pos += 4U;
        return true;
    }
    if (*pos + 8U > end) {
        return false;
    }
    *out = flow_ir_wire_read_le64(buf + *pos);
    *pos += 8U;
    return true;
}

/* --- "FLWA" Sparse 64-Byte Cell Arena Wire Codec --- */

static inline size_t flow_arena_pack_max_bytes(uint32_t cell_count) {
    return (size_t)FLOW_ARENA_PACK_HDR_B + ((size_t)cell_count * 70U) + 8U;
}

static inline uint32_t flow_arena__word_tag(uint64_t v) {
    if (v == UINT64_C(0)) {
        return 0U;
    }
    if (v <= UINT64_C(0xFF)) {
        return 1U;
    }
    if (v <= UINT64_C(0xFFFFFFFF)) {
        return 2U;
    }
    return 3U;
}

static inline bool flow_arena_pack_bytes(const uint8_t *raw_arena, size_t raw_len, uint8_t *out,
                                         size_t out_cap, size_t *out_len) {
    if (!raw_arena || !out || !out_len) {
        return false;
    }
    if (raw_len < (size_t)FLOW_ARENA_PACK_CELL_B || (raw_len & 63U) != 0U) {
        return false;
    }
    size_t cell_count_sz = raw_len >> 6U;
    if (cell_count_sz > (size_t)FLOW_ARENA_PACK_MAX_CELLS) {
        return false;
    }
    uint32_t cell_count = (uint32_t)cell_count_sz;
    if (out_cap < (size_t)FLOW_ARENA_PACK_HDR_B + 8U) {
        return false;
    }

    size_t body_cap = out_cap - 8U;
    flow_ir_wire_write_le32(out + 0U, FLOW_ARENA_PACK_MAGIC);
    flow_ir_wire_write_le32(out + 4U, FLOW_ARENA_PACK_VERSION);
    flow_ir_wire_write_le32(out + 8U, cell_count);
    flow_ir_wire_write_le32(out + 12U, 0U);

    size_t pos = (size_t)FLOW_ARENA_PACK_HDR_B;
    uint32_t nz_cells = 0U;
    uint32_t next_expected_idx = 0U;

    for (uint32_t c = 0U; c < cell_count; ++c) {
        const uint8_t *cellp = raw_arena + ((size_t)c * (size_t)FLOW_ARENA_PACK_CELL_B);
        uint64_t words[8];
        uint32_t desc = 0U;
        for (uint32_t w = 0U; w < 8U; ++w) {
            words[w] = flow_ir_wire_read_le64(cellp + ((size_t)w * 8U));
            desc |= (flow_arena__word_tag(words[w]) << (w * 2U));
        }
        if (desc == 0U) {
            continue;
        }
        uint32_t delta = c - next_expected_idx;
        if (!flow_wire_put_varu32(out, body_cap, &pos, delta)) {
            return false;
        }
        if (pos + 2U > body_cap) {
            return false;
        }
        flow_ir_wire_write_le16(out + pos, (uint16_t)desc);
        pos += 2U;
        for (uint32_t w = 0U; w < 8U; ++w) {
            uint32_t tag = (desc >> (w * 2U)) & 3U;
            if (!flow_wire_put_u64_tagged(out, body_cap, &pos, words[w], tag)) {
                return false;
            }
        }
        next_expected_idx = c + 1U;
        nz_cells += 1U;
    }

    flow_ir_wire_write_le32(out + 12U, nz_cells);
    *out_len = flow_ir_wire_seal_trailer(out, pos);
    return true;
}

static inline bool flow_arena_unpack_bytes(const uint8_t *in, size_t in_len, uint8_t *raw_out,
                                           size_t raw_cap, size_t *raw_len_out) {
    if (!in || !raw_out || !raw_len_out) {
        return false;
    }
    if (in_len < (size_t)FLOW_ARENA_PACK_HDR_B + 8U) {
        return false;
    }
    if (flow_ir_wire_read_le32(in + 0U) != FLOW_ARENA_PACK_MAGIC ||
        flow_ir_wire_read_le32(in + 4U) != FLOW_ARENA_PACK_VERSION) {
        return false;
    }
    uint32_t cell_count = flow_ir_wire_read_le32(in + 8U);
    uint32_t nz_cells = flow_ir_wire_read_le32(in + 12U);
    if (cell_count == 0U || cell_count > FLOW_ARENA_PACK_MAX_CELLS || nz_cells > cell_count) {
        return false;
    }

    size_t body_len = in_len - 8U;
    if (flow_ir_wire_read_le64(in + body_len) != flow_ir_wire_fnv1a64(in, body_len)) {
        return false;
    }

    size_t raw_need = (size_t)cell_count * (size_t)FLOW_ARENA_PACK_CELL_B;
    if (raw_need > raw_cap) {
        return false;
    }
    flow_ir_wire_zero(raw_out, raw_need);

    size_t pos = (size_t)FLOW_ARENA_PACK_HDR_B;
    uint32_t next_min_idx = 0U;

    for (uint32_t r = 0U; r < nz_cells; ++r) {
        uint32_t delta = 0U;
        if (!flow_wire_get_varu32(in, body_len, &pos, &delta)) {
            return false;
        }
        if (delta > (cell_count - 1U) - next_min_idx) {
            return false;
        }
        uint32_t idx = next_min_idx + delta;
        if (pos + 2U > body_len) {
            return false;
        }
        uint32_t desc = (uint32_t)flow_ir_wire_read_le16(in + pos);
        pos += 2U;
        if (desc == 0U) {
            return false;
        }
        uint8_t *cellp = raw_out + ((size_t)idx * (size_t)FLOW_ARENA_PACK_CELL_B);
        for (uint32_t w = 0U; w < 8U; ++w) {
            uint32_t tag = (desc >> (w * 2U)) & 3U;
            uint64_t val = UINT64_C(0);
            if (!flow_wire_get_u64_tagged(in, body_len, &pos, tag, &val)) {
                return false;
            }
            if (val != UINT64_C(0)) {
                flow_ir_wire_write_le64(cellp + ((size_t)w * 8U), val);
            }
        }
        next_min_idx = idx + 1U;
    }

    if (pos != body_len) {
        return false;
    }
    *raw_len_out = raw_need;
    return true;
}

static inline bool flow_arena_pack_cells(const uint64_t (*cells)[8], uint32_t cell_count,
                                         uint8_t *out, size_t out_cap, size_t *out_len) {
    if (!cells || cell_count == 0U || cell_count > FLOW_ARENA_PACK_MAX_CELLS) {
        return false;
    }
    return flow_arena_pack_bytes((const uint8_t *)cells,
                                 (size_t)cell_count * (size_t)FLOW_ARENA_PACK_CELL_B, out, out_cap,
                                 out_len);
}

static inline bool flow_arena_unpack_cells(const uint8_t *in, size_t in_len, uint64_t (*cells)[8],
                                           uint32_t cell_cap, uint32_t *cell_count_out) {
    if (!cells || !cell_count_out || cell_cap == 0U || cell_cap > FLOW_ARENA_PACK_MAX_CELLS) {
        return false;
    }
    size_t raw_len = 0U;
    if (!flow_arena_unpack_bytes(in, in_len, (uint8_t *)cells,
                                 (size_t)cell_cap * (size_t)FLOW_ARENA_PACK_CELL_B, &raw_len)) {
        return false;
    }
    *cell_count_out = (uint32_t)(raw_len >> 6U);
    return true;
}

/* ============================================================================
 * Compact Canonical 4-Invariant Record Codec (5B Magic+Ver + Varints + FNV64)
 * ============================================================================ */

#define FLOW_WIRE_REC4_HEADER_BYTES 5U
#define FLOW_WIRE_REC4_TAG_BYTES    8U
#define FLOW_WIRE_REC4_MIN_BYTES    20U
#define FLOW_WIRE_REC4_MAX_BYTES    80U

typedef struct {
    uint32_t kind;
    uint32_t preset_id;
    uint32_t status_flags;
    uint32_t pad;
    int64_t invariants[4];
    uint64_t tag;
} flow_wire_rec4_t;

static inline uint64_t flow_wire_zigzag_encode(int64_t v) {
    uint64_t uv = (uint64_t)v;
    uint64_t mask = (v < 0) ? ~UINT64_C(0) : UINT64_C(0);
    return (uv << 1U) ^ mask;
}

static inline int64_t flow_wire_zigzag_decode(uint64_t zz) {
    uint64_t mask = UINT64_C(0) - (zz & UINT64_C(1));
    return (int64_t)((zz >> 1U) ^ mask);
}

static inline bool flow_wire_rec4_encode(uint32_t magic, uint8_t version,
                                         const flow_wire_rec4_t *rec, uint8_t *out, size_t out_cap,
                                         size_t *out_len) {
    if (!rec || !out || !out_len) {
        return false;
    }
    if (out_cap < (size_t)FLOW_WIRE_REC4_HEADER_BYTES + (size_t)FLOW_WIRE_REC4_TAG_BYTES) {
        return false;
    }
    size_t body_cap = out_cap - (size_t)FLOW_WIRE_REC4_TAG_BYTES;
    flow_ir_wire_write_le32(out + 0U, magic);
    out[4] = version;
    size_t pos = (size_t)FLOW_WIRE_REC4_HEADER_BYTES;
    if (!flow_wire_put_varu64(out, body_cap, &pos, (uint64_t)rec->kind) ||
        !flow_wire_put_varu64(out, body_cap, &pos, (uint64_t)rec->preset_id) ||
        !flow_wire_put_varu64(out, body_cap, &pos, (uint64_t)rec->status_flags)) {
        return false;
    }
    for (size_t i = 0U; i < 4U; ++i) {
        if (!flow_wire_put_varu64(out, body_cap, &pos,
                                  flow_wire_zigzag_encode(rec->invariants[i]))) {
            return false;
        }
    }
    *out_len = flow_ir_wire_seal_trailer(out, pos);
    return true;
}

static inline uint64_t flow_wire_rec4_compute_tag(uint32_t magic, uint8_t version,
                                                  const flow_wire_rec4_t *rec) {
    uint8_t tmp[FLOW_WIRE_REC4_MAX_BYTES];
    size_t wlen = 0U;
    if (!flow_wire_rec4_encode(magic, version, rec, tmp, sizeof(tmp), &wlen) ||
        wlen < (size_t)FLOW_WIRE_REC4_TAG_BYTES) {
        return UINT64_C(0);
    }
    return flow_ir_wire_read_le64(tmp + (wlen - (size_t)FLOW_WIRE_REC4_TAG_BYTES));
}

static inline bool flow_wire_rec4_decode(uint32_t magic, uint8_t version, const uint8_t *in,
                                         size_t in_len, flow_wire_rec4_t *out) {
    if (!in || !out) {
        return false;
    }
    if (in_len < (size_t)FLOW_WIRE_REC4_MIN_BYTES) {
        return false;
    }
    if (flow_ir_wire_read_le32(in + 0U) != magic || in[4] != version) {
        return false;
    }
    if (in_len > (size_t)FLOW_WIRE_REC4_MAX_BYTES) {
        return false;
    }
    size_t body_len = in_len - (size_t)FLOW_WIRE_REC4_TAG_BYTES;
    uint64_t expected_tag = flow_ir_wire_fnv1a64(in, body_len);
    uint64_t got_tag = flow_ir_wire_read_le64(in + body_len);
    if (got_tag != expected_tag) {
        return false;
    }

    size_t pos = (size_t)FLOW_WIRE_REC4_HEADER_BYTES;
    uint64_t kind64 = UINT64_C(0);
    uint64_t id64 = UINT64_C(0);
    uint64_t flags64 = UINT64_C(0);
    if (!flow_wire_get_varu64(in, body_len, &pos, &kind64) || kind64 > (uint64_t)UINT32_MAX ||
        !flow_wire_get_varu64(in, body_len, &pos, &id64) || id64 > (uint64_t)UINT32_MAX ||
        !flow_wire_get_varu64(in, body_len, &pos, &flags64) || flags64 > (uint64_t)UINT32_MAX) {
        return false;
    }
    int64_t inv[4] = {0, 0, 0, 0};
    for (size_t i = 0U; i < 4U; ++i) {
        uint64_t zz = UINT64_C(0);
        if (!flow_wire_get_varu64(in, body_len, &pos, &zz)) {
            return false;
        }
        inv[i] = flow_wire_zigzag_decode(zz);
    }
    if (pos != body_len) {
        return false;
    }
    out->kind = (uint32_t)kind64;
    out->preset_id = (uint32_t)id64;
    out->status_flags = (uint32_t)flags64;
    out->pad = UINT32_C(0);
    for (size_t i = 0U; i < 4U; ++i) {
        out->invariants[i] = inv[i];
    }
    out->tag = got_tag;
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_WIRE_PACK_H */
