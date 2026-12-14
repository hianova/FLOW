/* SPDX-License-Identifier: MIT */
#ifndef FLOW_LEDGER_RING0_H
#define FLOW_LEDGER_RING0_H

#include "flow_sha256.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_LEDGER_RING0 — Freestanding Pure-GPR Anti-Replay Wire, WAL/Merkle & Cap-VM
 * ============================================================================
 * Zero libc, zero memcpy/memset, zero heap, zero floats/SIMD, zero udiv/sdiv,
 * zero blr/jump-tables. Suitable for -ffreestanding -mgeneral-regs-only.
 * ============================================================================ */

#define FLOW_VM_MAX_INSNS            256U
#define FLOW_VM_NUM_REGS             8U
#define FLOW_VM_MAX_CAPS             8U
#define FLOW_VM_MEM_WORDS            256U
#define FLOW_VM_LOG_CAP              64U
#define FLOW_VM_SNAP_CAP             16U

#define FLOW_CAP_R                   UINT32_C(1)
#define FLOW_CAP_W                   UINT32_C(2)
#define FLOW_CAP_X                   UINT32_C(4)
#define FLOW_CAP_G                   UINT32_C(8)

#define FLOW_OP_HALT                 0U
#define FLOW_OP_MOVI                 1U
#define FLOW_OP_ADD                  2U
#define FLOW_OP_SUB                  3U
#define FLOW_OP_XOR                  4U
#define FLOW_OP_AND                  5U
#define FLOW_OP_SHL                  6U
#define FLOW_OP_SHR                  7U
#define FLOW_OP_LOAD_CAP             8U
#define FLOW_OP_STORE_CAP            9U
#define FLOW_OP_ATTENUATE            10U
#define FLOW_OP_JNZ                  11U
#define FLOW_OP_EMIT                 12U

#define FLOW_FAULT_NONE              0U
#define FLOW_FAULT_FUEL              1U
#define FLOW_FAULT_CAP               2U
#define FLOW_FAULT_PC                3U
#define FLOW_FAULT_OP                4U

#define FLOW_WAL_MAX_RECS            256U
#define FLOW_WAL_PAGE_COUNT          64U
#define FLOW_WAL_FLAG_DATA           UINT32_C(1)
#define FLOW_WAL_FLAG_COMMIT         UINT32_C(2)
#define FLOW_WAL_CHAIN_SEED          UINT64_C(0x4E4F444557414C31)

#define FLOW_LEDGER_WIRE_MAGIC       UINT32_C(0x4E445732)
#define FLOW_LEDGER_WIRE_MAX_PAYLOAD 128U
#define FLOW_LEDGER_WIRE_HDR_BYTES   32U

typedef struct {
    uint32_t region_id;
    uint32_t base;
    uint32_t len;
    uint32_t rights;
} flow_cap_t;

typedef struct {
    uint16_t op;
    uint16_t dst;
    uint16_t src1;
    uint16_t src2;
    uint64_t imm;
} flow_vm_insn_t;

typedef struct {
    flow_vm_insn_t insns[FLOW_VM_MAX_INSNS];
    uint32_t len;
    uint32_t pad;
} flow_vm_prog_t;

typedef struct {
    uint64_t regs[FLOW_VM_NUM_REGS];
    flow_cap_t caps[FLOW_VM_MAX_CAPS];
    uint64_t mem[FLOW_VM_MEM_WORDS];
    uint64_t emit_log[FLOW_VM_LOG_CAP];
    uint32_t emit_len;
    uint32_t pc;
    uint32_t fuel;
    uint32_t steps;
    uint32_t halted;
    uint32_t fault;
} flow_vm_snap_t;

typedef struct {
    flow_vm_snap_t state;
    uint32_t fuel_budget;
    uint32_t snap_count;
    uint32_t snap_head;
    uint32_t pad;
    flow_vm_snap_t snaps[FLOW_VM_SNAP_CAP];
} flow_vm_t;

typedef struct {
    uint32_t lsn;
    uint32_t tx_id;
    uint32_t key;
    uint32_t flags;
    uint64_t val;
    uint64_t prev_hash;
    uint64_t rec_hash;
} flow_wal_rec_t;

typedef struct {
    flow_wal_rec_t recs[FLOW_WAL_MAX_RECS];
    uint32_t len;
    uint32_t next_tx_id;
    uint64_t chain_hash;
} flow_wal_t;

typedef struct {
    uint32_t leaf_idx;
    uint32_t depth;
    uint64_t leaf_val;
    uint8_t siblings[6][32];
} flow_merkle_proof_t;

typedef struct {
    uint64_t max_seq;
    uint64_t bitmap;
    uint32_t epoch;
    uint32_t initialized;
    uint64_t accepted;
    uint64_t rejected;
} flow_replay_win_t;

/* --- Internal Volatile Memory & Byte Helpers (Zero libc calls) --- */

static inline void flow_ledger__zero(void *dst, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; ++i) {
        p[i] = UINT8_C(0);
    }
}

static inline void flow_ledger__copy(void *dst, const void *src, size_t n) {
    volatile uint8_t *d = (volatile uint8_t *)dst;
    const volatile uint8_t *s = (const volatile uint8_t *)src;
    for (size_t i = 0U; i < n; ++i) {
        d[i] = s[i];
    }
}

static inline void flow_ledger__store_le16(uint8_t *p, uint16_t v) {
    uint32_t uv = (uint32_t)v;
    p[0] = (uint8_t)(uv & UINT32_C(0xFF));
    p[1] = (uint8_t)((uv >> 8U) & UINT32_C(0xFF));
}

static inline uint16_t flow_ledger__load_le16(const uint8_t *p) {
    return (uint16_t)(((uint32_t)p[0]) | (((uint32_t)p[1]) << 8U));
}

static inline void flow_ledger__store_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & UINT32_C(0xFF));
    p[1] = (uint8_t)((v >> 8U) & UINT32_C(0xFF));
    p[2] = (uint8_t)((v >> 16U) & UINT32_C(0xFF));
    p[3] = (uint8_t)((v >> 24U) & UINT32_C(0xFF));
}

static inline uint32_t flow_ledger__load_le32(const uint8_t *p) {
    return ((uint32_t)p[0]) | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) |
           ((uint32_t)p[3] << 24U);
}

static inline void flow_ledger__store_le64(uint8_t *p, uint64_t v) {
    for (uint32_t i = 0U; i < 8U; ++i) {
        p[i] = (uint8_t)((v >> (i * 8U)) & UINT64_C(0xFF));
    }
}

static inline uint64_t flow_ledger__load_le64(const uint8_t *p) {
    uint64_t acc = UINT64_C(0);
    for (uint32_t i = 0U; i < 8U; ++i) {
        acc |= ((uint64_t)p[i]) << (i * 8U);
    }
    return acc;
}

static inline uint64_t flow_ledger__splitmix64(uint64_t x) {
    x += UINT64_C(0x9E3779B97F4A7C15);
    x = (x ^ (x >> 30U)) * UINT64_C(0xBF58476D1CE4E5B9);
    x = (x ^ (x >> 27U)) * UINT64_C(0x94D049BB133111EB);
    return x ^ (x >> 31U);
}

static inline uint64_t flow_ledger__sha256_u64(const void *buf, size_t len) {
    flow_sha256_ctx_t ctx;
    uint8_t digest[32];
    flow_ledger__zero(&ctx, sizeof(ctx));
    flow_ledger__zero(digest, sizeof(digest));
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, (const uint8_t *)buf, len);
    flow_sha256_final(&ctx, digest);
    return flow_ledger__load_le64(digest);
}

static inline void flow_ledger__hash_pair(const uint8_t left[32],
                                          const uint8_t right[32],
                                          uint8_t out[32]) {
    flow_sha256_ctx_t ctx;
    uint8_t tag = UINT8_C(0x01);
    flow_ledger__zero(&ctx, sizeof(ctx));
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, &tag, 1U);
    flow_sha256_update(&ctx, left, 32U);
    flow_sha256_update(&ctx, right, 32U);
    flow_sha256_final(&ctx, out);
}

static inline void flow_ledger__hash_leaf(uint32_t idx, uint64_t val, uint8_t out[32]) {
    flow_sha256_ctx_t ctx;
    uint8_t buf[13];
    flow_ledger__zero(&ctx, sizeof(ctx));
    buf[0] = UINT8_C(0x00);
    flow_ledger__store_le32(&buf[1], idx);
    flow_ledger__store_le64(&buf[5], val);
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, buf, sizeof(buf));
    flow_sha256_final(&ctx, out);
}

/* --- Constant-Time Primitives --- */

static inline bool flow_ledger_ct_eq32(const uint8_t a[32], const uint8_t b[32]) {
    if (a == NULL || b == NULL) {
        return false;
    }
    uint32_t diff = 0U;
    for (size_t i = 0U; i < 32U; ++i) {
        diff |= (uint32_t)(a[i] ^ b[i]);
    }
    return diff == 0U;
}

static inline bool flow_ledger_ct_eq_u64(uint64_t a, uint64_t b) {
    return (a ^ b) == UINT64_C(0);
}

static inline void flow_ledger_ct_cswap32(uint8_t a[32], uint8_t b[32], uint32_t swap_bit) {
    if (a == NULL || b == NULL) {
        return;
    }
    uint8_t m = (uint8_t)(0U - (swap_bit & 1U));
    for (size_t i = 0U; i < 32U; ++i) {
        uint8_t t = m & (uint8_t)(a[i] ^ b[i]);
        a[i] ^= t;
        b[i] ^= t;
    }
}

/* --- Anti-Replay Sliding Window & Authenticated Framing --- */

static inline void flow_replay_win_init(flow_replay_win_t *w, uint32_t epoch) {
    if (w == NULL) {
        return;
    }
    flow_ledger__zero(w, sizeof(*w));
    w->epoch = epoch;
}

static inline bool flow_replay_win_check_and_mark(flow_replay_win_t *w,
                                                  uint32_t epoch,
                                                  uint64_t seq) {
    if (w == NULL) {
        return false;
    }
    if (w->initialized == 0U) {
        w->epoch = epoch;
        w->max_seq = seq;
        w->bitmap = UINT64_C(1);
        w->initialized = 1U;
        w->accepted++;
        return true;
    }
    if (epoch != w->epoch) {
        w->rejected++;
        return false;
    }
    if (seq > w->max_seq) {
        uint64_t shift = seq - w->max_seq;
        if (shift >= UINT64_C(64)) {
            w->bitmap = UINT64_C(1);
        } else {
            w->bitmap = (w->bitmap << shift) | UINT64_C(1);
        }
        w->max_seq = seq;
        w->accepted++;
        return true;
    }
    uint64_t diff = w->max_seq - seq;
    if (diff >= UINT64_C(64)) {
        w->rejected++;
        return false;
    }
    uint64_t mask = UINT64_C(1) << diff;
    if ((w->bitmap & mask) != UINT64_C(0)) {
        w->rejected++;
        return false;
    }
    w->bitmap |= mask;
    w->accepted++;
    return true;
}

static inline uint64_t flow_session_derive_key(uint64_t psk,
                                               uint32_t id_a,
                                               uint32_t id_b,
                                               uint64_t nonce_a,
                                               uint64_t nonce_b,
                                               uint32_t epoch,
                                               uint8_t caps_offered,
                                               uint8_t negotiated_ver) {
    uint64_t ids = ((uint64_t)id_a) | (((uint64_t)id_b) << 32U);
    uint64_t meta = ((uint64_t)epoch) | (((uint64_t)caps_offered) << 32U) |
                    (((uint64_t)negotiated_ver) << 40U) | UINT64_C(0x4E32000000000000);
    uint64_t s0 = flow_ledger__splitmix64(psk ^ ids);
    uint64_t s1 = flow_ledger__splitmix64(s0 ^ nonce_a);
    uint64_t s2 = flow_ledger__splitmix64(s1 ^ nonce_b);
    uint64_t s3 = flow_ledger__splitmix64(s2 ^ meta ^ psk);
    return s3 ^ ((s1 << 19U) | (s1 >> 45U)) ^ s0;
}

static inline uint64_t flow_ledger__wire_mac64(uint64_t session_key,
                                               const uint8_t *hdr24,
                                               const uint8_t *payload,
                                               size_t payload_len) {
    flow_sha256_ctx_t ctx;
    uint8_t key_le[8];
    uint8_t digest[32];
    uint8_t dom[4] = {UINT8_C('N'), UINT8_C('D'), UINT8_C('W'), UINT8_C('2')};
    flow_ledger__zero(&ctx, sizeof(ctx));
    flow_ledger__zero(digest, sizeof(digest));
    flow_ledger__store_le64(key_le, session_key);
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, dom, sizeof(dom));
    flow_sha256_update(&ctx, key_le, sizeof(key_le));
    flow_sha256_update(&ctx, hdr24, 24U);
    if (payload != NULL && payload_len > 0U) {
        flow_sha256_update(&ctx, payload, payload_len);
    }
    flow_sha256_final(&ctx, digest);
    return flow_ledger__load_le64(digest);
}

static inline size_t flow_wire_frame_encode(uint64_t session_key,
                                            uint32_t epoch,
                                            uint64_t seq,
                                            uint8_t caps_offered,
                                            uint8_t negotiated_ver,
                                            const uint8_t *payload,
                                            size_t payload_len,
                                            uint8_t *out_buf,
                                            size_t out_cap) {
    if (out_buf == NULL || payload_len > FLOW_LEDGER_WIRE_MAX_PAYLOAD ||
        out_cap < (FLOW_LEDGER_WIRE_HDR_BYTES + payload_len)) {
        return 0U;
    }
    if (payload_len > 0U && payload == NULL) {
        return 0U;
    }
    flow_ledger__store_le32(&out_buf[0], FLOW_LEDGER_WIRE_MAGIC);
    out_buf[4] = negotiated_ver;
    out_buf[5] = caps_offered;
    flow_ledger__store_le16(&out_buf[6], (uint16_t)payload_len);
    flow_ledger__store_le32(&out_buf[8], epoch);
    flow_ledger__store_le32(&out_buf[12], UINT32_C(0));
    flow_ledger__store_le64(&out_buf[16], seq);
    uint64_t mac = flow_ledger__wire_mac64(session_key, out_buf, payload, payload_len);
    flow_ledger__store_le64(&out_buf[24], mac);
    if (payload_len > 0U) {
        flow_ledger__copy(&out_buf[FLOW_LEDGER_WIRE_HDR_BYTES], payload, payload_len);
    }
    return FLOW_LEDGER_WIRE_HDR_BYTES + payload_len;
}

static inline bool flow_wire_frame_decode_verify(uint64_t session_key,
                                                 flow_replay_win_t *win,
                                                 const uint8_t *frame,
                                                 size_t frame_len,
                                                 uint8_t *payload_out,
                                                 size_t payload_cap,
                                                 size_t *payload_len_out,
                                                 uint64_t *seq_out) {
    if (frame == NULL || frame_len < FLOW_LEDGER_WIRE_HDR_BYTES) {
        return false;
    }
    if (flow_ledger__load_le32(&frame[0]) != FLOW_LEDGER_WIRE_MAGIC) {
        return false;
    }
    uint16_t plen = flow_ledger__load_le16(&frame[6]);
    if (plen > FLOW_LEDGER_WIRE_MAX_PAYLOAD ||
        frame_len != (FLOW_LEDGER_WIRE_HDR_BYTES + (size_t)plen)) {
        return false;
    }
    uint32_t epoch = flow_ledger__load_le32(&frame[8]);
    uint64_t seq = flow_ledger__load_le64(&frame[16]);
    uint64_t wire_mac = flow_ledger__load_le64(&frame[24]);
    const uint8_t *payload_ptr = (plen > 0U) ? &frame[FLOW_LEDGER_WIRE_HDR_BYTES] : NULL;
    uint64_t calc_mac = flow_ledger__wire_mac64(session_key, frame, payload_ptr, (size_t)plen);
    if (!flow_ledger_ct_eq_u64(wire_mac, calc_mac)) {
        return false;
    }
    if (win != NULL && !flow_replay_win_check_and_mark(win, epoch, seq)) {
        return false;
    }
    if (payload_out != NULL && plen > 0U) {
        if (payload_cap < (size_t)plen) {
            return false;
        }
        flow_ledger__copy(payload_out, payload_ptr, (size_t)plen);
    }
    if (payload_len_out != NULL) {
        *payload_len_out = (size_t)plen;
    }
    if (seq_out != NULL) {
        *seq_out = seq;
    }
    return true;
}

/* --- Hash-Chained In-Memory WAL & 64-Leaf Merkle Tree --- */

static inline uint64_t flow_wal__hash_rec(const flow_wal_rec_t *r) {
    return flow_ledger__sha256_u64(r, offsetof(flow_wal_rec_t, rec_hash));
}

static inline void flow_wal_init(flow_wal_t *w) {
    if (w == NULL) {
        return;
    }
    flow_ledger__zero(w, sizeof(*w));
    w->next_tx_id = 1U;
    w->chain_hash = FLOW_WAL_CHAIN_SEED;
}

static inline bool flow_wal_append_data(flow_wal_t *w,
                                        uint32_t tx_id,
                                        uint32_t key,
                                        uint64_t val) {
    if (w == NULL || w->len >= FLOW_WAL_MAX_RECS || key >= FLOW_WAL_PAGE_COUNT) {
        return false;
    }
    uint32_t idx = w->len;
    w->recs[idx].lsn = idx;
    w->recs[idx].tx_id = tx_id;
    w->recs[idx].key = key;
    w->recs[idx].flags = FLOW_WAL_FLAG_DATA;
    w->recs[idx].val = val;
    w->recs[idx].prev_hash = w->chain_hash;
    w->recs[idx].rec_hash = flow_wal__hash_rec(&w->recs[idx]);
    w->chain_hash = w->recs[idx].rec_hash;
    w->len++;
    return true;
}

static inline bool flow_wal_append_commit(flow_wal_t *w, uint32_t tx_id) {
    if (w == NULL || w->len >= FLOW_WAL_MAX_RECS) {
        return false;
    }
    uint32_t idx = w->len;
    w->recs[idx].lsn = idx;
    w->recs[idx].tx_id = tx_id;
    w->recs[idx].key = 0U;
    w->recs[idx].flags = FLOW_WAL_FLAG_COMMIT;
    w->recs[idx].val = UINT64_C(0);
    w->recs[idx].prev_hash = w->chain_hash;
    w->recs[idx].rec_hash = flow_wal__hash_rec(&w->recs[idx]);
    w->chain_hash = w->recs[idx].rec_hash;
    w->len++;
    return true;
}

static inline void flow_merkle_root64(const uint64_t pages[FLOW_WAL_PAGE_COUNT],
                                      uint8_t root_out[32]) {
    uint8_t level[FLOW_WAL_PAGE_COUNT][32];
    uint8_t tmp[32];
    for (uint32_t i = 0U; i < FLOW_WAL_PAGE_COUNT; ++i) {
        uint64_t v = (pages != NULL) ? pages[i] : UINT64_C(0);
        flow_ledger__hash_leaf(i, v, level[i]);
    }
    uint32_t width = FLOW_WAL_PAGE_COUNT;
    while (width > 1U) {
        uint32_t half = width >> 1U;
        for (uint32_t i = 0U; i < half; ++i) {
            size_t idx2 = (size_t)i * 2U;
            flow_ledger__hash_pair(level[idx2], level[idx2 + 1U], tmp);
            flow_ledger__copy(level[i], tmp, 32U);
        }
        width = half;
    }
    flow_ledger__copy(root_out, level[0], 32U);
}

static inline bool flow_merkle_proof64(const uint64_t pages[FLOW_WAL_PAGE_COUNT],
                                       uint32_t leaf_idx,
                                       flow_merkle_proof_t *proof_out) {
    if (pages == NULL || proof_out == NULL || leaf_idx >= FLOW_WAL_PAGE_COUNT) {
        return false;
    }
    uint8_t level[FLOW_WAL_PAGE_COUNT][32];
    uint8_t tmp[32];
    flow_ledger__zero(proof_out, sizeof(*proof_out));
    proof_out->leaf_idx = leaf_idx;
    proof_out->depth = 6U;
    proof_out->leaf_val = pages[leaf_idx];
    for (uint32_t i = 0U; i < FLOW_WAL_PAGE_COUNT; ++i) {
        flow_ledger__hash_leaf(i, pages[i], level[i]);
    }
    uint32_t width = FLOW_WAL_PAGE_COUNT;
    uint32_t cur = leaf_idx;
    for (uint32_t lvl = 0U; lvl < 6U; ++lvl) {
        uint32_t sib = cur ^ 1U;
        flow_ledger__copy(proof_out->siblings[lvl], level[sib], 32U);
        uint32_t half = width >> 1U;
        for (uint32_t i = 0U; i < half; ++i) {
            size_t idx2 = (size_t)i * 2U;
            flow_ledger__hash_pair(level[idx2], level[idx2 + 1U], tmp);
            flow_ledger__copy(level[i], tmp, 32U);
        }
        cur >>= 1U;
        width = half;
    }
    return true;
}

static inline bool flow_merkle_verify_proof64(const flow_merkle_proof_t *proof,
                                              const uint8_t root[32]) {
    if (proof == NULL || root == NULL || proof->leaf_idx >= FLOW_WAL_PAGE_COUNT ||
        proof->depth != 6U) {
        return false;
    }
    uint8_t cur_hash[32];
    uint8_t next_hash[32];
    flow_ledger__hash_leaf(proof->leaf_idx, proof->leaf_val, cur_hash);
    uint32_t idx = proof->leaf_idx;
    for (uint32_t lvl = 0U; lvl < 6U; ++lvl) {
        uint8_t left[32];
        uint8_t right[32];
        flow_ledger__copy(left, cur_hash, 32U);
        flow_ledger__copy(right, proof->siblings[lvl], 32U);
        flow_ledger_ct_cswap32(left, right, idx & 1U);
        flow_ledger__hash_pair(left, right, next_hash);
        flow_ledger__copy(cur_hash, next_hash, 32U);
        idx >>= 1U;
    }
    return flow_ledger_ct_eq32(cur_hash, root);
}

static inline uint32_t flow_wal_recover(const flow_wal_t *w,
                                        uint32_t prefix_len,
                                        uint32_t corrupt_idx,
                                        uint64_t corrupt_mask,
                                        uint64_t pages_out[FLOW_WAL_PAGE_COUNT],
                                        uint32_t *recovered_txs_out,
                                        uint64_t *merkle_root_out) {
    if (w == NULL || pages_out == NULL) {
        return 0U;
    }
    for (uint32_t i = 0U; i < FLOW_WAL_PAGE_COUNT; ++i) {
        pages_out[i] = UINT64_C(0);
    }
    uint32_t limit = (prefix_len < w->len) ? prefix_len : w->len;
    if (limit > FLOW_WAL_MAX_RECS) {
        limit = FLOW_WAL_MAX_RECS;
    }

    uint64_t stage_val[FLOW_WAL_PAGE_COUNT];
    uint8_t stage_dirty[FLOW_WAL_PAGE_COUNT];
    uint32_t stage_tx = 0U;
    flow_ledger__zero(stage_val, sizeof(stage_val));
    flow_ledger__zero(stage_dirty, sizeof(stage_dirty));

    uint64_t expected_prev = FLOW_WAL_CHAIN_SEED;
    uint32_t valid_lsn = 0U;
    uint32_t recovered_txs = 0U;

    for (uint32_t i = 0U; i < limit; ++i) {
        flow_wal_rec_t rec;
        flow_ledger__copy(&rec, &w->recs[i], sizeof(rec));
        if (i == corrupt_idx && corrupt_mask != UINT64_C(0)) {
            rec.val ^= corrupt_mask;
        }
        uint64_t expect_hash = flow_wal__hash_rec(&rec);
        if (rec.prev_hash != expected_prev || rec.rec_hash != expect_hash) {
            break;
        }
        expected_prev = rec.rec_hash;
        valid_lsn = i + 1U;
        if (rec.flags == FLOW_WAL_FLAG_DATA) {
            if (stage_tx != rec.tx_id) {
                flow_ledger__zero(stage_dirty, sizeof(stage_dirty));
                stage_tx = rec.tx_id;
            }
            if (rec.key < FLOW_WAL_PAGE_COUNT) {
                stage_val[rec.key] = rec.val;
                stage_dirty[rec.key] = UINT8_C(1);
            }
        } else if (rec.flags == FLOW_WAL_FLAG_COMMIT) {
            if (stage_tx == rec.tx_id) {
                for (uint32_t k = 0U; k < FLOW_WAL_PAGE_COUNT; ++k) {
                    if (stage_dirty[k] != UINT8_C(0)) {
                        pages_out[k] = stage_val[k];
                        stage_dirty[k] = UINT8_C(0);
                    }
                }
                recovered_txs++;
                stage_tx = 0U;
            }
        }
    }

    if (recovered_txs_out != NULL) {
        *recovered_txs_out = recovered_txs;
    }
    if (merkle_root_out != NULL) {
        uint8_t root[32];
        flow_merkle_root64(pages_out, root);
        *merkle_root_out = flow_ledger__load_le64(root);
    }
    return valid_lsn;
}

/* --- Capability Micro-VM --- */

static inline void flow_vm_init(flow_vm_t *vm, uint32_t fuel_budget) {
    if (vm == NULL) {
        return;
    }
    flow_ledger__zero(vm, sizeof(*vm));
    vm->state.fuel = fuel_budget;
    vm->fuel_budget = fuel_budget;
}

static inline bool flow_vm_grant_cap(flow_vm_t *vm,
                                     uint32_t slot,
                                     uint32_t region_id,
                                     uint32_t base,
                                     uint32_t len,
                                     uint32_t rights) {
    if (vm == NULL || slot >= FLOW_VM_MAX_CAPS) {
        return false;
    }
    if ((uint64_t)base > (uint64_t)FLOW_VM_MEM_WORDS ||
        (uint64_t)base + (uint64_t)len > (uint64_t)FLOW_VM_MEM_WORDS) {
        return false;
    }
    vm->state.caps[slot].region_id = region_id;
    vm->state.caps[slot].base = base;
    vm->state.caps[slot].len = len;
    vm->state.caps[slot].rights = rights;
    return true;
}

static inline bool flow_vm_attenuate_cap(flow_vm_t *vm,
                                         uint32_t dst_slot,
                                         uint32_t src_slot,
                                         uint32_t new_base,
                                         uint32_t new_len,
                                         uint32_t new_rights) {
    if (vm == NULL || dst_slot >= FLOW_VM_MAX_CAPS || src_slot >= FLOW_VM_MAX_CAPS) {
        return false;
    }
    const flow_cap_t src = vm->state.caps[src_slot];
    if ((src.rights & FLOW_CAP_G) == 0U || (new_rights & src.rights) != new_rights) {
        return false;
    }
    uint64_t src_end = (uint64_t)src.base + (uint64_t)src.len;
    if ((uint64_t)src.base > (uint64_t)FLOW_VM_MEM_WORDS ||
        src_end > (uint64_t)FLOW_VM_MEM_WORDS || new_base < src.base ||
        (uint64_t)new_base > src_end ||
        (uint64_t)new_base + (uint64_t)new_len > src_end) {
        return false;
    }
    vm->state.caps[dst_slot].region_id = src.region_id;
    vm->state.caps[dst_slot].base = new_base;
    vm->state.caps[dst_slot].len = new_len;
    vm->state.caps[dst_slot].rights = new_rights;
    return true;
}

static inline bool flow_vm__check_cap(const flow_cap_t *c, uint32_t addr, uint32_t req_right) {
    if (c == NULL || (c->rights & req_right) != req_right) {
        return false;
    }
    if (c->base > FLOW_VM_MEM_WORDS || c->len > FLOW_VM_MEM_WORDS - c->base || addr < c->base ||
        (addr - c->base) >= c->len || addr >= FLOW_VM_MEM_WORDS) {
        return false;
    }
    return true;
}

static inline void flow_vm_step(flow_vm_t *vm, const flow_vm_prog_t *prog) {
    if (vm == NULL || prog == NULL || vm->state.halted != 0U) {
        return;
    }
    if (vm->state.fuel == 0U) {
        vm->state.halted = 1U;
        vm->state.fault = FLOW_FAULT_FUEL;
        return;
    }
    vm->state.fuel--;
    vm->state.steps++;

    if (vm->state.pc >= prog->len || vm->state.pc >= FLOW_VM_MAX_INSNS) {
        vm->state.halted = 1U;
        vm->state.fault = (prog->len == 0U) ? FLOW_FAULT_NONE : FLOW_FAULT_PC;
        return;
    }

    const flow_vm_insn_t insn = prog->insns[vm->state.pc];
    uint32_t op = insn.op;
    uint32_t dst = (uint32_t)insn.dst & (FLOW_VM_NUM_REGS - 1U);
    uint32_t s1 = (uint32_t)insn.src1 & (FLOW_VM_NUM_REGS - 1U);
    uint32_t s2 = (uint32_t)insn.src2 & (FLOW_VM_NUM_REGS - 1U);

    if (op == FLOW_OP_HALT) {
        vm->state.halted = 1U;
    } else if (op == FLOW_OP_MOVI) {
        vm->state.regs[dst] = insn.imm;
        vm->state.pc++;
    } else if (op == FLOW_OP_ADD) {
        vm->state.regs[dst] = vm->state.regs[s1] + vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_SUB) {
        vm->state.regs[dst] = vm->state.regs[s1] - vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_XOR) {
        vm->state.regs[dst] = vm->state.regs[s1] ^ vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_AND) {
        vm->state.regs[dst] = vm->state.regs[s1] & vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_SHL) {
        vm->state.regs[dst] = vm->state.regs[s1] << (vm->state.regs[s2] & UINT64_C(63));
        vm->state.pc++;
    } else if (op == FLOW_OP_SHR) {
        vm->state.regs[dst] = vm->state.regs[s1] >> (vm->state.regs[s2] & UINT64_C(63));
        vm->state.pc++;
    } else if (op == FLOW_OP_LOAD_CAP) {
        uint32_t cidx = (uint32_t)insn.src1;
        uint32_t off = (uint32_t)insn.imm;
        if (cidx >= FLOW_VM_MAX_CAPS || !flow_vm__check_cap(&vm->state.caps[cidx], off, FLOW_CAP_R)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.regs[dst] = vm->state.mem[off];
        vm->state.pc++;
    } else if (op == FLOW_OP_STORE_CAP) {
        uint32_t cidx = (uint32_t)insn.dst;
        uint32_t off = (uint32_t)insn.imm;
        if (cidx >= FLOW_VM_MAX_CAPS || !flow_vm__check_cap(&vm->state.caps[cidx], off, FLOW_CAP_W)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.mem[off] = vm->state.regs[s1];
        vm->state.pc++;
    } else if (op == FLOW_OP_ATTENUATE) {
        uint32_t c_dst = (uint32_t)insn.dst;
        uint32_t c_src = (uint32_t)insn.src1;
        uint32_t new_rights = (uint32_t)insn.src2;
        uint32_t new_base = (uint32_t)(insn.imm & UINT64_C(0xFFFFFFFF));
        uint32_t new_len = (uint32_t)((insn.imm >> 32U) & UINT64_C(0xFFFFFFFF));
        if (!flow_vm_attenuate_cap(vm, c_dst, c_src, new_base, new_len, new_rights)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.pc++;
    } else if (op == FLOW_OP_JNZ) {
        if (vm->state.regs[dst] != UINT64_C(0)) {
            vm->state.pc = (uint32_t)insn.imm;
        } else {
            vm->state.pc++;
        }
    } else if (op == FLOW_OP_EMIT) {
        if (vm->state.emit_len < FLOW_VM_LOG_CAP) {
            vm->state.emit_log[vm->state.emit_len++] = vm->state.regs[s1];
        }
        vm->state.pc++;
    } else {
        vm->state.halted = 1U;
        vm->state.fault = FLOW_FAULT_OP;
    }
}

static inline void flow_vm_run(flow_vm_t *vm, const flow_vm_prog_t *prog, uint32_t max_steps) {
    if (vm == NULL || prog == NULL) {
        return;
    }
    for (uint32_t i = 0U; i < max_steps; ++i) {
        if (vm->state.halted != 0U) {
            break;
        }
        flow_vm_step(vm, prog);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_LEDGER_RING0_H */
