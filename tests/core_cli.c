#include "../core/core_ring0.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static double elapsed_ms(clock_t t0, clock_t t1) {
    if (t1 <= t0) {
        return 0.001;
    }
    return ((double)(t1 - t0) * 1000.0) / (double)CLOCKS_PER_SEC;
}

static void build_sample_dag(core_dag_t *dag) {
    uint32_t n0 = 0U;
    uint32_t n1 = 0U;
    uint32_t n2 = 0U;
    uint32_t n3 = 0U;
    uint32_t n4 = 0U;
    uint32_t n5 = 0U;
    uint32_t n6 = 0U;
    uint32_t n7 = 0U;
    uint32_t n8 = 0U;

    core_dag_init(dag);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_INPUT, (uint8_t)CORE_LC_PRE_TRUST,
                            1U, 0U, UINT32_C(4096), UINT32_C(0x1001), &n0);
    /* Passthrough wrapper 1 */
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_COMPUTE, 0U,
                            0U, 1U, UINT32_C(1024), UINT32_C(0x1002), &n1);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_GUARD, (uint8_t)CORE_LC_INPUT_GUARD,
                            0U, 0U, UINT32_C(8192), UINT32_C(0x1003), &n2);
    /* Passthrough wrapper 2 */
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_COMPUTE, 0U,
                            0U, 1U, UINT32_C(1024), UINT32_C(0x1004), &n3);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_FEEDBACK, (uint8_t)CORE_LC_INFLIGHT_FEEDBACK,
                            0U, 0U, UINT32_C(4096), UINT32_C(0x1005), &n4);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_RECOVERY,
                            (uint8_t)(CORE_LC_FAILURE_RECOVERY | CORE_LC_REVERSIBILITY),
                            0U, 0U, UINT32_C(12288), UINT32_C(0x1006), &n5);
    /* Passthrough wrapper 3 */
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_COMPUTE, 0U,
                            0U, 1U, UINT32_C(512), UINT32_C(0x1007), &n6);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_PERSIST, (uint8_t)CORE_LC_POST_CLOSURE,
                            0U, 0U, UINT32_C(8192), UINT32_C(0x1008), &n7);
    (void)core_dag_add_node(dag, (uint8_t)CORE_NODE_DELIVERY, 0U,
                            1U, 0U, UINT32_C(4096), UINT32_C(0x1009), &n8);

    (void)core_dag_add_edge(dag, n0, n1, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n1, n2, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n2, n3, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n3, n4, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n2, n5, (uint32_t)CORE_EDGE_FALLBACK, UINT32_C(2048));
    (void)core_dag_add_edge(dag, n4, n6, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n6, n7, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
    (void)core_dag_add_edge(dag, n5, n7, (uint32_t)CORE_EDGE_COMPENSATE, UINT32_C(2048));
    (void)core_dag_add_edge(dag, n7, n8, (uint32_t)CORE_EDGE_HAPPY, UINT32_C(4096));
}

static int cmd_selftest(bool json_out) {
    uint32_t checks = 0U;

    /* Pillar 1 */
    if (core_b4_tmeet(CORE_B4_T, CORE_B4_F) != CORE_B4_F ||
        core_b4_tjoin(CORE_B4_T, CORE_B4_F) != CORE_B4_T ||
        core_b4_kjoin(CORE_B4_T, CORE_B4_F) != CORE_B4_TOP ||
        core_b4_neg(CORE_B4_T) != CORE_B4_F ||
        core_b4_conf(CORE_B4_BOT) != CORE_B4_TOP) {
        return 1;
    }
    checks++;

    if (core_hohfeld_correlative(CORE_HOHFELD_RIGHT) != CORE_HOHFELD_DUTY ||
        core_hohfeld_opposite(CORE_HOHFELD_POWER) != CORE_HOHFELD_DISABILITY ||
        core_hohfeld_dual(CORE_HOHFELD_RIGHT) != CORE_HOHFELD_PRIVILEGE) {
        return 1;
    }
    checks++;

    core_divmod_u64_t dm_u;
    if (!core_divmod_u64(UINT64_C(1234567890123), UINT64_C(10000), &dm_u) ||
        dm_u.quot != UINT64_C(123456789) || dm_u.rem != UINT64_C(123)) {
        return 1;
    }
    checks++;

    /* Pillar 2 */
    uint8_t phi[3] = {0U, 0U, 0U};
    if (core_z4_cycle3(1U, 1U, 2U) != 0U ||
        !core_z4_is_coboundary3(1U, 1U, 2U, phi) ||
        core_v4_cycle3(1U, 2U, 3U) != 0U ||
        !core_v4_is_coboundary3(1U, 2U, 3U, phi)) {
        return 1;
    }
    checks++;

    core_mat_i64_t d1;
    core_mat_i64_t d2;
    core_snf_result_t snf;
    core_chain_build_triangle_boundary(&d1, &d2);
    if (!core_chain_check_nilpotent(&d1, &d2) ||
        !core_snf_i64(&d1, &snf) || snf.rank != UINT32_C(2)) {
        return 1;
    }
    checks++;

    /* Pillar 3 */
    const uint8_t crc_msg[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    if (core_crc32_ieee(crc_msg, sizeof(crc_msg)) != UINT32_C(0xCBF43926)) {
        return 1;
    }
    checks++;

    core_sha256_digest_t dig;
    const uint8_t abc[3] = {'a', 'b', 'c'};
    if (!core_sha256(abc, sizeof(abc), &dig) ||
        dig.bytes[0] != UINT8_C(0xBA) || dig.bytes[1] != UINT8_C(0x78) ||
        dig.bytes[31] != UINT8_C(0xAD)) {
        return 1;
    }
    checks++;

    core_dag_t dag;
    core_dag_t qdag;
    core_dag_quotient_report_t qrep;
    build_sample_dag(&dag);
    if (!core_dag_quotient(&dag, &qdag, &qrep) ||
        qrep.passthrough_collapsed != UINT32_C(3) ||
        qrep.quotient_nodes != UINT32_C(6) ||
        qrep.lifecycle_mask != (uint32_t)CORE_LC_ALL_MASK) {
        return 1;
    }
    checks++;

    uint8_t wire[CORE_DAG_WIRE_MAX_BYTES];
    size_t wlen = core_dag_encode_flwa(&qdag, UINT64_C(1760000000), wire, sizeof(wire));
    core_dag_t decoded;
    uint64_t decoded_utc = UINT64_C(0);
    if (wlen == 0U || !core_dag_decode_flwa(wire, wlen, &decoded, &decoded_utc) ||
        decoded_utc != UINT64_C(1760000000) ||
        decoded.node_count != qdag.node_count ||
        decoded.edge_count != qdag.edge_count) {
        return 1;
    }
    checks++;

    /* Pillar 4 */
    core_wal_ledger_t ledger;
    uint64_t init_bal[4] = {UINT64_C(100000), UINT64_C(50000), UINT64_C(0), UINT64_C(0)};
    if (core_wal_init(&ledger, 4U, init_bal) != CORE_WAL_OK) {
        return 1;
    }
    core_tx_t tx = {0U, 1U, 3U, 250U, UINT64_C(10000), UINT64_C(1)};
    uint64_t seq1 = UINT64_C(0);
    uint64_t rb_seq = UINT64_C(0);
    uint64_t sum = UINT64_C(0);
    if (core_wal_commit_tx(&ledger, &tx, &seq1) != CORE_WAL_OK ||
        ledger.balances[0] != UINT64_C(90000) ||
        ledger.balances[1] != UINT64_C(59750) ||
        ledger.balances[3] != UINT64_C(250) ||
        !core_wal_check_conservation(&ledger, &sum) ||
        sum != UINT64_C(150000) ||
        core_wal_rollback_tx(&ledger, seq1, &rb_seq) != CORE_WAL_OK ||
        ledger.balances[0] != UINT64_C(100000) ||
        ledger.balances[1] != UINT64_C(50000) ||
        ledger.balances[3] != UINT64_C(0) ||
        core_wal_verify_recovery(&ledger) != CORE_WAL_OK) {
        return 1;
    }
    checks++;

    if (json_out) {
        printf("{\"command\":\"selftest\",\"status\":\"PASS\",\"pillars\":4,\"checks\":%u}\n",
               checks);
    } else {
        printf("[core_cli] selftest PASS (4 pillars, %u/10 checks OK)\n", checks);
    }
    return 0;
}

static int cmd_wal_demo(bool json_out) {
    core_wal_ledger_t ledger;
    uint64_t init_bal[4] = {
        UINT64_C(100000), UINT64_C(50000), UINT64_C(25000), UINT64_C(0)
    };
    if (core_wal_init(&ledger, 4U, init_bal) != CORE_WAL_OK) {
        return 1;
    }

    core_tx_t tx1 = {0U, 1U, 3U, 250U, UINT64_C(10000), UINT64_C(101)};
    core_tx_quote_t q1;
    uint64_t seq1 = UINT64_C(0);
    if (core_wal_preview_quote(&ledger, &tx1, &q1) != CORE_WAL_OK ||
        core_wal_commit_tx(&ledger, &tx1, &seq1) != CORE_WAL_OK) {
        return 1;
    }

    core_tx_t tx2 = {1U, 2U, 3U, 100U, UINT64_C(5000), UINT64_C(102)};
    uint64_t seq2 = UINT64_C(0);
    if (core_wal_commit_tx(&ledger, &tx2, &seq2) != CORE_WAL_OK) {
        return 1;
    }

    uint64_t rb_seq = UINT64_C(0);
    if (core_wal_rollback_tx(&ledger, seq1, &rb_seq) != CORE_WAL_OK) {
        return 1;
    }

    uint64_t total_sum = UINT64_C(0);
    bool conserved = core_wal_check_conservation(&ledger, &total_sum);
    core_wal_status_t rec_st = core_wal_verify_recovery(&ledger);
    if (!conserved || rec_st != CORE_WAL_OK) {
        return 1;
    }

    if (json_out) {
        printf("{\"command\":\"wal-demo\",\"status\":\"PASS\",\"total_supply\":%" PRIu64
               ",\"observed_sum\":%" PRIu64 ",\"entries\":%u,\"rollback_seq\":%" PRIu64
               ",\"balances\":[%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64
               "],\"last_hash\":\"0x%016" PRIx64 "\",\"recovery\":\"%s\"}\n",
               ledger.total_supply, total_sum, ledger.entry_count, rb_seq,
               ledger.balances[0], ledger.balances[1], ledger.balances[2], ledger.balances[3],
               ledger.last_hash, core_wal_status_name(rec_st));
    } else {
        printf("[core_cli] wal-demo PASS\n");
        printf("  quote(tx1): gross=%" PRIu64 " net=%" PRIu64 " fee=%" PRIu64 "\n",
               q1.gross_amount, q1.net_amount, q1.fee_amount);
        printf("  post-rollback(seq=%" PRIu64 " -> rb=%" PRIu64 "): balances=[%" PRIu64
               ", %" PRIu64 ", %" PRIu64 ", %" PRIu64 "]\n",
               seq1, rb_seq,
               ledger.balances[0], ledger.balances[1], ledger.balances[2], ledger.balances[3]);
        printf("  conservation: sum=%" PRIu64 "/%" PRIu64 " recovery=%s entries=%u last_hash=0x%016" PRIx64 "\n",
               total_sum, ledger.total_supply, core_wal_status_name(rec_st),
               ledger.entry_count, ledger.last_hash);
    }
    return 0;
}

static int cmd_dag_demo(bool json_out) {
    core_dag_t dag;
    core_dag_t qdag;
    core_dag_quotient_report_t rep;
    build_sample_dag(&dag);

    if (!core_dag_quotient(&dag, &qdag, &rep)) {
        return 1;
    }

    uint8_t wire[CORE_DAG_WIRE_MAX_BYTES];
    size_t wlen = core_dag_encode_flwa(&qdag, UINT64_C(1760000000), wire, sizeof(wire));
    if (wlen == 0U) {
        return 1;
    }

    core_dag_t decoded;
    uint64_t decoded_utc = UINT64_C(0);
    if (!core_dag_decode_flwa(wire, wlen, &decoded, &decoded_utc)) {
        return 1;
    }

    core_sha256_digest_t dig;
    if (!core_sha256(wire, wlen, &dig)) {
        return 1;
    }

    if (json_out) {
        printf("{\"command\":\"dag-demo\",\"status\":\"PASS\",\"raw_nodes\":%u,"
               "\"raw_edges\":%u,\"quotient_nodes\":%u,\"quotient_edges\":%u,"
               "\"passthrough_collapsed\":%u,\"lifecycle_mask\":%u,"
               "\"lifecycle_count\":%u,\"wire_bytes\":%zu,"
               "\"merkle_hash\":\"0x%016" PRIx64 "\",\"sha256_prefix\":\"%02x%02x%02x%02x\"}\n",
               rep.raw_nodes, rep.raw_edges, rep.quotient_nodes, rep.quotient_edges,
               rep.passthrough_collapsed, rep.lifecycle_mask, rep.lifecycle_count, wlen,
               rep.merkle_hash, dig.bytes[0], dig.bytes[1], dig.bytes[2], dig.bytes[3]);
    } else {
        printf("[core_cli] dag-demo PASS\n");
        printf("  raw=(%u nodes, %u edges) -> quotient=(%u nodes, %u edges) collapsed=%u\n",
               rep.raw_nodes, rep.raw_edges, rep.quotient_nodes, rep.quotient_edges,
               rep.passthrough_collapsed);
        printf("  lifecycle_mask=0x%02x (%u/6) flwa_bytes=%zu merkle=0x%016" PRIx64 "\n",
               rep.lifecycle_mask, rep.lifecycle_count, wlen, rep.merkle_hash);
    }
    return 0;
}

static int cmd_bench(bool json_out) {
    uint8_t msg[64];
    for (uint32_t i = 0U; i < 64U; ++i) {
        msg[i] = (uint8_t)(i * 3U + 1U);
    }
    const uint8_t key[16] = {
        0U, 1U, 2U, 3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U, 11U, 12U, 13U, 14U, 15U
    };

    core_sha256_digest_t dig;
    uint64_t sink = UINT64_C(0);
    clock_t t0 = clock();
    const uint32_t sha_iters = 10000U;
    for (uint32_t i = 0U; i < sha_iters; ++i) {
        msg[0] = (uint8_t)(i & 0xFFU);
        (void)core_sha256(msg, sizeof(msg), &dig);
        sink ^= dig.bytes[0];
    }
    clock_t t1 = clock();
    double sha_ms = elapsed_ms(t0, t1);

    clock_t t2 = clock();
    const uint32_t sip_iters = 50000U;
    for (uint32_t i = 0U; i < sip_iters; ++i) {
        uint64_t h = UINT64_C(0);
        msg[0] = (uint8_t)(i & 0xFFU);
        (void)core_siphash24(key, msg, sizeof(msg), &h);
        sink ^= h;
    }
    clock_t t3 = clock();
    double sip_ms = elapsed_ms(t2, t3);

    core_dag_t dag;
    core_dag_t qdag;
    core_dag_quotient_report_t qrep;
    build_sample_dag(&dag);
    clock_t t4 = clock();
    const uint32_t dag_iters = 2000U;
    for (uint32_t i = 0U; i < dag_iters; ++i) {
        (void)core_dag_quotient(&dag, &qdag, &qrep);
        sink ^= qrep.merkle_hash;
    }
    clock_t t5 = clock();
    double dag_ms = elapsed_ms(t4, t5);

    core_wal_ledger_t ledger;
    uint64_t init_bal[4] = {UINT64_C(10000000), UINT64_C(0), UINT64_C(0), UINT64_C(0)};
    clock_t t6 = clock();
    const uint32_t wal_iters = 2000U;
    for (uint32_t i = 0U; i < wal_iters; ++i) {
        if ((i % 200U) == 0U) {
            (void)core_wal_init(&ledger, 4U, init_bal);
        }
        core_tx_t tx = {0U, 1U, 3U, 100U, UINT64_C(100), (uint64_t)i + UINT64_C(1)};
        uint64_t seq = UINT64_C(0);
        (void)core_wal_commit_tx(&ledger, &tx, &seq);
        sink ^= seq;
    }
    clock_t t7 = clock();
    double wal_ms = elapsed_ms(t6, t7);

    if (json_out) {
        printf("{\"command\":\"bench\",\"status\":\"PASS\",\"sink\":%" PRIu64
               ",\"sha256_10k_ms\":%.3f,\"siphash_50k_ms\":%.3f,"
               "\"dag_quotient_2k_ms\":%.3f,\"wal_commit_2k_ms\":%.3f}\n",
               sink, sha_ms, sip_ms, dag_ms, wal_ms);
    } else {
        printf("[core_cli] bench PASS (sink=0x%016" PRIx64 ")\n", sink);
        printf("  sha256   10,000 x 64B : %.3f ms\n", sha_ms);
        printf("  siphash  50,000 x 64B : %.3f ms\n", sip_ms);
        printf("  quotient  2,000 x 9N  : %.3f ms\n", dag_ms);
        printf("  wal_tx    2,000 txs   : %.3f ms\n", wal_ms);
    }
    return 0;
}

int main(int argc, char **argv) {
    bool json_out = false;
    const char *cmd = NULL;

    for (int i = 1; i < argc; ++i) {
        if (argv[i] == NULL) {
            continue;
        }
        if (strcmp(argv[i], "--json") == 0) {
            json_out = true;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            printf("Usage: core_cli <selftest|bench|wal-demo|dag-demo> [--json]\n");
            return 0;
        } else if (cmd == NULL) {
            cmd = argv[i];
        } else {
            fprintf(stderr, "Unexpected argument: %s\n", argv[i]);
            return 1;
        }
    }

    if (cmd == NULL) {
        fprintf(stderr, "Usage: core_cli <selftest|bench|wal-demo|dag-demo> [--json]\n");
        return 1;
    }
    if (strcmp(cmd, "selftest") == 0) {
        return cmd_selftest(json_out);
    }
    if (strcmp(cmd, "bench") == 0) {
        return cmd_bench(json_out);
    }
    if (strcmp(cmd, "wal-demo") == 0) {
        return cmd_wal_demo(json_out);
    }
    if (strcmp(cmd, "dag-demo") == 0) {
        return cmd_dag_demo(json_out);
    }

    fprintf(stderr, "Unknown command: %s\n", cmd);
    return 1;
}
