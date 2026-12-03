#ifndef FLOW_SHA256_H
#define FLOW_SHA256_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_SHA256 — Layer 1 Freestanding FIPS-180-4 SHA-256 Digest Helper
 * ============================================================================
 * Zero host I/O, zero memcpy, zero heap, zero FPU/SIMD, zero udiv/sdiv.
 * ============================================================================ */

typedef struct {
    uint32_t state[8];
    uint64_t bitlen;
    uint8_t data[64];
    size_t datalen;
} flow_sha256_ctx_t;

static inline uint32_t flow_sha256__rotr32(uint32_t x, uint32_t n) {
    return (x >> n) | (x << (32U - n));
}

static inline void flow_sha256__transform(flow_sha256_ctx_t *ctx, const uint8_t block[64]) {
    static const uint32_t k[64] = {
        0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U, 0x3956c25bU, 0x59f111f1U, 0x923f82a4U,
        0xab1c5ed5U, 0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U, 0x72be5d74U, 0x80deb1feU,
        0x9bdc06a7U, 0xc19bf174U, 0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU, 0x2de92c6fU,
        0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU, 0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
        0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U, 0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU,
        0x53380d13U, 0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U, 0xa2bfe8a1U, 0xa81a664bU,
        0xc24b8b70U, 0xc76c51a3U, 0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U, 0x19a4c116U,
        0x1e376c08U, 0x2748774cU, 0x34b0bcb5U, 0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
        0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U, 0x90befffaU, 0xa4506cebU, 0xbef9a3f7U,
        0xc67178f2U};
    uint32_t m[64];
    for (size_t i = 0; i < 16U; ++i) {
        size_t j = i * 4U;
        m[i] = ((uint32_t)block[j] << 24U) | ((uint32_t)block[j + 1U] << 16U) |
               ((uint32_t)block[j + 2U] << 8U) | (uint32_t)block[j + 3U];
    }
    for (size_t i = 16U; i < 64U; ++i) {
        uint32_t s0 = flow_sha256__rotr32(m[i - 15U], 7U) ^ flow_sha256__rotr32(m[i - 15U], 18U) ^
                      (m[i - 15U] >> 3U);
        uint32_t s1 = flow_sha256__rotr32(m[i - 2U], 17U) ^ flow_sha256__rotr32(m[i - 2U], 19U) ^
                      (m[i - 2U] >> 10U);
        m[i] = m[i - 16U] + s0 + m[i - 7U] + s1;
    }
    uint32_t a = ctx->state[0];
    uint32_t b = ctx->state[1];
    uint32_t c = ctx->state[2];
    uint32_t d = ctx->state[3];
    uint32_t e = ctx->state[4];
    uint32_t f = ctx->state[5];
    uint32_t g = ctx->state[6];
    uint32_t h = ctx->state[7];
    for (size_t i = 0; i < 64U; ++i) {
        uint32_t S1 =
            flow_sha256__rotr32(e, 6U) ^ flow_sha256__rotr32(e, 11U) ^ flow_sha256__rotr32(e, 25U);
        uint32_t ch = (e & f) ^ ((~e) & g);
        uint32_t temp1 = h + S1 + ch + k[i] + m[i];
        uint32_t S0 =
            flow_sha256__rotr32(a, 2U) ^ flow_sha256__rotr32(a, 13U) ^ flow_sha256__rotr32(a, 22U);
        uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
        uint32_t temp2 = S0 + maj;
        h = g;
        g = f;
        f = e;
        e = d + temp1;
        d = c;
        c = b;
        b = a;
        a = temp1 + temp2;
    }
    ctx->state[0] += a;
    ctx->state[1] += b;
    ctx->state[2] += c;
    ctx->state[3] += d;
    ctx->state[4] += e;
    ctx->state[5] += f;
    ctx->state[6] += g;
    ctx->state[7] += h;
}

static inline void flow_sha256_init(flow_sha256_ctx_t *ctx) {
    if (!ctx) {
        return;
    }
    ctx->datalen = 0U;
    ctx->bitlen = 0ULL;
    ctx->state[0] = 0x6a09e667U;
    ctx->state[1] = 0xbb67ae85U;
    ctx->state[2] = 0x3c6ef372U;
    ctx->state[3] = 0xa54ff53aU;
    ctx->state[4] = 0x510e527fU;
    ctx->state[5] = 0x9b05688cU;
    ctx->state[6] = 0x1f83d9abU;
    ctx->state[7] = 0x5be0cd19U;
}

static inline void flow_sha256_update(flow_sha256_ctx_t *ctx, const void *data, size_t len) {
    if (!ctx || !data || len == 0U) {
        return;
    }
    const uint8_t *p = (const uint8_t *)data;
    ctx->bitlen += (uint64_t)len * 8ULL;
    for (size_t i = 0; i < len; ++i) {
        ctx->data[ctx->datalen++] = p[i];
        if (ctx->datalen == 64U) {
            flow_sha256__transform(ctx, ctx->data);
            ctx->datalen = 0U;
        }
    }
}

static inline void flow_sha256_final(flow_sha256_ctx_t *ctx, uint8_t digest[32]) {
    if (!ctx || !digest) {
        return;
    }
    size_t i = ctx->datalen;
    ctx->data[i++] = 0x80U;
    if (i > 56U) {
        while (i < 64U) {
            ctx->data[i++] = 0U;
        }
        flow_sha256__transform(ctx, ctx->data);
        i = 0U;
    }
    while (i < 56U) {
        ctx->data[i++] = 0U;
    }
    for (size_t b = 0; b < 8U; ++b) {
        ctx->data[56U + b] = (uint8_t)((ctx->bitlen >> (56U - 8U * b)) & 0xFFU);
    }
    flow_sha256__transform(ctx, ctx->data);
    for (size_t w = 0; w < 8U; ++w) {
        digest[w * 4U + 0U] = (uint8_t)((ctx->state[w] >> 24U) & 0xFFU);
        digest[w * 4U + 1U] = (uint8_t)((ctx->state[w] >> 16U) & 0xFFU);
        digest[w * 4U + 2U] = (uint8_t)((ctx->state[w] >> 8U) & 0xFFU);
        digest[w * 4U + 3U] = (uint8_t)(ctx->state[w] & 0xFFU);
    }
}

static inline void flow_sha256_digest_to_hex(const uint8_t digest[32], char hex_out[65]) {
    static const char hex[] = "0123456789abcdef";
    if (!digest || !hex_out) {
        return;
    }
    for (size_t i = 0; i < 32U; ++i) {
        hex_out[2U * i] = hex[(digest[i] >> 4U) & 0xFU];
        hex_out[2U * i + 1U] = hex[digest[i] & 0xFU];
    }
    hex_out[64] = '\0';
}

static inline void flow_sha256_bytes_hex(const void *data, size_t len, char hex_out[65]) {
    if (!hex_out) {
        return;
    }
    flow_sha256_ctx_t ctx;
    uint8_t digest[32];
    flow_sha256_init(&ctx);
    if (data != NULL && len > 0U) {
        flow_sha256_update(&ctx, data, len);
    }
    flow_sha256_final(&ctx, digest);
    flow_sha256_digest_to_hex(digest, hex_out);
}

static inline void flow_hmac_sha256_bytes(
    const void *key, size_t key_len, const void *data, size_t data_len, uint8_t digest[32]) {
    if (!digest) {
        return;
    }
    uint8_t kbuf[64];
    for (size_t i = 0U; i < 64U; ++i) {
        kbuf[i] = 0U;
    }
    if (key != NULL && key_len > 64U) {
        flow_sha256_ctx_t kctx;
        flow_sha256_init(&kctx);
        flow_sha256_update(&kctx, key, key_len);
        flow_sha256_final(&kctx, kbuf);
    } else if (key != NULL) {
        const uint8_t *kp = (const uint8_t *)key;
        for (size_t i = 0U; i < key_len; ++i) {
            kbuf[i] = kp[i];
        }
    }

    uint8_t pad[64];
    uint8_t inner[32];
    for (size_t i = 0U; i < 64U; ++i) {
        pad[i] = (uint8_t)(kbuf[i] ^ 0x36U);
    }
    flow_sha256_ctx_t ctx;
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, pad, 64U);
    if (data != NULL && data_len > 0U) {
        flow_sha256_update(&ctx, data, data_len);
    }
    flow_sha256_final(&ctx, inner);

    for (size_t i = 0U; i < 64U; ++i) {
        pad[i] = (uint8_t)(kbuf[i] ^ 0x5cU);
    }
    flow_sha256_init(&ctx);
    flow_sha256_update(&ctx, pad, 64U);
    flow_sha256_update(&ctx, inner, 32U);
    flow_sha256_final(&ctx, digest);
}

static inline void flow_hmac_sha256_hex(
    const void *key, size_t key_len, const void *data, size_t data_len, char hex_out[65]) {
    if (!hex_out) {
        return;
    }
    uint8_t digest[32];
    flow_hmac_sha256_bytes(key, key_len, data, data_len, digest);
    flow_sha256_digest_to_hex(digest, hex_out);
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_SHA256_H */
