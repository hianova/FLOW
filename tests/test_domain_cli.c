#include "flow_domain_cli.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DOMAIN_CLI_TEST_DIR
#define DOMAIN_CLI_TEST_DIR "build/ir_gate"
#endif

static uint32_t g_suites_run = 0U;

#define CHECK(cond)                                                                             \
    do {                                                                                        \
        if (!(cond)) {                                                                          \
            fprintf(stderr, "FAIL at %s:%d: %s\n", __FILE__, __LINE__, #cond);                  \
            exit(1);                                                                            \
        }                                                                                       \
    } while (0)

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
    g_suites_run++;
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
    g_suites_run++;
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
    g_suites_run++;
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
    g_suites_run++;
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
    test_write_file_bytes();
    test_backup_and_restore_lifecycle();
    test_format_hex();
    test_existing_cli_helpers();
    printf("[test_domain_cli] ALL %u SUITES PASSED\n", g_suites_run);
    return 0;
}
