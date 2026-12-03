#ifndef FLOW_DATA_ENVELOPE_H
#define FLOW_DATA_ENVELOPE_H

#include "flow_wire_pack.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_DATA_ENVELOPE — Freestanding Packed Binary Data Envelope ("FLWA")
 * ============================================================================
 * Shared packed binary wire interface (`FLOW_ARENA_PACK_MAGIC` = 0x41574C46,
 * "FLWA") for causal data snapshots across FLOW & fleet ingest pipelines.
 *
 * Layout (40 bytes little-endian, matching Python struct "<IHHQQIIII"):
 *   [0..4)   magic         = FLOW_DATA_ENV_MAGIC (FLOW_ARENA_PACK_MAGIC, "FLWA")
 *   [4..6)   version       = FLOW_DATA_ENV_VERSION (1)
 *   [6..8)   flags         = user/codec flags
 *   [8..16)  schema_hash   = 64-bit schema identity hash
 *   [16..24) as_of_utc     = UTC epoch timestamp (seconds)
 *   [24..28) record_size   = bytes per record
 *   [28..32) record_count  = number of records
 *   [32..36) payload_bytes = record_count * record_size (overflow-checked)
 *   [36..40) crc32         = IEEE 802.3 CRC-32 over payload[0..payload_bytes)
 *
 * Zero heap, zero stdio, zero string.h, zero division, zero FPU/SIMD,
 * zero indirect calls (blr/br), zero jump tables, C17 & C++20 clean.
 * ============================================================================ */

#define FLOW_DATA_ENV_MAGIC     FLOW_ARENA_PACK_MAGIC /* 0x41574C46U ("FLWA") */
#define FLOW_DATA_ENV_VERSION   UINT16_C(1)
#define FLOW_DATA_ENV_HDR_BYTES 40U

#ifdef __cplusplus
#define FLOW_DATA_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#else
#define FLOW_DATA_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#endif

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint16_t version;
    uint16_t flags;
    uint64_t schema_hash;
    uint64_t as_of_utc;
    uint32_t record_size;
    uint32_t record_count;
    uint32_t payload_bytes;
    uint32_t crc32;
} flow_data_env_hdr_t;

FLOW_DATA_STATIC_ASSERT(sizeof(flow_data_env_hdr_t) == 40U, "flow_data_env_hdr_t must be 40 bytes");

static inline uint32_t flow_data_env_crc32(const uint8_t *buf, size_t len) {
    if (len == 0U || !buf) {
        return UINT32_C(0);
    }
    uint32_t crc = UINT32_C(0xFFFFFFFF);
    for (size_t i = 0U; i < len; ++i) {
        crc ^= (uint32_t)buf[i];
        for (uint32_t b = 0U; b < 8U; ++b) {
            uint32_t mask = UINT32_C(0) - (crc & UINT32_C(1));
            crc = (crc >> 1U) ^ (UINT32_C(0xEDB88320) & mask);
        }
    }
    return ~crc;
}

static inline bool flow_data_env_init_hdr(flow_data_env_hdr_t *hdr, uint64_t schema_hash,
                                          uint64_t as_of_utc, uint32_t record_size,
                                          uint32_t record_count, uint32_t payload_bytes,
                                          uint16_t flags, const uint8_t *payload) {
    if (!hdr) {
        return false;
    }
    uint64_t expected_bytes = (uint64_t)record_count * (uint64_t)record_size;
    if (expected_bytes != (uint64_t)payload_bytes) {
        return false;
    }
    if (payload_bytes > UINT32_C(0) && !payload) {
        return false;
    }
    uint32_t crc = flow_data_env_crc32(payload, (size_t)payload_bytes);
    uint8_t *raw = (uint8_t *)hdr;
    flow_ir_wire_write_le32(raw + 0U, FLOW_DATA_ENV_MAGIC);
    flow_ir_wire_write_le16(raw + 4U, FLOW_DATA_ENV_VERSION);
    flow_ir_wire_write_le16(raw + 6U, flags);
    flow_ir_wire_write_le64(raw + 8U, schema_hash);
    flow_ir_wire_write_le64(raw + 16U, as_of_utc);
    flow_ir_wire_write_le32(raw + 24U, record_size);
    flow_ir_wire_write_le32(raw + 28U, record_count);
    flow_ir_wire_write_le32(raw + 32U, payload_bytes);
    flow_ir_wire_write_le32(raw + 36U, crc);
    return true;
}

static inline bool flow_data_env_validate(const uint8_t *buf, size_t total_len,
                                          uint64_t expected_schema_hash,
                                          const flow_data_env_hdr_t **out_hdr,
                                          const uint8_t **out_payload) {
    if (!buf || total_len < (size_t)FLOW_DATA_ENV_HDR_BYTES) {
        return false;
    }
    uint32_t magic = flow_ir_wire_read_le32(buf + 0U);
    uint16_t version = flow_ir_wire_read_le16(buf + 4U);
    uint64_t schema_hash = flow_ir_wire_read_le64(buf + 8U);
    uint32_t record_size = flow_ir_wire_read_le32(buf + 24U);
    uint32_t record_count = flow_ir_wire_read_le32(buf + 28U);
    uint32_t payload_bytes = flow_ir_wire_read_le32(buf + 32U);
    uint32_t crc32 = flow_ir_wire_read_le32(buf + 36U);

    if (magic != FLOW_DATA_ENV_MAGIC || version != FLOW_DATA_ENV_VERSION) {
        return false;
    }
    if (expected_schema_hash != UINT64_C(0) && schema_hash != expected_schema_hash) {
        return false;
    }
    uint64_t expected_bytes = (uint64_t)record_count * (uint64_t)record_size;
    if (expected_bytes != (uint64_t)payload_bytes) {
        return false;
    }
    if (total_len - (size_t)FLOW_DATA_ENV_HDR_BYTES != (size_t)payload_bytes) {
        return false;
    }
    const uint8_t *payload = buf + (size_t)FLOW_DATA_ENV_HDR_BYTES;
    if (flow_data_env_crc32(payload, (size_t)payload_bytes) != crc32) {
        return false;
    }
    if (out_hdr) {
        *out_hdr = (const flow_data_env_hdr_t *)buf;
    }
    if (out_payload) {
        *out_payload = payload;
    }
    return true;
}

static inline uint32_t flow_wire_pack_env64(const uint8_t *cells64,
                                            uint32_t cell_count,
                                            uint64_t schema_hash,
                                            uint64_t as_of_utc,
                                            uint8_t *out,
                                            uint32_t out_cap) {
    if (!cells64 || !out || cell_count == 0U || cell_count > FLOW_ARENA_PACK_MAX_CELLS) {
        return 0U;
    }
    uint64_t payload64 = (uint64_t)cell_count * (uint64_t)FLOW_ARENA_PACK_CELL_B;
    uint64_t total64 = (uint64_t)FLOW_DATA_ENV_HDR_BYTES + payload64;
    if (payload64 > (uint64_t)UINT32_MAX || total64 > (uint64_t)out_cap) {
        return 0U;
    }
    uint32_t payload_bytes = (uint32_t)payload64;
    flow_data_env_hdr_t hdr;
    if (!flow_data_env_init_hdr(&hdr, schema_hash, as_of_utc,
                                (uint32_t)FLOW_ARENA_PACK_CELL_B, cell_count,
                                payload_bytes, UINT16_C(0), cells64)) {
        return 0U;
    }
    const uint8_t *hdr_bytes = (const uint8_t *)&hdr;
    for (uint32_t i = 0U; i < (uint32_t)FLOW_DATA_ENV_HDR_BYTES; ++i) {
        out[i] = hdr_bytes[i];
    }
    uint8_t *dst = out + (uint32_t)FLOW_DATA_ENV_HDR_BYTES;
    for (uint32_t i = 0U; i < payload_bytes; ++i) {
        dst[i] = cells64[i];
    }
    return (uint32_t)total64;
}

static inline uint32_t flow_wire_unpack_env64(const uint8_t *in,
                                              uint32_t in_len,
                                              uint64_t expected_schema_hash,
                                              uint8_t *out_cells64,
                                              uint32_t max_cells,
                                              uint32_t *out_count,
                                              uint64_t *as_of_utc_out) {
    if (!in || !out_cells64 || !out_count || max_cells == 0U) {
        return 0U;
    }
    const flow_data_env_hdr_t *hdr = NULL;
    const uint8_t *payload = NULL;
    if (!flow_data_env_validate(in, (size_t)in_len, expected_schema_hash, &hdr, &payload) ||
        !hdr || !payload) {
        return 0U;
    }
    uint32_t record_size = flow_ir_wire_read_le32(in + 24U);
    uint32_t record_count = flow_ir_wire_read_le32(in + 28U);
    uint32_t payload_bytes = flow_ir_wire_read_le32(in + 32U);
    if (record_size != (uint32_t)FLOW_ARENA_PACK_CELL_B ||
        record_count == 0U || record_count > max_cells) {
        return 0U;
    }
    for (uint32_t i = 0U; i < payload_bytes; ++i) {
        out_cells64[i] = payload[i];
    }
    *out_count = record_count;
    if (as_of_utc_out) {
        *as_of_utc_out = flow_ir_wire_read_le64(in + 16U);
    }
    return 1U;
}

static inline uint32_t flow_wire_pack_sparse64(const uint8_t *cells64,
                                               uint32_t cell_count,
                                               uint8_t *out,
                                               uint32_t out_cap) {
    if (!cells64 || !out || cell_count == 0U || cell_count > FLOW_ARENA_PACK_MAX_CELLS) {
        return 0U;
    }
    size_t raw_len = (size_t)cell_count * (size_t)FLOW_ARENA_PACK_CELL_B;
    size_t out_len = 0U;
    if (!flow_arena_pack_bytes(cells64, raw_len, out, (size_t)out_cap, &out_len) ||
        out_len > (size_t)UINT32_MAX) {
        return 0U;
    }
    return (uint32_t)out_len;
}

static inline uint32_t flow_wire_unpack_sparse64(const uint8_t *in,
                                                 uint32_t in_len,
                                                 uint8_t *out_cells64,
                                                 uint32_t max_cells,
                                                 uint32_t *out_count) {
    if (!in || !out_cells64 || !out_count || max_cells == 0U ||
        max_cells > FLOW_ARENA_PACK_MAX_CELLS) {
        return 0U;
    }
    size_t raw_cap = (size_t)max_cells * (size_t)FLOW_ARENA_PACK_CELL_B;
    size_t raw_len = 0U;
    if (!flow_arena_unpack_bytes(in, (size_t)in_len, out_cells64, raw_cap, &raw_len)) {
        return 0U;
    }
    *out_count = (uint32_t)(raw_len >> 6U);
    return 1U;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_DATA_ENVELOPE_H */
