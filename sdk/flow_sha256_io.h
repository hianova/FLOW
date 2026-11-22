#ifndef FLOW_SHA256_IO_H
#define FLOW_SHA256_IO_H

#include "flow_sha256.h"

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_SHA256_IO — Layer 1 Host File Wrapper for FIPS-180-4 SHA-256
 * ============================================================================ */

static inline int flow_sha256_file_hex(const char *path, char hex_out[65]) {
    if (path == NULL || path[0] == '\0' || hex_out == NULL) {
        return -1;
    }
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) {
        return -1;
    }
    flow_sha256_ctx_t ctx;
    uint8_t buf[4096];
    uint8_t digest[32];
    flow_sha256_init(&ctx);
    for (;;) {
        size_t nr = fread(buf, 1U, sizeof(buf), fp);
        if (nr > 0U) {
            flow_sha256_update(&ctx, buf, nr);
        }
        if (nr < sizeof(buf)) {
            break;
        }
    }
    int ferr = ferror(fp);
    int cls = fclose(fp);
    if (ferr != 0 || cls != 0) {
        return -1;
    }
    flow_sha256_final(&ctx, digest);
    flow_sha256_digest_to_hex(digest, hex_out);
    return 0;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_SHA256_IO_H */
