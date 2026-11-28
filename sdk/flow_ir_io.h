#ifndef FLOW_IR_IO_H
#define FLOW_IR_IO_H

#include "flow_ir.h"
#include "flow_ir_builder.h"

#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

static inline bool flow_ir_read_bytes_file(const char *path, uint8_t *buf, size_t cap,
                                           size_t *out_len) {
    if (!path || !buf || !out_len || cap == 0U) {
        return false;
    }
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return false;
    }
    size_t n = fread(buf, 1U, cap, fp);
    int extra = fgetc(fp);
    (void)fclose(fp);
    if (extra != EOF) {
        return false;
    }
    *out_len = n;
    return true;
}

static inline bool flow_ir_load_file(flow_ir_prog_t *out, const char *path, uint8_t *scratch_buf,
                                     size_t scratch_cap) {
    if (!out || scratch_cap < 16U) {
        return false;
    }
    size_t n = 0U;
    if (!flow_ir_read_bytes_file(path, scratch_buf, scratch_cap, &n)) {
        return false;
    }
    return flow_ir_load_bytes(out, scratch_buf, n);
}

static inline bool flow_ir_write_bytes_file(const char *path, const uint8_t *buf, size_t len) {
    if (!path || path[0] == '\0' || !buf) {
        return false;
    }
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return false;
    }
    size_t wr = fwrite(buf, 1U, len, fp);
    int cls = fclose(fp);
    return wr == len && cls == 0;
}

static inline bool flow_ir_save_file(const flow_ir_prog_t *p, const char *path,
                                     uint8_t *scratch_buf, size_t scratch_cap) {
    if (!path) {
        return false;
    }
    size_t len = 0U;
    if (!flow_ir_encode_bytes(p, scratch_buf, scratch_cap, &len)) {
        return false;
    }
    return flow_ir_write_bytes_file(path, scratch_buf, len);
}

static inline bool flow_ir_save_packed_file(const flow_ir_prog_t *p, const char *path,
                                            uint8_t *scratch_buf, size_t scratch_cap) {
    if (!path) {
        return false;
    }
    size_t len = 0U;
    if (!flow_ir_encode_packed_bytes(p, scratch_buf, scratch_cap, &len)) {
        return false;
    }
    return flow_ir_write_bytes_file(path, scratch_buf, len);
}

static inline bool flow_ir_builder_seal_and_write(flow_ir_builder_ws_t *ws,
                                                  const char *out_fir_path) {
    if (!flow_ir_builder_seal(ws)) {
        return false;
    }
    if (out_fir_path != NULL && out_fir_path[0] != '\0') {
        return flow_ir_write_bytes_file(out_fir_path, ws->wire_buf, ws->wire_len);
    }
    return true;
}

static inline bool flow_ir_builder_seal_packed_and_write(flow_ir_builder_ws_t *ws,
                                                         const char *out_fir_path) {
    if (!flow_ir_builder_seal_packed(ws)) {
        return false;
    }
    if (out_fir_path != NULL && out_fir_path[0] != '\0') {
        return flow_ir_write_bytes_file(out_fir_path, ws->wire_buf, ws->wire_len);
    }
    return true;
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_IR_IO_H */
