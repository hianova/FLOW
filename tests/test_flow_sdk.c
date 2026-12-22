/* SPDX-License-Identifier: MIT */
#include "flow_data_envelope.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* =========================================================================
 * FLWA Data-Envelope Oracles (CRC-32, Roundtrip, Tamper, Overflow, Env64)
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

    /* 4. Bad magic ("BAD!") & bad version (2) */
    memcpy(mut, base, total_len);
    flow_write_le32(mut, UINT32_C(0x21444142));
    if (flow_data_env_validate(mut, total_len, schema, &out_hdr, &out_pay)) {
        fprintf(stderr, "bad magic accepted\n");
        return 1;
    }
    memcpy(mut, base, total_len);
    flow_write_le16(mut + 4U, 2U);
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
    flow_write_le32(crafted + 0U, FLOW_DATA_ENV_MAGIC);
    flow_write_le16(crafted + 4U, FLOW_DATA_ENV_VERSION);
    flow_write_le16(crafted + 6U, 0U);
    flow_write_le64(crafted + 8U, UINT64_C(0xABCD));
    flow_write_le64(crafted + 16U, UINT64_C(1700000000));
    flow_write_le32(crafted + 24U, UINT32_C(0x10000));
    flow_write_le32(crafted + 28U, UINT32_C(0x10001));
    flow_write_le32(crafted + 32U, UINT32_C(0x10000));
    flow_write_le32(crafted + 36U, flow_data_env_crc32(crafted + 40U, 0x10000U));
    if (flow_data_env_validate(crafted, crafted_len, UINT64_C(0xABCD), &out_hdr, &out_pay)) {
        free(crafted);
        fprintf(stderr, "overflow not rejected in validate\n");
        return 1;
    }
    free(crafted);
    return 0;
}

static int check_env64_roundtrip(void) {
    uint64_t in_cells[4][8];
    uint64_t out_cells[4][8];
    memset(in_cells, 0, sizeof(in_cells));
    in_cells[0][0] = UINT64_C(42);
    in_cells[2][5] = UINT64_C(0xCAFEBABEDEADBEEF);
    in_cells[3][7] = UINT64_C(0x12345678);

    const uint64_t schema = UINT64_C(0x1122334455667788);
    const uint64_t as_of = UINT64_C(1733136000);
    uint8_t env[FLOW_DATA_ENV_HDR_BYTES + (4U * FLOW_DATA_ENV_CELL_BYTES)];
    uint32_t env_len = flow_wire_pack_env64((const uint8_t *)in_cells, 4U, schema, as_of, env,
                                            (uint32_t)sizeof(env));
    if (env_len != (uint32_t)sizeof(env) || flow_read_le32(env) != FLOW_DATA_ENV_MAGIC) {
        fprintf(stderr, "env64 pack failed\n");
        return 1;
    }
    uint32_t out_n = 0U;
    uint64_t out_ts = UINT64_C(0);
    memset(out_cells, 0, sizeof(out_cells));
    if (flow_wire_unpack_env64(env, env_len, schema, (uint8_t *)out_cells, 4U, &out_n, &out_ts) ==
            0U ||
        out_n != 4U || out_ts != as_of || memcmp(in_cells, out_cells, sizeof(in_cells)) != 0) {
        fprintf(stderr, "env64 unpack mismatch\n");
        return 1;
    }
    env[FLOW_DATA_ENV_HDR_BYTES + 12U] ^= UINT8_C(0x01);
    if (flow_wire_unpack_env64(env, env_len, schema, (uint8_t *)out_cells, 4U, &out_n, &out_ts) !=
        0U) {
        fprintf(stderr, "env64 unpack accepted tampered payload\n");
        return 1;
    }
    return 0;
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
    if (check_env64_roundtrip() != 0) {
        return 1;
    }
    printf("  [SDK-TEST] FLOW C17 FLWA data envelope + env64 PASS\n");
    return 0;
}
