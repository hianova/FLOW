/* SPDX-License-Identifier: MIT */
#ifndef FLOW_POD_H
#define FLOW_POD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "flow_prim.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_POD — Freestanding Pure-GPR Lean-4 POD Parser & C17/JS/TS ABI Emitter
 * ============================================================================
 * Parses zero-import Pure-Init Lean 4 flat POD `structure` declarations with
 * strict natural alignment and zero implicit padding, computes a canonical
 * FNV-1a-64 ABI hash, and emits freestanding C17/C++20 headers and ES modules.
 * ============================================================================ */

#define FLOW_POD_MAX_STRUCTS   16U
#define FLOW_POD_MAX_FIELDS    64U
#define FLOW_POD_MAX_IDENT     48U
#define FLOW_POD_MAX_ARRAY_LEN 65536U
#define FLOW_POD_MAX_NS_DEPTH  8U

typedef enum {
    FLOW_POD_TY_NONE = 0,
    FLOW_POD_TY_U8 = 1,
    FLOW_POD_TY_I8 = 2,
    FLOW_POD_TY_U16 = 3,
    FLOW_POD_TY_I16 = 4,
    FLOW_POD_TY_U32 = 5,
    FLOW_POD_TY_I32 = 6,
    FLOW_POD_TY_U64 = 7,
    FLOW_POD_TY_I64 = 8
} flow_pod_type_t;

typedef enum {
    FLOW_POD_OK = 0,
    FLOW_POD_ERR_NULL = 1,
    FLOW_POD_ERR_SYNTAX = 2,
    FLOW_POD_ERR_UNSUPPORTED_TYPE = 3,
    FLOW_POD_ERR_UNALIGNED_FIELD = 4,
    FLOW_POD_ERR_IMPLICIT_TAIL_PAD = 5,
    FLOW_POD_ERR_DUPLICATE = 6,
    FLOW_POD_ERR_EMPTY = 7,
    FLOW_POD_ERR_OVERFLOW = 8,
    FLOW_POD_ERR_IDENT = 9
} flow_pod_err_t;

typedef struct {
    flow_pod_err_t code;
    uint32_t line;
} flow_pod_status_t;

typedef struct {
    char name[FLOW_POD_MAX_IDENT];
    uint32_t offset;
    uint32_t array_len; /* 0 = scalar, >= 1 = Vector <Scalar> <N> */
    uint8_t type_id;
    uint8_t elem_size;
    uint8_t align;
    uint8_t pad;
} flow_pod_field_t;

typedef struct {
    char name[FLOW_POD_MAX_IDENT];
    flow_pod_field_t fields[FLOW_POD_MAX_FIELDS];
    uint32_t field_count;
    uint32_t byte_size;
    uint32_t max_align;
    uint32_t pad;
} flow_pod_struct_t;

typedef struct {
    flow_pod_struct_t structs[FLOW_POD_MAX_STRUCTS];
    uint32_t struct_count;
    uint32_t abi_hash_lo;
    uint32_t abi_hash_hi;
    uint32_t pad;
    uint64_t abi_hash;
} flow_pod_spec_t;

typedef struct {
    char *buf;
    size_t cap;
    size_t len;
    bool overflow;
} flow_pod__writer_t;

typedef struct {
    const char *lean_name;
    const char *c_name;
    const char *dv_name;
    uint8_t size;
} flow_pod__type_desc_t;

static inline const flow_pod__type_desc_t *flow_pod__type_desc(uint8_t tid) {
    static const flow_pod__type_desc_t tbl[9] = {
        {"", "", "", 0U},
        {"UInt8", "uint8_t", "Uint8", 1U},
        {"Int8", "int8_t", "Int8", 1U},
        {"UInt16", "uint16_t", "Uint16", 2U},
        {"Int16", "int16_t", "Int16", 2U},
        {"UInt32", "uint32_t", "Uint32", 4U},
        {"Int32", "int32_t", "Int32", 4U},
        {"UInt64", "uint64_t", "BigUint64", 8U},
        {"Int64", "int64_t", "BigInt64", 8U},
    };
    return (tid <= 8U) ? &tbl[tid] : &tbl[0];
}

static inline bool flow_pod__is_upper(char c) { return c >= 'A' && c <= 'Z'; }
static inline bool flow_pod__is_lower(char c) { return c >= 'a' && c <= 'z'; }
static inline bool flow_pod__is_digit(char c) { return c >= '0' && c <= '9'; }
static inline bool flow_pod__is_ws(char c) { return c == ' ' || c == '\t'; }
static inline bool flow_pod__is_id0(char c) {
    return flow_pod__is_upper(c) || flow_pod__is_lower(c) || c == '_';
}
static inline bool flow_pod__is_id(char c) { return flow_pod__is_id0(c) || flow_pod__is_digit(c); }

static inline size_t flow_pod__strlen(const char *s) {
    size_t n = 0U;
    while (s[n] != '\0') { ++n; }
    return n;
}

static inline bool flow_pod__streq(const char *a, const char *b) {
    size_t i = 0U;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) { return false; }
        ++i;
    }
    return a[i] == b[i];
}

static inline bool flow_pod__slice_eq(const char *s, size_t n, const char *lit) {
    size_t i = 0U;
    while (i < n && lit[i] != '\0') {
        if (s[i] != lit[i]) { return false; }
        ++i;
    }
    return (i == n && lit[i] == '\0');
}

static inline bool flow_pod__copy_id(const char *s, size_t n, char dst[FLOW_POD_MAX_IDENT]) {
    if (n == 0U || n >= FLOW_POD_MAX_IDENT) { return false; }
    for (size_t i = 0U; i < n; ++i) { dst[i] = s[i]; }
    dst[n] = '\0';
    return true;
}

static inline bool flow_pod__valid_ident(const char *s, size_t n, bool upper0) {
    if (n == 0U || n >= FLOW_POD_MAX_IDENT) { return false; }
    if (upper0 ? !flow_pod__is_upper(s[0]) : !flow_pod__is_id0(s[0])) { return false; }
    for (size_t i = 1U; i < n; ++i) {
        if (!flow_pod__is_id(s[i])) { return false; }
    }
    return true;
}

static inline bool flow_pod__valid_ns(const char *s, size_t n) {
    if (n == 0U || n >= FLOW_POD_MAX_IDENT) { return false; }
    bool seg0 = true;
    for (size_t i = 0U; i < n; ++i) {
        if (s[i] == '.') {
            if (seg0 || i + 1U == n) { return false; }
            seg0 = true;
        } else if (seg0) {
            if (!flow_pod__is_id0(s[i])) { return false; }
            seg0 = false;
        } else if (!flow_pod__is_id(s[i])) {
            return false;
        }
    }
    return true;
}

static inline size_t flow_pod__next_tok(const char *s, size_t end, size_t *pos, const char **tok) {
    size_t p = *pos;
    while (p < end && flow_pod__is_ws(s[p])) { ++p; }
    size_t st = p;
    while (p < end && !flow_pod__is_ws(s[p])) { ++p; }
    *pos = p;
    *tok = s + st;
    return p - st;
}

static inline bool flow_pod__parse_scalar(const char *s, size_t n, uint8_t *ty, uint8_t *sz) {
    for (uint8_t id = 1U; id <= 8U; ++id) {
        const flow_pod__type_desc_t *d = flow_pod__type_desc(id);
        if (flow_pod__slice_eq(s, n, d->lean_name)) {
            *ty = id;
            *sz = d->size;
            return true;
        }
    }
    return false;
}

static inline bool flow_pod__parse_pos_u32(const char *s, size_t n, uint32_t *out) {
    if (n == 0U) { return false; }
    uint32_t v = 0U;
    for (size_t i = 0U; i < n; ++i) {
        if (!flow_pod__is_digit(s[i]) || v > 10000U) { return false; }
        v = v * 10U + (uint32_t)(s[i] - '0');
        if (v > FLOW_POD_MAX_ARRAY_LEN) { return false; }
    }
    if (v == 0U) { return false; }
    *out = v;
    return true;
}

static inline bool flow_pod__valid_deriving(const char *s, size_t pos, size_t end) {
    bool want_id = true;
    uint32_t count = 0U;
    while (pos < end) {
        while (pos < end && flow_pod__is_ws(s[pos])) { ++pos; }
        if (pos >= end) { break; }
        if (want_id) {
            size_t st = pos;
            while (pos < end && (flow_pod__is_id(s[pos]) || s[pos] == '.')) { ++pos; }
            if (!flow_pod__valid_ns(s + st, pos - st)) { return false; }
            ++count;
            want_id = false;
        } else {
            if (s[pos++] != ',') { return false; }
            want_id = true;
        }
    }
    return (count > 0U && !want_id);
}

static inline void flow_pod__to_snake(const char *src, bool upper, char *dst, size_t cap) {
    size_t slen = flow_pod__strlen(src);
    size_t o = 0U;
    for (size_t i = 0U; i < slen && o + 2U < cap; ++i) {
        char c = src[i];
        if (i > 0U && flow_pod__is_upper(c) && o > 0U && dst[o - 1U] != '_') {
            bool prev_ld = flow_pod__is_lower(src[i - 1U]) || flow_pod__is_digit(src[i - 1U]);
            bool acro_end = flow_pod__is_upper(src[i - 1U]) && (i + 1U < slen) &&
                            flow_pod__is_lower(src[i + 1U]);
            if (prev_ld || acro_end) { dst[o++] = '_'; }
        }
        if (upper && flow_pod__is_lower(c)) {
            c = (char)(c - ('a' - 'A'));
        } else if (!upper && flow_pod__is_upper(c)) {
            c = (char)(c + ('a' - 'A'));
        }
        dst[o++] = c;
    }
    dst[o] = '\0';
}

static inline void flow_pod__le32(uint8_t dst[4], uint32_t v) {
    dst[0] = (uint8_t)(v);
    dst[1] = (uint8_t)(v >> 8U);
    dst[2] = (uint8_t)(v >> 16U);
    dst[3] = (uint8_t)(v >> 24U);
}

static inline uint64_t flow_pod__hash_mix(uint64_t h, const void *data, size_t len) {
    uint64_t part = flow_fnv1a64_bytes(data, len);
    uint8_t pair[16];
    for (uint32_t i = 0U; i < 8U; ++i) {
        pair[i] = (uint8_t)(h >> (i * 8U));
        pair[8U + i] = (uint8_t)(part >> (i * 8U));
    }
    return flow_fnv1a64_bytes(pair, 16U);
}

static inline uint64_t flow_pod__compute_hash(const flow_pod_spec_t *spec) {
    uint64_t h = flow_fnv1a64_bytes("FLOW_POD_V1", 11U);
    uint8_t u4[4];
    flow_pod__le32(u4, spec->struct_count);
    h = flow_pod__hash_mix(h, u4, 4U);
    for (uint32_t i = 0U; i < spec->struct_count; ++i) {
        const flow_pod_struct_t *st = &spec->structs[i];
        uint8_t smeta[8];
        h = flow_pod__hash_mix(h, st->name, flow_pod__strlen(st->name) + 1U);
        flow_pod__le32(smeta, st->byte_size);
        flow_pod__le32(smeta + 4, st->field_count);
        h = flow_pod__hash_mix(h, smeta, 8U);
        for (uint32_t j = 0U; j < st->field_count; ++j) {
            const flow_pod_field_t *f = &st->fields[j];
            uint8_t fmeta[12];
            h = flow_pod__hash_mix(h, f->name, flow_pod__strlen(f->name) + 1U);
            fmeta[0] = f->type_id;
            fmeta[1] = f->elem_size;
            fmeta[2] = f->align;
            fmeta[3] = 0U;
            flow_pod__le32(fmeta + 4, f->array_len);
            flow_pod__le32(fmeta + 8, f->offset);
            h = flow_pod__hash_mix(h, fmeta, 12U);
        }
    }
    return h;
}

static inline flow_pod_status_t flow_pod__finish_struct(const flow_pod_struct_t *st, uint32_t ln) {
    flow_pod_status_t r = {FLOW_POD_OK, ln};
    if (st->field_count == 0U || st->max_align == 0U) {
        r.code = FLOW_POD_ERR_EMPTY;
    } else if ((st->byte_size & (st->max_align - 1U)) != 0U) {
        r.code = FLOW_POD_ERR_IMPLICIT_TAIL_PAD;
    }
    return r;
}

static inline flow_pod_status_t flow_pod__err(flow_pod_err_t code, uint32_t line) {
    flow_pod_status_t r = {code, line};
    return r;
}

static inline flow_pod_status_t flow_pod_parse_lean(const char *src, size_t len,
                                                    flow_pod_spec_t *out) {
    if (!src || !out) { return flow_pod__err(FLOW_POD_ERR_NULL, 0U); }
    out->struct_count = 0U;
    out->abi_hash = 0ULL;
    out->abi_hash_lo = 0U;
    out->abi_hash_hi = 0U;
    out->pad = 0U;

    char ns_stack[FLOW_POD_MAX_NS_DEPTH][FLOW_POD_MAX_IDENT];
    uint32_t ns_depth = 0U;
    bool in_struct = false;
    size_t struct_indent = 0U;
    uint32_t line_no = 0U;
    size_t p = 0U;

    while (p < len) {
        ++line_no;
        size_t lstart = p;
        while (p < len && src[p] != '\n') { ++p; }
        size_t lend = p;
        if (p < len && src[p] == '\n') { ++p; }
        if (lend > lstart && src[lend - 1U] == '\r') { --lend; }
        for (size_t i = lstart; i + 1U < lend; ++i) {
            if (src[i] == '-' && src[i + 1U] == '-') {
                lend = i;
                break;
            }
        }
        while (lend > lstart && flow_pod__is_ws(src[lend - 1U])) { --lend; }
        size_t cpos = lstart;
        while (cpos < lend && flow_pod__is_ws(src[cpos])) { ++cpos; }
        if (cpos == lend) { continue; }

        size_t indent = cpos - lstart;
        size_t tpos = cpos;
        const char *tok0 = NULL;
        size_t tok0_len = flow_pod__next_tok(src, lend, &tpos, &tok0);

        if (in_struct && flow_pod__slice_eq(tok0, tok0_len, "deriving")) {
            flow_pod_status_t fin =
                flow_pod__finish_struct(&out->structs[out->struct_count - 1U], line_no);
            if (fin.code != FLOW_POD_OK) { return fin; }
            in_struct = false;
            if (!flow_pod__valid_deriving(src, tpos, lend)) {
                return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
            }
            continue;
        }
        if (in_struct && indent <= struct_indent) {
            flow_pod_status_t fin =
                flow_pod__finish_struct(&out->structs[out->struct_count - 1U], line_no);
            if (fin.code != FLOW_POD_OK) { return fin; }
            in_struct = false;
        }

        if (in_struct) {
            flow_pod_struct_t *st = &out->structs[out->struct_count - 1U];
            size_t fp = cpos;
            while (fp < lend && flow_pod__is_id(src[fp])) { ++fp; }
            size_t fname_len = fp - cpos;
            if (!flow_pod__valid_ident(src + cpos, fname_len, false)) {
                return flow_pod__err(FLOW_POD_ERR_IDENT, line_no);
            }
            while (fp < lend && flow_pod__is_ws(src[fp])) { ++fp; }
            if (fp >= lend || src[fp++] != ':') {
                return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
            }
            const char *ty0 = NULL;
            size_t ty0_len = flow_pod__next_tok(src, lend, &fp, &ty0);
            if (ty0_len == 0U) { return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no); }

            uint8_t type_id = 0U, elem_sz = 0U;
            uint32_t arr_len = 0U;
            if (flow_pod__slice_eq(ty0, ty0_len, "Vector")) {
                const char *ty1 = NULL, *ty2 = NULL, *ex = NULL;
                size_t ty1_len = flow_pod__next_tok(src, lend, &fp, &ty1);
                size_t ty2_len = flow_pod__next_tok(src, lend, &fp, &ty2);
                if (flow_pod__next_tok(src, lend, &fp, &ex) != 0U || ty1_len == 0U ||
                    ty2_len == 0U) {
                    return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
                }
                if (!flow_pod__parse_scalar(ty1, ty1_len, &type_id, &elem_sz) ||
                    !flow_pod__parse_pos_u32(ty2, ty2_len, &arr_len)) {
                    return flow_pod__err(FLOW_POD_ERR_UNSUPPORTED_TYPE, line_no);
                }
            } else {
                const char *ex = NULL;
                if (flow_pod__next_tok(src, lend, &fp, &ex) != 0U ||
                    !flow_pod__parse_scalar(ty0, ty0_len, &type_id, &elem_sz)) {
                    return flow_pod__err(FLOW_POD_ERR_UNSUPPORTED_TYPE, line_no);
                }
            }
            if (st->field_count >= FLOW_POD_MAX_FIELDS) {
                return flow_pod__err(FLOW_POD_ERR_OVERFLOW, line_no);
            }
            flow_pod_field_t *f = &st->fields[st->field_count];
            if (!flow_pod__copy_id(src + cpos, fname_len, f->name)) {
                return flow_pod__err(FLOW_POD_ERR_IDENT, line_no);
            }
            for (uint32_t k = 0U; k < st->field_count; ++k) {
                if (flow_pod__streq(st->fields[k].name, f->name)) {
                    return flow_pod__err(FLOW_POD_ERR_DUPLICATE, line_no);
                }
            }
            uint32_t align = (uint32_t)elem_sz;
            if ((st->byte_size & (align - 1U)) != 0U) {
                return flow_pod__err(FLOW_POD_ERR_UNALIGNED_FIELD, line_no);
            }
            uint32_t fbytes = (arr_len > 0U) ? ((uint32_t)elem_sz * arr_len) : (uint32_t)elem_sz;
            if (st->byte_size > UINT32_MAX - fbytes) {
                return flow_pod__err(FLOW_POD_ERR_OVERFLOW, line_no);
            }
            f->offset = st->byte_size;
            f->array_len = arr_len;
            f->type_id = type_id;
            f->elem_size = elem_sz;
            f->align = elem_sz;
            f->pad = 0U;
            st->byte_size += fbytes;
            if (align > st->max_align) { st->max_align = align; }
            ++st->field_count;
            continue;
        }

        if (flow_pod__slice_eq(tok0, tok0_len, "namespace")) {
            const char *ns = NULL, *ex = NULL;
            size_t ns_len = flow_pod__next_tok(src, lend, &tpos, &ns);
            if (flow_pod__next_tok(src, lend, &tpos, &ex) != 0U || !flow_pod__valid_ns(ns, ns_len)) {
                return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
            }
            if (ns_depth >= FLOW_POD_MAX_NS_DEPTH ||
                !flow_pod__copy_id(ns, ns_len, ns_stack[ns_depth])) {
                return flow_pod__err(FLOW_POD_ERR_OVERFLOW, line_no);
            }
            ++ns_depth;
        } else if (flow_pod__slice_eq(tok0, tok0_len, "end")) {
            const char *ns = NULL, *ex = NULL;
            size_t ns_len = flow_pod__next_tok(src, lend, &tpos, &ns);
            if (ns_depth == 0U || flow_pod__next_tok(src, lend, &tpos, &ex) != 0U ||
                (ns_len > 0U && !flow_pod__slice_eq(ns, ns_len, ns_stack[ns_depth - 1U]))) {
                return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
            }
            --ns_depth;
        } else if (flow_pod__slice_eq(tok0, tok0_len, "structure")) {
            const char *sn = NULL, *kw = NULL, *ex = NULL;
            size_t sn_len = flow_pod__next_tok(src, lend, &tpos, &sn);
            size_t kw_len = flow_pod__next_tok(src, lend, &tpos, &kw);
            if (flow_pod__next_tok(src, lend, &tpos, &ex) != 0U ||
                !flow_pod__slice_eq(kw, kw_len, "where")) {
                return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
            }
            if (!flow_pod__valid_ident(sn, sn_len, true)) {
                return flow_pod__err(FLOW_POD_ERR_IDENT, line_no);
            }
            if (out->struct_count >= FLOW_POD_MAX_STRUCTS) {
                return flow_pod__err(FLOW_POD_ERR_OVERFLOW, line_no);
            }
            flow_pod_struct_t *st = &out->structs[out->struct_count];
            if (!flow_pod__copy_id(sn, sn_len, st->name)) {
                return flow_pod__err(FLOW_POD_ERR_IDENT, line_no);
            }
            char s_new[FLOW_POD_MAX_IDENT * 2U], s_old[FLOW_POD_MAX_IDENT * 2U];
            flow_pod__to_snake(st->name, false, s_new, sizeof(s_new));
            for (uint32_t k = 0U; k < out->struct_count; ++k) {
                flow_pod__to_snake(out->structs[k].name, false, s_old, sizeof(s_old));
                if (flow_pod__streq(out->structs[k].name, st->name) ||
                    flow_pod__streq(s_old, s_new)) {
                    return flow_pod__err(FLOW_POD_ERR_DUPLICATE, line_no);
                }
            }
            st->field_count = 0U;
            st->byte_size = 0U;
            st->max_align = 0U;
            st->pad = 0U;
            ++out->struct_count;
            in_struct = true;
            struct_indent = indent;
        } else {
            return flow_pod__err(FLOW_POD_ERR_SYNTAX, line_no);
        }
    }

    if (in_struct) {
        flow_pod_status_t fin =
            flow_pod__finish_struct(&out->structs[out->struct_count - 1U], line_no);
        if (fin.code != FLOW_POD_OK) { return fin; }
    }
    if (out->struct_count == 0U) { return flow_pod__err(FLOW_POD_ERR_EMPTY, line_no); }

    uint64_t h = flow_pod__compute_hash(out);
    out->abi_hash = h;
    out->abi_hash_lo = (uint32_t)h;
    out->abi_hash_hi = (uint32_t)(h >> 32U);
    return flow_pod__err(FLOW_POD_OK, 0U);
}

static inline void flow_pod__putc(flow_pod__writer_t *w, char c) {
    if (w->overflow) { return; }
    if (w->len + 1U >= w->cap) {
        w->overflow = true;
        return;
    }
    w->buf[w->len++] = c;
    w->buf[w->len] = '\0';
}

static inline void flow_pod__puts(flow_pod__writer_t *w, const char *s) {
    for (size_t i = 0U; s[i] != '\0'; ++i) { flow_pod__putc(w, s[i]); }
}

static inline void flow_pod__put_u32(flow_pod__writer_t *w, uint32_t v) {
    static const uint32_t p10[10] = {1000000000U, 100000000U, 10000000U, 1000000U, 100000U,
                                     10000U,      1000U,      100U,      10U,      1U};
    if (v == 0U) {
        flow_pod__putc(w, '0');
        return;
    }
    bool started = false;
    uint32_t rem = v;
    for (uint32_t i = 0U; i < 10U; ++i) {
        uint32_t d = 0U;
        while (rem >= p10[i]) {
            rem -= p10[i];
            ++d;
        }
        if (d > 0U || started) {
            flow_pod__putc(w, (char)('0' + d));
            started = true;
        }
    }
}

static inline void flow_pod__put_hex(flow_pod__writer_t *w, uint64_t v, uint32_t digits) {
    static const char hx[] = "0123456789ABCDEF";
    flow_pod__puts(w, "0x");
    for (uint32_t i = 0U; i < digits; ++i) {
        flow_pod__putc(w, hx[(v >> ((digits - 1U - i) * 4U)) & 0xFU]);
    }
}

static inline void flow_pod__norm_prefix(const char *prefix, char up[FLOW_POD_MAX_IDENT],
                                         const char **hsuf) {
    const char *src = (prefix && prefix[0] != '\0') ? prefix : "FLOW_POD";
    size_t o = 0U;
    if (flow_pod__is_digit(src[0])) { up[o++] = '_'; }
    for (size_t i = 0U; src[i] != '\0' && o + 1U < FLOW_POD_MAX_IDENT; ++i) {
        char c = src[i];
        if (flow_pod__is_lower(c)) {
            c = (char)(c - ('a' - 'A'));
        } else if (!flow_pod__is_upper(c) && !flow_pod__is_digit(c)) {
            c = '_';
        }
        up[o++] = c;
    }
    up[o] = '\0';
    bool ends_abi =
        (o >= 4U && up[o - 4U] == '_' && up[o - 3U] == 'A' && up[o - 2U] == 'B' &&
         up[o - 1U] == 'I') ||
        (o == 3U && up[0] == 'A' && up[1] == 'B' && up[2] == 'I');
    *hsuf = ends_abi ? "_HASH" : "_ABI_HASH";
}

static inline size_t flow_pod_emit_c17(const flow_pod_spec_t *spec, const char *prefix, char *out,
                                       size_t cap) {
    if (!spec || spec->struct_count == 0U || spec->struct_count > FLOW_POD_MAX_STRUCTS || !out ||
        cap == 0U) {
        return 0U;
    }
    char up[FLOW_POD_MAX_IDENT];
    const char *hsuf = NULL;
    flow_pod__norm_prefix(prefix, up, &hsuf);
    flow_pod__writer_t w = {out, cap, 0U, false};
    out[0] = '\0';

    flow_pod__puts(&w, "/* Auto-generated by FLOW POD emitter. Do not edit manually. */\n#ifndef ");
    flow_pod__puts(&w, up);
    flow_pod__puts(&w, "_H\n#define ");
    flow_pod__puts(&w, up);
    flow_pod__puts(&w, "_H\n\n#include <stddef.h>\n#include <stdint.h>\n\n#ifdef __cplusplus\n"
                       "extern \"C\" {\n#define FLOW_POD_SA(c, m) static_assert((c), m)\n#else\n"
                       "#define FLOW_POD_SA(c, m) _Static_assert((c), m)\n#endif\n\n#define ");
    flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf);
    flow_pod__puts(&w, " UINT64_C("); flow_pod__put_hex(&w, spec->abi_hash, 16U);
    flow_pod__puts(&w, ")\n#define "); flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf);
    flow_pod__puts(&w, "_LO UINT32_C("); flow_pod__put_hex(&w, (uint64_t)spec->abi_hash_lo, 8U);
    flow_pod__puts(&w, ")\n#define "); flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf);
    flow_pod__puts(&w, "_HI UINT32_C("); flow_pod__put_hex(&w, (uint64_t)spec->abi_hash_hi, 8U);
    flow_pod__puts(&w, ")\n");

    for (uint32_t i = 0U; i < spec->struct_count; ++i) {
        const flow_pod_struct_t *st = &spec->structs[i];
        char snake[FLOW_POD_MAX_IDENT * 2U], upper[FLOW_POD_MAX_IDENT * 2U];
        flow_pod__to_snake(st->name, false, snake, sizeof(snake));
        flow_pod__to_snake(st->name, true, upper, sizeof(upper));

        flow_pod__puts(&w, "\n#define "); flow_pod__puts(&w, upper);
        flow_pod__puts(&w, "_SIZE "); flow_pod__put_u32(&w, st->byte_size);
        flow_pod__puts(&w, "U\n\ntypedef struct {\n");
        for (uint32_t j = 0U; j < st->field_count; ++j) {
            const flow_pod_field_t *f = &st->fields[j];
            flow_pod__puts(&w, "    "); flow_pod__puts(&w, flow_pod__type_desc(f->type_id)->c_name);
            flow_pod__putc(&w, ' '); flow_pod__puts(&w, f->name);
            if (f->array_len > 0U) {
                flow_pod__putc(&w, '['); flow_pod__put_u32(&w, f->array_len); flow_pod__putc(&w, ']');
            }
            flow_pod__puts(&w, ";\n");
        }
        flow_pod__puts(&w, "} "); flow_pod__puts(&w, snake); flow_pod__puts(&w, "_t;\n\n");
        flow_pod__puts(&w, "FLOW_POD_SA(sizeof("); flow_pod__puts(&w, snake);
        flow_pod__puts(&w, "_t) == "); flow_pod__put_u32(&w, st->byte_size);
        flow_pod__puts(&w, "U, \""); flow_pod__puts(&w, snake);
        flow_pod__puts(&w, "_t size mismatch\");\n");
        for (uint32_t j = 0U; j < st->field_count; ++j) {
            const flow_pod_field_t *f = &st->fields[j];
            flow_pod__puts(&w, "FLOW_POD_SA(offsetof("); flow_pod__puts(&w, snake);
            flow_pod__puts(&w, "_t, "); flow_pod__puts(&w, f->name);
            flow_pod__puts(&w, ") == "); flow_pod__put_u32(&w, f->offset);
            flow_pod__puts(&w, "U, \""); flow_pod__puts(&w, snake); flow_pod__putc(&w, '.');
            flow_pod__puts(&w, f->name); flow_pod__puts(&w, " offset mismatch\");\n");
        }
    }

    flow_pod__puts(&w, "\n#undef FLOW_POD_SA\n\n#ifdef __cplusplus\n}\n#endif\n\n#endif /* ");
    flow_pod__puts(&w, up); flow_pod__puts(&w, "_H */\n");
    return w.overflow ? 0U : w.len;
}

static inline size_t flow_pod__emit_es(const flow_pod_spec_t *spec, const char *prefix, bool is_ts,
                                       char *out, size_t cap) {
    if (!spec || spec->struct_count == 0U || spec->struct_count > FLOW_POD_MAX_STRUCTS || !out ||
        cap == 0U) {
        return 0U;
    }
    char up[FLOW_POD_MAX_IDENT];
    const char *hsuf = NULL;
    flow_pod__norm_prefix(prefix, up, &hsuf);
    flow_pod__writer_t w = {out, cap, 0U, false};
    out[0] = '\0';

    flow_pod__puts(&w, "// Auto-generated by FLOW POD emitter. Do not edit manually.\nexport const ");
    flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf); flow_pod__puts(&w, "_LO = ");
    flow_pod__put_hex(&w, (uint64_t)spec->abi_hash_lo, 8U);
    flow_pod__puts(&w, " >>> 0;\nexport const "); flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf);
    flow_pod__puts(&w, "_HI = "); flow_pod__put_hex(&w, (uint64_t)spec->abi_hash_hi, 8U);
    flow_pod__puts(&w, " >>> 0;\nexport const "); flow_pod__puts(&w, up); flow_pod__puts(&w, hsuf);
    flow_pod__puts(&w, "_HEX = \""); flow_pod__put_hex(&w, spec->abi_hash, 16U);
    flow_pod__puts(&w, "\";\n");

    for (uint32_t i = 0U; i < spec->struct_count; ++i) {
        const flow_pod_struct_t *st = &spec->structs[i];
        char upper[FLOW_POD_MAX_IDENT * 2U];
        flow_pod__to_snake(st->name, true, upper, sizeof(upper));

        flow_pod__puts(&w, "\nexport const "); flow_pod__puts(&w, upper);
        flow_pod__puts(&w, "_SIZE = "); flow_pod__put_u32(&w, st->byte_size);
        flow_pod__puts(&w, ";\nexport const "); flow_pod__puts(&w, upper);
        flow_pod__puts(&w, "_OFFSETS = Object.freeze({\n");
        for (uint32_t j = 0U; j < st->field_count; ++j) {
            flow_pod__puts(&w, "  "); flow_pod__puts(&w, st->fields[j].name);
            flow_pod__puts(&w, ": "); flow_pod__put_u32(&w, st->fields[j].offset);
            flow_pod__puts(&w, ",\n");
        }
        flow_pod__puts(&w, "});\n");

        if (is_ts) {
            flow_pod__puts(&w, "\nexport interface "); flow_pod__puts(&w, st->name);
            flow_pod__puts(&w, "View {\n  readonly byteOffset: number;\n"
                               "  readonly byteLength: number;\n");
            for (uint32_t j = 0U; j < st->field_count; ++j) {
                const flow_pod_field_t *f = &st->fields[j];
                const char *ts_ty = (f->elem_size == 8U) ? "bigint" : "number";
                if (f->array_len > 0U) {
                    flow_pod__puts(&w, "  get_"); flow_pod__puts(&w, f->name);
                    flow_pod__puts(&w, "(i: number): "); flow_pod__puts(&w, ts_ty);
                    flow_pod__puts(&w, ";\n  set_"); flow_pod__puts(&w, f->name);
                    flow_pod__puts(&w, "(i: number, v: "); flow_pod__puts(&w, ts_ty);
                    flow_pod__puts(&w, "): void;\n");
                } else {
                    flow_pod__puts(&w, "  "); flow_pod__puts(&w, f->name);
                    flow_pod__puts(&w, ": "); flow_pod__puts(&w, ts_ty); flow_pod__puts(&w, ";\n");
                }
            }
            flow_pod__puts(&w, "}\n");
        }

        flow_pod__puts(&w, "\nexport function create"); flow_pod__puts(&w, st->name);
        if (is_ts) {
            flow_pod__puts(&w, "View(buffer: ArrayBufferLike, byteOffset = 0): ");
            flow_pod__puts(&w, st->name); flow_pod__puts(&w, "View {\n");
        } else {
            flow_pod__puts(&w, "View(buffer, byteOffset = 0) {\n");
        }
        flow_pod__puts(&w, "  if (!Number.isInteger(byteOffset) || byteOffset < 0 || byteOffset + ");
        flow_pod__puts(&w, upper); flow_pod__puts(&w, "_SIZE > buffer.byteLength) {\n"
                           "    throw new RangeError(\"");
        flow_pod__puts(&w, st->name); flow_pod__puts(&w, " view out of bounds\");\n  }\n"
                           "  const dv = new DataView(buffer, byteOffset, ");
        flow_pod__puts(&w, upper); flow_pod__puts(&w, "_SIZE);\n  return {\n"
                           "    get byteOffset() { return byteOffset; },\n"
                           "    get byteLength() { return ");
        flow_pod__puts(&w, upper); flow_pod__puts(&w, "_SIZE; },\n");

        for (uint32_t j = 0U; j < st->field_count; ++j) {
            const flow_pod_field_t *f = &st->fields[j];
            const char *suf = flow_pod__type_desc(f->type_id)->dv_name;
            const char *le = (f->elem_size > 1U) ? ", true" : "";
            const char *ts_ty = (f->elem_size == 8U) ? "bigint" : "number";
            if (f->array_len > 0U) {
                flow_pod__puts(&w, "    get_"); flow_pod__puts(&w, f->name);
                flow_pod__puts(&w, is_ts ? "(i: number) {\n" : "(i) {\n");
                flow_pod__puts(&w, "      if (!Number.isInteger(i) || i < 0 || i >= ");
                flow_pod__put_u32(&w, f->array_len);
                flow_pod__puts(&w, ") throw new RangeError(\""); flow_pod__puts(&w, f->name);
                flow_pod__puts(&w, " index out of bounds\");\n      return dv.get");
                flow_pod__puts(&w, suf); flow_pod__putc(&w, '(');
                flow_pod__put_u32(&w, f->offset); flow_pod__puts(&w, " + i * ");
                flow_pod__put_u32(&w, (uint32_t)f->elem_size); flow_pod__puts(&w, le);
                flow_pod__puts(&w, ");\n    },\n    set_"); flow_pod__puts(&w, f->name);
                if (is_ts) {
                    flow_pod__puts(&w, "(i: number, v: "); flow_pod__puts(&w, ts_ty);
                    flow_pod__puts(&w, ") {\n");
                } else {
                    flow_pod__puts(&w, "(i, v) {\n");
                }
                flow_pod__puts(&w, "      if (!Number.isInteger(i) || i < 0 || i >= ");
                flow_pod__put_u32(&w, f->array_len);
                flow_pod__puts(&w, ") throw new RangeError(\""); flow_pod__puts(&w, f->name);
                flow_pod__puts(&w, " index out of bounds\");\n      dv.set");
                flow_pod__puts(&w, suf); flow_pod__putc(&w, '(');
                flow_pod__put_u32(&w, f->offset); flow_pod__puts(&w, " + i * ");
                flow_pod__put_u32(&w, (uint32_t)f->elem_size); flow_pod__puts(&w, ", v");
                flow_pod__puts(&w, le); flow_pod__puts(&w, ");\n    },\n");
            } else {
                flow_pod__puts(&w, "    get "); flow_pod__puts(&w, f->name);
                flow_pod__puts(&w, "() { return dv.get"); flow_pod__puts(&w, suf);
                flow_pod__putc(&w, '('); flow_pod__put_u32(&w, f->offset); flow_pod__puts(&w, le);
                flow_pod__puts(&w, "); },\n    set "); flow_pod__puts(&w, f->name);
                if (is_ts) {
                    flow_pod__puts(&w, "(v: "); flow_pod__puts(&w, ts_ty);
                    flow_pod__puts(&w, ") { dv.set");
                } else {
                    flow_pod__puts(&w, "(v) { dv.set");
                }
                flow_pod__puts(&w, suf); flow_pod__putc(&w, '(');
                flow_pod__put_u32(&w, f->offset); flow_pod__puts(&w, ", v"); flow_pod__puts(&w, le);
                flow_pod__puts(&w, "); },\n");
            }
        }
        flow_pod__puts(&w, "  };\n}\n");
    }

    return w.overflow ? 0U : w.len;
}

static inline size_t flow_pod_emit_js(const flow_pod_spec_t *spec, const char *prefix, char *out,
                                      size_t cap) {
    return flow_pod__emit_es(spec, prefix, false, out, cap);
}

static inline size_t flow_pod_emit_ts(const flow_pod_spec_t *spec, const char *prefix, char *out,
                                      size_t cap) {
    return flow_pod__emit_es(spec, prefix, true, out, cap);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_POD_H */
