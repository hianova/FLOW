#ifndef FLOW_SCHEMA_H
#define FLOW_SCHEMA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FLOW_SCHEMA_MAX_NAME           24U
#define FLOW_SCHEMA_MAX_IDENT          48U
#define FLOW_SCHEMA_MAX_FIELDS         24U
#define FLOW_SCHEMA_MAX_LAYOUTS        32U
#define FLOW_SCHEMA_MAX_REGIONS        32U
#define FLOW_SCHEMA_MAX_SPEC_FIELDS    32U
#define FLOW_SCHEMA_MAX_CONTRACT_VARS  16U
#define FLOW_SCHEMA_MAX_CONTRACT_PREDS 24U

typedef enum {
    FLOW_SCHEMA_OK = 0,
    FLOW_SCHEMA_ERR_NULL = 1,
    FLOW_SCHEMA_ERR_SYNTAX = 2,
    FLOW_SCHEMA_ERR_OVERFLOW = 3,
    FLOW_SCHEMA_ERR_NAME_TOO_LONG = 4,
    FLOW_SCHEMA_ERR_DUPLICATE = 5,
    FLOW_SCHEMA_ERR_BOUNDS = 6,
    FLOW_SCHEMA_ERR_OVERLAP = 7,
    FLOW_SCHEMA_ERR_ALIGNMENT = 8,
    FLOW_SCHEMA_ERR_KIND = 9
} flow_schema_err_t;

typedef enum {
    FLOW_SCALAR_U1 = 0,
    FLOW_SCALAR_U8 = 1,
    FLOW_SCALAR_I8 = 2,
    FLOW_SCALAR_U16 = 3,
    FLOW_SCALAR_I16 = 4,
    FLOW_SCALAR_U32 = 5,
    FLOW_SCALAR_I32 = 6,
    FLOW_SCALAR_U64 = 7,
    FLOW_SCALAR_I64 = 8,
    FLOW_SCALAR_Q16 = 9,
    FLOW_SCALAR_F32_BITS = 10,
    FLOW_SCALAR_F16_BITS = 11
} flow_scalar_ty_t;

typedef enum {
    FLOW_SCHEMA_KIND_NONE = 0,
    FLOW_SCHEMA_KIND_ARENA = 1,
    FLOW_SCHEMA_KIND_SPEC = 2,
    FLOW_SCHEMA_KIND_CONTRACT = 3
} flow_schema_kind_t;

typedef enum {
    FLOW_CONTRACT_MODE_IGNORE = 0U,
    FLOW_CONTRACT_MODE_OBSERVE = 1U,
    FLOW_CONTRACT_MODE_ENFORCE = 2U,
    FLOW_CONTRACT_MODE_PROVED_STATIC = 3U
} flow_contract_mode_t;

typedef enum {
    FLOW_CONTRACT_PRED_PRE = 0U,
    FLOW_CONTRACT_PRED_POST = 1U,
    FLOW_CONTRACT_PRED_INV = 2U
} flow_contract_pred_kind_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    uint32_t bit_offset;
    flow_scalar_ty_t ty;
    uint32_t count;
} flow_bit_slice_field_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    char c_type_name[FLOW_SCHEMA_MAX_IDENT];
    char union_member[FLOW_SCHEMA_MAX_IDENT];
    uint32_t field_count;
    flow_bit_slice_field_t fields[FLOW_SCHEMA_MAX_FIELDS];
} flow_cell_layout_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    uint32_t base_slot;
    uint32_t count;
    char c_slot_macro[FLOW_SCHEMA_MAX_IDENT];
    char c_count_macro[FLOW_SCHEMA_MAX_IDENT];
    char layout_name[FLOW_SCHEMA_MAX_IDENT];
} flow_slot_region_t;

typedef struct {
    char header_guard[FLOW_SCHEMA_MAX_IDENT];
    char c_prefix[FLOW_SCHEMA_MAX_IDENT];
    char c_cell_union_name[FLOW_SCHEMA_MAX_IDENT];
    char c_arena_map_name[FLOW_SCHEMA_MAX_IDENT];
    char c_arena_union_name[FLOW_SCHEMA_MAX_IDENT];
    uint32_t total_cells;
    uint32_t layout_count;
    flow_cell_layout_t layouts[FLOW_SCHEMA_MAX_LAYOUTS];
    uint32_t region_count;
    flow_slot_region_t regions[FLOW_SCHEMA_MAX_REGIONS];
} flow_arena_spec_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    uint32_t chart_slot;
    uint32_t lane;
    int64_t min_val;
    int64_t max_val;
} flow_spec_field_t;

typedef struct {
    char header_guard[FLOW_SCHEMA_MAX_IDENT];
    char c_prefix[FLOW_SCHEMA_MAX_IDENT];
    uint32_t k_exp;
    uint32_t tag_chart;
    uint32_t field_count;
    flow_spec_field_t fields[FLOW_SCHEMA_MAX_SPEC_FIELDS];
} flow_bundle_spec_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    int64_t min_val;
    int64_t max_val;
} flow_contract_var_t;

typedef struct {
    flow_contract_pred_kind_t kind;
    char lhs[FLOW_SCHEMA_MAX_IDENT];
    char cmp_op[4];
    char rhs_a[FLOW_SCHEMA_MAX_IDENT];
    char arith_op[4];
    char rhs_b[FLOW_SCHEMA_MAX_IDENT];
    bool has_arith;
} flow_contract_pred_t;

typedef struct {
    char name[FLOW_SCHEMA_MAX_IDENT];
    flow_contract_mode_t mode;
    uint8_t ub_req;
    uint8_t pure_ok;
    uint32_t var_count;
    flow_contract_var_t vars[FLOW_SCHEMA_MAX_CONTRACT_VARS];
    uint32_t pred_count;
    flow_contract_pred_t preds[FLOW_SCHEMA_MAX_CONTRACT_PREDS];
    uint32_t frame_count;
    char frames[FLOW_SCHEMA_MAX_CONTRACT_VARS][FLOW_SCHEMA_MAX_IDENT];
} flow_contract_spec_t;

typedef struct {
    flow_schema_err_t code;
    uint32_t index;
    uint32_t aux;
} flow_schema_fiber_t;

static inline uint32_t flow_schema_scalar_bits(flow_scalar_ty_t ty) {
    switch (ty) {
    case FLOW_SCALAR_U1:
        return 1U;
    case FLOW_SCALAR_U8:
    case FLOW_SCALAR_I8:
        return 8U;
    case FLOW_SCALAR_U16:
    case FLOW_SCALAR_I16:
    case FLOW_SCALAR_F16_BITS:
        return 16U;
    case FLOW_SCALAR_U32:
    case FLOW_SCALAR_I32:
    case FLOW_SCALAR_Q16:
    case FLOW_SCALAR_F32_BITS:
        return 32U;
    case FLOW_SCALAR_U64:
    case FLOW_SCALAR_I64:
        return 64U;
    }
    return 0U;
}

static inline uint32_t flow_schema__cstrlen(const char *s) {
    uint32_t n = 0U;
    if (!s) {
        return 0U;
    }
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static inline bool flow_schema__streq(const char *a, const char *b) {
    uint32_t i = 0U;
    if (!a || !b) {
        return false;
    }
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return false;
        }
        i++;
    }
    return a[i] == b[i];
}

static inline bool flow_schema__streq_n(const char *a, uint32_t alen, const char *b) {
    uint32_t i = 0U;
    if (!a || !b) {
        return false;
    }
    while (i < alen && b[i] != '\0') {
        if (a[i] != b[i]) {
            return false;
        }
        i++;
    }
    return (i == alen) && (b[i] == '\0');
}

static inline bool flow_schema__copy_ident(char dst[FLOW_SCHEMA_MAX_IDENT], const char *src,
                                           uint32_t len) {
    if (!src || len == 0U || len >= FLOW_SCHEMA_MAX_IDENT) {
        return false;
    }
    for (uint32_t i = 0U; i < len; i++) {
        dst[i] = src[i];
    }
    dst[len] = '\0';
    return true;
}

static inline void flow_schema__zero_bytes(void *ptr, size_t n) {
    uint8_t *p = (uint8_t *)ptr;
    for (size_t i = 0U; i < n; i++) {
        p[i] = 0U;
    }
}

static inline void flow_schema_arena_init(flow_arena_spec_t *arena) {
    if (arena) {
        flow_schema__zero_bytes(arena, sizeof(*arena));
    }
}

static inline void flow_schema_spec_init(flow_bundle_spec_t *spec) {
    if (spec) {
        flow_schema__zero_bytes(spec, sizeof(*spec));
    }
}

static inline bool flow_schema__is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r';
}

static inline void flow_schema__fnv_byte(uint64_t *h, uint8_t b) {
    uint64_t x = (*h) ^ (uint64_t)b;
    *h = x * 0x00000100000001B3ULL;
}

static inline void flow_schema__fnv_le32(uint64_t *h, uint32_t v) {
    flow_schema__fnv_byte(h, (uint8_t)(v & 0xFFU));
    flow_schema__fnv_byte(h, (uint8_t)((v >> 8U) & 0xFFU));
    flow_schema__fnv_byte(h, (uint8_t)((v >> 16U) & 0xFFU));
    flow_schema__fnv_byte(h, (uint8_t)((v >> 24U) & 0xFFU));
}

static inline void flow_schema__fnv_le64(uint64_t *h, uint64_t v) {
    for (uint32_t i = 0U; i < 8U; i++) {
        flow_schema__fnv_byte(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
    }
}

static inline void flow_schema__fnv_fixed24(uint64_t *h, const char *s) {
    uint32_t len = flow_schema__cstrlen(s);
    for (uint32_t i = 0U; i < FLOW_SCHEMA_MAX_NAME; i++) {
        uint8_t b = (i < len) ? (uint8_t)s[i] : 0U;
        flow_schema__fnv_byte(h, b);
    }
}

static inline uint64_t flow_schema_arena_hash(const flow_arena_spec_t *arena) {
    if (!arena) {
        return 0ULL;
    }
    uint64_t h = 0xCBF29CE484222325ULL;
    flow_schema__fnv_fixed24(&h, arena->c_prefix);
    flow_schema__fnv_le32(&h, arena->total_cells);
    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        flow_schema__fnv_fixed24(&h, r->name);
        flow_schema__fnv_le32(&h, r->base_slot);
        flow_schema__fnv_le32(&h, r->count);
    }
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        const flow_cell_layout_t *l = &arena->layouts[i];
        flow_schema__fnv_fixed24(&h, l->name);
        flow_schema__fnv_fixed24(&h, l->c_type_name);
        for (uint32_t j = 0U; j < l->field_count; j++) {
            const flow_bit_slice_field_t *f = &l->fields[j];
            flow_schema__fnv_fixed24(&h, f->name);
            flow_schema__fnv_le32(&h, f->bit_offset);
            flow_schema__fnv_le32(&h, flow_schema_scalar_bits(f->ty));
            flow_schema__fnv_le32(&h, f->count);
        }
    }
    return h;
}

static inline uint64_t flow_schema_spec_hash(const flow_bundle_spec_t *spec) {
    if (!spec) {
        return 0ULL;
    }
    uint64_t h = 0xCBF29CE484222325ULL;
    flow_schema__fnv_fixed24(&h, spec->c_prefix);
    flow_schema__fnv_le32(&h, spec->k_exp);
    flow_schema__fnv_le32(&h, spec->tag_chart);
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        const flow_spec_field_t *f = &spec->fields[i];
        flow_schema__fnv_fixed24(&h, f->name);
        flow_schema__fnv_le32(&h, f->chart_slot);
        flow_schema__fnv_le32(&h, f->lane);
        flow_schema__fnv_le64(&h, (uint64_t)f->min_val);
        flow_schema__fnv_le64(&h, (uint64_t)f->max_val);
    }
    return h;
}

static inline bool flow_schema__bit_aligned(uint32_t bit_offset, uint32_t bw) {
    if (bw <= 1U) {
        return true;
    }
    /* Power-of-two bit widths (8, 16, 32, 64) avoid hardware division. */
    return (bit_offset & (bw - 1U)) == 0U;
}

static inline flow_schema_fiber_t flow_schema_layout_validate_fiber(const flow_cell_layout_t *l) {
    flow_schema_fiber_t res = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!l) {
        res.code = FLOW_SCHEMA_ERR_NULL;
        return res;
    }
    if (l->name[0] == '\0' || l->c_type_name[0] == '\0') {
        res.code = FLOW_SCHEMA_ERR_SYNTAX;
        return res;
    }
    if (l->field_count > FLOW_SCHEMA_MAX_FIELDS) {
        res.code = FLOW_SCHEMA_ERR_OVERFLOW;
        return res;
    }
    for (uint32_t i = 0U; i < l->field_count; i++) {
        const flow_bit_slice_field_t *f = &l->fields[i];
        uint32_t bw = flow_schema_scalar_bits(f->ty);
        if (f->name[0] == '\0' || f->count == 0U || bw == 0U) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        uint64_t total_bits = (uint64_t)bw * (uint64_t)f->count;
        if (total_bits > 512ULL || (uint64_t)f->bit_offset + total_bits > 512ULL) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        if (!flow_schema__bit_aligned(f->bit_offset, bw)) {
            res.code = FLOW_SCHEMA_ERR_ALIGNMENT;
            res.index = i;
            return res;
        }
        if (f->ty == FLOW_SCALAR_U1 && f->count > 64U) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        uint32_t s_a = f->bit_offset;
        uint32_t e_a = f->bit_offset + (uint32_t)total_bits;
        for (uint32_t j = 0U; j < i; j++) {
            const flow_bit_slice_field_t *g = &l->fields[j];
            if (flow_schema__streq(f->name, g->name)) {
                res.code = FLOW_SCHEMA_ERR_DUPLICATE;
                res.index = i;
                res.aux = j;
                return res;
            }
            uint32_t gw = flow_schema_scalar_bits(g->ty);
            uint32_t s_b = g->bit_offset;
            uint32_t e_b = g->bit_offset + (gw * g->count);
            if (!(e_a <= s_b || e_b <= s_a)) {
                res.code = FLOW_SCHEMA_ERR_OVERLAP;
                res.index = i;
                res.aux = j;
                return res;
            }
        }
    }
    return res;
}

static inline int32_t flow_schema_find_layout(const flow_arena_spec_t *arena, const char *name) {
    if (!arena || !name) {
        return -1;
    }
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        if (flow_schema__streq(arena->layouts[i].name, name)) {
            return (int32_t)i;
        }
    }
    return -1;
}

static inline flow_schema_fiber_t flow_schema_arena_validate_fiber(const flow_arena_spec_t *arena) {
    flow_schema_fiber_t res = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!arena) {
        res.code = FLOW_SCHEMA_ERR_NULL;
        return res;
    }
    if (arena->header_guard[0] == '\0' || arena->c_prefix[0] == '\0' ||
        arena->c_cell_union_name[0] == '\0' || arena->c_arena_map_name[0] == '\0' ||
        arena->c_arena_union_name[0] == '\0') {
        res.code = FLOW_SCHEMA_ERR_SYNTAX;
        return res;
    }
    if (arena->total_cells == 0U || arena->layout_count > FLOW_SCHEMA_MAX_LAYOUTS ||
        arena->region_count > FLOW_SCHEMA_MAX_REGIONS) {
        res.code = FLOW_SCHEMA_ERR_OVERFLOW;
        return res;
    }
    for (uint32_t i = 0U; i < arena->layout_count; i++) {
        flow_schema_fiber_t lf = flow_schema_layout_validate_fiber(&arena->layouts[i]);
        if (lf.code != FLOW_SCHEMA_OK) {
            lf.aux = i;
            return lf;
        }
        for (uint32_t j = 0U; j < i; j++) {
            if (flow_schema__streq(arena->layouts[i].name, arena->layouts[j].name) ||
                flow_schema__streq(arena->layouts[i].c_type_name, arena->layouts[j].c_type_name)) {
                res.code = FLOW_SCHEMA_ERR_DUPLICATE;
                res.index = i;
                res.aux = j;
                return res;
            }
        }
    }
    for (uint32_t i = 0U; i < arena->region_count; i++) {
        const flow_slot_region_t *r = &arena->regions[i];
        if (r->name[0] == '\0' || r->count == 0U) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        uint64_t end_slot = (uint64_t)r->base_slot + (uint64_t)r->count;
        if (end_slot > (uint64_t)arena->total_cells) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        if (r->layout_name[0] != '\0' && flow_schema_find_layout(arena, r->layout_name) < 0) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        for (uint32_t j = 0U; j < i; j++) {
            const flow_slot_region_t *g = &arena->regions[j];
            if (flow_schema__streq(r->name, g->name)) {
                res.code = FLOW_SCHEMA_ERR_DUPLICATE;
                res.index = i;
                res.aux = j;
                return res;
            }
            uint64_t g_end = (uint64_t)g->base_slot + (uint64_t)g->count;
            if (!(end_slot <= (uint64_t)g->base_slot || g_end <= (uint64_t)r->base_slot)) {
                res.code = FLOW_SCHEMA_ERR_OVERLAP;
                res.index = i;
                res.aux = j;
                return res;
            }
        }
    }
    return res;
}

static inline flow_schema_fiber_t flow_schema_spec_validate_fiber(const flow_bundle_spec_t *spec) {
    flow_schema_fiber_t res = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!spec) {
        res.code = FLOW_SCHEMA_ERR_NULL;
        return res;
    }
    if (spec->header_guard[0] == '\0' || spec->c_prefix[0] == '\0') {
        res.code = FLOW_SCHEMA_ERR_SYNTAX;
        return res;
    }
    if (spec->k_exp > 16U || spec->tag_chart >= 16U ||
        spec->field_count > FLOW_SCHEMA_MAX_SPEC_FIELDS) {
        res.code = FLOW_SCHEMA_ERR_BOUNDS;
        return res;
    }
    for (uint32_t i = 0U; i < spec->field_count; i++) {
        const flow_spec_field_t *f = &spec->fields[i];
        if (f->name[0] == '\0' || f->chart_slot >= 16U || f->lane >= 8U) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        if (f->min_val > f->max_val) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        for (uint32_t j = 0U; j < i; j++) {
            const flow_spec_field_t *g = &spec->fields[j];
            if (flow_schema__streq(f->name, g->name) ||
                (f->chart_slot == g->chart_slot && f->lane == g->lane)) {
                res.code = FLOW_SCHEMA_ERR_DUPLICATE;
                res.index = i;
                res.aux = j;
                return res;
            }
        }
    }
    return res;
}

static inline bool flow_schema__parse_scalar_ty(const char *tok, uint32_t len,
                                                flow_scalar_ty_t *out) {
    if (flow_schema__streq_n(tok, len, "u1")) {
        *out = FLOW_SCALAR_U1;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "u8")) {
        *out = FLOW_SCALAR_U8;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "i8")) {
        *out = FLOW_SCALAR_I8;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "u16")) {
        *out = FLOW_SCALAR_U16;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "i16")) {
        *out = FLOW_SCALAR_I16;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "u32")) {
        *out = FLOW_SCALAR_U32;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "i32")) {
        *out = FLOW_SCALAR_I32;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "u64")) {
        *out = FLOW_SCALAR_U64;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "i64")) {
        *out = FLOW_SCALAR_I64;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "q16")) {
        *out = FLOW_SCALAR_Q16;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "f32Bits") || flow_schema__streq_n(tok, len, "f32_bits")) {
        *out = FLOW_SCALAR_F32_BITS;
        return true;
    }
    if (flow_schema__streq_n(tok, len, "f16Bits") || flow_schema__streq_n(tok, len, "f16_bits")) {
        *out = FLOW_SCALAR_F16_BITS;
        return true;
    }
    return false;
}

static inline bool flow_schema__parse_u32(const char *s, uint32_t len, uint32_t *out) {
    if (!s || len == 0U) {
        return false;
    }
    uint64_t val = 0ULL;
    if (len > 2U && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        for (uint32_t i = 2U; i < len; i++) {
            uint64_t d = 0ULL;
            char c = s[i];
            if (c >= '0' && c <= '9') {
                d = (uint64_t)(c - '0');
            } else if (c >= 'a' && c <= 'f') {
                d = (uint64_t)(c - 'a' + 10);
            } else if (c >= 'A' && c <= 'F') {
                d = (uint64_t)(c - 'A' + 10);
            } else {
                return false;
            }
            val = (val << 4U) | d;
            if (val > 0xFFFFFFFFULL) {
                return false;
            }
        }
    } else {
        for (uint32_t i = 0U; i < len; i++) {
            char c = s[i];
            if (c < '0' || c > '9') {
                return false;
            }
            val = (val * 10ULL) + (uint64_t)(c - '0');
            if (val > 0xFFFFFFFFULL) {
                return false;
            }
        }
    }
    *out = (uint32_t)val;
    return true;
}

static inline bool flow_schema__parse_i64(const char *s, uint32_t len, int64_t *out) {
    if (!s || len == 0U) {
        return false;
    }
    bool neg = false;
    uint32_t idx = 0U;
    if (s[0] == '-') {
        neg = true;
        idx = 1U;
    } else if (s[0] == '+') {
        idx = 1U;
    }
    if (idx >= len) {
        return false;
    }
    uint64_t acc = 0ULL;
    uint64_t limit = neg ? 0x8000000000000000ULL : 0x7FFFFFFFFFFFFFFFULL;
    for (uint32_t i = idx; i < len; i++) {
        char c = s[i];
        if (c < '0' || c > '9') {
            return false;
        }
        uint64_t d = (uint64_t)(c - '0');
        if (acc > 1844674407370955161ULL) {
            return false;
        }
        uint64_t next = (acc * 10ULL) + d;
        if (next < acc || next > limit) {
            return false;
        }
        acc = next;
    }
    if (neg) {
        *out = (acc == 0x8000000000000000ULL) ? INT64_MIN : -(int64_t)acc;
    } else {
        *out = (int64_t)acc;
    }
    return true;
}

typedef struct {
    const char *ptr;
    uint32_t len;
} flow_schema_tok_t;

static inline uint32_t flow_schema__tokenize_line(const char *line, uint32_t len,
                                                  flow_schema_tok_t *out, uint32_t max_toks) {
    uint32_t n = 0U;
    uint32_t i = 0U;
    while (i < len) {
        while (i < len && flow_schema__is_space(line[i])) {
            i++;
        }
        if (i >= len || line[i] == '#' ||
            (line[i] == '-' && (i + 1U) < len && line[i + 1U] == '-')) {
            break;
        }
        uint32_t start = i;
        while (i < len && !flow_schema__is_space(line[i]) && line[i] != '#') {
            if (line[i] == '-' && (i + 1U) < len && line[i + 1U] == '-') {
                break;
            }
            i++;
        }
        if (i > start && n < max_toks) {
            out[n].ptr = line + start;
            out[n].len = i - start;
            n++;
        }
    }
    return n;
}

static inline flow_schema_kind_t flow_schema_detect_kind(const char *text, size_t len) {
    if (!text) {
        return FLOW_SCHEMA_KIND_NONE;
    }
    size_t pos = 0U;
    while (pos < len) {
        size_t line_end = pos;
        while (line_end < len && text[line_end] != '\n') {
            line_end++;
        }
        flow_schema_tok_t toks[4];
        uint32_t nt = flow_schema__tokenize_line(text + pos, (uint32_t)(line_end - pos), toks, 4U);
        if (nt > 0U) {
            if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "arena")) {
                return FLOW_SCHEMA_KIND_ARENA;
            }
            if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "spec")) {
                return FLOW_SCHEMA_KIND_SPEC;
            }
            if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "contract")) {
                return FLOW_SCHEMA_KIND_CONTRACT;
            }
        }
        pos = (line_end < len) ? (line_end + 1U) : len;
    }
    return FLOW_SCHEMA_KIND_NONE;
}

static inline flow_schema_fiber_t flow_schema_parse_arena(const char *text, size_t len,
                                                          flow_arena_spec_t *out) {
    flow_schema_fiber_t err = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!text || !out) {
        err.code = FLOW_SCHEMA_ERR_NULL;
        return err;
    }
    flow_schema_arena_init(out);
    bool seen_header = false;
    int32_t cur_layout = -1;
    uint32_t line_no = 0U;
    size_t pos = 0U;

    while (pos < len) {
        line_no++;
        size_t line_end = pos;
        while (line_end < len && text[line_end] != '\n') {
            line_end++;
        }
        flow_schema_tok_t toks[12];
        uint32_t nt = flow_schema__tokenize_line(text + pos, (uint32_t)(line_end - pos), toks, 12U);
        pos = (line_end < len) ? (line_end + 1U) : len;
        if (nt == 0U) {
            continue;
        }
        if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "arena")) {
            if (nt != 7U || seen_header) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (!flow_schema__parse_u32(toks[1].ptr, toks[1].len, &out->total_cells) ||
                !flow_schema__copy_ident(out->c_prefix, toks[2].ptr, toks[2].len) ||
                !flow_schema__copy_ident(out->header_guard, toks[3].ptr, toks[3].len) ||
                !flow_schema__copy_ident(out->c_cell_union_name, toks[4].ptr, toks[4].len) ||
                !flow_schema__copy_ident(out->c_arena_map_name, toks[5].ptr, toks[5].len) ||
                !flow_schema__copy_ident(out->c_arena_union_name, toks[6].ptr, toks[6].len)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            seen_header = true;
            cur_layout = -1;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "layout")) {
            if (nt != 3U && nt != 4U) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (out->layout_count >= FLOW_SCHEMA_MAX_LAYOUTS) {
                err.code = FLOW_SCHEMA_ERR_OVERFLOW;
                err.index = line_no;
                return err;
            }
            flow_cell_layout_t *l = &out->layouts[out->layout_count];
            flow_schema__zero_bytes(l, sizeof(*l));
            if (!flow_schema__copy_ident(l->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__copy_ident(l->c_type_name, toks[2].ptr, toks[2].len)) {
                err.code = FLOW_SCHEMA_ERR_NAME_TOO_LONG;
                err.index = line_no;
                return err;
            }
            if (nt == 4U && !flow_schema__streq_n(toks[3].ptr, toks[3].len, "-")) {
                if (!flow_schema__copy_ident(l->union_member, toks[3].ptr, toks[3].len)) {
                    err.code = FLOW_SCHEMA_ERR_NAME_TOO_LONG;
                    err.index = line_no;
                    return err;
                }
            } else {
                flow_schema__copy_ident(l->union_member, toks[1].ptr, toks[1].len);
            }
            cur_layout = (int32_t)out->layout_count;
            out->layout_count++;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "field")) {
            if (cur_layout < 0 || nt != 5U) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            flow_cell_layout_t *l = &out->layouts[(uint32_t)cur_layout];
            if (l->field_count >= FLOW_SCHEMA_MAX_FIELDS) {
                err.code = FLOW_SCHEMA_ERR_OVERFLOW;
                err.index = line_no;
                return err;
            }
            flow_bit_slice_field_t *f = &l->fields[l->field_count];
            flow_schema__zero_bytes(f, sizeof(*f));
            if (!flow_schema__copy_ident(f->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__parse_u32(toks[2].ptr, toks[2].len, &f->bit_offset) ||
                !flow_schema__parse_scalar_ty(toks[3].ptr, toks[3].len, &f->ty) ||
                !flow_schema__parse_u32(toks[4].ptr, toks[4].len, &f->count)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            l->field_count++;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "region")) {
            if (nt < 5U || nt > 7U) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (out->region_count >= FLOW_SCHEMA_MAX_REGIONS) {
                err.code = FLOW_SCHEMA_ERR_OVERFLOW;
                err.index = line_no;
                return err;
            }
            flow_slot_region_t *r = &out->regions[out->region_count];
            flow_schema__zero_bytes(r, sizeof(*r));
            if (!flow_schema__copy_ident(r->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__parse_u32(toks[2].ptr, toks[2].len, &r->base_slot) ||
                !flow_schema__parse_u32(toks[3].ptr, toks[3].len, &r->count)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (!flow_schema__streq_n(toks[4].ptr, toks[4].len, "-") &&
                !flow_schema__copy_ident(r->layout_name, toks[4].ptr, toks[4].len)) {
                err.code = FLOW_SCHEMA_ERR_NAME_TOO_LONG;
                err.index = line_no;
                return err;
            }
            if (nt >= 6U && !flow_schema__streq_n(toks[5].ptr, toks[5].len, "-") &&
                !flow_schema__copy_ident(r->c_slot_macro, toks[5].ptr, toks[5].len)) {
                err.code = FLOW_SCHEMA_ERR_NAME_TOO_LONG;
                err.index = line_no;
                return err;
            }
            if (nt >= 7U && !flow_schema__streq_n(toks[6].ptr, toks[6].len, "-") &&
                !flow_schema__copy_ident(r->c_count_macro, toks[6].ptr, toks[6].len)) {
                err.code = FLOW_SCHEMA_ERR_NAME_TOO_LONG;
                err.index = line_no;
                return err;
            }
            cur_layout = -1;
            out->region_count++;
        } else {
            err.code = FLOW_SCHEMA_ERR_SYNTAX;
            err.index = line_no;
            return err;
        }
    }
    if (!seen_header) {
        err.code = FLOW_SCHEMA_ERR_KIND;
        return err;
    }
    return flow_schema_arena_validate_fiber(out);
}

static inline flow_schema_fiber_t flow_schema_parse_spec(const char *text, size_t len,
                                                         flow_bundle_spec_t *out) {
    flow_schema_fiber_t err = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!text || !out) {
        err.code = FLOW_SCHEMA_ERR_NULL;
        return err;
    }
    flow_schema_spec_init(out);
    bool seen_header = false;
    uint32_t line_no = 0U;
    size_t pos = 0U;

    while (pos < len) {
        line_no++;
        size_t line_end = pos;
        while (line_end < len && text[line_end] != '\n') {
            line_end++;
        }
        flow_schema_tok_t toks[8];
        uint32_t nt = flow_schema__tokenize_line(text + pos, (uint32_t)(line_end - pos), toks, 8U);
        pos = (line_end < len) ? (line_end + 1U) : len;
        if (nt == 0U) {
            continue;
        }
        if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "spec")) {
            if (nt != 5U || seen_header) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (!flow_schema__parse_u32(toks[1].ptr, toks[1].len, &out->k_exp) ||
                !flow_schema__parse_u32(toks[2].ptr, toks[2].len, &out->tag_chart) ||
                !flow_schema__copy_ident(out->c_prefix, toks[3].ptr, toks[3].len) ||
                !flow_schema__copy_ident(out->header_guard, toks[4].ptr, toks[4].len)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            seen_header = true;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "field")) {
            if (!seen_header || nt != 6U) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            if (out->field_count >= FLOW_SCHEMA_MAX_SPEC_FIELDS) {
                err.code = FLOW_SCHEMA_ERR_OVERFLOW;
                err.index = line_no;
                return err;
            }
            flow_spec_field_t *f = &out->fields[out->field_count];
            flow_schema__zero_bytes(f, sizeof(*f));
            if (!flow_schema__copy_ident(f->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__parse_u32(toks[2].ptr, toks[2].len, &f->chart_slot) ||
                !flow_schema__parse_u32(toks[3].ptr, toks[3].len, &f->lane) ||
                !flow_schema__parse_i64(toks[4].ptr, toks[4].len, &f->min_val) ||
                !flow_schema__parse_i64(toks[5].ptr, toks[5].len, &f->max_val)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            out->field_count++;
        } else {
            err.code = FLOW_SCHEMA_ERR_SYNTAX;
            err.index = line_no;
            return err;
        }
    }
    if (!seen_header) {
        err.code = FLOW_SCHEMA_ERR_KIND;
        return err;
    }
    return flow_schema_spec_validate_fiber(out);
}

static inline void flow_schema_contract_init(flow_contract_spec_t *c) {
    if (c) {
        flow_schema__zero_bytes(c, sizeof(*c));
    }
}

static inline bool flow_schema__parse_contract_mode(const char *s, uint32_t len,
                                                    flow_contract_mode_t *out) {
    if (!s || !out) {
        return false;
    }
    if (flow_schema__streq_n(s, len, "ignore")) {
        *out = FLOW_CONTRACT_MODE_IGNORE;
        return true;
    }
    if (flow_schema__streq_n(s, len, "observe")) {
        *out = FLOW_CONTRACT_MODE_OBSERVE;
        return true;
    }
    if (flow_schema__streq_n(s, len, "enforced_trap") ||
        flow_schema__streq_n(s, len, "enforce")) {
        *out = FLOW_CONTRACT_MODE_ENFORCE;
        return true;
    }
    if (flow_schema__streq_n(s, len, "proved_static")) {
        *out = FLOW_CONTRACT_MODE_PROVED_STATIC;
        return true;
    }
    return false;
}

static inline bool flow_schema__parse_u8_bit(const char *s, uint32_t len, uint8_t *out) {
    if (!s || !out || len != 1U) {
        return false;
    }
    if (s[0] == '0') {
        *out = 0U;
        return true;
    }
    if (s[0] == '1') {
        *out = 1U;
        return true;
    }
    return false;
}

static inline bool flow_schema__valid_cmp_op(const char *s, uint32_t len) {
    return flow_schema__streq_n(s, len, "<=") || flow_schema__streq_n(s, len, "<") ||
           flow_schema__streq_n(s, len, ">=") || flow_schema__streq_n(s, len, ">") ||
           flow_schema__streq_n(s, len, "==") || flow_schema__streq_n(s, len, "!=");
}

static inline flow_schema_fiber_t
flow_schema_contract_validate_fiber(const flow_contract_spec_t *c) {
    flow_schema_fiber_t res = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!c) {
        res.code = FLOW_SCHEMA_ERR_NULL;
        return res;
    }
    if (c->name[0] == '\0' || c->var_count == 0U) {
        res.code = FLOW_SCHEMA_ERR_SYNTAX;
        return res;
    }
    if (c->var_count > FLOW_SCHEMA_MAX_CONTRACT_VARS ||
        c->pred_count > FLOW_SCHEMA_MAX_CONTRACT_PREDS ||
        c->frame_count > FLOW_SCHEMA_MAX_CONTRACT_VARS) {
        res.code = FLOW_SCHEMA_ERR_OVERFLOW;
        return res;
    }
    if ((c->ub_req != 0U && (uint32_t)c->mode < (uint32_t)FLOW_CONTRACT_MODE_ENFORCE) ||
        c->pure_ok == 0U) {
        res.code = FLOW_SCHEMA_ERR_KIND;
        return res;
    }
    for (uint32_t i = 0U; i < c->var_count; i++) {
        const flow_contract_var_t *v = &c->vars[i];
        if (v->name[0] == '\0' || v->min_val > v->max_val) {
            res.code = FLOW_SCHEMA_ERR_BOUNDS;
            res.index = i;
            return res;
        }
        for (uint32_t j = i + 1U; j < c->var_count; j++) {
            if (flow_schema__streq(v->name, c->vars[j].name)) {
                res.code = FLOW_SCHEMA_ERR_DUPLICATE;
                res.index = j;
                return res;
            }
        }
    }
    for (uint32_t i = 0U; i < c->pred_count; i++) {
        const flow_contract_pred_t *p = &c->preds[i];
        uint32_t oplen = flow_schema__cstrlen(p->cmp_op);
        if (p->lhs[0] == '\0' || p->rhs_a[0] == '\0' ||
            !flow_schema__valid_cmp_op(p->cmp_op, oplen)) {
            res.code = FLOW_SCHEMA_ERR_SYNTAX;
            res.index = i;
            return res;
        }
        if (p->has_arith && (p->rhs_b[0] == '\0' ||
                             (p->arith_op[0] != '+' && p->arith_op[0] != '-'))) {
            res.code = FLOW_SCHEMA_ERR_SYNTAX;
            res.index = i;
            return res;
        }
    }
    return res;
}

static inline uint64_t flow_schema_contract_hash(const flow_contract_spec_t *c) {
    if (!c) {
        return 0ULL;
    }
    uint64_t h = 0xCBF29CE484222325ULL;
    flow_schema__fnv_fixed24(&h, c->name);
    flow_schema__fnv_le32(&h, (uint32_t)c->mode);
    flow_schema__fnv_le32(&h, (uint32_t)c->ub_req);
    flow_schema__fnv_le32(&h, (uint32_t)c->pure_ok);
    for (uint32_t i = 0U; i < c->var_count; i++) {
        flow_schema__fnv_fixed24(&h, c->vars[i].name);
        flow_schema__fnv_le64(&h, (uint64_t)c->vars[i].min_val);
        flow_schema__fnv_le64(&h, (uint64_t)c->vars[i].max_val);
    }
    for (uint32_t i = 0U; i < c->pred_count; i++) {
        const flow_contract_pred_t *p = &c->preds[i];
        flow_schema__fnv_le32(&h, (uint32_t)p->kind);
        flow_schema__fnv_fixed24(&h, p->lhs);
        flow_schema__fnv_fixed24(&h, p->cmp_op);
        flow_schema__fnv_fixed24(&h, p->rhs_a);
        if (p->has_arith) {
            flow_schema__fnv_fixed24(&h, p->arith_op);
            flow_schema__fnv_fixed24(&h, p->rhs_b);
        }
    }
    for (uint32_t i = 0U; i < c->frame_count; i++) {
        flow_schema__fnv_fixed24(&h, c->frames[i]);
    }
    return h;
}

static inline flow_schema_fiber_t flow_schema_parse_contract(const char *text, size_t len,
                                                             flow_contract_spec_t *out) {
    flow_schema_fiber_t err = {FLOW_SCHEMA_OK, 0U, 0U};
    if (!text || !out) {
        err.code = FLOW_SCHEMA_ERR_NULL;
        return err;
    }
    flow_schema_contract_init(out);
    bool seen_header = false;
    uint32_t line_no = 0U;
    size_t pos = 0U;

    while (pos < len) {
        line_no++;
        size_t line_end = pos;
        while (line_end < len && text[line_end] != '\n') {
            line_end++;
        }
        flow_schema_tok_t toks[8];
        uint32_t nt = flow_schema__tokenize_line(text + pos, (uint32_t)(line_end - pos), toks, 8U);
        pos = (line_end < len) ? (line_end + 1U) : len;
        if (nt == 0U) {
            continue;
        }
        if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "contract")) {
            if (nt != 5U || seen_header ||
                !flow_schema__copy_ident(out->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__parse_contract_mode(toks[2].ptr, toks[2].len, &out->mode) ||
                !flow_schema__parse_u8_bit(toks[3].ptr, toks[3].len, &out->ub_req) ||
                !flow_schema__parse_u8_bit(toks[4].ptr, toks[4].len, &out->pure_ok)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            seen_header = true;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "var")) {
            if (!seen_header || nt != 4U || out->var_count >= FLOW_SCHEMA_MAX_CONTRACT_VARS) {
                err.code = (out->var_count >= FLOW_SCHEMA_MAX_CONTRACT_VARS)
                               ? FLOW_SCHEMA_ERR_OVERFLOW
                               : FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            flow_contract_var_t *v = &out->vars[out->var_count];
            flow_schema__zero_bytes(v, sizeof(*v));
            if (!flow_schema__copy_ident(v->name, toks[1].ptr, toks[1].len) ||
                !flow_schema__parse_i64(toks[2].ptr, toks[2].len, &v->min_val) ||
                !flow_schema__parse_i64(toks[3].ptr, toks[3].len, &v->max_val)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            out->var_count++;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "pre") ||
                   flow_schema__streq_n(toks[0].ptr, toks[0].len, "post") ||
                   flow_schema__streq_n(toks[0].ptr, toks[0].len, "inv")) {
            if (!seen_header || (nt != 4U && nt != 6U) ||
                out->pred_count >= FLOW_SCHEMA_MAX_CONTRACT_PREDS) {
                err.code = (out->pred_count >= FLOW_SCHEMA_MAX_CONTRACT_PREDS)
                               ? FLOW_SCHEMA_ERR_OVERFLOW
                               : FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            flow_contract_pred_t *p = &out->preds[out->pred_count];
            flow_schema__zero_bytes(p, sizeof(*p));
            p->kind = flow_schema__streq_n(toks[0].ptr, toks[0].len, "pre")
                          ? FLOW_CONTRACT_PRED_PRE
                          : (flow_schema__streq_n(toks[0].ptr, toks[0].len, "post")
                                 ? FLOW_CONTRACT_PRED_POST
                                 : FLOW_CONTRACT_PRED_INV);
            if (!flow_schema__copy_ident(p->lhs, toks[1].ptr, toks[1].len) ||
                !flow_schema__valid_cmp_op(toks[2].ptr, toks[2].len) || toks[2].len >= 4U ||
                !flow_schema__copy_ident(p->rhs_a, toks[3].ptr, toks[3].len)) {
                err.code = FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            for (uint32_t k = 0U; k < toks[2].len; k++) {
                p->cmp_op[k] = toks[2].ptr[k];
            }
            if (nt == 6U) {
                if (toks[4].len != 1U || (toks[4].ptr[0] != '+' && toks[4].ptr[0] != '-') ||
                    !flow_schema__copy_ident(p->rhs_b, toks[5].ptr, toks[5].len)) {
                    err.code = FLOW_SCHEMA_ERR_SYNTAX;
                    err.index = line_no;
                    return err;
                }
                p->arith_op[0] = toks[4].ptr[0];
                p->has_arith = true;
            }
            out->pred_count++;
        } else if (flow_schema__streq_n(toks[0].ptr, toks[0].len, "frame")) {
            if (!seen_header || nt != 2U || out->frame_count >= FLOW_SCHEMA_MAX_CONTRACT_VARS ||
                !flow_schema__copy_ident(out->frames[out->frame_count], toks[1].ptr, toks[1].len)) {
                err.code = (out->frame_count >= FLOW_SCHEMA_MAX_CONTRACT_VARS)
                               ? FLOW_SCHEMA_ERR_OVERFLOW
                               : FLOW_SCHEMA_ERR_SYNTAX;
                err.index = line_no;
                return err;
            }
            out->frame_count++;
        } else {
            err.code = FLOW_SCHEMA_ERR_SYNTAX;
            err.index = line_no;
            return err;
        }
    }
    if (!seen_header) {
        err.code = FLOW_SCHEMA_ERR_KIND;
        return err;
    }
    return flow_schema_contract_validate_fiber(out);
}

#ifdef __cplusplus
}
#endif

#endif
