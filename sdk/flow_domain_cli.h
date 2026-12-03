/* SPDX-License-Identifier: MIT */
#ifndef FLOW_DOMAIN_CLI_H
#define FLOW_DOMAIN_CLI_H

#include <errno.h>
#include <inttypes.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_DOMAIN_CLI — Layer 1 Shared Host CLI Parsing & Bounded File I/O
 * ============================================================================
 * Extracts the duplicated host CLI boilerplate (`read_file_bytes`, `parse_i64`,
 * `parse_i64_csv`, `analyze` flag parsing, and `--help` / `selftest` dispatch)
 * shared across domain Ring-0 CLI frontends.
 * ============================================================================ */

static inline bool flow_cli_is_help(const char *arg) {
    return arg != NULL && (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0);
}

static inline bool flow_cli_parse_i64(const char *s, int64_t *out) {
    if (!s || !*s || !out) {
        return false;
    }
    errno = 0;
    char *end = NULL;
    long long v = strtoll(s, &end, 10);
    if (errno != 0 || !end || *end != '\0') {
        return false;
    }
    *out = (int64_t)v;
    return true;
}

static inline bool flow_cli_parse_u64(const char *s, uint64_t *out) {
    if (!s || !*s || !out || s[0] == '-') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long long v = strtoull(s, &end, 10);
    if (errno != 0 || !end || *end != '\0') {
        return false;
    }
    *out = (uint64_t)v;
    return true;
}

static inline bool flow_cli_parse_i64_args(char *const *args, size_t count, int64_t *out) {
    if (!args || !out) {
        return false;
    }
    for (size_t i = 0U; i < count; ++i) {
        if (!flow_cli_parse_i64(args[i], &out[i])) {
            return false;
        }
    }
    return true;
}

static inline int flow_cli_parse_i64_csv(const char *csv, int64_t *out, uint32_t expected_n) {
    if (!csv || !*csv || !out || expected_n == 0U) {
        return -1;
    }
    const char *p = csv;
    for (uint32_t idx = 0U; idx < expected_n; ++idx) {
        if (!*p) {
            return -1;
        }
        errno = 0;
        char *end = NULL;
        long long v = strtoll(p, &end, 10);
        if (errno != 0 || end == p) {
            return -1;
        }
        out[idx] = (int64_t)v;
        if (idx + 1U < expected_n) {
            if (*end != ',') {
                return -1;
            }
            p = end + 1;
        } else {
            if (*end != '\0') {
                return -1;
            }
        }
    }
    return 0;
}

static inline uint8_t *flow_cli_read_file_bytes(const char *path, size_t max_bytes,
                                                size_t *out_len) {
    if (!path || !out_len) {
        return NULL;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        (void)fclose(fp);
        return NULL;
    }
    long sz = ftell(fp);
    if (sz < 0 || (unsigned long)sz > (unsigned long)max_bytes) {
        (void)fclose(fp);
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        (void)fclose(fp);
        return NULL;
    }
    size_t len = (size_t)sz;
    uint8_t *buf = (uint8_t *)malloc(len > 0U ? len : 1U);
    if (!buf) {
        (void)fclose(fp);
        return NULL;
    }
    if (len > 0U && fread(buf, 1U, len, fp) != len) {
        free(buf);
        (void)fclose(fp);
        return NULL;
    }
    (void)fclose(fp);
    *out_len = len;
    return buf;
}

typedef struct {
    bool as_json;
    int64_t cut_n;
    bool extra_flag;
} flow_cli_analyze_opts_t;

static inline bool flow_cli_parse_analyze_flags(int argc, char *const *argv, int start_idx,
                                                const char *extra_flag_name,
                                                flow_cli_analyze_opts_t *out) {
    if (!argv || !out) {
        return false;
    }
    out->as_json = false;
    out->cut_n = -1;
    out->extra_flag = false;

    for (int i = start_idx; i < argc; ++i) {
        if (strcmp(argv[i], "--json") == 0) {
            out->as_json = true;
        } else if (extra_flag_name != NULL && strcmp(argv[i], extra_flag_name) == 0) {
            out->extra_flag = true;
        } else if (strcmp(argv[i], "--cut") == 0 && i + 1 < argc) {
            if (!flow_cli_parse_i64(argv[i + 1], &out->cut_n) || out->cut_n <= 0) {
                fprintf(stderr, "error: invalid --cut value\n");
                return false;
            }
            i += 1;
        } else {
            fprintf(stderr, "error: unknown flag: %s\n", argv[i]);
            return false;
        }
    }
    return true;
}

static inline bool flow_cli_dispatch_common(int argc, char *const *argv,
                                            void (*print_help)(void),
                                            int (*run_selftest)(void), int *out_rc) {
    if (argc < 2 || flow_cli_is_help(argv[1])) {
        if (print_help != NULL) {
            print_help();
        }
        if (out_rc != NULL) {
            *out_rc = 0;
        }
        return true;
    }
    if (strcmp(argv[1], "selftest") == 0 && run_selftest != NULL) {
        int rc = run_selftest();
        if (out_rc != NULL) {
            *out_rc = rc;
        }
        return true;
    }
    return false;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_DOMAIN_CLI_H */
