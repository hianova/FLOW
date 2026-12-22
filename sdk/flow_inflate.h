/* SPDX-License-Identifier: MIT */
#ifndef FLOW_INFLATE_H
#define FLOW_INFLATE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_INFLATE — Freestanding Pure-GPR RFC-1951 DEFLATE / RFC-1950 zlib / ZIP
 * ============================================================================
 * Zero libc, zero <string.h>, zero heap, zero FPU/SIMD, zero hardware udiv/sdiv,
 * zero jump tables.
 * ============================================================================ */

#define FLOW_INFLATE__HUFF_MAX_BITS     15U
#define FLOW_INFLATE__MAX_LITLEN_SYMS   288U
#define FLOW_INFLATE__MAX_DIST_SYMS     32U
#define FLOW_INFLATE__MAX_CODELEN_SYMS  19U
#define FLOW_INFLATE__MAX_WINDOW_BYTES  32768U
#define FLOW_INFLATE__ADLER_MOD         65521U
#define FLOW_INFLATE__ADLER_CHUNK       4096U
#define FLOW_INFLATE__CRC32_POLY        0xEDB88320U

#define FLOW_INFLATE__ZIP_EOCD_SIG      0x06054b50U
#define FLOW_INFLATE__ZIP_CD_SIG        0x02014b50U
#define FLOW_INFLATE__ZIP_LFH_SIG       0x04034b50U
#define FLOW_INFLATE__ZIP_EOCD_MIN_LEN  22U
#define FLOW_INFLATE__ZIP_EOCD_MAX_SCAN 65557U
#define FLOW_INFLATE__ZIP_CD_MIN_LEN    46U
#define FLOW_INFLATE__ZIP_LFH_MIN_LEN   30U

typedef struct {
    const uint8_t *src;
    size_t src_len;
    size_t byte_pos;
    uint64_t bit_buf;
    uint32_t bit_count;
} flow_inflate__bitreader_t;

typedef struct {
    uint16_t count[FLOW_INFLATE__HUFF_MAX_BITS + 1U];
    uint16_t symbol[FLOW_INFLATE__MAX_LITLEN_SYMS];
    uint16_t num_syms;
    uint16_t max_len;
    bool empty;
} flow_inflate__huff_t;

/* --- Freestanding Zero-Libc Memory & String Helpers --- */

static inline void flow_inflate__memzero(void *dst, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; i++) {
        p[i] = UINT8_C(0);
    }
}

static inline void flow_inflate__memcpy(void *dst, const void *src, size_t n) {
    volatile uint8_t *d = (volatile uint8_t *)dst;
    const volatile uint8_t *s = (const volatile uint8_t *)src;
    for (size_t i = 0U; i < n; i++) {
        d[i] = s[i];
    }
}

static inline bool flow_inflate__memeq(const void *a, const void *b, size_t n) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (size_t i = 0U; i < n; i++) {
        if (pa[i] != pb[i]) {
            return false;
        }
    }
    return true;
}

static inline size_t flow_inflate__cstrlen(const char *s) {
    if (s == NULL) {
        return 0U;
    }
    size_t n = 0U;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

/* --- Division-Free Exact Modular Reductions --- */

/* Exact x mod 65521 using 65536 === 15 (mod 65521) shift-fold (0 udiv). */
static inline uint32_t flow_inflate__mod_65521(uint32_t x) {
    x = (x & 0xFFFFU) + 15U * (x >> 16U);
    x = (x & 0xFFFFU) + 15U * (x >> 16U);
    x = (x & 0xFFFFU) + 15U * (x >> 16U);
    if (x >= FLOW_INFLATE__ADLER_MOD) {
        x -= FLOW_INFLATE__ADLER_MOD;
    }
    return x;
}

/* Exact x mod 31 using 32 === 1 (mod 31) 5-bit fold (0 udiv). */
static inline uint32_t flow_inflate__mod_31(uint32_t x) {
    while (x >= 31U) {
        x = (x & 31U) + (x >> 5U);
        if (x == 31U) {
            return 0U;
        }
    }
    return x;
}

/* --- Checksums (Adler-32 & IEEE CRC-32) --- */

/* Compute RFC-1950 Adler-32 checksum over data[0..len-1]. */
static inline uint32_t flow_adler32(const uint8_t *data, size_t len) {
    uint32_t s1 = 1U;
    uint32_t s2 = 0U;
    size_t pos = 0U;

    if (data == NULL || len == 0U) {
        return 1U;
    }

    while (pos < len) {
        size_t chunk = len - pos;
        if (chunk > FLOW_INFLATE__ADLER_CHUNK) {
            chunk = FLOW_INFLATE__ADLER_CHUNK;
        }
        for (size_t i = 0U; i < chunk; i++) {
            s1 += (uint32_t)data[pos + i];
            s2 += s1;
        }
        s1 = flow_inflate__mod_65521(s1);
        s2 = flow_inflate__mod_65521(s2);
        pos += chunk;
    }

    return (s2 << 16U) | s1;
}

/* Compute IEEE 802.3 CRC-32 checksum over data[0..len-1]. */
static inline uint32_t flow_crc32(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFU;

    if (data == NULL || len == 0U) {
        return 0U;
    }

    for (size_t i = 0U; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (uint32_t bit = 0U; bit < 8U; bit++) {
            if ((crc & 1U) != 0U) {
                crc = (crc >> 1U) ^ FLOW_INFLATE__CRC32_POLY;
            } else {
                crc >>= 1U;
            }
        }
    }

    return ~crc;
}

/* --- Bit Reader (LSB-first per RFC-1951) --- */

static inline void flow_inflate__br_init(flow_inflate__bitreader_t *br,
                                         const uint8_t *src,
                                         size_t src_len) {
    br->src = src;
    br->src_len = src_len;
    br->byte_pos = 0U;
    br->bit_buf = UINT64_C(0);
    br->bit_count = 0U;
}

static inline bool flow_inflate__br_read_bit(flow_inflate__bitreader_t *br, uint32_t *bit_out) {
    if (br->bit_count == 0U) {
        if (br->byte_pos >= br->src_len) {
            return false;
        }
        br->bit_buf = (uint64_t)br->src[br->byte_pos++];
        br->bit_count = 8U;
    }
    *bit_out = (uint32_t)(br->bit_buf & UINT64_C(1));
    br->bit_buf >>= 1U;
    br->bit_count--;
    return true;
}

static inline bool flow_inflate__br_read_bits(flow_inflate__bitreader_t *br,
                                              uint32_t nbits,
                                              uint32_t *out) {
    if (nbits == 0U) {
        *out = 0U;
        return true;
    }
    if (nbits > 24U) {
        return false;
    }
    while (br->bit_count < nbits) {
        if (br->byte_pos >= br->src_len) {
            return false;
        }
        br->bit_buf |= ((uint64_t)br->src[br->byte_pos++]) << br->bit_count;
        br->bit_count += 8U;
    }
    *out = (uint32_t)(br->bit_buf & ((UINT64_C(1) << nbits) - UINT64_C(1)));
    br->bit_buf >>= nbits;
    br->bit_count -= nbits;
    return true;
}

static inline void flow_inflate__br_align_byte(flow_inflate__bitreader_t *br) {
    uint32_t skip = br->bit_count & 7U;
    br->bit_buf >>= skip;
    br->bit_count -= skip;
}

static inline bool flow_inflate__br_read_byte(flow_inflate__bitreader_t *br, uint8_t *out) {
    if ((br->bit_count & 7U) != 0U) {
        return false;
    }
    if (br->bit_count >= 8U) {
        *out = (uint8_t)(br->bit_buf & UINT64_C(0xFF));
        br->bit_buf >>= 8U;
        br->bit_count -= 8U;
        return true;
    }
    if (br->byte_pos >= br->src_len) {
        return false;
    }
    *out = br->src[br->byte_pos++];
    return true;
}

static inline size_t flow_inflate__br_bytes_consumed(const flow_inflate__bitreader_t *br) {
    size_t buffered = (size_t)(br->bit_count >> 3U);
    if (buffered > br->byte_pos) {
        return 0U;
    }
    return br->byte_pos - buffered;
}

/* --- Canonical Huffman Tables (Non-recursive, Zero-heap) --- */

static inline bool flow_inflate__huff_build(flow_inflate__huff_t *h,
                                            const uint8_t *lengths,
                                            uint16_t num_syms,
                                            bool allow_empty,
                                            bool allow_single) {
    uint16_t offs[FLOW_INFLATE__HUFF_MAX_BITS + 1U];
    uint32_t left = 1U;
    uint32_t nonzero = 0U;
    uint32_t max_len = 0U;

    if (h == NULL || lengths == NULL || num_syms == 0U ||
        num_syms > FLOW_INFLATE__MAX_LITLEN_SYMS) {
        return false;
    }

    flow_inflate__memzero(h, sizeof(*h));
    flow_inflate__memzero(offs, sizeof(offs));
    h->num_syms = num_syms;

    for (uint16_t sym = 0U; sym < num_syms; sym++) {
        uint8_t l = lengths[sym];
        if (l > FLOW_INFLATE__HUFF_MAX_BITS) {
            return false;
        }
        h->count[l]++;
        if (l > 0U) {
            nonzero++;
            if ((uint32_t)l > max_len) {
                max_len = (uint32_t)l;
            }
        }
    }

    if (nonzero == 0U) {
        if (allow_empty) {
            h->empty = true;
            return true;
        }
        return false;
    }

    for (uint32_t len = 1U; len <= FLOW_INFLATE__HUFF_MAX_BITS; len++) {
        uint32_t c = (uint32_t)h->count[len];
        left <<= 1U;
        if (c > left) {
            return false; /* Over-subscribed code lengths. */
        }
        left -= c;
    }

    if (left != 0U) {
        if (!(allow_single && nonzero == 1U && h->count[1] == 1U)) {
            return false; /* Incomplete Huffman tree. */
        }
    }

    offs[1] = 0U;
    for (uint32_t len = 1U; len < FLOW_INFLATE__HUFF_MAX_BITS; len++) {
        offs[len + 1U] = (uint16_t)(offs[len] + h->count[len]);
    }

    for (uint16_t sym = 0U; sym < num_syms; sym++) {
        uint8_t l = lengths[sym];
        if (l != 0U) {
            uint16_t pos = offs[l];
            if (pos >= FLOW_INFLATE__MAX_LITLEN_SYMS) {
                return false;
            }
            h->symbol[pos] = sym;
            offs[l] = (uint16_t)(pos + 1U);
        }
    }

    h->max_len = (uint16_t)max_len;
    h->empty = false;
    return true;
}

static inline bool flow_inflate__huff_decode(flow_inflate__bitreader_t *br,
                                             const flow_inflate__huff_t *h,
                                             uint32_t *sym_out) {
    uint32_t code = 0U;
    uint32_t first = 0U;
    uint32_t index = 0U;

    if (h->empty || h->max_len == 0U) {
        return false;
    }

    for (uint32_t len = 1U; len <= (uint32_t)h->max_len; len++) {
        uint32_t bit = 0U;
        uint32_t count = (uint32_t)h->count[len];
        if (!flow_inflate__br_read_bit(br, &bit)) {
            return false;
        }
        code |= bit;
        if (code < first + count) {
            uint32_t pos = index + (code - first);
            if (pos >= FLOW_INFLATE__MAX_LITLEN_SYMS) {
                return false;
            }
            *sym_out = (uint32_t)h->symbol[pos];
            return true;
        }
        index += count;
        first += count;
        first <<= 1U;
        code <<= 1U;
    }

    return false;
}

static inline bool flow_inflate__huff_block(flow_inflate__bitreader_t *br,
                                            const flow_inflate__huff_t *litlen,
                                            const flow_inflate__huff_t *dist,
                                            uint8_t *dst,
                                            size_t dst_cap,
                                            size_t *out_pos) {
    static const uint16_t k_len_base[29] = {
        3U, 4U, 5U, 6U, 7U, 8U, 9U, 10U,
        11U, 13U, 15U, 17U, 19U, 23U, 27U, 31U,
        35U, 43U, 51U, 59U, 67U, 83U, 99U, 115U,
        131U, 163U, 195U, 227U, 258U
    };
    static const uint8_t k_len_extra[29] = {
        0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U,
        1U, 1U, 1U, 1U, 2U, 2U, 2U, 2U,
        3U, 3U, 3U, 3U, 4U, 4U, 4U, 4U,
        5U, 5U, 5U, 5U, 0U
    };
    static const uint16_t k_dist_base[30] = {
        1U, 2U, 3U, 4U, 5U, 7U, 9U, 13U,
        17U, 25U, 33U, 49U, 65U, 97U, 129U, 193U,
        257U, 385U, 513U, 769U, 1025U, 1537U, 2049U, 3073U,
        4097U, 6145U, 8193U, 12289U, 16385U, 24577U
    };
    static const uint8_t k_dist_extra[30] = {
        0U, 0U, 0U, 0U, 1U, 1U, 2U, 2U,
        3U, 3U, 4U, 4U, 5U, 5U, 6U, 6U,
        7U, 7U, 8U, 8U, 9U, 9U, 10U, 10U,
        11U, 11U, 12U, 12U, 13U, 13U
    };

    for (;;) {
        uint32_t sym = 0U;
        if (!flow_inflate__huff_decode(br, litlen, &sym)) {
            return false;
        }
        if (sym < 256U) {
            if (*out_pos >= dst_cap) {
                return false;
            }
            dst[(*out_pos)++] = (uint8_t)sym;
        } else if (sym == 256U) {
            return true;
        } else if (sym <= 285U) {
            uint32_t len_idx = sym - 257U;
            uint32_t extra = 0U;
            uint32_t dist_sym = 0U;

            if (!flow_inflate__br_read_bits(br, (uint32_t)k_len_extra[len_idx], &extra)) {
                return false;
            }
            uint32_t copy_len = (uint32_t)k_len_base[len_idx] + extra;

            if (!flow_inflate__huff_decode(br, dist, &dist_sym) || dist_sym >= 30U) {
                return false;
            }
            extra = 0U;
            if (!flow_inflate__br_read_bits(br, (uint32_t)k_dist_extra[dist_sym], &extra)) {
                return false;
            }
            uint32_t dist_val = (uint32_t)k_dist_base[dist_sym] + extra;

            if (dist_val == 0U || dist_val > FLOW_INFLATE__MAX_WINDOW_BYTES ||
                (size_t)dist_val > *out_pos) {
                return false;
            }
            if ((size_t)copy_len > dst_cap - *out_pos) {
                return false;
            }

            for (size_t k = 0U; k < (size_t)copy_len; k++) {
                dst[*out_pos] = dst[*out_pos - (size_t)dist_val];
                (*out_pos)++;
            }
        } else {
            return false; /* Symbols 286..287 are invalid in RFC-1951. */
        }
    }
}

static inline bool flow_inflate__stored_block(flow_inflate__bitreader_t *br,
                                              uint8_t *dst,
                                              size_t dst_cap,
                                              size_t *out_pos) {
    uint8_t hdr[4];

    flow_inflate__br_align_byte(br);
    for (uint32_t i = 0U; i < 4U; i++) {
        if (!flow_inflate__br_read_byte(br, &hdr[i])) {
            return false;
        }
    }
    uint32_t len = (uint32_t)hdr[0] | ((uint32_t)hdr[1] << 8U);
    uint32_t nlen = (uint32_t)hdr[2] | ((uint32_t)hdr[3] << 8U);
    if ((len ^ nlen) != 0xFFFFU) {
        return false;
    }
    if ((size_t)len > dst_cap - *out_pos) {
        return false;
    }
    for (uint32_t i = 0U; i < len; i++) {
        uint8_t b = 0U;
        if (!flow_inflate__br_read_byte(br, &b)) {
            return false;
        }
        dst[(*out_pos)++] = b;
    }
    return true;
}

static inline bool flow_inflate__fixed_block(flow_inflate__bitreader_t *br,
                                             uint8_t *dst,
                                             size_t dst_cap,
                                             size_t *out_pos) {
    uint8_t lengths[FLOW_INFLATE__MAX_LITLEN_SYMS];
    flow_inflate__huff_t litlen;
    flow_inflate__huff_t dist;

    for (uint32_t i = 0U; i < 144U; i++) {
        lengths[i] = 8U;
    }
    for (uint32_t i = 144U; i < 256U; i++) {
        lengths[i] = 9U;
    }
    for (uint32_t i = 256U; i < 280U; i++) {
        lengths[i] = 7U;
    }
    for (uint32_t i = 280U; i < 288U; i++) {
        lengths[i] = 8U;
    }
    if (!flow_inflate__huff_build(&litlen, lengths, 288U, false, false)) {
        return false;
    }

    for (uint32_t i = 0U; i < 32U; i++) {
        lengths[i] = 5U;
    }
    if (!flow_inflate__huff_build(&dist, lengths, 32U, false, false)) {
        return false;
    }

    return flow_inflate__huff_block(br, &litlen, &dist, dst, dst_cap, out_pos);
}

static inline bool flow_inflate__dynamic_block(flow_inflate__bitreader_t *br,
                                               uint8_t *dst,
                                               size_t dst_cap,
                                               size_t *out_pos) {
    static const uint8_t k_cl_order[FLOW_INFLATE__MAX_CODELEN_SYMS] = {
        16U, 17U, 18U, 0U, 8U, 7U, 9U, 6U, 10U, 5U,
        11U, 4U, 12U, 3U, 13U, 2U, 14U, 1U, 15U
    };

    uint32_t hlit = 0U;
    uint32_t hdist = 0U;
    uint32_t hclen = 0U;
    uint8_t cl_lengths[FLOW_INFLATE__MAX_CODELEN_SYMS];
    uint8_t all_lengths[FLOW_INFLATE__MAX_LITLEN_SYMS + FLOW_INFLATE__MAX_DIST_SYMS];
    flow_inflate__huff_t cl_tree;
    flow_inflate__huff_t litlen;
    flow_inflate__huff_t dist;

    if (!flow_inflate__br_read_bits(br, 5U, &hlit) ||
        !flow_inflate__br_read_bits(br, 5U, &hdist) ||
        !flow_inflate__br_read_bits(br, 4U, &hclen)) {
        return false;
    }

    uint32_t nlen = hlit + 257U;
    uint32_t ndist = hdist + 1U;
    uint32_t ncode = hclen + 4U;
    if (nlen > 286U || ndist > 30U || ncode > FLOW_INFLATE__MAX_CODELEN_SYMS) {
        return false;
    }
    uint32_t total = nlen + ndist;

    flow_inflate__memzero(cl_lengths, sizeof(cl_lengths));
    for (uint32_t i = 0U; i < ncode; i++) {
        uint32_t v = 0U;
        if (!flow_inflate__br_read_bits(br, 3U, &v)) {
            return false;
        }
        cl_lengths[k_cl_order[i]] = (uint8_t)v;
    }
    if (!flow_inflate__huff_build(&cl_tree, cl_lengths, FLOW_INFLATE__MAX_CODELEN_SYMS, false,
                                  true)) {
        return false;
    }

    flow_inflate__memzero(all_lengths, sizeof(all_lengths));
    uint32_t idx = 0U;
    while (idx < total) {
        uint32_t sym = 0U;
        uint32_t rep = 0U;
        uint32_t extra = 0U;
        uint8_t fill = 0U;

        if (!flow_inflate__huff_decode(br, &cl_tree, &sym)) {
            return false;
        }
        if (sym < 16U) {
            all_lengths[idx++] = (uint8_t)sym;
            continue;
        }
        if (sym == 16U) {
            if (idx == 0U || !flow_inflate__br_read_bits(br, 2U, &extra)) {
                return false;
            }
            fill = all_lengths[idx - 1U];
            rep = 3U + extra;
        } else if (sym == 17U) {
            if (!flow_inflate__br_read_bits(br, 3U, &extra)) {
                return false;
            }
            fill = 0U;
            rep = 3U + extra;
        } else if (sym == 18U) {
            if (!flow_inflate__br_read_bits(br, 7U, &extra)) {
                return false;
            }
            fill = 0U;
            rep = 11U + extra;
        } else {
            return false;
        }

        if (rep > total - idx) {
            return false;
        }
        for (uint32_t i = 0U; i < rep; i++) {
            all_lengths[idx++] = fill;
        }
    }

    /* End-of-block symbol (256) must have a non-zero code length. */
    if (all_lengths[256] == 0U) {
        return false;
    }
    if (!flow_inflate__huff_build(&litlen, all_lengths, (uint16_t)nlen, false, true)) {
        return false;
    }
    if (!flow_inflate__huff_build(&dist, all_lengths + nlen, (uint16_t)ndist, true, true)) {
        return false;
    }

    return flow_inflate__huff_block(br, &litlen, &dist, dst, dst_cap, out_pos);
}

static inline bool flow_inflate__raw_ex(const uint8_t *src,
                                        size_t src_len,
                                        uint8_t *dst,
                                        size_t dst_cap,
                                        size_t *out_len,
                                        size_t *consumed_len) {
    flow_inflate__bitreader_t br;
    size_t out_pos = 0U;
    uint32_t bfinal = 0U;

    if (out_len == NULL || (src == NULL && src_len > 0U) || (dst == NULL && dst_cap > 0U)) {
        return false;
    }
    *out_len = 0U;
    if (consumed_len != NULL) {
        *consumed_len = 0U;
    }
    if (src_len == 0U) {
        return false;
    }

    flow_inflate__br_init(&br, src, src_len);

    do {
        uint32_t btype = 0U;
        if (!flow_inflate__br_read_bits(&br, 1U, &bfinal) ||
            !flow_inflate__br_read_bits(&br, 2U, &btype)) {
            return false;
        }
        if (btype == 0U) {
            if (!flow_inflate__stored_block(&br, dst, dst_cap, &out_pos)) {
                return false;
            }
        } else if (btype == 1U) {
            if (!flow_inflate__fixed_block(&br, dst, dst_cap, &out_pos)) {
                return false;
            }
        } else if (btype == 2U) {
            if (!flow_inflate__dynamic_block(&br, dst, dst_cap, &out_pos)) {
                return false;
            }
        } else {
            return false;
        }
    } while (bfinal == 0U);

    flow_inflate__br_align_byte(&br);
    *out_len = out_pos;
    if (consumed_len != NULL) {
        *consumed_len = flow_inflate__br_bytes_consumed(&br);
    }
    return true;
}

/*
 * Inflate a raw RFC-1951 DEFLATE stream from src[0..src_len-1] into dst[0..dst_cap-1].
 */
static inline bool flow_inflate_raw(const uint8_t *src,
                                    size_t src_len,
                                    uint8_t *dst,
                                    size_t dst_cap,
                                    size_t *out_len) {
    return flow_inflate__raw_ex(src, src_len, dst, dst_cap, out_len, NULL);
}

/* --- RFC-1950 zlib Inflate --- */

static inline uint32_t flow_inflate__rd_u32_be(const uint8_t *p) {
    return ((uint32_t)p[0] << 24U) |
           ((uint32_t)p[1] << 16U) |
           ((uint32_t)p[2] << 8U) |
           (uint32_t)p[3];
}

static inline uint16_t flow_inflate__rd_u16_le(const uint8_t *p) {
    return (uint16_t)((uint32_t)p[0] | ((uint32_t)p[1] << 8U));
}

static inline uint32_t flow_inflate__rd_u32_le(const uint8_t *p) {
    return (uint32_t)p[0] |
           ((uint32_t)p[1] << 8U) |
           ((uint32_t)p[2] << 16U) |
           ((uint32_t)p[3] << 24U);
}

/*
 * Inflate an RFC-1950 zlib-wrapped DEFLATE stream from src[0..src_len-1] into
 * dst[0..dst_cap-1].
 */
static inline bool flow_inflate_zlib(const uint8_t *src,
                                     size_t src_len,
                                     uint8_t *dst,
                                     size_t dst_cap,
                                     size_t *out_len) {
    size_t consumed = 0U;
    size_t produced = 0U;

    if (out_len == NULL || src == NULL || (dst == NULL && dst_cap > 0U)) {
        return false;
    }
    *out_len = 0U;
    if (src_len < 6U) {
        return false;
    }

    uint32_t cmf = (uint32_t)src[0];
    uint32_t flg = (uint32_t)src[1];
    if ((cmf & 0x0FU) != 8U || (cmf >> 4U) > 7U) {
        return false;
    }
    if (flow_inflate__mod_31((cmf << 8U) + flg) != 0U) {
        return false;
    }
    if ((flg & 0x20U) != 0U) {
        return false; /* Preset dictionary (FDICT) rejected fail-closed. */
    }

    size_t payload_len = src_len - 6U;
    if (!flow_inflate__raw_ex(src + 2U, payload_len, dst, dst_cap, &produced, &consumed)) {
        return false;
    }
    if (consumed != payload_len) {
        return false;
    }

    uint32_t expected_adler = flow_inflate__rd_u32_be(src + 2U + payload_len);
    uint32_t actual_adler = flow_adler32(dst, produced);
    if (actual_adler != expected_adler) {
        return false;
    }

    *out_len = produced;
    return true;
}

/* --- ZIP Member Extraction --- */

static inline bool flow_inflate__zip_find_eocd(const uint8_t *zip,
                                               size_t zip_len,
                                               uint16_t *total_entries_out,
                                               size_t *cd_offset_out,
                                               size_t *cd_size_out) {
    if (zip_len < FLOW_INFLATE__ZIP_EOCD_MIN_LEN) {
        return false;
    }
    size_t min_off = (zip_len > FLOW_INFLATE__ZIP_EOCD_MAX_SCAN)
                         ? (zip_len - FLOW_INFLATE__ZIP_EOCD_MAX_SCAN)
                         : 0U;
    size_t pos = zip_len - FLOW_INFLATE__ZIP_EOCD_MIN_LEN;

    for (;;) {
        if (flow_inflate__rd_u32_le(zip + pos) == FLOW_INFLATE__ZIP_EOCD_SIG) {
            uint16_t disk_no = flow_inflate__rd_u16_le(zip + pos + 4U);
            uint16_t cd_disk = flow_inflate__rd_u16_le(zip + pos + 6U);
            uint16_t disk_entries = flow_inflate__rd_u16_le(zip + pos + 8U);
            uint16_t total_entries = flow_inflate__rd_u16_le(zip + pos + 10U);
            uint32_t cd_size = flow_inflate__rd_u32_le(zip + pos + 12U);
            uint32_t cd_offset = flow_inflate__rd_u32_le(zip + pos + 16U);
            uint16_t comment_len = flow_inflate__rd_u16_le(zip + pos + 20U);

            if ((size_t)comment_len == zip_len - pos - FLOW_INFLATE__ZIP_EOCD_MIN_LEN &&
                disk_no == 0U &&
                cd_disk == 0U &&
                disk_entries == total_entries &&
                total_entries != 0xFFFFU &&
                cd_size != 0xFFFFFFFFU &&
                cd_offset != 0xFFFFFFFFU &&
                (size_t)cd_offset <= pos &&
                (size_t)cd_size <= pos - (size_t)cd_offset) {
                *total_entries_out = total_entries;
                *cd_offset_out = (size_t)cd_offset;
                *cd_size_out = (size_t)cd_size;
                return true;
            }
        }
        if (pos == min_off) {
            break;
        }
        pos--;
    }

    return false;
}

/*
 * Extract an exact-named member from an in-memory ZIP archive zip[0..zip_len-1]
 * into dst[0..dst_cap-1].
 */
static inline bool flow_zip_extract_member(const uint8_t *zip,
                                           size_t zip_len,
                                           const char *member_name,
                                           uint8_t *dst,
                                           size_t dst_cap,
                                           size_t *out_len) {
    uint16_t total_entries = 0U;
    size_t cd_offset = 0U;
    size_t cd_size = 0U;

    if (zip == NULL ||
        member_name == NULL ||
        member_name[0] == '\0' ||
        out_len == NULL ||
        (dst == NULL && dst_cap > 0U)) {
        return false;
    }
    *out_len = 0U;
    size_t member_len = flow_inflate__cstrlen(member_name);

    if (!flow_inflate__zip_find_eocd(zip, zip_len, &total_entries, &cd_offset, &cd_size)) {
        return false;
    }

    size_t cd_pos = cd_offset;
    size_t cd_end = cd_offset + cd_size;

    for (uint32_t entry_idx = 0U; entry_idx < (uint32_t)total_entries; entry_idx++) {
        if (cd_end - cd_pos < FLOW_INFLATE__ZIP_CD_MIN_LEN) {
            return false;
        }
        if (flow_inflate__rd_u32_le(zip + cd_pos) != FLOW_INFLATE__ZIP_CD_SIG) {
            return false;
        }

        uint16_t gp_flag = flow_inflate__rd_u16_le(zip + cd_pos + 8U);
        uint16_t method = flow_inflate__rd_u16_le(zip + cd_pos + 10U);
        uint32_t expected_crc = flow_inflate__rd_u32_le(zip + cd_pos + 16U);
        uint32_t comp_size = flow_inflate__rd_u32_le(zip + cd_pos + 20U);
        uint32_t uncomp_size = flow_inflate__rd_u32_le(zip + cd_pos + 24U);
        uint16_t fname_len = flow_inflate__rd_u16_le(zip + cd_pos + 28U);
        uint16_t extra_len = flow_inflate__rd_u16_le(zip + cd_pos + 30U);
        uint16_t cmt_len = flow_inflate__rd_u16_le(zip + cd_pos + 32U);
        uint32_t lfh_off_u32 = flow_inflate__rd_u32_le(zip + cd_pos + 42U);

        size_t hdr_extra = (size_t)fname_len + (size_t)extra_len + (size_t)cmt_len;
        if (cd_end - cd_pos - FLOW_INFLATE__ZIP_CD_MIN_LEN < hdr_extra) {
            return false;
        }

        if ((size_t)fname_len == member_len &&
            flow_inflate__memeq(zip + cd_pos + FLOW_INFLATE__ZIP_CD_MIN_LEN,
                                member_name,
                                member_len)) {
            if ((gp_flag & 1U) != 0U) {
                return false; /* Encrypted entry rejected. */
            }
            if (comp_size == 0xFFFFFFFFU ||
                uncomp_size == 0xFFFFFFFFU ||
                lfh_off_u32 == 0xFFFFFFFFU) {
                return false; /* ZIP64 entry rejected. */
            }
            if (method != 0U && method != 8U) {
                return false;
            }
            if ((size_t)uncomp_size > dst_cap) {
                return false;
            }

            size_t lfh_off = (size_t)lfh_off_u32;
            if (lfh_off > cd_offset || cd_offset - lfh_off < FLOW_INFLATE__ZIP_LFH_MIN_LEN) {
                return false;
            }
            if (flow_inflate__rd_u32_le(zip + lfh_off) != FLOW_INFLATE__ZIP_LFH_SIG) {
                return false;
            }

            uint16_t lfh_flag = flow_inflate__rd_u16_le(zip + lfh_off + 6U);
            uint16_t lfh_method = flow_inflate__rd_u16_le(zip + lfh_off + 8U);
            uint16_t lfh_fname_len = flow_inflate__rd_u16_le(zip + lfh_off + 26U);
            uint16_t lfh_extra_len = flow_inflate__rd_u16_le(zip + lfh_off + 28U);
            if ((lfh_flag & 1U) != 0U || lfh_method != method) {
                return false;
            }

            size_t lfh_hdr_size =
                FLOW_INFLATE__ZIP_LFH_MIN_LEN + (size_t)lfh_fname_len + (size_t)lfh_extra_len;
            if (cd_offset - lfh_off < lfh_hdr_size) {
                return false;
            }
            if ((size_t)lfh_fname_len != member_len ||
                !flow_inflate__memeq(zip + lfh_off + FLOW_INFLATE__ZIP_LFH_MIN_LEN,
                                     member_name,
                                     member_len)) {
                return false;
            }

            size_t data_off = lfh_off + lfh_hdr_size;
            if (cd_offset - data_off < (size_t)comp_size) {
                return false;
            }

            size_t actual_len = 0U;
            size_t consumed = 0U;
            if (method == 0U) {
                if (comp_size != uncomp_size) {
                    return false;
                }
                if (uncomp_size > 0U) {
                    flow_inflate__memcpy(dst, zip + data_off, (size_t)uncomp_size);
                }
                actual_len = (size_t)uncomp_size;
            } else {
                if (!flow_inflate__raw_ex(zip + data_off,
                                          (size_t)comp_size,
                                          dst,
                                          (size_t)uncomp_size,
                                          &actual_len,
                                          &consumed)) {
                    return false;
                }
                if (actual_len != (size_t)uncomp_size || consumed != (size_t)comp_size) {
                    return false;
                }
            }

            if (flow_crc32(dst, actual_len) != expected_crc) {
                return false;
            }

            *out_len = actual_len;
            return true;
        }

        cd_pos += FLOW_INFLATE__ZIP_CD_MIN_LEN + hdr_extra;
    }

    return false;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_INFLATE_H */
