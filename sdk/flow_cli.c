#include "flow.h"
#include "searu.h"
#include "flow_ir.h"
#include "flow_ir_io.h"
#include "flow_ir_asm.h"
#include "flow_ir_emit.h"
#include "flow_schema.h"
#include "flow_schema_emit.h"
#include "flow_pod.h"

#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static FLOW_ALIGN64 flow_cell g_arena[FLOW_ATLAS_MAX_CHARTS];
static flow_ir_prog_t g_synth_in;
static flow_ir_prog_t g_synth_out;
static uint8_t g_synth_buf[FLOW_IR_MAX_FILE_BYTES];
static flow_arena_spec_t g_cli_arena;
static flow_bundle_spec_t g_cli_spec;
static flow_contract_spec_t g_cli_contract;
static flow_ir_asm_ctx_t g_cli_asm_ctx;
static flow_pod_spec_t g_cli_pod;
static char g_cli_src[131072];
static char g_cli_emit[262144];
static uint8_t g_arena_raw[262144];
static uint8_t g_arena_wire[294912];

static void fmt_q16(int64_t v, char out[32]) {
    bool neg = (v < 0);
    uint64_t mag = flow_abs_i64(v);
    uint64_t whole = mag >> FLOW_Q16_SHIFT;
    uint64_t frac =
        ((mag & UINT64_C(0xFFFF)) * UINT64_C(10000) + UINT64_C(32768)) >> FLOW_Q16_SHIFT;
    if (frac == 10000ULL) {
        ++whole;
        frac = 0ULL;
    }
    if (whole == 0ULL && frac == 0ULL) {
        neg = false;
    }
    snprintf(out, 32U, "%s%llu.%04llu", neg ? "-" : "", (unsigned long long)whole,
             (unsigned long long)frac);
}

static bool parse_u64_token(const char *s, uint64_t max_val, uint64_t *out) {
    if (s == NULL || *s == '\0') {
        return false;
    }
    uint32_t base = 10U;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16U;
        s += 2;
        if (*s == '\0') {
            return false;
        }
    }
    uint64_t acc = 0ULL;
    for (const char *p = s; *p != '\0'; ++p) {
        uint32_t d = 0U;
        if (*p >= '0' && *p <= '9') {
            d = (uint32_t)(*p - '0');
        } else if (base == 16U && *p >= 'a' && *p <= 'f') {
            d = 10U + (uint32_t)(*p - 'a');
        } else if (base == 16U && *p >= 'A' && *p <= 'F') {
            d = 10U + (uint32_t)(*p - 'A');
        } else {
            return false;
        }
        if (d >= base || acc > (max_val - (uint64_t)d) / (uint64_t)base) {
            return false;
        }
        acc = acc * (uint64_t)base + (uint64_t)d;
    }
    *out = acc;
    return true;
}

static bool parse_q16_token(const char *s, int64_t *out) {
    if (s == NULL || *s == '\0') {
        return false;
    }
    if (strncmp(s, "q16:", 4U) == 0) {
        const char *p = s + 4;
        bool neg = false;
        if (*p == '-' || *p == '+') {
            neg = (*p == '-');
            ++p;
        }
        uint64_t mag = 0ULL;
        if (!parse_u64_token(p, (uint64_t)FLOW_MAX_Q16, &mag)) {
            return false;
        }
        *out = neg ? -(int64_t)mag : (int64_t)mag;
        return true;
    }

    const char *p = s;
    bool neg = false;
    if (*p == '-' || *p == '+') {
        neg = (*p == '-');
        ++p;
    }
    if (*p == '\0' || (*p == '.' && p[1] == '\0')) {
        return false;
    }

    uint64_t whole = 0ULL;
    uint64_t max_whole = ((uint64_t)FLOW_MAX_Q16) >> FLOW_Q16_SHIFT;
    bool has_digit = false;
    while (*p >= '0' && *p <= '9') {
        has_digit = true;
        uint64_t d = (uint64_t)(*p - '0');
        if (whole > (max_whole - d) / 10ULL) {
            return false;
        }
        whole = whole * 10ULL + d;
        ++p;
    }

    uint64_t frac_num = 0ULL;
    uint64_t frac_den = 1ULL;
    if (*p == '.') {
        ++p;
        uint32_t places = 0U;
        while (*p >= '0' && *p <= '9') {
            has_digit = true;
            if (places < 9U) {
                frac_num = frac_num * 10ULL + (uint64_t)(*p - '0');
                frac_den *= 10ULL;
                ++places;
            }
            ++p;
        }
    }
    if (!has_digit || *p != '\0') {
        return false;
    }

    uint64_t frac_q16 = (frac_num * UINT64_C(65536) + (frac_den >> 1U)) / frac_den;
    uint64_t mag_q16 = (whole << FLOW_Q16_SHIFT) + frac_q16;
    if (mag_q16 > (uint64_t)FLOW_MAX_Q16) {
        return false;
    }
    *out = neg ? -(int64_t)mag_q16 : (int64_t)mag_q16;
    return true;
}

static bool verify_chart_geometry(const uint64_t b[8], size_t chart_count) {
    int64_t b0 = (int64_t)b[0];
    int64_t b1 = (int64_t)b[1];
    int64_t b2 = (int64_t)b[2];
    int64_t b_exit = (int64_t)(int32_t)(uint32_t)(b[3] >> 32U);
    int64_t b_enter = (int64_t)(int32_t)(uint32_t)(b[3] & UINT64_C(0xFFFFFFFF));
    int64_t dt_max = (int64_t)(int32_t)(uint32_t)(b[4] >> 32U);
    int64_t u_gain = (int64_t)(int32_t)(uint32_t)(b[4] & UINT64_C(0xFFFFFFFF));
    uint16_t next_lo = (uint16_t)((b[5] >> 24U) & UINT64_C(0xFF));
    uint16_t next_hi = (uint16_t)((b[5] >> 16U) & UINT64_C(0xFF));

    return (flow_abs_i64(b0) <= (uint64_t)FLOW_MAX_Q16) &&
           (flow_abs_i64(b1) <= (uint64_t)FLOW_MAX_Q16) &&
           (flow_abs_i64(b2) <= (uint64_t)FLOW_MAX_Q16) &&
           (flow_abs_i64(b_exit) <= (uint64_t)FLOW_MAX_Q16) &&
           (flow_abs_i64(b_enter) <= (uint64_t)FLOW_MAX_Q16) &&
           (flow_abs_i64(u_gain) <= (uint64_t)FLOW_MAX_Q16) && (dt_max >= 1) &&
           (dt_max <= FLOW_MAX_Q16) && (b_exit <= b_enter) && ((size_t)next_lo < chart_count) &&
           ((size_t)next_hi < chart_count);
}

static bool load_and_verify_bundle(const char *path, uint64_t out_state[8], size_t *out_count) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        fprintf(stderr, "flow: cannot open bundle '%s'\n", path);
        return false;
    }

    uint8_t raw[64];
    if (fread(raw, 1U, 64U, fp) != 64U) {
        fprintf(stderr, "flow: '%s' truncated before initial State cell\n", path);
        fclose(fp);
        return false;
    }
    flow_cell_from_bytes(out_state, raw);

    size_t n = 0U;
    for (;;) {
        size_t got = fread(raw, 1U, 64U, fp);
        if (got == 0U) {
            break;
        }
        if (got != 64U) {
            fprintf(stderr, "flow: '%s' is not 64-byte cache-line aligned\n", path);
            fclose(fp);
            return false;
        }
        if (n >= FLOW_ATLAS_MAX_CHARTS) {
            fprintf(stderr, "flow: '%s' exceeds maximum %u charts\n", path, FLOW_ATLAS_MAX_CHARTS);
            fclose(fp);
            return false;
        }
        flow_cell_from_bytes(g_arena[n], raw);
        ++n;
    }
    fclose(fp);

    if (n == 0U || (n & (n - 1U)) != 0U) {
        fprintf(stderr, "flow: '%s' chart count (%zu) is not a power of two\n", path, n);
        return false;
    }
    uint16_t init_chart = (uint16_t)((out_state[5] >> 16U) & UINT64_C(0xFFFF));
    if ((size_t)init_chart >= n) {
        fprintf(stderr, "flow: '%s' initial chart (%u) out of range for %zu charts\n", path,
                (unsigned)init_chart, n);
        return false;
    }
    if (flow_abs_i64((int64_t)out_state[3]) > (uint64_t)FLOW_MAX_Q16) {
        fprintf(stderr, "flow: '%s' initial x exceeds symmetric Q16.16 range\n", path);
        return false;
    }

    for (size_t i = 0U; i < n; ++i) {
        if (!verify_chart_geometry(g_arena[i], n)) {
            fprintf(stderr, "flow: '%s' Chart[%zu] failed Atlas geometry check\n", path, i);
            return false;
        }
    }

    *out_count = n;
    return true;
}

static bool load_single_chart(const char *path, uint64_t out_bound[8]) {
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return false;
    }
    uint8_t raw[64];
    size_t got = fread(raw, 1U, 64U, fp);
    int extra = fgetc(fp);
    fclose(fp);
    if (got != 64U || extra != EOF) {
        return false;
    }
    flow_cell_from_bytes(out_bound, raw);
    return true;
}

static int cmd_verify(const char *bundle_path) {
    FLOW_ALIGN64 flow_cell st;
    size_t count = 0U;
    if (!load_and_verify_bundle(bundle_path, st, &count)) {
        return 1;
    }
    uint16_t init_chart = (uint16_t)((st[5] >> 16U) & UINT64_C(0xFFFF));
    uint16_t init_mode = (uint16_t)(st[5] & UINT64_C(0xFFFF));
    char x_buf[32];
    fmt_q16((int64_t)st[3], x_buf);

    printf("[OK] %s: charts=%zu init_chart=%u init_x=%s init_mode=0x%04x\n", bundle_path, count,
           (unsigned)init_chart, x_buf, (unsigned)init_mode);
    for (size_t i = 0U; i < count; ++i) {
        const uint64_t *b = g_arena[i];
        char lo_s[32];
        char hi_s[32];
        char dt_s[32];
        char ug_s[32];
        fmt_q16((int64_t)(int32_t)(uint32_t)(b[3] >> 32U), lo_s);
        fmt_q16((int64_t)(int32_t)(uint32_t)(b[3] & UINT64_C(0xFFFFFFFF)), hi_s);
        fmt_q16((int64_t)(int32_t)(uint32_t)(b[4] >> 32U), dt_s);
        fmt_q16((int64_t)(int32_t)(uint32_t)(b[4] & UINT64_C(0xFFFFFFFF)), ug_s);
        uint16_t n_lo = (uint16_t)((b[5] >> 24U) & UINT64_C(0xFF));
        uint16_t n_hi = (uint16_t)((b[5] >> 16U) & UINT64_C(0xFF));
        uint16_t lock = (uint16_t)(b[5] & UINT64_C(0xFFFF));
        printf("  chart[%zu]: band=[%s, %s] -> (%u, %u) dt_max=%s u_gain=%s kan_lock=0x%04x\n", i,
               lo_s, hi_s, (unsigned)n_lo, (unsigned)n_hi, dt_s, ug_s, (unsigned)lock);
    }
    return 0;
}

static int cmd_run(const char *bundle_path) {
    FLOW_ALIGN64 flow_cell state;
    size_t count = 0U;
    if (!load_and_verify_bundle(bundle_path, state, &count)) {
        return 1;
    }

    uint64_t cap_mask = (uint64_t)(count - 1U);
    for (size_t i = 0U; i < count; ++i) {
        uint32_t ep = (uint32_t)(g_arena[i][6] >> 32U);
        flow_arena_publish_bound(g_arena, (uint64_t)i, cap_mask, ep, g_arena[i]);
    }

    char line[1024];
    uint64_t step_idx = 0ULL;
    while (fgets(line, (int)sizeof(line), stdin) != NULL) {
        size_t len = strlen(line);
        bool has_nl = (len > 0U && line[len - 1U] == '\n');
        char *p = line;
        while (*p != '\0' && isspace((unsigned char)*p)) {
            ++p;
        }
        if (*p == '#') {
            if (!has_nl) {
                int ch = 0;
                while ((ch = fgetc(stdin)) != EOF && ch != '\n') {
                }
            }
            continue;
        }
        if (!has_nl) {
            int ch = fgetc(stdin);
            if (ch != EOF) {
                while (ch != EOF && ch != '\n') {
                    ch = fgetc(stdin);
                }
                fprintf(stderr, "flow: input line exceeds %zu-byte limit\n", sizeof(line) - 1U);
                return 1;
            }
        }
        if (*p == '\0') {
            continue;
        }

        char *tok1 = strtok(p, " \t\r\n");
        if (tok1 == NULL) {
            continue;
        }

        if (strcmp(tok1, "@swap") == 0) {
            char *slot_s = strtok(NULL, " \t\r\n");
            char *ep_s = strtok(NULL, " \t\r\n");
            char *cell_path = strtok(NULL, " \t\r\n");
            char *extra_tok = strtok(NULL, " \t\r\n");
            uint64_t slot = 0ULL;
            uint64_t ep = 0ULL;
            FLOW_ALIGN64 flow_cell new_b;
            bool swapped =
                (slot_s != NULL && ep_s != NULL && cell_path != NULL &&
                 (extra_tok == NULL || *extra_tok == '#') &&
                 parse_u64_token(slot_s, (uint64_t)(count - 1U), &slot) &&
                 parse_u64_token(ep_s, UINT64_C(0xFFFFFFFF), &ep) &&
                 load_single_chart(cell_path, new_b) && verify_chart_geometry(new_b, count) &&
                 flow_arena_try_swap(g_arena, slot, cap_mask, (uint32_t)ep, new_b));
            if (swapped) {
                printf("# swap slot=%llu epoch=%llu ok\n", (unsigned long long)slot,
                       (unsigned long long)ep);
            } else {
                printf("# swap slot=%s epoch=%s rejected\n", slot_s != NULL ? slot_s : "?",
                       ep_s != NULL ? ep_s : "?");
            }
            continue;
        }

        int64_t u_ext = 0;
        if (!parse_q16_token(tok1, &u_ext)) {
            fprintf(stderr, "flow: invalid Q16.16 input token '%s'\n", tok1);
            return 1;
        }

        uint16_t mode_req = (uint16_t)(state[5] & UINT64_C(0xFFFF));
        char *tok2 = strtok(NULL, " \t\r\n");
        if (tok2 != NULL && *tok2 != '#') {
            uint64_t m_val = 0ULL;
            if (!parse_u64_token(tok2, UINT64_C(0xFFFF), &m_val)) {
                fprintf(stderr, "flow: invalid 16-bit mode token '%s'\n", tok2);
                return 1;
            }
            mode_req = (uint16_t)m_val;
            char *tok3 = strtok(NULL, " \t\r\n");
            if (tok3 != NULL && *tok3 != '#') {
                fprintf(stderr, "flow: unexpected trailing token '%s'\n", tok3);
                return 1;
            }
        }

        flow_step_atlas(state, state, (const flow_cell *)g_arena, cap_mask, u_ext, mode_req);
        ++step_idx;

        char x_s[32];
        char dt_s[32];
        char r0_s[32];
        fmt_q16((int64_t)state[3], x_s);
        fmt_q16((int64_t)state[4], dt_s);
        fmt_q16((int64_t)state[0], r0_s);

        uint16_t chart_now = (uint16_t)((state[5] >> 16U) & UINT64_C(0xFFFF));
        uint16_t mode_now = (uint16_t)(state[5] & UINT64_C(0xFFFF));
        uint32_t ep_now = (uint32_t)(state[6] >> 32U);
        uint32_t st_now = (uint32_t)(state[6] & UINT64_C(0xFFFFFFFF));

        printf("step=%llu chart=%u x=%s dt=%s r0=%s mode=0x%04x epoch=%u status=0x%02x\n",
               (unsigned long long)step_idx, (unsigned)chart_now, x_s, dt_s, r0_s,
               (unsigned)mode_now, (unsigned)ep_now, (unsigned)st_now);
    }
    return 0;
}

static bool cli_read_bin_file(const char *path, uint8_t *dst, size_t cap, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    size_t n = fread(dst, 1U, cap, fp);
    bool at_eof = (fgetc(fp) == EOF);
    fclose(fp);
    if (!at_eof) {
        return false;
    }
    *out_len = n;
    return true;
}

static bool cli_read_text_file(const char *path, char *dst, size_t cap, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    size_t n = fread(dst, 1U, cap - 1U, fp);
    bool at_eof = (fgetc(fp) == EOF);
    fclose(fp);
    if (!at_eof) {
        return false;
    }
    dst[n] = '\0';
    *out_len = n;
    return true;
}

static bool cli_write_text_file(const char *path, const char *src, size_t len) {
    if (strcmp(path, "-") == 0) {
        size_t w = fwrite(src, 1U, len, stdout);
        return w == len;
    }
    return flow_ir_write_bytes_file(path, (const uint8_t *)src, len);
}

static uint64_t cli_schema_hash_for_kind(flow_schema_kind_t kind) {
    if (kind == FLOW_SCHEMA_KIND_ARENA) {
        return flow_schema_arena_hash(&g_cli_arena);
    }
    if (kind == FLOW_SCHEMA_KIND_SPEC) {
        return flow_schema_spec_hash(&g_cli_spec);
    }
    if (kind == FLOW_SCHEMA_KIND_CONTRACT) {
        return flow_schema_contract_hash(&g_cli_contract);
    }
    return 0ULL;
}

static flow_schema_fiber_t cli_schema_parse_for_kind(flow_schema_kind_t kind, const char *src,
                                                     size_t len, flow_arena_spec_t *arena_out,
                                                     flow_bundle_spec_t *spec_out,
                                                     flow_contract_spec_t *contract_out) {
    if (kind == FLOW_SCHEMA_KIND_ARENA) {
        return flow_schema_parse_arena(src, len, arena_out);
    }
    if (kind == FLOW_SCHEMA_KIND_SPEC) {
        return flow_schema_parse_spec(src, len, spec_out);
    }
    return flow_schema_parse_contract(src, len, contract_out);
}

static int cmd_schema(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage:\n  flow schema check <in.fspec>\n"
                        "  flow schema hash <in.fspec>\n"
                        "  flow schema fmt <in.fspec> [out.fspec|--check]\n"
                        "  flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]\n");
        return 2;
    }
    const char *sub = argv[2];
    bool discharged = false;
    bool fmt_check = false;
    const char *fmt_out = "-";
    const char *in_path = NULL;

    if (strcmp(sub, "emit") == 0) {
        if (argc < 6 || argc > 7) {
            fprintf(stderr,
                    "Usage: flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]\n");
            return 2;
        }
        in_path = argv[4];
        if (argc == 7) {
            if (strcmp(argv[6], "--discharged") != 0) {
                fprintf(stderr, "schema emit: unknown flag '%s'\n", argv[6]);
                return 2;
            }
            discharged = true;
        }
    } else if (strcmp(sub, "fmt") == 0) {
        if (argc == 4) {
            in_path = argv[3];
        } else if (argc == 5) {
            if (strcmp(argv[3], "--check") == 0) {
                fmt_check = true;
                in_path = argv[4];
            } else if (strcmp(argv[4], "--check") == 0) {
                fmt_check = true;
                in_path = argv[3];
            } else {
                in_path = argv[3];
                fmt_out = argv[4];
            }
        } else {
            fprintf(stderr, "Usage: flow schema fmt <in.fspec> [out.fspec|--check]\n");
            return 2;
        }
    } else {
        if (argc != 4) {
            fprintf(stderr, "Usage: flow schema <check|hash> <in.fspec>\n");
            return 2;
        }
        in_path = argv[3];
    }

    size_t src_len = 0U;
    if (!cli_read_text_file(in_path, g_cli_src, sizeof(g_cli_src), &src_len)) {
        fprintf(stderr, "schema: failed to read '%s'\n", in_path);
        return 1;
    }
    flow_schema_kind_t kind = flow_schema_detect_kind(g_cli_src, src_len);
    if (kind == FLOW_SCHEMA_KIND_NONE) {
        fprintf(stderr, "schema: unknown or missing 'arena'/'spec'/'contract' header in '%s'\n",
                in_path);
        return 1;
    }

    flow_schema_fiber_t st = cli_schema_parse_for_kind(kind, g_cli_src, src_len, &g_cli_arena,
                                                       &g_cli_spec, &g_cli_contract);
    uint64_t hash = cli_schema_hash_for_kind(kind);
    if (st.code != FLOW_SCHEMA_OK) {
        fprintf(stderr, "schema: validation failed in '%s' (err=%u, index=%u, aux=%u)\n", in_path,
                (unsigned)st.code, st.index, st.aux);
        return 1;
    }

    if (strcmp(sub, "hash") == 0) {
        printf("0x%016llX\n", (unsigned long long)hash);
        return 0;
    }
    if (strcmp(sub, "check") == 0) {
        const char *kname = (kind == FLOW_SCHEMA_KIND_ARENA)
                                ? "arena"
                                : ((kind == FLOW_SCHEMA_KIND_SPEC) ? "spec" : "contract");
        printf("  [FLOW-SCHEMA] %s (%s) PASS hash=0x%016llX\n", in_path, kname,
               (unsigned long long)hash);
        return 0;
    }
    if (strcmp(sub, "fmt") == 0) {
        size_t out_len = 0U;
        flow_schema_err_t rc =
            flow_schema_fmt(g_cli_src, src_len, g_cli_emit, sizeof(g_cli_emit), &out_len);
        if (rc != FLOW_SCHEMA_OK) {
            fprintf(stderr, "schema fmt: formatting failed on '%s' (err=%u)\n", in_path,
                    (unsigned)rc);
            return 1;
        }
        flow_arena_spec_t rt_arena;
        flow_bundle_spec_t rt_spec;
        flow_contract_spec_t rt_contract;
        flow_schema_fiber_t rt_st = cli_schema_parse_for_kind(kind, g_cli_emit, out_len, &rt_arena,
                                                              &rt_spec, &rt_contract);
        uint64_t rt_hash = (kind == FLOW_SCHEMA_KIND_ARENA)
                               ? flow_schema_arena_hash(&rt_arena)
                               : ((kind == FLOW_SCHEMA_KIND_SPEC)
                                      ? flow_schema_spec_hash(&rt_spec)
                                      : flow_schema_contract_hash(&rt_contract));
        if (rt_st.code != FLOW_SCHEMA_OK || rt_hash != hash) {
            fprintf(stderr, "schema fmt: self-verification hash drift on '%s'\n", in_path);
            return 1;
        }
        if (fmt_check) {
            if (out_len != src_len || memcmp(g_cli_emit, g_cli_src, src_len) != 0) {
                fprintf(stderr, "schema fmt: '%s' is not canonically formatted\n", in_path);
                return 1;
            }
            return 0;
        }
        if (!cli_write_text_file(fmt_out, g_cli_emit, out_len)) {
            fprintf(stderr, "schema fmt: failed to write '%s'\n", fmt_out);
            return 1;
        }
        return 0;
    }
    if (strcmp(sub, "emit") == 0) {
        const char *lang = argv[3];
        const char *out_path = argv[5];
        size_t out_len = 0U;
        flow_schema_err_t rc = FLOW_SCHEMA_ERR_KIND;
        if (kind == FLOW_SCHEMA_KIND_ARENA) {
            if (strcmp(lang, "c17") == 0) {
                rc = flow_schema_emit_arena_c17(&g_cli_arena, g_cli_emit, sizeof(g_cli_emit),
                                                &out_len);
            } else if (strcmp(lang, "wgsl") == 0) {
                rc = flow_schema_emit_arena_wgsl(&g_cli_arena, g_cli_emit, sizeof(g_cli_emit),
                                                 &out_len);
            } else if (strcmp(lang, "smt2") == 0) {
                rc = flow_schema_emit_arena_smt2(&g_cli_arena, g_cli_emit, sizeof(g_cli_emit),
                                                 &out_len);
            } else if (strcmp(lang, "lean") == 0) {
                rc = flow_schema_emit_arena_lean(&g_cli_arena, g_cli_emit, sizeof(g_cli_emit),
                                                 &out_len);
            }
        } else if (kind == FLOW_SCHEMA_KIND_SPEC) {
            if (strcmp(lang, "c17") == 0) {
                rc = flow_schema_emit_spec_c17(&g_cli_spec, g_cli_emit, sizeof(g_cli_emit),
                                               &out_len);
            } else if (strcmp(lang, "smt2") == 0) {
                rc = flow_schema_emit_spec_smt2(&g_cli_spec, g_cli_emit, sizeof(g_cli_emit),
                                                &out_len);
            } else if (strcmp(lang, "lean") == 0) {
                rc = flow_schema_emit_spec_lean(&g_cli_spec, g_cli_emit, sizeof(g_cli_emit),
                                                &out_len);
            }
        } else {
            if (strcmp(lang, "c17") == 0) {
                rc = flow_schema_emit_contract_c17(&g_cli_contract, discharged, g_cli_emit,
                                                   sizeof(g_cli_emit), &out_len);
            } else if (strcmp(lang, "smt2") == 0) {
                rc = flow_schema_emit_contract_smt2(&g_cli_contract, g_cli_emit, sizeof(g_cli_emit),
                                                    &out_len);
            }
        }
        if (rc != FLOW_SCHEMA_OK) {
            fprintf(stderr, "schema emit: unsupported target '%s' or buffer overflow (err=%u)\n",
                    lang, (unsigned)rc);
            return 1;
        }
        if (!cli_write_text_file(out_path, g_cli_emit, out_len)) {
            fprintf(stderr, "schema emit: failed to write '%s'\n", out_path);
            return 1;
        }
        return 0;
    }
    fprintf(stderr, "schema: unknown subcommand '%s'\n", sub);
    return 2;
}

static int cmd_fir(int argc, char **argv) {
    if (argc < 5) {
        fprintf(stderr, "Usage:\n  flow fir asm <in.fasm> <out.fir>\n"
                        "  flow fir emit <c17|smt2|lean> <in.fir> <out> [--name <ident>]\n"
                        "  flow fir equiv <a.fir> <b.fir> <out.smt2>\n"
                        "  flow fir pack <in.fir> <out.fir2>\n"
                        "  flow fir unpack <in.fir2> <out.fir>\n");
        return 2;
    }
    const char *sub = argv[2];
    if (strcmp(sub, "pack") == 0 && argc == 5) {
        size_t in_len = 0U;
        if (!cli_read_bin_file(argv[3], g_synth_buf, sizeof(g_synth_buf), &in_len) ||
            !flow_ir_load_bytes(&g_synth_in, g_synth_buf, in_len)) {
            fprintf(stderr, "fir pack: failed to load '%s'\n", argv[3]);
            return 1;
        }
        size_t out_len = 0U;
        if (!flow_ir_encode_packed_bytes(&g_synth_in, g_synth_buf, sizeof(g_synth_buf), &out_len) ||
            !flow_ir_write_bytes_file(argv[4], g_synth_buf, out_len)) {
            fprintf(stderr, "fir pack: failed to write '%s'\n", argv[4]);
            return 1;
        }
        printf("  [FLOW-FIR-PACK] %s (%zu B) -> %s (%zu B)\n", argv[3], in_len, argv[4], out_len);
        return 0;
    }
    if (strcmp(sub, "unpack") == 0 && argc == 5) {
        size_t in_len = 0U;
        if (!cli_read_bin_file(argv[3], g_synth_buf, sizeof(g_synth_buf), &in_len) ||
            !flow_ir_load_bytes(&g_synth_in, g_synth_buf, in_len)) {
            fprintf(stderr, "fir unpack: failed to load '%s'\n", argv[3]);
            return 1;
        }
        size_t out_len = 0U;
        if (!flow_ir_encode_bytes(&g_synth_in, g_synth_buf, sizeof(g_synth_buf), &out_len) ||
            !flow_ir_write_bytes_file(argv[4], g_synth_buf, out_len)) {
            fprintf(stderr, "fir unpack: failed to write '%s'\n", argv[4]);
            return 1;
        }
        printf("  [FLOW-FIR-UNPACK] %s (%zu B) -> %s (%zu B)\n", argv[3], in_len, argv[4], out_len);
        return 0;
    }
    if (strcmp(sub, "asm") == 0 && argc == 5) {
        size_t src_len = 0U;
        if (!cli_read_text_file(argv[3], g_cli_src, sizeof(g_cli_src), &src_len)) {
            fprintf(stderr, "fir asm: failed to read '%s'\n", argv[3]);
            return 1;
        }
        size_t wire_len = 0U;
        flow_ir_asm_status_t st =
            flow_ir_asm_assemble_bytes(g_cli_src, src_len, &g_synth_in, &g_cli_asm_ctx, g_synth_buf,
                                       sizeof(g_synth_buf), &wire_len);
        if (st.code != FLOW_IR_ASM_OK) {
            fprintf(stderr, "fir asm: error %u at line %u (fiber=%u)\n", (unsigned)st.code, st.line,
                    (unsigned)st.fiber);
            return 1;
        }
        if (!flow_ir_write_bytes_file(argv[4], g_synth_buf, wire_len)) {
            fprintf(stderr, "fir asm: failed to write '%s'\n", argv[4]);
            return 1;
        }
        return 0;
    }
    if (strcmp(sub, "emit") == 0 && (argc == 6 || argc == 8)) {
        const char *lang = argv[3];
        const char *in_path = argv[4];
        const char *out_path = argv[5];
        const char *sym_name = NULL;
        if (argc == 8) {
            if (strcmp(argv[6], "--name") != 0) {
                fprintf(stderr, "fir emit: unknown option '%s'\n", argv[6]);
                return 2;
            }
            sym_name = argv[7];
        }
        if (!flow_ir_load_file(&g_synth_in, in_path, g_synth_buf, sizeof(g_synth_buf))) {
            fprintf(stderr, "fir emit: failed to load '%s'\n", in_path);
            return 1;
        }
        if (!sym_name) {
            sym_name = (g_synth_in.name[0] != '\0') ? g_synth_in.name : "flow_ir_kernel";
        }
        size_t out_len = 0U;
        bool ok = false;
        if (strcmp(lang, "c17") == 0) {
            ok = flow_ir_emit_c17(&g_synth_in, sym_name, g_cli_emit, sizeof(g_cli_emit), &out_len);
        } else if (strcmp(lang, "smt2") == 0) {
            ok = flow_ir_emit_smt2(&g_synth_in, g_cli_emit, sizeof(g_cli_emit), &out_len);
        } else if (strcmp(lang, "lean") == 0) {
            ok = flow_ir_emit_lean(&g_synth_in, sym_name, g_cli_emit, sizeof(g_cli_emit), &out_len);
        }
        if (!ok) {
            fprintf(stderr, "fir emit: failed for target '%s'\n", lang);
            return 1;
        }
        if (!cli_write_text_file(out_path, g_cli_emit, out_len)) {
            fprintf(stderr, "fir emit: failed to write '%s'\n", out_path);
            return 1;
        }
        return 0;
    }
    if (strcmp(sub, "equiv") == 0 && argc == 6) {
        if (!flow_ir_load_file(&g_synth_in, argv[3], g_synth_buf, sizeof(g_synth_buf))) {
            fprintf(stderr, "fir equiv: failed to load '%s'\n", argv[3]);
            return 1;
        }
        if (!flow_ir_load_file(&g_synth_out, argv[4], g_synth_buf, sizeof(g_synth_buf))) {
            fprintf(stderr, "fir equiv: failed to load '%s'\n", argv[4]);
            return 1;
        }
        size_t out_len = 0U;
        if (!flow_ir_emit_equiv_smt2(&g_synth_in, &g_synth_out, g_cli_emit, sizeof(g_cli_emit),
                                     &out_len)) {
            fprintf(stderr, "fir equiv: failed to lower miter for '%s' vs '%s'\n", argv[3],
                    argv[4]);
            return 1;
        }
        if (!cli_write_text_file(argv[5], g_cli_emit, out_len)) {
            fprintf(stderr, "fir equiv: failed to write '%s'\n", argv[5]);
            return 1;
        }
        return 0;
    }
    fprintf(stderr, "fir: invalid subcommand or arguments\n");
    return 2;
}

static int cmd_arena(int argc, char **argv) {
    if (argc != 5) {
        fprintf(stderr, "Usage:\n  flow arena pack <in.bin> <out.flwa>\n"
                        "  flow arena unpack <in.flwa> <out.bin>\n");
        return 2;
    }
    const char *sub = argv[2];
    if (strcmp(sub, "pack") == 0) {
        size_t in_len = 0U;
        if (!cli_read_bin_file(argv[3], g_arena_raw, sizeof(g_arena_raw), &in_len)) {
            fprintf(stderr, "arena pack: failed to read '%s'\n", argv[3]);
            return 1;
        }
        size_t out_len = 0U;
        if (!flow_arena_pack_bytes(g_arena_raw, in_len, g_arena_wire, sizeof(g_arena_wire),
                                   &out_len) ||
            !flow_ir_write_bytes_file(argv[4], g_arena_wire, out_len)) {
            fprintf(stderr, "arena pack: failed on '%s' (len=%zu)\n", argv[3], in_len);
            return 1;
        }
        printf("  [FLOW-ARENA-PACK] %s (%zu cells, %zu B) -> %s (%zu B)\n", argv[3], in_len >> 6U,
               in_len, argv[4], out_len);
        return 0;
    }
    if (strcmp(sub, "unpack") == 0) {
        size_t in_len = 0U;
        if (!cli_read_bin_file(argv[3], g_arena_wire, sizeof(g_arena_wire), &in_len)) {
            fprintf(stderr, "arena unpack: failed to read '%s'\n", argv[3]);
            return 1;
        }
        size_t out_len = 0U;
        if (!flow_arena_unpack_bytes(g_arena_wire, in_len, g_arena_raw, sizeof(g_arena_raw),
                                     &out_len) ||
            !flow_ir_write_bytes_file(argv[4], g_arena_raw, out_len)) {
            fprintf(stderr, "arena unpack: failed on '%s'\n", argv[3]);
            return 1;
        }
        printf("  [FLOW-ARENA-UNPACK] %s (%zu B) -> %s (%zu cells, %zu B)\n", argv[3], in_len,
               argv[4], out_len >> 6U, out_len);
        return 0;
    }
    fprintf(stderr, "arena: unknown subcommand '%s'\n", sub);
    return 2;
}

static void cli_pod_default_prefix(const char *path, char out[FLOW_POD_MAX_IDENT]) {
    const char *base = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }
    size_t blen = strlen(base);
    if (blen > 5U && strcmp(base + blen - 5U, ".lean") == 0) {
        blen -= 5U;
    }
    size_t o = 0U;
    for (size_t i = 0U; i < blen && o + 1U < FLOW_POD_MAX_IDENT; ++i) {
        char c = base[i];
        if (c >= 'a' && c <= 'z') {
            c = (char)(c - ('a' - 'A'));
        } else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) {
            c = '_';
        }
        out[o++] = c;
    }
    if (o == 0U) {
        memcpy(out, "FLOW_POD", 9U);
    } else {
        out[o] = '\0';
    }
}

static int cmd_pod(int argc, char **argv) {
    if (argc < 4) {
        fprintf(stderr, "Usage:\n  flow pod check <in.lean>\n"
                        "  flow pod hash <in.lean>\n"
                        "  flow pod emit <c17|js|ts> <in.lean> <out> [--prefix <NAME>]\n");
        return 2;
    }
    const char *sub = argv[2];
    const char *in_path = NULL;
    const char *lang = NULL;
    const char *out_path = NULL;
    const char *prefix = NULL;
    char def_prefix[FLOW_POD_MAX_IDENT];

    if (strcmp(sub, "emit") == 0) {
        if (argc != 6 && argc != 8) {
            fprintf(stderr,
                    "Usage: flow pod emit <c17|js|ts> <in.lean> <out> [--prefix <NAME>]\n");
            return 2;
        }
        lang = argv[3];
        in_path = argv[4];
        out_path = argv[5];
        if (argc == 8) {
            if (strcmp(argv[6], "--prefix") != 0 || argv[7][0] == '\0') {
                fprintf(stderr, "pod emit: expected '--prefix <NAME>'\n");
                return 2;
            }
            prefix = argv[7];
        } else {
            cli_pod_default_prefix(in_path, def_prefix);
            prefix = def_prefix;
        }
    } else if (strcmp(sub, "check") == 0 || strcmp(sub, "hash") == 0) {
        if (argc != 4) {
            fprintf(stderr, "Usage: flow pod <check|hash> <in.lean>\n");
            return 2;
        }
        in_path = argv[3];
    } else {
        fprintf(stderr, "pod: unknown subcommand '%s'\n", sub);
        return 2;
    }

    size_t src_len = 0U;
    if (!cli_read_text_file(in_path, g_cli_src, sizeof(g_cli_src), &src_len)) {
        fprintf(stderr, "pod: failed to read '%s'\n", in_path);
        return 1;
    }
    flow_pod_status_t st = flow_pod_parse_lean(g_cli_src, src_len, &g_cli_pod);
    if (st.code != FLOW_POD_OK) {
        fprintf(stderr, "pod: parse/layout error in '%s' at line %u (err=%u)\n", in_path, st.line,
                (unsigned)st.code);
        return 1;
    }
    if (strcmp(sub, "hash") == 0) {
        printf("0x%016llX\n", (unsigned long long)g_cli_pod.abi_hash);
        return 0;
    }
    if (strcmp(sub, "check") == 0) {
        printf("  [FLOW-POD] %s PASS structs=%u hash=0x%016llX (lo=0x%08X hi=0x%08X)\n", in_path,
               g_cli_pod.struct_count, (unsigned long long)g_cli_pod.abi_hash,
               g_cli_pod.abi_hash_lo, g_cli_pod.abi_hash_hi);
        return 0;
    }

    size_t out_len = 0U;
    if (strcmp(lang, "c17") == 0) {
        out_len = flow_pod_emit_c17(&g_cli_pod, prefix, g_cli_emit, sizeof(g_cli_emit));
    } else if (strcmp(lang, "js") == 0) {
        out_len = flow_pod_emit_js(&g_cli_pod, prefix, g_cli_emit, sizeof(g_cli_emit));
    } else if (strcmp(lang, "ts") == 0) {
        out_len = flow_pod_emit_ts(&g_cli_pod, prefix, g_cli_emit, sizeof(g_cli_emit));
    } else {
        fprintf(stderr, "pod emit: unsupported target '%s' (expected c17|js|ts)\n", lang);
        return 2;
    }
    if (out_len == 0U) {
        fprintf(stderr, "pod emit: output buffer overflow for '%s'\n", in_path);
        return 1;
    }
    if (!cli_write_text_file(out_path, g_cli_emit, out_len)) {
        fprintf(stderr, "pod emit: failed to write '%s'\n", out_path);
        return 1;
    }
    return 0;
}

static void print_usage(FILE *fp) {
    fprintf(fp,
            "Usage:\n  flow verify <bundle.flow>\n  flow run <bundle.flow>\n"
            "  flow pod <check|hash> <in.lean>\n"
            "  flow pod emit <c17|js|ts> <in.lean> <out> [--prefix <NAME>]\n"
            "  flow schema <check|hash> <in.fspec>\n"
            "  flow schema fmt <in.fspec> [out.fspec|--check]\n"
            "  flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]\n"
            "  flow fir asm <in.fasm> <out.fir>\n"
            "  flow fir emit <c17|smt2|lean> <in.fir> <out> [--name <ident>]\n"
            "  flow fir equiv <a.fir> <b.fir> <out.smt2>\n"
            "  flow fir pack <in.fir> <out.fir2>\n"
            "  flow fir unpack <in.fir2> <out.fir>\n"
            "  flow arena pack <in.bin> <out.flwa>\n"
            "  flow arena unpack <in.flwa> <out.bin>\n");
}

int main(int argc, char **argv) {
    if (argc == 2 && (strcmp(argv[1], "--version") == 0 || strcmp(argv[1], "-v") == 0)) {
        printf("FLOW %s\n", FLOW_VERSION_STRING);
        return 0;
    }
    if (argc >= 2 && (strcmp(argv[1], "--help") == 0 || strcmp(argv[1], "-h") == 0)) {
        print_usage(stdout);
        return 0;
    }
    if (argc >= 3 && strcmp(argv[1], "pod") == 0) {
        return cmd_pod(argc, argv);
    }
    if (argc >= 3 && strcmp(argv[1], "schema") == 0) {
        return cmd_schema(argc, argv);
    }
    if (argc >= 3 && strcmp(argv[1], "fir") == 0) {
        return cmd_fir(argc, argv);
    }
    if (argc >= 3 && strcmp(argv[1], "arena") == 0) {
        return cmd_arena(argc, argv);
    }
    if (argc == 3 && strcmp(argv[1], "verify") == 0) {
        return cmd_verify(argv[2]);
    }
    if (argc == 3 && strcmp(argv[1], "run") == 0) {
        return cmd_run(argv[2]);
    }
    print_usage(stderr);
    return 2;
}
