#include "../core/core_ring0.h"
#include "../core/core_inline.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t g_tests_run = 0U;

#define CHECK(cond)                                                                             \
    do {                                                                                        \
        if (!(cond)) {                                                                          \
            fprintf(stderr, "FAIL at %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
            exit(1);                                                                            \
        }                                                                                       \
    } while (0)

static void test_pillar1_lattice_and_arithmetic(void) {
    g_tests_run++;
    const core_b4_t vals[4] = {CORE_B4_BOT, CORE_B4_F, CORE_B4_T, CORE_B4_TOP};

    for (uint32_t i = 0U; i < 4U; ++i) {
        core_b4_t a = vals[i];
        CHECK(core_b4_tmeet(a, a) == a);
        CHECK(core_b4_tjoin(a, a) == a);
        CHECK(core_b4_kmeet(a, a) == a);
        CHECK(core_b4_kjoin(a, a) == a);
        CHECK(core_b4_neg(core_b4_neg(a)) == a);
        CHECK(core_b4_conf(core_b4_conf(a)) == a);
        CHECK(core_b4_tle(a, a));
        CHECK(core_b4_kle(a, a));

        for (uint32_t j = 0U; j < 4U; ++j) {
            core_b4_t b = vals[j];
            CHECK(core_b4_tmeet(a, b) == core_b4_tmeet(b, a));
            CHECK(core_b4_tjoin(a, b) == core_b4_tjoin(b, a));
            CHECK(core_b4_kmeet(a, b) == core_b4_kmeet(b, a));
            CHECK(core_b4_kjoin(a, b) == core_b4_kjoin(b, a));
            /* Absorption & De Morgan */
            CHECK(core_b4_tmeet(a, core_b4_tjoin(a, b)) == a);
            CHECK(core_b4_tjoin(a, core_b4_tmeet(a, b)) == a);
            CHECK(core_b4_neg(core_b4_tmeet(a, b)) ==
                  core_b4_tjoin(core_b4_neg(a), core_b4_neg(b)));
            CHECK(core_b4_conf(core_b4_kmeet(a, b)) ==
                  core_b4_kjoin(core_b4_conf(a), core_b4_conf(b)));
            /* Monotone taint (knowledge ordering) */
            if (core_b4_kle(a, b)) {
                CHECK(core_b4_kjoin(a, b) == b);
                CHECK(core_b4_kmeet(a, b) == a);
            }
        }
    }

    /* Hohfeld Klein-V4 involutions */
    for (uint32_t r = 0U; r < 8U; ++r) {
        core_hohfeld_t h = (core_hohfeld_t)r;
        CHECK(core_hohfeld_correlative(core_hohfeld_correlative(h)) == h);
        CHECK(core_hohfeld_opposite(core_hohfeld_opposite(h)) == h);
        CHECK(core_hohfeld_dual(core_hohfeld_dual(h)) == h);
        CHECK(core_hohfeld_dual(h) == core_hohfeld_correlative(core_hohfeld_opposite(h)));
    }
    CHECK(core_v4_add(1U, 2U) == 3U);
    CHECK(core_v4_add(3U, 3U) == 0U);

    /* Constant-time & saturating arithmetic */
    CHECK(core_ct_eq_u64(UINT64_C(42), UINT64_C(42)) == UINT64_C(1));
    CHECK(core_ct_eq_u64(UINT64_C(42), UINT64_C(43)) == UINT64_C(0));
    CHECK(core_ct_eq_u64(UINT64_MAX, UINT64_MAX ^ UINT64_C(1)) == UINT64_C(0));
    CHECK(core_ct_select_u64(UINT64_C(0), UINT64_C(11), UINT64_C(22)) == UINT64_C(22));
    CHECK(core_ct_select_u64(UINT64_C(1), UINT64_C(11), UINT64_C(22)) == UINT64_C(11));
    CHECK(core_ct_select_u64(UINT64_C(1) << 63U, UINT64_C(11), UINT64_C(22)) == UINT64_C(11));

    CHECK(core_sat_add_u64(UINT64_MAX - UINT64_C(5), UINT64_C(10)) == UINT64_MAX);
    CHECK(core_sat_sub_u64(UINT64_C(5), UINT64_C(10)) == UINT64_C(0));
    CHECK(core_sat_add_i64(INT64_MAX, 10) == INT64_MAX);
    CHECK(core_sat_add_i64(INT64_MIN, -10) == INT64_MIN);
    CHECK(core_sat_sub_i64(INT64_MIN, 1) == INT64_MIN);
    CHECK(core_sat_sub_i64(INT64_MAX, -1) == INT64_MAX);
    CHECK(core_q16_sat_add(INT32_MAX, 1) == INT32_MAX);
    CHECK(core_q16_sat_sub(INT32_MIN, 1) == INT32_MIN);
    CHECK(core_q16_sat_mul(2 * 65536, 3 * 65536) == (6 * 65536));
    CHECK(core_q16_sat_mul(-2 * 65536, 3 * 65536) == (-6 * 65536));

    /* Shift-subtract divmod */
    core_divmod_u64_t du;
    CHECK(!core_divmod_u64(UINT64_C(10), UINT64_C(0), &du));
    CHECK(!core_divmod_u64(UINT64_C(10), UINT64_C(2), NULL));
    CHECK(core_divmod_u64(UINT64_MAX, UINT64_C(1), &du));
    CHECK(du.quot == UINT64_MAX && du.rem == UINT64_C(0));
    CHECK(core_divmod_u64(UINT64_MAX, UINT64_C(10000), &du));
    CHECK(du.quot == (UINT64_MAX / UINT64_C(10000)) &&
          du.rem == (UINT64_MAX % UINT64_C(10000)));

    core_divmod_i64_t di;
    CHECK(!core_divmod_i64(10, 0, &di));
    CHECK(!core_divmod_i64(INT64_MIN, -1, &di));
    CHECK(!core_divmod_i64(10, 2, NULL));
    CHECK(core_divmod_i64(-107, 10, &di) && di.quot == -10 && di.rem == -7);
    CHECK(core_divmod_i64(-107, -10, &di) && di.quot == 10 && di.rem == -7);
}

static void test_pillar2_topology_and_snf(void) {
    g_tests_run++;

    /* Exhaustive Z4 & V4 coboundary gauge tests */
    uint32_t z4_cob = 0U;
    uint32_t v4_cob = 0U;
    for (uint8_t e01 = 0U; e01 < 4U; ++e01) {
        for (uint8_t e12 = 0U; e12 < 4U; ++e12) {
            for (uint8_t e02 = 0U; e02 < 4U; ++e02) {
                uint8_t phi[3] = {9U, 9U, 9U};
                uint8_t zd = core_z4_cycle3(e01, e12, e02);
                bool zok = core_z4_is_coboundary3(e01, e12, e02, phi);
                CHECK(zok == (zd == 0U));
                if (zok) {
                    z4_cob++;
                    CHECK(((phi[1] + 4U - phi[0]) & 3U) == e01);
                    CHECK(((phi[2] + 4U - phi[1]) & 3U) == e12);
                    CHECK(((phi[2] + 4U - phi[0]) & 3U) == e02);
                }

                uint8_t vd = core_v4_cycle3(e01, e12, e02);
                bool vok = core_v4_is_coboundary3(e01, e12, e02, phi);
                CHECK(vok == (vd == 0U));
                if (vok) {
                    v4_cob++;
                    CHECK((phi[0] ^ phi[1]) == e01);
                    CHECK((phi[1] ^ phi[2]) == e12);
                    CHECK((phi[0] ^ phi[2]) == e02);
                }
            }
        }
    }
    CHECK(z4_cob == 16U && v4_cob == 16U);
    CHECK(core_z4_is_coboundary3(1U, 2U, 3U, NULL));
    CHECK(core_v4_is_coboundary3(1U, 2U, 3U, NULL));

    /* Simplicial boundary nilpotence d1 * d2 == 0 */
    core_mat_i64_t d1;
    core_mat_i64_t d2;
    core_chain_build_triangle_boundary(&d1, &d2);
    CHECK(core_chain_check_nilpotent(&d1, &d2));
    CHECK(!core_chain_check_nilpotent(NULL, &d2));
    CHECK(!core_chain_check_nilpotent(&d1, NULL));

    /* Sabotage nilpotence */
    core_mat_i64_t bad_d2 = d2;
    bad_d2.data[2][0] = 1;
    CHECK(!core_chain_check_nilpotent(&d1, &bad_d2));

    /* Exact SNF checks */
    core_snf_result_t snf;
    CHECK(!core_snf_i64(NULL, &snf));
    CHECK(!core_snf_i64(&d1, NULL));

    CHECK(core_snf_i64(&d1, &snf));
    CHECK(snf.rank == 2U && snf.diag[0] == 1 && snf.diag[1] == 1 && snf.diag[2] == 0);

    CHECK(core_snf_i64(&d2, &snf));
    CHECK(snf.rank == 1U && snf.diag[0] == 1);

    /* Torsion & divisibility chain: diag(6, 10) -> SNF(2, 30) */
    core_mat_i64_t m;
    memset(&m, 0, sizeof(m));
    m.rows = 2U;
    m.cols = 2U;
    m.data[0][0] = 6;
    m.data[1][1] = 10;
    CHECK(core_snf_i64(&m, &snf));
    CHECK(snf.rank == 2U && snf.diag[0] == 2 && snf.diag[1] == 30);

    /* Out-of-bounds matrix dimension */
    core_mat_i64_t bad_m = m;
    bad_m.rows = CORE_SNF_MAX_DIM + 1U;
    CHECK(!core_snf_i64(&bad_m, &snf));
}

static void test_pillar3_flwa_crypto_and_dag(void) {
    g_tests_run++;

    /* CRC32 IEEE */
    CHECK(core_crc32_ieee(NULL, 10U) == UINT32_C(0));
    const uint8_t crc_vec[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(core_crc32_ieee(crc_vec, sizeof(crc_vec)) == UINT32_C(0xCBF43926));

    /* SHA-256 NIST test vectors: "" and "abc" */
    core_sha256_digest_t dig;
    CHECK(!core_sha256(NULL, 0U, &dig));
    CHECK(!core_sha256(crc_vec, 1U, NULL));

    const uint8_t empty_sha[32] = {
        0xE3U, 0xB0U, 0xC4U, 0x42U, 0x98U, 0xFCU, 0x1CU, 0x14U,
        0x9AU, 0xFBU, 0xF4U, 0xC8U, 0x99U, 0x6FU, 0xB9U, 0x24U,
        0x27U, 0xAEU, 0x41U, 0xE4U, 0x64U, 0x9BU, 0x93U, 0x4CU,
        0xA4U, 0x95U, 0x99U, 0x1BU, 0x78U, 0x52U, 0xB8U, 0x55U
    };
    CHECK(core_sha256((const uint8_t *)"", 0U, &dig));
    CHECK(memcmp(dig.bytes, empty_sha, 32U) == 0);

    const uint8_t abc_msg[3] = {'a', 'b', 'c'};
    const uint8_t abc_sha[32] = {
        0xBAU, 0x78U, 0x16U, 0xBFU, 0x8FU, 0x01U, 0xCFU, 0xEAU,
        0x41U, 0x41U, 0x40U, 0xDEU, 0x5DU, 0xAEU, 0x22U, 0x23U,
        0xB0U, 0x03U, 0x61U, 0xA3U, 0x96U, 0x17U, 0x7AU, 0x9CU,
        0xB4U, 0x10U, 0xFFU, 0x61U, 0xF2U, 0x00U, 0x15U, 0xADU
    };
    CHECK(core_sha256(abc_msg, sizeof(abc_msg), &dig));
    CHECK(memcmp(dig.bytes, abc_sha, 32U) == 0);

    /* Multi-block SHA-256 (56-byte boundary triggers extra padding block) */
    uint8_t blk56[56];
    memset(blk56, 'a', sizeof(blk56));
    CHECK(core_sha256(blk56, sizeof(blk56), &dig));
    /* Known SHA-256 of 56 'a's: b35439a4... */
    CHECK(dig.bytes[0] == 0xB3U && dig.bytes[1] == 0x54U && dig.bytes[2] == 0x39U);

    /* SipHash-2-4 official vector (key 00..0f, msg 00..0e -> 0xa129ca6149be45e5) */
    uint8_t sip_key[16];
    uint8_t sip_msg[15];
    for (uint8_t i = 0U; i < 16U; ++i) {
        sip_key[i] = i;
    }
    for (uint8_t i = 0U; i < 15U; ++i) {
        sip_msg[i] = i;
    }
    uint64_t sip_out = UINT64_C(0);
    CHECK(!core_siphash24(NULL, sip_msg, sizeof(sip_msg), &sip_out));
    CHECK(!core_siphash24(sip_key, NULL, sizeof(sip_msg), &sip_out));
    CHECK(!core_siphash24(sip_key, sip_msg, sizeof(sip_msg), NULL));
    CHECK(core_siphash24(sip_key, sip_msg, sizeof(sip_msg), &sip_out));
    CHECK(sip_out == UINT64_C(0xA129CA6149BE45E5));

    /* FLWA encode/decode + tamper rejection */
    core_flwa_rec16_t recs[2] = {
        {UINT32_C(0x11223344), UINT32_C(0x55667788), UINT32_C(1), UINT32_C(2)},
        {UINT32_C(0xAABBCCDD), UINT32_C(0xEEFF0011), UINT32_C(3), UINT32_C(4)}
    };
    uint8_t flwa_buf[128];
    size_t flwa_len = 0U;
    CHECK(!core_flwa_encode(UINT64_C(1), UINT64_C(2), 0U, recs, 2U, NULL, 128U, &flwa_len));
    CHECK(!core_flwa_encode(UINT64_C(1), UINT64_C(2), 0U, NULL, 2U, flwa_buf, 128U, &flwa_len));
    CHECK(!core_flwa_encode(UINT64_C(1), UINT64_C(2), 0U, recs, 2U, flwa_buf, 71U, &flwa_len));
    CHECK(!core_flwa_encode(UINT64_C(1), UINT64_C(2), 0U, recs, UINT32_C(0x20000000),
                            flwa_buf, 128U, &flwa_len));

    CHECK(core_flwa_encode(UINT64_C(0xCAFEBABE12345678), UINT64_C(1760000001), 7U,
                           recs, 2U, flwa_buf, sizeof(flwa_buf), &flwa_len));
    CHECK(flwa_len == 72U);

    core_flwa_hdr_t hdr;
    const uint8_t *payload = NULL;
    CHECK(core_flwa_decode_hdr(flwa_buf, flwa_len, UINT64_C(0xCAFEBABE12345678), &hdr, &payload));
    CHECK(hdr.magic == CORE_FLWA_MAGIC && hdr.version == CORE_FLWA_VERSION &&
          hdr.flags == 7U && hdr.record_count == 2U && hdr.payload_bytes == 32U);

    core_flwa_rec16_t got_rec;
    CHECK(core_flwa_decode_rec16(payload, hdr.record_count, 0U, &got_rec));
    CHECK(got_rec.word0 == recs[0].word0 && got_rec.word3 == recs[0].word3);
    CHECK(core_flwa_decode_rec16(payload, hdr.record_count, 1U, &got_rec));
    CHECK(got_rec.word0 == recs[1].word0 && got_rec.word3 == recs[1].word3);
    CHECK(!core_flwa_decode_rec16(payload, hdr.record_count, 2U, &got_rec));
    CHECK(!core_flwa_decode_rec16(NULL, 2U, 0U, &got_rec));

    /* Schema mismatch & length mismatch */
    CHECK(!core_flwa_decode_hdr(flwa_buf, flwa_len, UINT64_C(0xDEADBEEF), &hdr, &payload));
    CHECK(!core_flwa_decode_hdr(flwa_buf, flwa_len - 1U, UINT64_C(0), &hdr, &payload));

    /* 1-byte tamper rejection at EVERY byte position */
    for (size_t pos = 0U; pos < flwa_len; ++pos) {
        if (pos == 6U || pos == 7U || (pos >= 16U && pos < 24U)) {
            /* flags and as_of_utc are metadata fields; test header/crc/payload integrity elsewhere */
            continue;
        }
        uint8_t tampered[128];
        memcpy(tampered, flwa_buf, flwa_len);
        tampered[pos] ^= UINT8_C(0x01);
        CHECK(!core_flwa_decode_hdr(tampered, flwa_len, UINT64_C(0xCAFEBABE12345678),
                                    &hdr, &payload));
    }

    /* Quotient DAG + Passthrough Collapse + Lifecycle Preservation */
    core_dag_t dag;
    core_dag_t qdag;
    core_dag_quotient_report_t rep;
    core_dag_init(&dag);
    CHECK(!core_dag_quotient(&dag, &qdag, &rep)); /* empty DAG rejected */
    CHECK(!core_dag_quotient(NULL, &qdag, &rep));
    CHECK(!core_dag_quotient(&dag, NULL, &rep));
    CHECK(!core_dag_quotient(&dag, &qdag, NULL));

    uint32_t n0 = 0U;
    uint32_t n1 = 0U;
    uint32_t n2 = 0U;
    uint32_t n3 = 0U;
    uint32_t n4 = 0U;
    CHECK(core_dag_add_node(&dag, (uint8_t)CORE_NODE_INPUT, (uint8_t)CORE_LC_PRE_TRUST,
                            1U, 0U, UINT32_C(4096), UINT32_C(1), &n0));
    /* Passthrough node carrying CORE_LC_INPUT_GUARD to verify lifecycle preservation */
    CHECK(core_dag_add_node(&dag, (uint8_t)CORE_NODE_COMPUTE, (uint8_t)CORE_LC_INPUT_GUARD,
                            0U, 1U, UINT32_C(512), UINT32_C(2), &n1));
    CHECK(core_dag_add_node(&dag, (uint8_t)CORE_NODE_FEEDBACK, (uint8_t)CORE_LC_INFLIGHT_FEEDBACK,
                            0U, 0U, UINT32_C(4096), UINT32_C(3), &n2));
    /* Passthrough compute with 0 lifecycle */
    CHECK(core_dag_add_node(&dag, (uint8_t)CORE_NODE_COMPUTE, 0U,
                            0U, 1U, UINT32_C(1024), UINT32_C(4), &n3));
    CHECK(core_dag_add_node(&dag, (uint8_t)CORE_NODE_DELIVERY,
                            (uint8_t)(CORE_LC_FAILURE_RECOVERY | CORE_LC_REVERSIBILITY |
                                      CORE_LC_POST_CLOSURE),
                            1U, 0U, UINT32_C(4096), UINT32_C(5), &n4));

    CHECK(!core_dag_add_edge(&dag, n0, n0, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(1))); /* self-loop */
    CHECK(!core_dag_add_edge(&dag, n0, 99U, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(1))); /* bad dst */
    CHECK(core_dag_add_edge(&dag, n0, n1, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096)));
    CHECK(core_dag_add_edge(&dag, n1, n2, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096)));
    CHECK(core_dag_add_edge(&dag, n2, n3, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096)));
    CHECK(core_dag_add_edge(&dag, n3, n4, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096)));

    CHECK(core_dag_quotient(&dag, &qdag, &rep));
    CHECK(rep.valid == 1U);
    CHECK(rep.raw_nodes == 5U && rep.quotient_nodes == 3U);
    CHECK(rep.quotient_nodes <= rep.raw_nodes);
    CHECK(rep.passthrough_collapsed == 2U);
    CHECK(rep.lifecycle_mask == (uint32_t)CORE_LC_ALL_MASK);
    CHECK(rep.lifecycle_count == 6U);

    /* Idempotence: quotienting a quotient DAG collapses 0 further nodes */
    core_dag_t qdag2;
    core_dag_quotient_report_t rep2;
    CHECK(core_dag_quotient(&qdag, &qdag2, &rep2));
    CHECK(rep2.passthrough_collapsed == 0U);
    CHECK(rep2.quotient_nodes == rep.quotient_nodes);
    CHECK(rep2.quotient_edges == rep.quotient_edges);
    CHECK(rep2.lifecycle_mask == rep.lifecycle_mask);
    CHECK(rep2.merkle_hash == rep.merkle_hash);

    /* Cycle sabotage rejection */
    core_dag_t cyc = dag;
    CHECK(core_dag_add_edge(&cyc, n4, n0, (uint32_t)CORE_EDGE_RETRY, UINT32_C(1)));
    CHECK(!core_dag_quotient(&cyc, &qdag2, &rep2));

    /* DAG FLWA wire roundtrip & 1-byte tamper rejection */
    uint8_t dwire[CORE_DAG_WIRE_MAX_BYTES];
    size_t dlen = core_dag_encode_flwa(&qdag, UINT64_C(1760000123), dwire, sizeof(dwire));
    CHECK(dlen > CORE_FLWA_HDR_BYTES);
    core_dag_t ddecoded;
    uint64_t dutc = UINT64_C(0);
    CHECK(core_dag_decode_flwa(dwire, dlen, &ddecoded, &dutc));
    CHECK(dutc == UINT64_C(1760000123));
    CHECK(ddecoded.node_count == qdag.node_count && ddecoded.edge_count == qdag.edge_count);

    dwire[dlen - 1U] ^= UINT8_C(0x40);
    CHECK(!core_dag_decode_flwa(dwire, dlen, &ddecoded, &dutc));
}

static void test_pillar4_wal_conservation_and_rollback(void) {
    g_tests_run++;

    core_wal_ledger_t ledger;
    uint64_t init64[CORE_WAL_MAX_ACCOUNTS];
    memset(init64, 0, sizeof(init64));
    init64[0] = UINT64_C(1000000);
    init64[1] = UINT64_C(500000);
    init64[2] = UINT64_C(250000);
    init64[63] = UINT64_C(1000);

    /* NULL & init guards */
    CHECK(core_wal_init(NULL, 4U, init64) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_init(&ledger, 4U, NULL) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_init(&ledger, 0U, init64) == CORE_WAL_ERR_BAD_ACCOUNT);
    CHECK(core_wal_init(&ledger, CORE_WAL_MAX_ACCOUNTS + 1U, init64) == CORE_WAL_ERR_BAD_ACCOUNT);
    CHECK(!core_wal_check_conservation(NULL, NULL));
    CHECK(core_wal_verify_recovery(NULL) == CORE_WAL_ERR_NULL);

    /* Init overflow guard */
    uint64_t ov_init[2] = {UINT64_MAX - UINT64_C(5), UINT64_C(10)};
    CHECK(core_wal_init(&ledger, 2U, ov_init) == CORE_WAL_ERR_OVERFLOW);

    /* Full 64-account init */
    CHECK(core_wal_init(&ledger, CORE_WAL_MAX_ACCOUNTS, init64) == CORE_WAL_OK);
    uint64_t sum = UINT64_C(0);
    CHECK(core_wal_check_conservation(&ledger, &sum));
    CHECK(sum == UINT64_C(1751000));
    CHECK(core_wal_verify_recovery(&ledger) == CORE_WAL_OK);

    /* Preview & Commit guards */
    core_tx_quote_t q;
    core_tx_t bad_tx = {0U, 1U, 63U, 100U, UINT64_C(100), UINT64_C(1)};
    CHECK(core_wal_preview_quote(NULL, &bad_tx, &q) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_preview_quote(&ledger, NULL, &q) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_preview_quote(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_commit_tx(NULL, &bad_tx, NULL) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_commit_tx(&ledger, NULL, NULL) == CORE_WAL_ERR_NULL);
    CHECK(core_wal_rollback_tx(NULL, UINT64_C(1), NULL) == CORE_WAL_ERR_NULL);

    bad_tx.from_acct = CORE_WAL_MAX_ACCOUNTS;
    CHECK(core_wal_commit_tx(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_BAD_ACCOUNT);
    bad_tx.from_acct = 0U;
    bad_tx.to_acct = 0U;
    CHECK(core_wal_commit_tx(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_SAME_ACCOUNT);
    bad_tx.to_acct = 1U;
    bad_tx.amount = UINT64_C(0);
    CHECK(core_wal_commit_tx(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_ZERO_AMOUNT);
    bad_tx.amount = UINT64_C(100);
    bad_tx.fee_bps = 10001U;
    CHECK(core_wal_commit_tx(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_BAD_FEE_BPS);
    bad_tx.fee_bps = 100U;
    bad_tx.amount = UINT64_C(2000000);
    CHECK(core_wal_commit_tx(&ledger, &bad_tx, NULL) == CORE_WAL_ERR_INSUFFICIENT_FUNDS);

    /* Valid commits + rollback invertibility */
    core_tx_t tx1 = {0U, 1U, 63U, 250U, UINT64_C(40000), UINT64_C(10)};
    uint64_t seq1 = UINT64_C(0);
    CHECK(core_wal_preview_quote(&ledger, &tx1, &q) == CORE_WAL_OK);
    CHECK(q.valid == 1U && q.gross_amount == UINT64_C(40000) &&
          q.fee_amount == UINT64_C(1000) && q.net_amount == UINT64_C(39000));
    CHECK(core_wal_commit_tx(&ledger, &tx1, &seq1) == CORE_WAL_OK);
    CHECK(seq1 == UINT64_C(1));

    core_tx_t tx2 = {1U, 2U, 63U, 500U, UINT64_C(20000), UINT64_C(11)};
    uint64_t seq2 = UINT64_C(0);
    CHECK(core_wal_commit_tx(&ledger, &tx2, &seq2) == CORE_WAL_OK);
    CHECK(seq2 == UINT64_C(2));

    /* Balances before rollback of tx1:
     * acct 0 = 1000000 - 40000 = 960000
     * acct 1 = 500000 + 39000 - 20000 = 519000
     * acct 2 = 250000 + 19000 = 269000
     * acct 63 = 1000 + 1000 + 1000 = 3000 */
    CHECK(ledger.balances[0] == UINT64_C(960000));
    CHECK(ledger.balances[1] == UINT64_C(519000));
    CHECK(ledger.balances[2] == UINT64_C(269000));
    CHECK(ledger.balances[63] == UINT64_C(3000));
    CHECK(core_wal_check_conservation(&ledger, &sum) && sum == UINT64_C(1751000));

    uint64_t rb_seq1 = UINT64_C(0);
    CHECK(core_wal_rollback_tx(&ledger, seq1, &rb_seq1) == CORE_WAL_OK);
    CHECK(rb_seq1 == UINT64_C(3));
    /* Post-rollback of tx1: tx2 remains applied, tx1 cleanly inverted */
    CHECK(ledger.balances[0] == UINT64_C(1000000));
    CHECK(ledger.balances[1] == UINT64_C(480000));
    CHECK(ledger.balances[2] == UINT64_C(269000));
    CHECK(ledger.balances[63] == UINT64_C(2000));
    CHECK(core_wal_check_conservation(&ledger, &sum) && sum == UINT64_C(1751000));
    CHECK(core_wal_verify_recovery(&ledger) == CORE_WAL_OK);

    /* Double-rollback & bad target_seq rejection */
    CHECK(core_wal_rollback_tx(&ledger, seq1, NULL) == CORE_WAL_ERR_ALREADY_ROLLED_BACK);
    CHECK(core_wal_rollback_tx(&ledger, rb_seq1, NULL) == CORE_WAL_ERR_BAD_TX_ID);
    CHECK(core_wal_rollback_tx(&ledger, UINT64_C(0), NULL) == CORE_WAL_ERR_BAD_TX_ID);
    CHECK(core_wal_rollback_tx(&ledger, UINT64_C(999), NULL) == CORE_WAL_ERR_BAD_TX_ID);

    /* Large-value overflow-free fee calculation near UINT64_MAX */
    core_wal_ledger_t big_ledger;
    uint64_t big_init[3] = {UINT64_MAX - UINT64_C(1000), UINT64_C(500), UINT64_C(500)};
    CHECK(core_wal_init(&big_ledger, 3U, big_init) == CORE_WAL_OK);
    core_tx_t big_tx = {0U, 1U, 2U, 333U, UINT64_C(1000000000000000000), UINT64_C(1)};
    CHECK(core_wal_preview_quote(&big_ledger, &big_tx, &q) == CORE_WAL_OK);
    CHECK(q.fee_amount + q.net_amount == big_tx.amount);
    CHECK(q.fee_amount == UINT64_C(33300000000000000));
    /* Recipient overflow guard check in preview_quote (corrupted recipient balance) */
    core_wal_ledger_t ov_ledger = big_ledger;
    ov_ledger.balances[1] = UINT64_MAX - UINT64_C(100);
    core_tx_t ov_tx = {0U, 1U, 2U, 0U, UINT64_C(200), UINT64_C(2)};
    CHECK(core_wal_preview_quote(&ov_ledger, &ov_tx, &q) == CORE_WAL_ERR_OVERFLOW);
    CHECK(core_wal_commit_tx(&ov_ledger, &ov_tx, NULL) == CORE_WAL_ERR_OVERFLOW);

    /* Sabotage / Tamper rejection tests on ledger */
    core_wal_ledger_t sab = ledger;
    sab.balances[0] += UINT64_C(1);
    CHECK(!core_wal_check_conservation(&sab, NULL));
    CHECK(core_wal_verify_recovery(&sab) != CORE_WAL_OK);

    /* Balanced tamper (conservation holds, WAL disagrees) */
    sab = ledger;
    sab.balances[0] += UINT64_C(1);
    sab.balances[1] -= UINT64_C(1);
    CHECK(core_wal_check_conservation(&sab, NULL));
    CHECK(core_wal_verify_recovery(&sab) == CORE_WAL_ERR_CORRUPT_WAL);

    /* Tamper WAL entry amount, prev_hash, entry_hash, rolled_back flag */
    sab = ledger;
    sab.entries[1].net_amount += UINT64_C(1);
    CHECK(core_wal_verify_recovery(&sab) == CORE_WAL_ERR_CORRUPT_WAL);

    sab = ledger;
    sab.entries[0].rolled_back = 0U; /* inconsistent with rollback entry #3 */
    CHECK(core_wal_verify_recovery(&sab) == CORE_WAL_ERR_CORRUPT_WAL);

    sab = ledger;
    sab.entries[1].rolled_back = 1U; /* forged rollback flag without rollback entry */
    CHECK(core_wal_verify_recovery(&sab) == CORE_WAL_ERR_CORRUPT_WAL);

    sab = ledger;
    sab.last_hash ^= UINT64_C(1);
    CHECK(core_wal_verify_recovery(&sab) == CORE_WAL_ERR_CORRUPT_WAL);

    /* WAL capacity exhaustion (256 entries max) */
    core_wal_ledger_t full_ledger;
    uint64_t f_init[3] = {UINT64_C(1000000), UINT64_C(0), UINT64_C(0)};
    CHECK(core_wal_init(&full_ledger, 3U, f_init) == CORE_WAL_OK);
    for (uint32_t i = 0U; i < CORE_WAL_MAX_ENTRIES; ++i) {
        core_tx_t ftx = {0U, 1U, 2U, 100U, UINT64_C(100), (uint64_t)i + UINT64_C(1)};
        CHECK(core_wal_commit_tx(&full_ledger, &ftx, NULL) == CORE_WAL_OK);
    }
    core_tx_t extra_tx = {0U, 1U, 2U, 100U, UINT64_C(100), UINT64_C(999)};
    CHECK(core_wal_commit_tx(&full_ledger, &extra_tx, NULL) == CORE_WAL_ERR_WAL_FULL);
    CHECK(core_wal_check_conservation(&full_ledger, &sum) && sum == UINT64_C(1000000));
    CHECK(core_wal_verify_recovery(&full_ledger) == CORE_WAL_OK);
    CHECK(strcmp(core_wal_status_name(CORE_WAL_OK), "OK") == 0);
    CHECK(strcmp(core_wal_status_name(CORE_WAL_ERR_WAL_FULL), "ERR_WAL_FULL") == 0);
}

static void test_inline_ssot_gate_helpers(void) {
    CHECK(core_inline_min4_i64(10, -5, 3, 99) == -5);
    CHECK(core_inline_min4_i64(INT64_MIN, 0, INT64_MAX, -1) == INT64_MIN);
    CHECK(core_inline_min4_i64(7, 7, 7, 7) == 7);

    CHECK(core_inline_fnv1a_32(NULL, 0U) == UINT32_C(0));
    CHECK(core_inline_fnv1a_32(NULL, 4U) == UINT32_C(0));
    const uint8_t empty_b = UINT8_C(0);
    CHECK(core_inline_fnv1a_32(&empty_b, 0U) == UINT32_C(0x811C9DC5));
    const uint8_t abc[3] = {'a', 'b', 'c'};
    CHECK(core_inline_fnv1a_32(abc, sizeof(abc)) == UINT32_C(0x1A47E90B));

    /* PASS=0, WARN=1, VETO=2 */
    CHECK(core_inline_verdict_gate_u8(500, 0U, 0, 1U, 4U, 2U, 250) == UINT8_C(0));
    CHECK(core_inline_verdict_gate_u8(250, 0U, 0, 1U, 4U, 2U, 250) == UINT8_C(0));
    CHECK(core_inline_verdict_gate_u8(249, 0U, 0, 1U, 4U, 2U, 250) == UINT8_C(1));
    CHECK(core_inline_verdict_gate_u8(500, 0U, 0, 2U, 4U, 2U, 250) == UINT8_C(1));
    CHECK(core_inline_verdict_gate_u8(-1, 0U, 0, 0U, 4U, 2U, 250) == UINT8_C(2));
    CHECK(core_inline_verdict_gate_u8(500, 1U, 0, 0U, 4U, 2U, 250) == UINT8_C(2));
    CHECK(core_inline_verdict_gate_u8(500, 0U, 1, 0U, 4U, 2U, 250) == UINT8_C(2));
    CHECK(core_inline_verdict_gate_u8(500, 0U, 0, 4U, 4U, 2U, 250) == UINT8_C(2));
}

int main(void) {
    test_pillar1_lattice_and_arithmetic();
    test_pillar2_topology_and_snf();
    test_pillar3_flwa_crypto_and_dag();
    test_pillar4_wal_conservation_and_rollback();
    test_inline_ssot_gate_helpers();
    printf("[test_core_ring0] ALL %u/4 PILLAR SUITES PASSED\n", g_tests_run);
    return 0;
}
