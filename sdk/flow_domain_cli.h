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
 * Extracts the duplicated host CLI boilerplate (`read_file_bytes`,
 * `write_file_bytes`, `write_file_atomic_backup`, `restore_file_backup`,
 * `format_hex`, `parse_i64`, `parse_i64_csv`, `analyze` flag parsing, and
 * `--help` / `selftest` dispatch) shared across domain Ring-0 CLI frontends.
 * ============================================================================ */

#ifndef FLOW_CLI_BACKUP_MAX_BYTES
#define FLOW_CLI_BACKUP_MAX_BYTES ((size_t)(64U * 1024U))
#endif

#ifndef FLOW_CLI_IO_MAX_BYTES
#define FLOW_CLI_IO_MAX_BYTES ((size_t)(64U * 1024U * 1024U))
#endif

#ifndef FLOW_CLI_IO_MAX_RETRIES
#define FLOW_CLI_IO_MAX_RETRIES 64U
#endif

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

static inline uint8_t *flow_cli__read_fp_bytes(FILE *fp, size_t max_bytes, size_t *out_len) {
    if (fp == NULL || out_len == NULL) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        return NULL;
    }
    long sz = ftell(fp);
    if (sz < 0 || (unsigned long)sz > (unsigned long)max_bytes) {
        return NULL;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        return NULL;
    }
    size_t len = (size_t)sz;
    uint8_t *buf = (uint8_t *)malloc(len > 0U ? len : 1U);
    if (buf == NULL) {
        return NULL;
    }
    size_t rem = len;
    uint8_t *dst = buf;
    for (uint32_t attempt = 0U; rem > 0U && attempt < FLOW_CLI_IO_MAX_RETRIES; ++attempt) {
        errno = 0;
        size_t chunk = fread(dst, 1U, rem, fp);
        if (chunk > rem) {
            free(buf);
            return NULL;
        }
        dst += chunk;
        rem -= chunk;
        if (rem == 0U) {
            break;
        }
        if (errno != EINTR && errno != EAGAIN) {
            break;
        }
        clearerr(fp);
    }
    if (rem != 0U) {
        free(buf);
        return NULL;
    }
    *out_len = len;
    return buf;
}

static inline bool flow_cli__fwrite_all_bounded(FILE *fp, const uint8_t *buf, size_t len) {
    if (fp == NULL || (len > 0U && buf == NULL)) {
        return false;
    }
    size_t rem = len;
    const uint8_t *src = buf;
    for (uint32_t attempt = 0U; rem > 0U && attempt < FLOW_CLI_IO_MAX_RETRIES; ++attempt) {
        errno = 0;
        size_t chunk = fwrite(src, 1U, rem, fp);
        if (chunk > rem) {
            return false;
        }
        src += chunk;
        rem -= chunk;
        if (rem == 0U) {
            break;
        }
        if (errno != EINTR && errno != EAGAIN) {
            return false;
        }
        clearerr(fp);
    }
    if (rem != 0U) {
        return false;
    }
    for (uint32_t attempt = 0U; attempt < FLOW_CLI_IO_MAX_RETRIES; ++attempt) {
        errno = 0;
        if (fflush(fp) == 0) {
            return true;
        }
        if (errno != EINTR && errno != EAGAIN) {
            return false;
        }
        clearerr(fp);
    }
    return false;
}

static inline uint8_t *flow_cli_read_file_bytes(const char *path, size_t max_bytes,
                                                size_t *out_len) {
    if (path == NULL || path[0] == '\0' || out_len == NULL) {
        return NULL;
    }
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return NULL;
    }
    uint8_t *buf = flow_cli__read_fp_bytes(fp, max_bytes, out_len);
    (void)fclose(fp);
    return buf;
}

static inline bool flow_cli_write_file_bytes(const char *path, const uint8_t *buf, size_t len) {
    if (path == NULL || path[0] == '\0' || (len > 0U && buf == NULL)) {
        return false;
    }
    if (len > FLOW_CLI_IO_MAX_BYTES) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (fp == NULL) {
        return false;
    }
    bool ok = flow_cli__fwrite_all_bounded(fp, buf, len);
    if (fclose(fp) != 0) {
        return false;
    }
    return ok;
}

static inline bool flow_cli_write_file_atomic_backup(const char *path, const uint8_t *buf,
                                                     size_t len, const char *bak_path) {
    if (path == NULL || path[0] == '\0' || (len > 0U && buf == NULL)) {
        return false;
    }
    if (len > FLOW_CLI_IO_MAX_BYTES) {
        return false;
    }
    if (bak_path != NULL && bak_path[0] != '\0') {
        if (strcmp(path, bak_path) == 0) {
            return false;
        }
        errno = 0;
        FILE *fp = fopen(path, "rb");
        if (fp != NULL) {
            size_t old_len = 0U;
            uint8_t *old_buf = flow_cli__read_fp_bytes(fp, FLOW_CLI_BACKUP_MAX_BYTES, &old_len);
            (void)fclose(fp);
            if (old_buf == NULL) {
                return false;
            }
            bool bak_ok = flow_cli_write_file_bytes(bak_path, old_buf, old_len);
            free(old_buf);
            if (!bak_ok) {
                return false;
            }
        } else if (errno != ENOENT) {
            return false;
        }
    }
    return flow_cli_write_file_bytes(path, buf, len);
}

static inline bool flow_cli_restore_file_backup(const char *bak_path, const char *target_path) {
    if (bak_path == NULL || bak_path[0] == '\0' || target_path == NULL ||
        target_path[0] == '\0') {
        return false;
    }
    size_t bak_len = 0U;
    uint8_t *bak_buf = flow_cli_read_file_bytes(bak_path, FLOW_CLI_BACKUP_MAX_BYTES, &bak_len);
    if (bak_buf == NULL) {
        return false;
    }
    if (bak_len == 0U) {
        free(bak_buf);
        return false;
    }
    bool ok = flow_cli_write_file_bytes(target_path, bak_buf, bak_len);
    free(bak_buf);
    return ok;
}

static inline void flow_cli_format_hex(const uint8_t *buf, size_t len, char *out_hex) {
    static const char k_hex[] = "0123456789abcdef";
    if (out_hex == NULL) {
        return;
    }
    if (len == 0U || buf == NULL) {
        out_hex[0] = '\0';
        return;
    }
    for (size_t i = 0U; i < len; ++i) {
        uint8_t b = buf[i];
        out_hex[2U * i] = k_hex[(size_t)(((uint32_t)b >> 4U) & 0x0FU)];
        out_hex[2U * i + 1U] = k_hex[(size_t)((uint32_t)b & 0x0FU)];
    }
    out_hex[2U * len] = '\0';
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
