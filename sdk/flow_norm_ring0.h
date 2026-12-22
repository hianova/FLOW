/* SPDX-License-Identifier: MIT */
#ifndef FLOW_NORM_RING0_H
#define FLOW_NORM_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_NORM_RING0 — Freestanding Pure-GPR Format Sniffer & Text Scrubber
 * ============================================================================
 * Zero libc, zero heap, zero FPU/SIMD, zero hardware div, zero jump tables.
 * ============================================================================ */

/* Format IDs */
#define FLOW_FMT_UNKNOWN    0U
#define FLOW_FMT_PLAIN_TEXT 1U
#define FLOW_FMT_HTML       2U
#define FLOW_FMT_MARKDOWN   3U
#define FLOW_FMT_CSV        4U
#define FLOW_FMT_XML        5U
#define FLOW_FMT_PDF_RAW    6U
#define FLOW_FMT_ZIP_DOCX   7U

/* Ingest Hazard Flags (5 bits: 0x01 - 0x10) */
#define FLOW_INGEST_BIDI_TROJAN    (1U << 0) /* 0x01: zero-width / BiDi controls stripped */
#define FLOW_INGEST_HTML_HIDDEN    (1U << 1) /* 0x02: script/style/comment/HTML tags stripped */
#define FLOW_INGEST_ENCODING_BOM   (1U << 2) /* 0x04: UTF-8 BOM or CRLF/CR normalized */
#define FLOW_INGEST_BINARY_EXTRACT (1U << 3) /* 0x08: extracted from XML/PDF container */
#define FLOW_INGEST_TRUNCATED      (1U << 4) /* 0x10: output buffer cap reached (fail-closed) */
#define FLOW_INGEST_NUM_FLAGS      5U

#define FLOW_NORM__FNV_OFFSET    UINT64_C(14695981039346656037)
#define FLOW_NORM__FNV_PRIME     UINT64_C(1099511628211)
#define FLOW_NORM__TAG_NAME_MAX  16U
#define FLOW_NORM__CSV_SCAN_MAX  2048U
#define FLOW_NORM__CSV_MAX_LINES 16U

typedef struct {
    uint32_t format;
    uint32_t flags;
    uint32_t stripped_bidi_count;
    uint32_t stripped_html_tags;
    uint32_t lines_out;
    uint32_t bytes_in;
    uint32_t bytes_out;
    uint64_t norm_wal_hash;
} flow_norm_stats_t;

typedef struct {
    uint8_t *buf;
    size_t cap;
    size_t len;
    bool truncated;
} flow_norm__out_buf_t;

static inline uint32_t flow_norm__sat_inc_u32(uint32_t x) {
    return (x < UINT32_MAX) ? (x + 1U) : UINT32_MAX;
}

static inline uint32_t flow_norm__clamp_u32(size_t v) {
    return (v > (size_t)UINT32_MAX) ? UINT32_MAX : (uint32_t)v;
}

static inline uint8_t flow_norm__ascii_lower(uint8_t c) {
    if (c >= (uint8_t)'A' && c <= (uint8_t)'Z') {
        return (uint8_t)(c + 32U);
    }
    return c;
}

static inline bool flow_norm__is_ascii_ws(uint8_t c) {
    return c == (uint8_t)' ' || c == (uint8_t)'\t' ||
           c == (uint8_t)'\r' || c == (uint8_t)'\n' ||
           c == (uint8_t)'\f' || c == (uint8_t)'\v';
}

static inline bool flow_norm__is_ascii_alpha(uint8_t c) {
    uint8_t lc = flow_norm__ascii_lower(c);
    return lc >= (uint8_t)'a' && lc <= (uint8_t)'z';
}

static inline bool flow_norm__is_tag_name_char(uint8_t c) {
    return flow_norm__is_ascii_alpha(c) ||
           (c >= (uint8_t)'0' && c <= (uint8_t)'9') ||
           c == (uint8_t)':' || c == (uint8_t)'-' || c == (uint8_t)'_';
}

static inline bool flow_norm__is_tag_delim(uint8_t c) {
    return flow_norm__is_ascii_ws(c) || c == (uint8_t)'>' || c == (uint8_t)'/';
}

static inline bool flow_norm__is_utf8_bom_at(const uint8_t *data, size_t len, size_t pos) {
    if (data == NULL || pos > len || (len - pos) < 3U) {
        return false;
    }
    return data[pos] == 0xEFU && data[pos + 1U] == 0xBBU && data[pos + 2U] == 0xBFU;
}

static inline bool flow_norm__is_bidi_seq_at(const uint8_t *data, size_t len, size_t pos) {
    if (data == NULL || pos > len || (len - pos) < 3U) {
        return false;
    }
    uint8_t b0 = data[pos];
    uint8_t b1 = data[pos + 1U];
    uint8_t b2 = data[pos + 2U];
    if (b0 == 0xE2U && b1 == 0x80U) {
        return (b2 >= 0x8BU && b2 <= 0x8FU) || (b2 >= 0xAAU && b2 <= 0xAEU);
    }
    if (b0 == 0xE2U && b1 == 0x81U) {
        return b2 >= 0xA6U && b2 <= 0xA9U;
    }
    if (b0 == 0xEFU && b1 == 0xBBU && b2 == 0xBFU) {
        return true;
    }
    return false;
}

static inline bool flow_norm__prefix_eq_cs(const uint8_t *data, size_t len, size_t pos,
                                           const uint8_t *pat, size_t plen) {
    if (pos > len || (len - pos) < plen) {
        return false;
    }
    for (size_t k = 0U; k < plen; k++) {
        if (data[pos + k] != pat[k]) {
            return false;
        }
    }
    return true;
}

static inline bool flow_norm__prefix_eq_ci(const uint8_t *data, size_t len, size_t pos,
                                           const uint8_t *pat_lower, size_t plen) {
    if (pos > len || (len - pos) < plen) {
        return false;
    }
    for (size_t k = 0U; k < plen; k++) {
        if (flow_norm__ascii_lower(data[pos + k]) != pat_lower[k]) {
            return false;
        }
    }
    return true;
}

static inline bool flow_norm__prefix_html_tag_ci(const uint8_t *data, size_t len, size_t pos,
                                                 const uint8_t *pat_lower, size_t plen) {
    if (!flow_norm__prefix_eq_ci(data, len, pos, pat_lower, plen)) {
        return false;
    }
    if ((len - pos) == plen) {
        return false;
    }
    return flow_norm__is_tag_delim(data[pos + plen]);
}

static inline bool flow_norm__name_eq(const uint8_t *name, size_t nlen,
                                      const uint8_t *lit, size_t llen) {
    if (nlen != llen) {
        return false;
    }
    for (size_t k = 0U; k < llen; k++) {
        if (name[k] != lit[k]) {
            return false;
        }
    }
    return true;
}

static inline bool flow_norm__is_md_heading_prefix(const uint8_t *data, size_t len, size_t pos) {
    static const uint8_t p1[2] = { (uint8_t)'#', (uint8_t)' ' };
    static const uint8_t p2[3] = { (uint8_t)'#', (uint8_t)'#', (uint8_t)' ' };
    static const uint8_t p3[4] = { (uint8_t)'#', (uint8_t)'#', (uint8_t)'#', (uint8_t)' ' };
    return flow_norm__prefix_eq_cs(data, len, pos, p1, 2U) ||
           flow_norm__prefix_eq_cs(data, len, pos, p2, 3U) ||
           flow_norm__prefix_eq_cs(data, len, pos, p3, 4U);
}

static inline bool flow_norm__sniff_csv_pattern(const uint8_t *data, size_t len, size_t pos,
                                                bool started_with_hash) {
    size_t limit = pos;
    size_t cur = pos;
    uint32_t data_lines = 0U;
    uint32_t first_commas = 0U;
    uint32_t matching_lines = 0U;
    bool first_ends_bad = false;

    if (pos >= len) {
        return false;
    }
    if ((len - pos) > FLOW_NORM__CSV_SCAN_MAX) {
        limit = pos + FLOW_NORM__CSV_SCAN_MAX;
    } else {
        limit = len;
    }

    while (cur < limit && data_lines < FLOW_NORM__CSV_MAX_LINES) {
        size_t line_start = cur;
        size_t line_end = cur;
        bool in_quote = false;
        uint32_t commas = 0U;
        uint8_t last_non_ws = 0U;

        while (line_end < limit && data[line_end] != (uint8_t)'\n' &&
               data[line_end] != (uint8_t)'\r') {
            line_end++;
        }
        cur = line_end;
        if (cur < limit && data[cur] == (uint8_t)'\r') {
            cur++;
            if (cur < limit && data[cur] == (uint8_t)'\n') {
                cur++;
            }
        } else if (cur < limit && data[cur] == (uint8_t)'\n') {
            cur++;
        }

        while (line_start < line_end &&
               (data[line_start] == (uint8_t)' ' || data[line_start] == (uint8_t)'\t')) {
            line_start++;
        }
        if (line_start >= line_end) {
            continue;
        }
        if (data[line_start] == (uint8_t)'#') {
            continue;
        }

        for (size_t p = line_start; p < line_end; p++) {
            uint8_t ch = data[p];
            if (ch == (uint8_t)'"') {
                in_quote = !in_quote;
            } else if (ch == (uint8_t)',' && !in_quote) {
                commas = flow_norm__sat_inc_u32(commas);
            }
            if (ch != (uint8_t)' ' && ch != (uint8_t)'\t') {
                last_non_ws = ch;
            }
        }

        if (data_lines == 0U) {
            first_commas = commas;
            first_ends_bad = (last_non_ws == (uint8_t)',' || last_non_ws == (uint8_t)'.');
            if (first_commas == 0U) {
                return false;
            }
            matching_lines = 1U;
        } else if (commas == first_commas) {
            matching_lines = flow_norm__sat_inc_u32(matching_lines);
        }
        data_lines = flow_norm__sat_inc_u32(data_lines);
    }

    if (started_with_hash) {
        return data_lines >= 2U && first_commas >= 2U && matching_lines >= 2U;
    }
    if (data_lines == 1U) {
        return first_commas >= 2U && !first_ends_bad;
    }
    return data_lines >= 2U && first_commas >= 1U && matching_lines >= 2U && !first_ends_bad;
}

static inline uint32_t flow_sniff_format_ring0(const uint8_t *data, size_t len) {
    static const uint8_t pdf_magic[5] = {
        (uint8_t)'%', (uint8_t)'P', (uint8_t)'D', (uint8_t)'F', (uint8_t)'-'
    };
    static const uint8_t zip_magic[4] = { (uint8_t)'P', (uint8_t)'K', 0x03U, 0x04U };
    static const uint8_t xml_decl[5] = {
        (uint8_t)'<', (uint8_t)'?', (uint8_t)'x', (uint8_t)'m', (uint8_t)'l'
    };
    static const uint8_t w_prefix[3] = { (uint8_t)'<', (uint8_t)'w', (uint8_t)':' };
    static const uint8_t doctype_html[14] = {
        (uint8_t)'<', (uint8_t)'!', (uint8_t)'d', (uint8_t)'o', (uint8_t)'c',
        (uint8_t)'t', (uint8_t)'y', (uint8_t)'p', (uint8_t)'e', (uint8_t)' ',
        (uint8_t)'h', (uint8_t)'t', (uint8_t)'m', (uint8_t)'l'
    };
    static const uint8_t tag_html[5] = {
        (uint8_t)'<', (uint8_t)'h', (uint8_t)'t', (uint8_t)'m', (uint8_t)'l'
    };
    static const uint8_t tag_head[5] = {
        (uint8_t)'<', (uint8_t)'h', (uint8_t)'e', (uint8_t)'a', (uint8_t)'d'
    };
    static const uint8_t tag_body[5] = {
        (uint8_t)'<', (uint8_t)'b', (uint8_t)'o', (uint8_t)'d', (uint8_t)'y'
    };
    static const uint8_t tag_div[4] = {
        (uint8_t)'<', (uint8_t)'d', (uint8_t)'i', (uint8_t)'v'
    };
    static const uint8_t tag_p[2] = { (uint8_t)'<', (uint8_t)'p' };
    static const uint8_t tag_script[7] = {
        (uint8_t)'<', (uint8_t)'s', (uint8_t)'c', (uint8_t)'r',
        (uint8_t)'i', (uint8_t)'p', (uint8_t)'t'
    };
    static const uint8_t tag_style[6] = {
        (uint8_t)'<', (uint8_t)'s', (uint8_t)'t', (uint8_t)'y', (uint8_t)'l', (uint8_t)'e'
    };

    size_t pos = 0U;
    if (data == NULL || len == 0U) {
        return FLOW_FMT_UNKNOWN;
    }
    if (flow_norm__is_utf8_bom_at(data, len, 0U)) {
        pos = 3U;
    }
    while (pos < len && flow_norm__is_ascii_ws(data[pos])) {
        pos++;
    }
    if (pos >= len) {
        return FLOW_FMT_PLAIN_TEXT;
    }

    if (flow_norm__prefix_eq_cs(data, len, pos, pdf_magic, 5U)) {
        return FLOW_FMT_PDF_RAW;
    }
    if (flow_norm__prefix_eq_cs(data, len, pos, zip_magic, 4U)) {
        return FLOW_FMT_ZIP_DOCX;
    }
    if (flow_norm__prefix_eq_ci(data, len, pos, xml_decl, 5U) ||
        flow_norm__prefix_eq_cs(data, len, pos, w_prefix, 3U)) {
        return FLOW_FMT_XML;
    }
    if (flow_norm__prefix_eq_ci(data, len, pos, doctype_html, 14U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_html, 5U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_head, 5U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_body, 5U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_div, 4U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_p, 2U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_script, 7U) ||
        flow_norm__prefix_html_tag_ci(data, len, pos, tag_style, 6U)) {
        return FLOW_FMT_HTML;
    }

    bool md_prefix = flow_norm__is_md_heading_prefix(data, len, pos);
    if (flow_norm__sniff_csv_pattern(data, len, pos, md_prefix)) {
        return FLOW_FMT_CSV;
    }
    if (md_prefix) {
        return FLOW_FMT_MARKDOWN;
    }
    return FLOW_FMT_PLAIN_TEXT;
}

static inline void flow_norm__out_emit_byte(flow_norm__out_buf_t *ob, uint8_t ch) {
    if (ob->len < ob->cap) {
        ob->buf[ob->len] = ch;
        ob->len++;
    } else {
        ob->truncated = true;
    }
}

static inline void flow_norm__out_emit_block_nl(flow_norm__out_buf_t *ob) {
    if (ob->len == 0U) {
        return;
    }
    if (ob->buf[ob->len - 1U] == (uint8_t)'\n') {
        return;
    }
    flow_norm__out_emit_byte(ob, (uint8_t)'\n');
}

static inline bool flow_norm__is_tag_start(const uint8_t *in, size_t in_len, size_t pos) {
    if (pos >= in_len || (in_len - pos) < 2U || in[pos] != (uint8_t)'<') {
        return false;
    }
    uint8_t next = in[pos + 1U];
    return flow_norm__is_ascii_alpha(next) || next == (uint8_t)'/' ||
           next == (uint8_t)'!' || next == (uint8_t)'?';
}

static inline bool flow_norm__is_html_comment_start(const uint8_t *in, size_t in_len, size_t pos) {
    static const uint8_t cmt[4] = {
        (uint8_t)'<', (uint8_t)'!', (uint8_t)'-', (uint8_t)'-'
    };
    return flow_norm__prefix_eq_cs(in, in_len, pos, cmt, 4U);
}

static inline void flow_norm__skip_comment(const uint8_t *in, size_t in_len, size_t *pos,
                                           flow_norm_stats_t *stats) {
    static const uint8_t cmt_end[3] = { (uint8_t)'-', (uint8_t)'-', (uint8_t)'>' };
    size_t i = *pos + 4U;
    stats->stripped_html_tags = flow_norm__sat_inc_u32(stats->stripped_html_tags);
    while (i < in_len) {
        if (flow_norm__is_bidi_seq_at(in, in_len, i)) {
            stats->stripped_bidi_count = flow_norm__sat_inc_u32(stats->stripped_bidi_count);
            stats->flags |= FLOW_INGEST_BIDI_TROJAN;
            i += 3U;
            continue;
        }
        if (flow_norm__prefix_eq_cs(in, in_len, i, cmt_end, 3U)) {
            i += 3U;
            break;
        }
        i++;
    }
    *pos = i;
}

static inline size_t flow_norm__skip_tag_to_gt(const uint8_t *in, size_t in_len, size_t pos,
                                               flow_norm_stats_t *stats) {
    size_t i = pos + 1U;
    uint8_t quote = 0U;
    while (i < in_len) {
        uint8_t c = in[i];
        if (flow_norm__is_bidi_seq_at(in, in_len, i)) {
            stats->stripped_bidi_count = flow_norm__sat_inc_u32(stats->stripped_bidi_count);
            stats->flags |= FLOW_INGEST_BIDI_TROJAN;
            i += 3U;
            continue;
        }
        if (quote != 0U) {
            if (c == quote) {
                quote = 0U;
            }
        } else if (c == (uint8_t)'"' || c == (uint8_t)'\'') {
            quote = c;
        } else if (c == (uint8_t)'>') {
            return i + 1U;
        }
        i++;
    }
    return in_len;
}

static inline void flow_norm__skip_raw_block(const uint8_t *in, size_t in_len, size_t *pos,
                                             const uint8_t *close_pat_lower, size_t close_len,
                                             flow_norm_stats_t *stats) {
    size_t i = flow_norm__skip_tag_to_gt(in, in_len, *pos, stats);
    stats->flags |= FLOW_INGEST_HTML_HIDDEN;
    stats->stripped_html_tags = flow_norm__sat_inc_u32(stats->stripped_html_tags);
    while (i < in_len) {
        if (flow_norm__is_bidi_seq_at(in, in_len, i)) {
            stats->stripped_bidi_count = flow_norm__sat_inc_u32(stats->stripped_bidi_count);
            stats->flags |= FLOW_INGEST_BIDI_TROJAN;
            i += 3U;
            continue;
        }
        if (flow_norm__prefix_eq_ci(in, in_len, i, close_pat_lower, close_len) &&
            (in_len - i) > close_len &&
            (flow_norm__is_ascii_ws(in[i + close_len]) || in[i + close_len] == (uint8_t)'>')) {
            i = flow_norm__skip_tag_to_gt(in, in_len, i, stats);
            break;
        }
        i++;
    }
    *pos = i;
}

static inline size_t flow_norm__parse_tag_name(const uint8_t *in, size_t in_len, size_t pos,
                                               bool *is_closing,
                                               uint8_t name[FLOW_NORM__TAG_NAME_MAX]) {
    size_t i = pos + 1U;
    size_t nlen = 0U;
    *is_closing = false;
    if (i < in_len && in[i] == (uint8_t)'/') {
        *is_closing = true;
        i++;
    }
    while (i < in_len && flow_norm__is_tag_name_char(in[i])) {
        if (nlen < FLOW_NORM__TAG_NAME_MAX) {
            name[nlen] = flow_norm__ascii_lower(in[i]);
            nlen++;
        } else {
            return FLOW_NORM__TAG_NAME_MAX + 1U;
        }
        i++;
    }
    return nlen;
}

static inline bool flow_norm__is_html_block_tag(const uint8_t *name, size_t nlen) {
    static const uint8_t t_div[3] = { (uint8_t)'d', (uint8_t)'i', (uint8_t)'v' };
    static const uint8_t t_li[2] = { (uint8_t)'l', (uint8_t)'i' };
    static const uint8_t t_br[2] = { (uint8_t)'b', (uint8_t)'r' };
    static const uint8_t t_tr[2] = { (uint8_t)'t', (uint8_t)'r' };

    if (nlen == 1U && name[0] == (uint8_t)'p') {
        return true;
    }
    if (nlen == 2U) {
        if (flow_norm__name_eq(name, nlen, t_li, 2U) ||
            flow_norm__name_eq(name, nlen, t_br, 2U) ||
            flow_norm__name_eq(name, nlen, t_tr, 2U)) {
            return true;
        }
        if (name[0] == (uint8_t)'h' &&
            name[1] >= (uint8_t)'1' && name[1] <= (uint8_t)'6') {
            return true;
        }
        return false;
    }
    return flow_norm__name_eq(name, nlen, t_div, 3U);
}

static inline bool flow_norm__is_xml_break_tag(bool is_closing, const uint8_t *name, size_t nlen) {
    static const uint8_t t_wp[3] = { (uint8_t)'w', (uint8_t)':', (uint8_t)'p' };
    static const uint8_t t_p[1] = { (uint8_t)'p' };
    static const uint8_t t_row[3] = { (uint8_t)'r', (uint8_t)'o', (uint8_t)'w' };
    static const uint8_t t_wbr[4] = { (uint8_t)'w', (uint8_t)':', (uint8_t)'b', (uint8_t)'r' };
    static const uint8_t t_wcr[4] = { (uint8_t)'w', (uint8_t)':', (uint8_t)'c', (uint8_t)'r' };

    if (is_closing) {
        return flow_norm__name_eq(name, nlen, t_wp, 3U) ||
               flow_norm__name_eq(name, nlen, t_p, 1U) ||
               flow_norm__name_eq(name, nlen, t_row, 3U);
    }
    return flow_norm__name_eq(name, nlen, t_wbr, 4U) ||
           flow_norm__name_eq(name, nlen, t_wcr, 4U);
}

static inline bool flow_norm__decode_entity(const uint8_t *in, size_t in_len, size_t pos,
                                            uint8_t *out_ch, size_t *consumed) {
    static const uint8_t e_amp[5] = {
        (uint8_t)'&', (uint8_t)'a', (uint8_t)'m', (uint8_t)'p', (uint8_t)';'
    };
    static const uint8_t e_lt[4] = {
        (uint8_t)'&', (uint8_t)'l', (uint8_t)'t', (uint8_t)';'
    };
    static const uint8_t e_gt[4] = {
        (uint8_t)'&', (uint8_t)'g', (uint8_t)'t', (uint8_t)';'
    };
    static const uint8_t e_quot[6] = {
        (uint8_t)'&', (uint8_t)'q', (uint8_t)'u', (uint8_t)'o', (uint8_t)'t', (uint8_t)';'
    };
    static const uint8_t e_apos[6] = {
        (uint8_t)'&', (uint8_t)'a', (uint8_t)'p', (uint8_t)'o', (uint8_t)'s', (uint8_t)';'
    };
    static const uint8_t e_nbsp[6] = {
        (uint8_t)'&', (uint8_t)'n', (uint8_t)'b', (uint8_t)'s', (uint8_t)'p', (uint8_t)';'
    };

    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_amp, 5U)) {
        *out_ch = (uint8_t)'&';
        *consumed = 5U;
        return true;
    }
    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_lt, 4U)) {
        *out_ch = (uint8_t)'<';
        *consumed = 4U;
        return true;
    }
    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_gt, 4U)) {
        *out_ch = (uint8_t)'>';
        *consumed = 4U;
        return true;
    }
    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_quot, 6U)) {
        *out_ch = (uint8_t)'"';
        *consumed = 6U;
        return true;
    }
    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_apos, 6U)) {
        *out_ch = (uint8_t)'\'';
        *consumed = 6U;
        return true;
    }
    if (flow_norm__prefix_eq_cs(in, in_len, pos, e_nbsp, 6U)) {
        *out_ch = (uint8_t)' ';
        *consumed = 6U;
        return true;
    }
    return false;
}

static inline void flow_norm__fnv_mix_u32(uint64_t *h, uint32_t v) {
    uint64_t x = *h;
    for (uint32_t k = 0U; k < 4U; k++) {
        uint8_t b = (uint8_t)((v >> (k * 8U)) & 0xFFU);
        x ^= (uint64_t)b;
        x *= FLOW_NORM__FNV_PRIME;
    }
    *h = x;
}

/*
 * Scrub input bytes into NUL-terminated UTF-8 text in out[0..out_cap-1].
 */
static inline bool flow_scrub_text_ring0(const uint8_t *in,
                                         size_t in_len,
                                         uint32_t fmt_hint,
                                         uint8_t *out,
                                         size_t out_cap,
                                         flow_norm_stats_t *stats) {
    static const uint8_t open_script[7] = {
        (uint8_t)'<', (uint8_t)'s', (uint8_t)'c', (uint8_t)'r',
        (uint8_t)'i', (uint8_t)'p', (uint8_t)'t'
    };
    static const uint8_t close_script[8] = {
        (uint8_t)'<', (uint8_t)'/', (uint8_t)'s', (uint8_t)'c',
        (uint8_t)'r', (uint8_t)'i', (uint8_t)'p', (uint8_t)'t'
    };
    static const uint8_t open_style[6] = {
        (uint8_t)'<', (uint8_t)'s', (uint8_t)'t', (uint8_t)'y', (uint8_t)'l', (uint8_t)'e'
    };
    static const uint8_t close_style[7] = {
        (uint8_t)'<', (uint8_t)'/', (uint8_t)'s', (uint8_t)'t',
        (uint8_t)'y', (uint8_t)'l', (uint8_t)'e'
    };

    if (out == NULL || out_cap == 0U || stats == NULL || (in == NULL && in_len > 0U)) {
        return false;
    }

    stats->format = FLOW_FMT_UNKNOWN;
    stats->flags = 0U;
    stats->stripped_bidi_count = 0U;
    stats->stripped_html_tags = 0U;
    stats->lines_out = 0U;
    stats->bytes_in = flow_norm__clamp_u32(in_len);
    stats->bytes_out = 0U;
    stats->norm_wal_hash = FLOW_NORM__FNV_OFFSET;

    uint32_t fmt = (fmt_hint == FLOW_FMT_UNKNOWN) ? flow_sniff_format_ring0(in, in_len) : fmt_hint;
    stats->format = fmt;
    if (fmt == FLOW_FMT_XML || fmt == FLOW_FMT_PDF_RAW) {
        stats->flags |= FLOW_INGEST_BINARY_EXTRACT;
    }

    flow_norm__out_buf_t ob;
    ob.buf = out;
    ob.cap = out_cap - 1U;
    ob.len = 0U;
    ob.truncated = false;

    size_t i = 0U;
    if (in_len >= 3U && flow_norm__is_utf8_bom_at(in, in_len, 0U)) {
        stats->flags |= FLOW_INGEST_ENCODING_BOM;
        i = 3U;
    }

    while (i < in_len && !ob.truncated) {
        uint8_t c = in[i];

        if (flow_norm__is_bidi_seq_at(in, in_len, i)) {
            stats->stripped_bidi_count = flow_norm__sat_inc_u32(stats->stripped_bidi_count);
            stats->flags |= FLOW_INGEST_BIDI_TROJAN;
            i += 3U;
            continue;
        }

        if (fmt == FLOW_FMT_HTML) {
            if (flow_norm__is_html_comment_start(in, in_len, i)) {
                stats->flags |= FLOW_INGEST_HTML_HIDDEN;
                flow_norm__skip_comment(in, in_len, &i, stats);
                continue;
            }
            if (flow_norm__prefix_html_tag_ci(in, in_len, i, open_script, 7U)) {
                flow_norm__skip_raw_block(in, in_len, &i, close_script, 8U, stats);
                continue;
            }
            if (flow_norm__prefix_html_tag_ci(in, in_len, i, open_style, 6U)) {
                flow_norm__skip_raw_block(in, in_len, &i, close_style, 7U, stats);
                continue;
            }
            if (flow_norm__is_tag_start(in, in_len, i)) {
                uint8_t name[FLOW_NORM__TAG_NAME_MAX];
                bool is_closing = false;
                size_t nlen = flow_norm__parse_tag_name(in, in_len, i, &is_closing, name);
                i = flow_norm__skip_tag_to_gt(in, in_len, i, stats);
                stats->flags |= FLOW_INGEST_HTML_HIDDEN;
                stats->stripped_html_tags = flow_norm__sat_inc_u32(stats->stripped_html_tags);
                if (nlen <= FLOW_NORM__TAG_NAME_MAX && flow_norm__is_html_block_tag(name, nlen)) {
                    flow_norm__out_emit_block_nl(&ob);
                }
                continue;
            }
        } else if (fmt == FLOW_FMT_XML) {
            if (flow_norm__is_html_comment_start(in, in_len, i)) {
                flow_norm__skip_comment(in, in_len, &i, stats);
                continue;
            }
            if (flow_norm__is_tag_start(in, in_len, i)) {
                uint8_t name[FLOW_NORM__TAG_NAME_MAX];
                bool is_closing = false;
                size_t nlen = flow_norm__parse_tag_name(in, in_len, i, &is_closing, name);
                i = flow_norm__skip_tag_to_gt(in, in_len, i, stats);
                stats->stripped_html_tags = flow_norm__sat_inc_u32(stats->stripped_html_tags);
                if (nlen <= FLOW_NORM__TAG_NAME_MAX &&
                    flow_norm__is_xml_break_tag(is_closing, name, nlen)) {
                    flow_norm__out_emit_block_nl(&ob);
                }
                continue;
            }
        }

        if ((fmt == FLOW_FMT_HTML || fmt == FLOW_FMT_XML) && c == (uint8_t)'&') {
            uint8_t decoded = 0U;
            size_t consumed = 0U;
            if (flow_norm__decode_entity(in, in_len, i, &decoded, &consumed)) {
                flow_norm__out_emit_byte(&ob, decoded);
                i += consumed;
                continue;
            }
        }

        if (c == (uint8_t)'\r') {
            stats->flags |= FLOW_INGEST_ENCODING_BOM;
            flow_norm__out_emit_byte(&ob, (uint8_t)'\n');
            if ((in_len - i) >= 2U && in[i + 1U] == (uint8_t)'\n') {
                i += 2U;
            } else {
                i += 1U;
            }
            continue;
        }

        flow_norm__out_emit_byte(&ob, c);
        i++;
    }

    if (ob.truncated) {
        stats->flags |= FLOW_INGEST_TRUNCATED;
    }
    out[ob.len] = 0U;
    stats->bytes_out = flow_norm__clamp_u32(ob.len);

    if (ob.len > 0U) {
        uint32_t nl_cnt = 0U;
        for (size_t k = 0U; k < ob.len; k++) {
            if (out[k] == (uint8_t)'\n') {
                nl_cnt = flow_norm__sat_inc_u32(nl_cnt);
            }
        }
        stats->lines_out =
            (out[ob.len - 1U] == (uint8_t)'\n') ? nl_cnt : flow_norm__sat_inc_u32(nl_cnt);
    }

    uint64_t wal = FLOW_NORM__FNV_OFFSET;
    flow_norm__fnv_mix_u32(&wal, stats->format);
    flow_norm__fnv_mix_u32(&wal, stats->flags);
    flow_norm__fnv_mix_u32(&wal, stats->stripped_bidi_count);
    flow_norm__fnv_mix_u32(&wal, stats->stripped_html_tags);
    flow_norm__fnv_mix_u32(&wal, stats->lines_out);
    flow_norm__fnv_mix_u32(&wal, stats->bytes_out);
    for (size_t k = 0U; k < ob.len; k++) {
        wal ^= (uint64_t)out[k];
        wal *= FLOW_NORM__FNV_PRIME;
    }
    stats->norm_wal_hash = wal;
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_NORM_RING0_H */
