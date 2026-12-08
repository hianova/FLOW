#ifndef CORE_RING0_H
#define CORE_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#define CORE_STATIC_ASSERT(cond, msg) static_assert((cond), msg)
#else
#define CORE_STATIC_ASSERT(cond, msg) _Static_assert((cond), msg)
#endif

/* ============================================================================
 * CORE Ring-0 Public API (Freestanding C17 & C++20, Zero External Deps)
 * ============================================================================
 * Pure-GPR, zero malloc, zero float/SIMD, zero hardware udiv/sdiv,
 * zero indirect branch (br/blr), zero jump tables.
 *
 * 4 Layer-0 Primitives:
 *   Pillar 1 (core_lattice.c)  : Belnap B4, Klein-V4 norm, CT & Saturating
 *   Pillar 2 (core_topology.c) : Cech V4/Z4 coboundary, Chain d^2=0, Exact SNF
 *   Pillar 3 (core_envelope.c) : FLWA 40B/16B, SHA-256, SipHash-2-4, Quotient DAG
 *   Pillar 4 (core_wal.c)      : Bounded 64-Account Double-Entry WAL State Machine
 * ============================================================================ */

/* ----------------------------------------------------------------------------
 * Pillar 1: Belnap B4, Klein-V4 norm, Constant-Time, Saturating & DivMod
 * ---------------------------------------------------------------------------- */

/* Bit layout: bit 0 = false-evidence, bit 1 = true-evidence */
typedef enum {
    CORE_B4_BOT = 0, /* 0b00: neither true nor false (unknown) */
    CORE_B4_F   = 1, /* 0b01: false only */
    CORE_B4_T   = 2, /* 0b10: true only */
    CORE_B4_TOP = 3  /* 0b11: both true and false (contradiction) */
} core_b4_t;

core_b4_t core_b4_tmeet(core_b4_t a, core_b4_t b);
core_b4_t core_b4_tjoin(core_b4_t a, core_b4_t b);
core_b4_t core_b4_kmeet(core_b4_t a, core_b4_t b);
core_b4_t core_b4_kjoin(core_b4_t a, core_b4_t b);
core_b4_t core_b4_neg(core_b4_t a);  /* Truth negation: BOT->BOT, F<->T, TOP->TOP */
core_b4_t core_b4_conf(core_b4_t a); /* Conflation (knowledge neg): BOT<->TOP, F->F, T->T */
bool core_b4_tle(core_b4_t a, core_b4_t b);
bool core_b4_kle(core_b4_t a, core_b4_t b);

/* Hohfeldian fundamental legal relations (two Klein-V4 squares) */
typedef enum {
    CORE_HOHFELD_RIGHT      = 0,
    CORE_HOHFELD_DUTY       = 1,
    CORE_HOHFELD_NO_RIGHT   = 2,
    CORE_HOHFELD_PRIVILEGE  = 3,
    CORE_HOHFELD_POWER      = 4,
    CORE_HOHFELD_LIABILITY  = 5,
    CORE_HOHFELD_DISABILITY = 6,
    CORE_HOHFELD_IMMUNITY   = 7
} core_hohfeld_t;

core_hohfeld_t core_hohfeld_correlative(core_hohfeld_t r); /* r ^ 1 */
core_hohfeld_t core_hohfeld_opposite(core_hohfeld_t r);    /* r ^ 2 */
core_hohfeld_t core_hohfeld_dual(core_hohfeld_t r);        /* r ^ 3 */
uint8_t core_v4_add(uint8_t a, uint8_t b);                 /* (a ^ b) & 3 */

/* Branchless constant-time & saturating integer / Q16.16 helpers */
uint64_t core_ct_eq_u64(uint64_t a, uint64_t b);
uint64_t core_ct_select_u64(uint64_t cond, uint64_t a, uint64_t b);
uint64_t core_sat_add_u64(uint64_t a, uint64_t b);
uint64_t core_sat_sub_u64(uint64_t a, uint64_t b);
int64_t core_sat_add_i64(int64_t a, int64_t b);
int64_t core_sat_sub_i64(int64_t a, int64_t b);
int32_t core_q16_sat_add(int32_t a, int32_t b);
int32_t core_q16_sat_sub(int32_t a, int32_t b);
int32_t core_q16_sat_mul(int32_t a, int32_t b);

/* Pure shift-subtract integer division (zero ARM64 udiv/sdiv) */
typedef struct {
    uint64_t quot;
    uint64_t rem;
} core_divmod_u64_t;

typedef struct {
    int64_t quot;
    int64_t rem;
} core_divmod_i64_t;

bool core_divmod_u64(uint64_t num, uint64_t den, core_divmod_u64_t *out);
bool core_divmod_i64(int64_t num, int64_t den, core_divmod_i64_t *out);

/* ----------------------------------------------------------------------------
 * Pillar 2: Cech 1-Cochain Holonomy, Simplicial Nilpotence & Exact Integer SNF
 * ---------------------------------------------------------------------------- */

#define CORE_SNF_MAX_DIM UINT32_C(16)

/* Triangle (0,1,2) Cech 1-cochain coboundary defect & 0-cochain witness */
uint8_t core_z4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02);
bool core_z4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02, uint8_t out_phi[3]);
uint8_t core_v4_cycle3(uint8_t e01, uint8_t e12, uint8_t e02);
bool core_v4_is_coboundary3(uint8_t e01, uint8_t e12, uint8_t e02, uint8_t out_phi[3]);

typedef struct {
    uint32_t rows;
    uint32_t cols;
    int64_t data[CORE_SNF_MAX_DIM][CORE_SNF_MAX_DIM];
} core_mat_i64_t;

typedef struct {
    uint32_t rows;
    uint32_t cols;
    uint32_t rank;
    int64_t diag[CORE_SNF_MAX_DIM];
    core_mat_i64_t smith;
} core_snf_result_t;

bool core_chain_check_nilpotent(const core_mat_i64_t *d_prev, const core_mat_i64_t *d_curr);
void core_chain_build_triangle_boundary(core_mat_i64_t *out_d1, core_mat_i64_t *out_d2);
bool core_snf_i64(const core_mat_i64_t *mat, core_snf_result_t *out);

/* ----------------------------------------------------------------------------
 * Pillar 3: FLWA 40B/16B Envelope, Pure-GPR Crypto Hash & Quotient DAG
 * ---------------------------------------------------------------------------- */

#define CORE_FLWA_MAGIC     UINT32_C(0x41574C46) /* "FLWA" */
#define CORE_FLWA_VERSION   UINT16_C(1)
#define CORE_FLWA_HDR_BYTES UINT32_C(40)
#define CORE_FLWA_REC_BYTES UINT32_C(16)

#define CORE_DAG_MAX_NODES        UINT32_C(64)
#define CORE_DAG_MAX_EDGES        UINT32_C(256)
#define CORE_DAG_WIRE_SCHEMA_HASH UINT64_C(0x434F524531444147) /* "CORE1DAG" */
#define CORE_DAG_WIRE_TAG         UINT32_C(0x31474443)        /* "CDG1" */
#define CORE_DAG_WIRE_MAX_BYTES \
    (CORE_FLWA_HDR_BYTES + (UINT32_C(1) + CORE_DAG_MAX_NODES + CORE_DAG_MAX_EDGES) * CORE_FLWA_REC_BYTES)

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
} core_flwa_hdr_t;

CORE_STATIC_ASSERT(sizeof(core_flwa_hdr_t) == 40U, "core_flwa_hdr_t must be 40 bytes");

typedef struct __attribute__((packed)) {
    uint32_t word0;
    uint32_t word1;
    uint32_t word2;
    uint32_t word3;
} core_flwa_rec16_t;

CORE_STATIC_ASSERT(sizeof(core_flwa_rec16_t) == 16U, "core_flwa_rec16_t must be 16 bytes");

uint32_t core_crc32_ieee(const uint8_t *buf, size_t len);
bool core_flwa_encode(uint64_t schema_hash, uint64_t as_of_utc, uint16_t flags,
                      const core_flwa_rec16_t *recs, uint32_t rec_count,
                      uint8_t *out_buf, size_t out_cap, size_t *out_len);
bool core_flwa_decode_hdr(const uint8_t *buf, size_t len, uint64_t expected_schema_hash,
                          core_flwa_hdr_t *out_hdr, const uint8_t **out_payload);
bool core_flwa_decode_rec16(const uint8_t *payload, uint32_t rec_count, uint32_t idx,
                            core_flwa_rec16_t *out_rec);

typedef struct {
    uint8_t bytes[32];
} core_sha256_digest_t;

bool core_sha256(const uint8_t *data, size_t len, core_sha256_digest_t *out_digest);
bool core_siphash24(const uint8_t *key /* 16 bytes */, const uint8_t *data, size_t len,
                    uint64_t *out_hash);

typedef enum {
    CORE_NODE_INPUT    = 0,
    CORE_NODE_GUARD    = 1,
    CORE_NODE_COMPUTE  = 2,
    CORE_NODE_IO_ASYNC = 3,
    CORE_NODE_RECOVERY = 4,
    CORE_NODE_PERSIST  = 5,
    CORE_NODE_FEEDBACK = 6,
    CORE_NODE_DELIVERY = 7
} core_node_kind_t;

typedef enum {
    CORE_EDGE_HAPPY      = 0,
    CORE_EDGE_RETRY      = 1,
    CORE_EDGE_FALLBACK   = 2,
    CORE_EDGE_ASYNC      = 3,
    CORE_EDGE_COMPENSATE = 4
} core_edge_kind_t;

enum {
    CORE_LC_PRE_TRUST         = 0x01U,
    CORE_LC_INPUT_GUARD       = 0x02U,
    CORE_LC_INFLIGHT_FEEDBACK = 0x04U,
    CORE_LC_FAILURE_RECOVERY  = 0x08U,
    CORE_LC_REVERSIBILITY     = 0x10U,
    CORE_LC_POST_CLOSURE      = 0x20U,
    CORE_LC_ALL_MASK          = 0x3FU
};

typedef struct {
    uint32_t id;
    uint8_t kind;
    uint8_t lifecycle_bits; /* 6-bit mask (bits 0..5) */
    uint8_t is_user_facing;
    uint8_t is_passthrough_candidate;
    uint32_t info_bits_q12;
    uint32_t sig_hash;
} core_dag_node_t;

typedef struct {
    uint32_t src;
    uint32_t dst;
    uint32_t kind;
    uint32_t weight_q12;
} core_dag_edge_t;

typedef struct {
    uint32_t node_count;
    uint32_t edge_count;
    core_dag_node_t nodes[CORE_DAG_MAX_NODES];
    core_dag_edge_t edges[CORE_DAG_MAX_EDGES];
} core_dag_t;

typedef struct {
    uint32_t valid;
    uint32_t raw_nodes;
    uint32_t raw_edges;
    uint32_t quotient_nodes;
    uint32_t quotient_edges;
    uint32_t passthrough_collapsed;
    uint32_t lifecycle_mask;
    uint32_t lifecycle_count;
    uint64_t merkle_hash;
} core_dag_quotient_report_t;

void core_dag_init(core_dag_t *dag);
bool core_dag_add_node(core_dag_t *dag, uint8_t kind, uint8_t lifecycle_bits,
                       uint8_t is_user_facing, uint8_t is_passthrough_candidate,
                       uint32_t info_bits_q12, uint32_t sig_hash, uint32_t *out_id);
bool core_dag_add_edge(core_dag_t *dag, uint32_t src, uint32_t dst, uint32_t kind,
                       uint32_t weight_q12);
bool core_dag_quotient(const core_dag_t *in_dag, core_dag_t *out_quotient,
                       core_dag_quotient_report_t *out_report);
size_t core_dag_encode_flwa(const core_dag_t *dag, uint64_t as_of_utc,
                            uint8_t *out_buf, size_t cap);
bool core_dag_decode_flwa(const uint8_t *buf, size_t len,
                          core_dag_t *out_dag, uint64_t *out_as_of_utc);

/* ----------------------------------------------------------------------------
 * Pillar 4: Bounded 64-Account Double-Entry WAL State Machine
 * ---------------------------------------------------------------------------- */

#define CORE_WAL_MAX_ACCOUNTS UINT32_C(64)
#define CORE_WAL_MAX_ENTRIES  UINT32_C(256)

typedef enum {
    CORE_WAL_OK                    = 0,
    CORE_WAL_ERR_NULL              = 1,
    CORE_WAL_ERR_BAD_ACCOUNT       = 2,
    CORE_WAL_ERR_SAME_ACCOUNT      = 3,
    CORE_WAL_ERR_ZERO_AMOUNT       = 4,
    CORE_WAL_ERR_INSUFFICIENT_FUNDS = 5,
    CORE_WAL_ERR_OVERFLOW          = 6,
    CORE_WAL_ERR_WAL_FULL          = 7,
    CORE_WAL_ERR_BAD_TX_ID         = 8,
    CORE_WAL_ERR_ALREADY_ROLLED_BACK = 9,
    CORE_WAL_ERR_CORRUPT_WAL       = 10,
    CORE_WAL_ERR_CONSERVATION      = 11,
    CORE_WAL_ERR_BAD_FEE_BPS       = 12
} core_wal_status_t;

typedef struct {
    uint32_t from_acct;
    uint32_t to_acct;
    uint32_t fee_acct;
    uint32_t fee_bps; /* 0..10000 */
    uint64_t amount;  /* gross debit from from_acct */
    uint64_t nonce;
} core_tx_t;

typedef struct {
    uint32_t valid;
    core_wal_status_t status;
    uint64_t gross_amount;
    uint64_t fee_amount;
    uint64_t net_amount;
} core_tx_quote_t;

typedef enum {
    CORE_WAL_OP_COMMIT   = 1,
    CORE_WAL_OP_ROLLBACK = 2
} core_wal_op_t;

typedef struct {
    uint64_t seq;
    uint64_t tx_id;
    uint32_t op;
    uint32_t target_seq;
    uint32_t from_acct;
    uint32_t to_acct;
    uint32_t fee_acct;
    uint32_t rolled_back;
    uint64_t net_amount;
    uint64_t fee_amount;
    uint64_t prev_hash;
    uint64_t entry_hash;
} core_wal_entry_t;

typedef struct {
    uint32_t account_count;
    uint32_t entry_count;
    uint64_t initial_balances[CORE_WAL_MAX_ACCOUNTS];
    uint64_t balances[CORE_WAL_MAX_ACCOUNTS];
    uint64_t total_supply;
    uint64_t next_seq;
    uint64_t last_hash;
    core_wal_entry_t entries[CORE_WAL_MAX_ENTRIES];
} core_wal_ledger_t;

core_wal_status_t core_wal_init(core_wal_ledger_t *ledger, uint32_t account_count,
                                const uint64_t *initial_balances);
core_wal_status_t core_wal_preview_quote(const core_wal_ledger_t *ledger, const core_tx_t *tx,
                                         core_tx_quote_t *out_quote);
core_wal_status_t core_wal_commit_tx(core_wal_ledger_t *ledger, const core_tx_t *tx,
                                     uint64_t *out_seq);
core_wal_status_t core_wal_rollback_tx(core_wal_ledger_t *ledger, uint64_t target_seq,
                                       uint64_t *out_rollback_seq);
bool core_wal_check_conservation(const core_wal_ledger_t *ledger, uint64_t *out_sum);
core_wal_status_t core_wal_verify_recovery(const core_wal_ledger_t *ledger);
const char *core_wal_status_name(core_wal_status_t st);

#ifdef __cplusplus
}
#endif

#endif /* CORE_RING0_H */
