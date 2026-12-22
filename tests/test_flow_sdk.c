/* SPDX-License-Identifier: MIT */
#include "flow_data_envelope.h"
#include "flow_domain_cli.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DOMAIN_CLI_TEST_DIR
#define DOMAIN_CLI_TEST_DIR "build/ir_gate"
#endif

static uint32_t g_cli_suites_run = 0U;

#define CHECK(cond)                                                                             \
    do {                                                                                        \
        if (!(cond)) {                                                                          \
            fprintf(stderr, "FAIL at %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
            exit(1);                                                                            \
        }                                                                                       \
    } while (0)

/* =========================================================================
 * Part 1: FLWA Data-Envelope + Wire Pack + Rec4 Oracles
 * ========================================================================= */

static int check_crc32(void) {
    const uint8_t check_vec[] = "123456789";
    uint32_t c0 = flow_data_env_crc32(NULL, 0U);
    uint32_t c1 = flow_data_env_crc32(check_vec, 9U);
    if (c0 != UINT32_C(0) || c1 != UINT32_C(0xCBF43926)) {
        fprintf(stderr, "crc32 check failed: c0=0x%08x c1=0x%08x\n", c0, c1);
        return 1;
    }
    return 0;
}

static int check_roundtrip_case(uint64_t schema_hash,
                                uint64_t as_of_utc,
                                uint32_t rec_size,
                                uint32_t rec_count,
                                uint16_t flags) {
    uint64_t pay64 = (uint64_t)rec_size * (uint64_t)rec_count;
    if (pay64 > (uint64_t)UINT32_MAX) {
        return 1;
    }
    uint32_t pay_len = (uint32_t)pay64;
    size_t total_len = (size_t)FLOW_DATA_ENV_HDR_BYTES + (size_t)pay_len;
    uint8_t *buf = (uint8_t *)calloc(total_len, 1U);
    if (!buf) {
        return 1;
    }
    uint8_t *payload = buf + FLOW_DATA_ENV_HDR_BYTES;
    for (uint32_t i = 0U; i < pay_len; ++i) {
        payload[i] = (uint8_t)((i * 73U + 19U) & 0xFFU);
    }

    flow_data_env_hdr_t *hdr = (flow_data_env_hdr_t *)buf;
    if (!flow_data_env_init_hdr(hdr, schema_hash, as_of_utc, rec_size, rec_count, pay_len, flags,
                                payload)) {
        free(buf);
        fprintf(stderr, "init_hdr failed for rec_size=%u rec_count=%u\n", rec_size, rec_count);
        return 1;
    }

    const flow_data_env_hdr_t *out_hdr = NULL;
    const uint8_t *out_pay = NULL;
    if (!flow_data_env_validate(buf, total_len, schema_hash, &out_hdr, &out_pay) || !out_hdr ||
        !out_pay) {
        free(buf);
        fprintf(stderr, "validate failed for rec_size=%u rec_count=%u\n", rec_size, rec_count);
        return 1;
    }
    if (out_hdr->magic != FLOW_DATA_ENV_MAGIC || out_hdr->version != FLOW_DATA_ENV_VERSION ||
        out_hdr->flags != flags || out_hdr->schema_hash != schema_hash ||
        out_hdr->as_of_utc != as_of_utc || out_hdr->record_size != rec_size ||
        out_hdr->record_count != rec_count || out_hdr->payload_bytes != pay_len ||
        out_hdr->crc32 != flow_data_env_crc32(payload, pay_len)) {
        free(buf);
        fprintf(stderr, "header mismatch for rec_size=%u rec_count=%u\n", rec_size, rec_count);
        return 1;
    }
    if (pay_len > 0U && memcmp(out_pay, payload, pay_len) != 0) {
        free(buf);
        fprintf(stderr, "payload mismatch for rec_size=%u rec_count=%u\n", rec_size, rec_count);
        return 1;
    }
    if (!flow_data_env_validate(buf, total_len, UINT64_C(0), &out_hdr, &out_pay)) {
        free(buf);
        fprintf(stderr, "wildcard schema validate failed\n");
        return 1;
    }
    free(buf);
    return 0;
}

static int check_negative_and_tamper_matrix(void) {
    const uint64_t schema = UINT64_C(0xCAFEBABE12345678);
    const uint64_t as_of = UINT64_C(1733135000);
    const uint32_t rec_size = 16U;
    const uint32_t rec_count = 5U;
    const uint32_t pay_len = rec_size * rec_count;
    const size_t total_len = (size_t)FLOW_DATA_ENV_HDR_BYTES + (size_t)pay_len;

    uint8_t base[FLOW_DATA_ENV_HDR_BYTES + 80U];
    memset(base, 0, sizeof(base));
    for (uint32_t i = 0U; i < pay_len; ++i) {
        base[FLOW_DATA_ENV_HDR_BYTES + i] = (uint8_t)((i * 73U + 19U) & 0xFFU);
    }
    flow_data_env_hdr_t *hdr = (flow_data_env_hdr_t *)base;
    if (!flow_data_env_init_hdr(hdr, schema, as_of, rec_size, rec_count, pay_len, 9U,
                                base + FLOW_DATA_ENV_HDR_BYTES)) {
        fprintf(stderr, "base envelope init failed\n");
        return 1;
    }

    const flow_data_env_hdr_t *out_hdr = NULL;
    const uint8_t *out_pay = NULL;

    /* 1. Exhaustive byte-by-byte bit-flip tamper matrix */
    uint8_t mut[FLOW_DATA_ENV_HDR_BYTES + 80U + 1U];
    for (size_t off = 0U; off < total_len; ++off) {
        if ((off >= 6U && off < 8U) || (off >= 16U && off < 24U)) {
            continue; /* flags & as_of_utc are unauthenticated metadata fields */
        }
        static const uint8_t bits[2] = {UINT8_C(0x01), UINT8_C(0x80)};
        for (size_t b = 0U; b < 2U; ++b) {
            memcpy(mut, base, total_len);
            mut[off] ^= bits[b];
            if (flow_data_env_validate(mut, total_len, schema, &out_hdr, &out_pay)) {
                fprintf(stderr, "tampered byte accepted at off=%zu bit=0x%02x\n", off, bits[b]);
                return 1;
            }
        }
    }

    /* 2. Schema mismatch */
    if (flow_data_env_validate(base, total_len, schema ^ UINT64_C(1), &out_hdr, &out_pay)) {
        fprintf(stderr, "schema mismatch accepted\n");
        return 1;
    }

    /* 3. Truncated & trailing-byte buffers */
    const size_t truncs[4] = {0U, 1U, 39U, total_len - 1U};
    for (size_t i = 0U; i < 4U; ++i) {
        if (flow_data_env_validate(base, truncs[i], schema, &out_hdr, &out_pay)) {
            fprintf(stderr, "truncated buffer accepted at len=%zu\n", truncs[i]);
            return 1;
        }
    }
    memcpy(mut, base, total_len);
    mut[total_len] = UINT8_C(0);
    if (flow_data_env_validate(mut, total_len + 1U, schema, &out_hdr, &out_pay)) {
        fprintf(stderr, "trailing garbage byte accepted\n");
        return 1;
    }

    /* 4. Bad magic ("FIR1") & bad version (2) */
    memcpy(mut, base, total_len);
    flow_ir_wire_write_le32(mut, UINT32_C(0x31524946));
    if (flow_data_env_validate(mut, total_len, schema, &out_hdr, &out_pay)) {
        fprintf(stderr, "bad magic accepted\n");
        return 1;
    }
    memcpy(mut, base, total_len);
    flow_ir_wire_write_le16(mut + 4U, 2U);
    if (flow_data_env_validate(mut, total_len, schema, &out_hdr, &out_pay)) {
        fprintf(stderr, "bad version accepted\n");
        return 1;
    }

    /* 5. 32-bit multiplication overflow rejection in init_hdr & validate */
    flow_data_env_hdr_t tmp_hdr;
    uint8_t dummy[4] = {1U, 2U, 3U, 4U};
    if (flow_data_env_init_hdr(&tmp_hdr, UINT64_C(0x1234), UINT64_C(1700000000),
                               UINT32_C(0x10000), UINT32_C(0x10001), UINT32_C(0x10000), 0U,
                               dummy)) {
        fprintf(stderr, "overflow not rejected in init_hdr\n");
        return 1;
    }
    if (flow_data_env_init_hdr(&tmp_hdr, UINT64_C(0x1234), UINT64_C(1700000000), 4U, 1U, 4U, 0U,
                               NULL)) {
        fprintf(stderr, "null payload not rejected in init_hdr\n");
        return 1;
    }

    size_t crafted_len = (size_t)FLOW_DATA_ENV_HDR_BYTES + (size_t)0x10000U;
    uint8_t *crafted = (uint8_t *)calloc(crafted_len, 1U);
    if (!crafted) {
        return 1;
    }
    flow_ir_wire_write_le32(crafted + 0U, FLOW_DATA_ENV_MAGIC);
    flow_ir_wire_write_le16(crafted + 4U, FLOW_DATA_ENV_VERSION);
    flow_ir_wire_write_le16(crafted + 6U, 0U);
    flow_ir_wire_write_le64(crafted + 8U, UINT64_C(0xABCD));
    flow_ir_wire_write_le64(crafted + 16U, UINT64_C(1700000000));
    flow_ir_wire_write_le32(crafted + 24U, UINT32_C(0x10000));
    flow_ir_wire_write_le32(crafted + 28U, UINT32_C(0x10001));
    flow_ir_wire_write_le32(crafted + 32U, UINT32_C(0x10000));
    flow_ir_wire_write_le32(crafted + 36U, flow_data_env_crc32(crafted + 40U, 0x10000U));
    if (flow_data_env_validate(crafted, crafted_len, UINT64_C(0xABCD), &out_hdr, &out_pay)) {
        free(crafted);
        fprintf(stderr, "overflow not rejected in validate\n");
        return 1;
    }
    free(crafted);
    return 0;
}

static int check_wire_pack_and_rec4(void) {
    /* 1. FLWA sparse arena pack/unpack roundtrip & trailer tamper rejection */
    uint64_t in_cells[4][8];
    uint64_t out_cells[4][8];
    memset(in_cells, 0, sizeof(in_cells));
    in_cells[0][0] = UINT64_C(42);
    in_cells[2][5] = UINT64_C(0xCAFEBABEDEADBEEF);
    in_cells[3][7] = UINT64_C(0x12345678);

    uint8_t wire[512];
    size_t wlen = 0U;
    if (!flow_arena_pack_cells(in_cells, 4U, wire, sizeof(wire), &wlen)) {
        fprintf(stderr, "arena pack failed\n");
        return 1;
    }
    if (flow_ir_wire_read_le32(wire) != FLOW_ARENA_PACK_MAGIC) {
        fprintf(stderr, "arena pack missing FLWA magic\n");
        return 1;
    }
    uint32_t out_n = 0U;
    if (!flow_arena_unpack_cells(wire, wlen, out_cells, 4U, &out_n) || out_n != 4U ||
        memcmp(in_cells, out_cells, sizeof(in_cells)) != 0) {
        fprintf(stderr, "arena unpack mismatch\n");
        return 1;
    }
    wire[wlen - 1U] ^= UINT8_C(0x01);
    if (flow_arena_unpack_cells(wire, wlen, out_cells, 4U, &out_n)) {
        fprintf(stderr, "arena unpack accepted tampered FNV trailer\n");
        return 1;
    }

    /* 2. Compact rec4 encode/decode roundtrip & tamper rejection */
    flow_wire_rec4_t rec = {
        7U,
        11U,
        3U,
        0U,
        {INT64_C(-123456789), INT64_C(0), INT64_C(42), INT64_C(9999999999)},
        UINT64_C(0),
    };
    uint8_t rbuf[FLOW_WIRE_REC4_MAX_BYTES];
    size_t rlen = 0U;
    if (!flow_wire_rec4_encode(FLOW_DATA_ENV_MAGIC, 1U, &rec, rbuf, sizeof(rbuf), &rlen)) {
        fprintf(stderr, "rec4 encode failed\n");
        return 1;
    }
    flow_wire_rec4_t dec;
    memset(&dec, 0, sizeof(dec));
    if (!flow_wire_rec4_decode(FLOW_DATA_ENV_MAGIC, 1U, rbuf, rlen, &dec) || dec.kind != rec.kind ||
        dec.preset_id != rec.preset_id || dec.invariants[0] != rec.invariants[0] ||
        dec.invariants[3] != rec.invariants[3]) {
        fprintf(stderr, "rec4 decode mismatch\n");
        return 1;
    }
    rbuf[FLOW_WIRE_REC4_HEADER_BYTES] ^= UINT8_C(0x01);
    if (flow_wire_rec4_decode(FLOW_DATA_ENV_MAGIC, 1U, rbuf, rlen, &dec)) {
        fprintf(stderr, "rec4 decode accepted tampered bytes\n");
        return 1;
    }
    return 0;
}

/* =========================================================================
 * Part 2: Domain CLI Host Helpers (file I/O, atomic backup/restore, hex, parse)
 * ========================================================================= */

static void make_path(char *out, size_t cap, const char *name) {
    int n = snprintf(out, cap, "%s/%s", DOMAIN_CLI_TEST_DIR, name);
    CHECK(n > 0 && (size_t)n < cap);
}

static void assert_file_eq(const char *path, const uint8_t *expected, size_t expected_len) {
    size_t got_len = 0U;
    uint8_t *got = flow_cli_read_file_bytes(path, FLOW_CLI_IO_MAX_BYTES, &got_len);
    CHECK(got != NULL);
    CHECK(got_len == expected_len);
    if (expected_len > 0U) {
        CHECK(memcmp(got, expected, expected_len) == 0);
    }
    free(got);
}

static void test_write_file_bytes(void) {
    g_cli_suites_run++;
    char p[256];
    char bad_dir[256];
    make_path(p, sizeof(p), "test_cli_write.bin");
    make_path(bad_dir, sizeof(bad_dir), "no_such_subdir_xyz/file.bin");
    (void)remove(p);

    const uint8_t payload[] = {0x00U, 0x01U, 0x7FU, 0x80U, 0xFEU, 0xFFU};
    CHECK(!flow_cli_write_file_bytes(NULL, payload, sizeof(payload)));
    CHECK(!flow_cli_write_file_bytes("", payload, sizeof(payload)));
    CHECK(!flow_cli_write_file_bytes(p, NULL, sizeof(payload)));
    CHECK(!flow_cli_write_file_bytes(bad_dir, payload, sizeof(payload)));

    CHECK(flow_cli_write_file_bytes(p, payload, sizeof(payload)));
    assert_file_eq(p, payload, sizeof(payload));

    /* Overwrite with 0 bytes */
    const uint8_t empty_b = 0U;
    CHECK(flow_cli_write_file_bytes(p, &empty_b, 0U));
    assert_file_eq(p, &empty_b, 0U);

    /* 0-length with NULL buf safely truncates without dereferencing buf */
    CHECK(flow_cli_write_file_bytes(p, NULL, 0U));
    assert_file_eq(p, &empty_b, 0U);

    (void)remove(p);
}

static void test_backup_and_restore_lifecycle(void) {
    g_cli_suites_run++;
    char target[256];
    char bak[256];
    make_path(target, sizeof(target), "test_cli_target.bin");
    make_path(bak, sizeof(bak), "test_cli_target.bin.bak");
    (void)remove(target);
    (void)remove(bak);

    const uint8_t v1[] = {0x10U, 0x20U, 0x30U, 0x40U, 0x50U};
    const uint8_t v2[] = {0xAAU, 0xBBU, 0xCCU};

    /* Initial write when target does not exist: must succeed and not create bak */
    CHECK(flow_cli_write_file_atomic_backup(target, v1, sizeof(v1), bak));
    assert_file_eq(target, v1, sizeof(v1));
    size_t missing_len = 0U;
    CHECK(flow_cli_read_file_bytes(bak, FLOW_CLI_BACKUP_MAX_BYTES, &missing_len) == NULL);

    /* Overwrite with backup: bak gets v1, target gets v2 */
    CHECK(flow_cli_write_file_atomic_backup(target, v2, sizeof(v2), bak));
    assert_file_eq(target, v2, sizeof(v2));
    assert_file_eq(bak, v1, sizeof(v1));

    /* Restore backup: target returns to v1 (real REVERSIBILITY) */
    CHECK(flow_cli_restore_file_backup(bak, target));
    assert_file_eq(target, v1, sizeof(v1));

    /* NULL / empty bak_path writes target directly without touching bak */
    CHECK(flow_cli_write_file_atomic_backup(target, v2, sizeof(v2), NULL));
    assert_file_eq(target, v2, sizeof(v2));
    CHECK(flow_cli_write_file_atomic_backup(target, v1, sizeof(v1), ""));
    assert_file_eq(target, v1, sizeof(v1));

    /* Identical path and bak_path must fail without corrupting target */
    CHECK(!flow_cli_write_file_atomic_backup(target, v2, sizeof(v2), target));
    assert_file_eq(target, v1, sizeof(v1));

    /* Empty backup file must fail restore */
    const uint8_t dummy = 0U;
    CHECK(flow_cli_write_file_bytes(bak, &dummy, 0U));
    CHECK(!flow_cli_restore_file_backup(bak, target));
    assert_file_eq(target, v1, sizeof(v1));

    /* Missing backup file and invalid args must fail restore */
    (void)remove(bak);
    CHECK(!flow_cli_restore_file_backup(bak, target));
    CHECK(!flow_cli_restore_file_backup(NULL, target));
    CHECK(!flow_cli_restore_file_backup("", target));
    CHECK(!flow_cli_restore_file_backup(bak, NULL));
    CHECK(!flow_cli_restore_file_backup(bak, ""));

    /* Existing file > 64 KiB must fail bounded backup without overwriting target */
    size_t over_cap = FLOW_CLI_BACKUP_MAX_BYTES + 1U;
    uint8_t *big = (uint8_t *)malloc(over_cap);
    CHECK(big != NULL);
    memset(big, 0x5AU, over_cap);
    CHECK(flow_cli_write_file_bytes(target, big, over_cap));
    CHECK(!flow_cli_write_file_atomic_backup(target, v2, sizeof(v2), bak));
    assert_file_eq(target, big, over_cap);

    /* Backup file > 64 KiB must fail restore */
    CHECK(flow_cli_write_file_bytes(bak, big, over_cap));
    CHECK(!flow_cli_restore_file_backup(bak, target));
    free(big);

    (void)remove(target);
    (void)remove(bak);
}

static void test_format_hex(void) {
    g_cli_suites_run++;
    const uint8_t vec[] = {0x00U, 0x0FU, 0x10U, 0x9AU, 0xBCU, 0xDEU, 0xFFU};
    char out[sizeof(vec) * 2U + 1U];
    memset(out, 'X', sizeof(out));
    flow_cli_format_hex(vec, sizeof(vec), out);
    CHECK(strcmp(out, "000f109abcdeff") == 0);
    CHECK(out[sizeof(vec) * 2U] == '\0');

    char empty_out[4] = {'A', 'B', 'C', 'D'};
    flow_cli_format_hex(vec, 0U, empty_out);
    CHECK(empty_out[0] == '\0');

    empty_out[0] = 'Z';
    flow_cli_format_hex(NULL, 0U, empty_out);
    CHECK(empty_out[0] == '\0');

    empty_out[0] = 'Z';
    flow_cli_format_hex(NULL, 3U, empty_out);
    CHECK(empty_out[0] == '\0');

    flow_cli_format_hex(vec, sizeof(vec), NULL);
}

static void test_existing_cli_helpers(void) {
    g_cli_suites_run++;
    int64_t iv = 0;
    uint64_t uv = 0U;
    CHECK(flow_cli_is_help("-h"));
    CHECK(flow_cli_is_help("--help"));
    CHECK(!flow_cli_is_help(NULL));
    CHECK(flow_cli_parse_i64("-42", &iv) && iv == -42);
    CHECK(flow_cli_parse_u64("42", &uv) && uv == 42U);
    CHECK(!flow_cli_parse_u64("-1", &uv));
    int64_t arr[3] = {0, 0, 0};
    CHECK(flow_cli_parse_i64_csv("1,-2,300", arr, 3U) == 0);
    CHECK(arr[0] == 1 && arr[1] == -2 && arr[2] == 300);
}

int main(void) {
    if (check_crc32() != 0) {
        return 1;
    }
    if (check_roundtrip_case(UINT64_C(0x9E3779B97F4A7C15), UINT64_C(1733134383), 16U, 0U, 0U) !=
            0 ||
        check_roundtrip_case(UINT64_C(0x0123456789ABCDEF), UINT64_C(1733134384), 24U, 1U, 0x1234U) !=
            0 ||
        check_roundtrip_case(UINT64_C(0xCAFEBABE12345678), UINT64_C(1733135000), 16U, 5U, 9U) !=
            0 ||
        check_roundtrip_case(UINT64_C(0xFEDCBA9876543210), UINT64_C(1733134385), 32U, 17U, 7U) !=
            0) {
        return 1;
    }
    if (check_negative_and_tamper_matrix() != 0) {
        return 1;
    }
    if (check_wire_pack_and_rec4() != 0) {
        return 1;
    }
    test_write_file_bytes();
    test_backup_and_restore_lifecycle();
    test_format_hex();
    test_existing_cli_helpers();
    printf("  [SDK-TEST] FLOW C17 FLWA envelope + wire_pack + domain_cli (%u suites) PASS\n",
           g_cli_suites_run);
    return 0;
}
