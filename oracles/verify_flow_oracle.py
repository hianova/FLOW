#!/usr/bin/env python3
"""External independent oracle verifying FLOW FLWA data-envelope, wire-pack, and ingest SDK."""

from __future__ import annotations

import gzip
import hashlib
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import threading
import zlib

FLOW_ROOT = Path(__file__).resolve().parent.parent
SDK_DIR = FLOW_ROOT / "sdk"
CORE_DIR = FLOW_ROOT / "core"

sys.path.insert(0, str(SDK_DIR))
import flow_ingest  # noqa: E402


ORACLE_C_SRC = r"""
#include "flow_data_envelope.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int read_file_alloc(const char *path, uint8_t **out_buf, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        return 0;
    }
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return 0;
    }
    long sz = ftell(fp);
    if (sz < 0) {
        fclose(fp);
        return 0;
    }
    if (fseek(fp, 0, SEEK_SET) != 0) {
        fclose(fp);
        return 0;
    }
    size_t len = (size_t)sz;
    uint8_t *buf = (uint8_t *)malloc(len > 0U ? len : 1U);
    if (!buf) {
        fclose(fp);
        return 0;
    }
    size_t n = len > 0U ? fread(buf, 1U, len, fp) : 0U;
    fclose(fp);
    if (n != len) {
        free(buf);
        return 0;
    }
    *out_buf = buf;
    *out_len = len;
    return 1;
}

static int write_file_all(const char *path, const uint8_t *buf, size_t len) {
    FILE *fp = fopen(path, "wb");
    if (!fp) {
        return 0;
    }
    size_t wr = len > 0U ? fwrite(buf, 1U, len, fp) : 0U;
    int rc = fclose(fp);
    return wr == len && rc == 0;
}

static int cmd_crc_check(void) {
    const uint8_t check_vec[] = "123456789";
    uint32_t c0 = flow_data_env_crc32(NULL, 0U);
    uint32_t c1 = flow_data_env_crc32(check_vec, 9U);
    if (c0 != UINT32_C(0) || c1 != UINT32_C(0xCBF43926)) {
        fprintf(stderr, "crc_check failed: c0=0x%08x c1=0x%08x\n", c0, c1);
        return 1;
    }
    return 0;
}

static int cmd_validate(int argc, char **argv) {
    if (argc < 4) {
        return 2;
    }
    uint64_t expected_schema = strtoull(argv[3], NULL, 0);
    uint8_t *buf = NULL;
    size_t len = 0U;
    if (!read_file_alloc(argv[2], &buf, &len)) {
        fprintf(stderr, "failed to read %s\n", argv[2]);
        return 2;
    }
    const flow_data_env_hdr_t *hdr = NULL;
    const uint8_t *payload = NULL;
    bool ok = flow_data_env_validate(buf, len, expected_schema, &hdr, &payload);
    if (!ok) {
        free(buf);
        return 1;
    }
    if (!hdr || !payload) {
        free(buf);
        return 3;
    }
    printf("magic=0x%08x version=%u flags=%u schema=0x%016llx as_of=%llu rec_sz=%u rec_cnt=%u pay_b=%u crc=0x%08x\n",
           (unsigned)hdr->magic,
           (unsigned)hdr->version,
           (unsigned)hdr->flags,
           (unsigned long long)hdr->schema_hash,
           (unsigned long long)hdr->as_of_utc,
           (unsigned)hdr->record_size,
           (unsigned)hdr->record_count,
           (unsigned)hdr->payload_bytes,
           (unsigned)hdr->crc32);
    free(buf);
    return 0;
}

static int cmd_emit(int argc, char **argv) {
    if (argc < 8) {
        return 2;
    }
    const char *out_path = argv[2];
    uint64_t schema_hash = strtoull(argv[3], NULL, 0);
    uint64_t as_of_utc = strtoull(argv[4], NULL, 0);
    uint32_t rec_size = (uint32_t)strtoul(argv[5], NULL, 0);
    uint32_t rec_count = (uint32_t)strtoul(argv[6], NULL, 0);
    uint16_t flags = (uint16_t)strtoul(argv[7], NULL, 0);

    uint64_t pay64 = (uint64_t)rec_size * (uint64_t)rec_count;
    if (pay64 > (uint64_t)UINT32_MAX) {
        return 2;
    }
    uint32_t pay_len = (uint32_t)pay64;
    size_t total_len = (size_t)FLOW_DATA_ENV_HDR_BYTES + (size_t)pay_len;
    uint8_t *buf = (uint8_t *)calloc(total_len, 1U);
    if (!buf) {
        return 2;
    }
    uint8_t *payload = buf + FLOW_DATA_ENV_HDR_BYTES;
    for (uint32_t i = 0U; i < pay_len; ++i) {
        payload[i] = (uint8_t)((i * 73U + 19U) & 0xFFU);
    }
    flow_data_env_hdr_t *hdr = (flow_data_env_hdr_t *)buf;
    if (!flow_data_env_init_hdr(hdr, schema_hash, as_of_utc, rec_size, rec_count, pay_len, flags,
                                payload)) {
        free(buf);
        return 1;
    }
    int wr = write_file_all(out_path, buf, total_len);
    free(buf);
    return wr ? 0 : 2;
}

static int cmd_torture(void) {
    /* 1. 32-bit multiplication overflow rejection in flow_data_env_init_hdr */
    flow_data_env_hdr_t hdr;
    uint8_t dummy[4] = {1U, 2U, 3U, 4U};
    if (flow_data_env_init_hdr(&hdr, UINT64_C(0x1234), UINT64_C(1700000000),
                               UINT32_C(0x10000), UINT32_C(0x10001),
                               UINT32_C(0x10000), 0U, dummy)) {
        fprintf(stderr, "overflow not rejected in init_hdr\n");
        return 1;
    }

    /* 2. Null payload with nonzero payload_bytes rejected */
    if (flow_data_env_init_hdr(&hdr, UINT64_C(0x1234), UINT64_C(1700000000),
                               4U, 1U, 4U, 0U, NULL)) {
        fprintf(stderr, "null payload not rejected in init_hdr\n");
        return 1;
    }

    /* 3. Validate crafted 32-bit overflow header rejected */
    size_t crafted_len = (size_t)FLOW_DATA_ENV_HDR_BYTES + (size_t)0x10000U;
    uint8_t *crafted = (uint8_t *)calloc(crafted_len, 1U);
    if (!crafted) {
        return 2;
    }
    flow_ir_wire_write_le32(crafted + 0U, FLOW_DATA_ENV_MAGIC);
    flow_ir_wire_write_le16(crafted + 4U, FLOW_DATA_ENV_VERSION);
    flow_ir_wire_write_le16(crafted + 6U, 0U);
    flow_ir_wire_write_le64(crafted + 8U, UINT64_C(0xABCD));
    flow_ir_wire_write_le64(crafted + 16U, UINT64_C(1700000000));
    flow_ir_wire_write_le32(crafted + 24U, UINT32_C(0x10000));
    flow_ir_wire_write_le32(crafted + 28U, UINT32_C(0x10001));
    flow_ir_wire_write_le32(crafted + 32U, UINT32_C(0x10000));
    flow_ir_wire_write_le32(crafted + 36U, flow_data_env_crc32(crafted + 40U, 0x10000U));
    const flow_data_env_hdr_t *out_hdr = NULL;
    const uint8_t *out_pay = NULL;
    if (flow_data_env_validate(crafted, crafted_len, UINT64_C(0xABCD), &out_hdr, &out_pay)) {
        free(crafted);
        fprintf(stderr, "overflow not rejected in validate\n");
        return 1;
    }
    free(crafted);

    /* 4. FLWA sparse arena pack/unpack roundtrip & tamper rejection */
    uint64_t in_cells[4][8];
    uint64_t out_cells[4][8];
    memset(in_cells, 0, sizeof(in_cells));
    in_cells[0][0] = UINT64_C(42);
    in_cells[2][5] = UINT64_C(0xCAFEBABEDEADBEEF);
    in_cells[3][7] = UINT64_C(0x12345678);

    uint8_t wire[512];
    size_t wlen = 0U;
    if (!flow_arena_pack_cells(in_cells, 4U, wire, sizeof(wire), &wlen)) {
        fprintf(stderr, "arena pack failed\n");
        return 1;
    }
    if (flow_ir_wire_read_le32(wire) != FLOW_ARENA_PACK_MAGIC) {
        fprintf(stderr, "arena pack missing FLWA magic\n");
        return 1;
    }
    uint32_t out_n = 0U;
    if (!flow_arena_unpack_cells(wire, wlen, out_cells, 4U, &out_n) || out_n != 4U ||
        memcmp(in_cells, out_cells, sizeof(in_cells)) != 0) {
        fprintf(stderr, "arena unpack mismatch\n");
        return 1;
    }
    wire[wlen - 1U] ^= UINT8_C(0x01);
    if (flow_arena_unpack_cells(wire, wlen, out_cells, 4U, &out_n)) {
        fprintf(stderr, "arena unpack accepted tampered FNV trailer\n");
        return 1;
    }

    /* 5. Compact rec4 encode/decode roundtrip & tamper rejection */
    flow_wire_rec4_t rec = {7U, 11U, 3U, 0U, {-123456789LL, 0LL, 42LL, 9999999999LL}, 0ULL};
    uint8_t rbuf[FLOW_WIRE_REC4_MAX_BYTES];
    size_t rlen = 0U;
    if (!flow_wire_rec4_encode(FLOW_DATA_ENV_MAGIC, 1U, &rec, rbuf, sizeof(rbuf), &rlen)) {
        fprintf(stderr, "rec4 encode failed\n");
        return 1;
    }
    flow_wire_rec4_t dec;
    memset(&dec, 0, sizeof(dec));
    if (!flow_wire_rec4_decode(FLOW_DATA_ENV_MAGIC, 1U, rbuf, rlen, &dec) ||
        dec.kind != rec.kind || dec.preset_id != rec.preset_id ||
        dec.invariants[0] != rec.invariants[0] || dec.invariants[3] != rec.invariants[3]) {
        fprintf(stderr, "rec4 decode mismatch\n");
        return 1;
    }
    rbuf[FLOW_WIRE_REC4_HEADER_BYTES] ^= UINT8_C(0x01);
    if (flow_wire_rec4_decode(FLOW_DATA_ENV_MAGIC, 1U, rbuf, rlen, &dec)) {
        fprintf(stderr, "rec4 decode accepted tampered bytes\n");
        return 1;
    }

    return 0;
}

int main(int argc, char **argv) {
    if (argc < 2) {
        return 2;
    }
    if (strcmp(argv[1], "crc") == 0) {
        return cmd_crc_check();
    }
    if (strcmp(argv[1], "validate") == 0) {
        return cmd_validate(argc, argv);
    }
    if (strcmp(argv[1], "emit") == 0) {
        return cmd_emit(argc, argv);
    }
    if (strcmp(argv[1], "torture") == 0) {
        return cmd_torture();
    }
    return 2;
}
"""


def _run_c(bin_path: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(bin_path), *args],
        text=True,
        capture_output=True,
        check=False,
    )


def _expect_py_reject(blob: bytes, expected_schema: int | None, label: str) -> None:
    try:
        flow_ingest.unpack_flow_envelope(blob, expected_schema_hash=expected_schema)
    except ValueError:
        return
    raise AssertionError(f"Python unpack_flow_envelope unexpectedly accepted: {label}")


def _expect_c_reject(bin_path: Path, tmp_file: Path, blob: bytes, expected_schema: int, label: str) -> None:
    tmp_file.write_bytes(blob)
    res = _run_c(bin_path, "validate", str(tmp_file), hex(expected_schema))
    if res.returncode == 0:
        raise AssertionError(f"C flow_data_env_validate unexpectedly accepted: {label}")


def _test_http_fetch_json() -> None:
    sample = {"ok": True, "series": [1, 2, 3], "wire": "FLWA"}
    raw_json = json.dumps(sample).encode("utf-8")
    gz_json = gzip.compress(raw_json)

    class _Handler(BaseHTTPRequestHandler):
        def do_GET(self) -> None:  # noqa: N802
            if self.path == "/gz":
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Encoding", "gzip")
                self.send_header("Content-Length", str(len(gz_json)))
                self.end_headers()
                self.wfile.write(gz_json)
            else:
                self.send_response(200)
                self.send_header("Content-Type", "application/json")
                self.send_header("Content-Length", str(len(raw_json)))
                self.end_headers()
                self.wfile.write(raw_json)

        def log_message(self, format: str, *args: object) -> None:
            return

    server = HTTPServer(("127.0.0.1", 0), _Handler)
    port = server.server_address[1]
    thread = threading.Thread(target=server.serve_forever, daemon=True)
    thread.start()
    try:
        plain = flow_ingest.http_fetch_json(f"http://127.0.0.1:{port}/plain", gzip_ok=False, timeout=5)
        assert plain == sample, f"plain fetch mismatch: {plain}"
        gz = flow_ingest.http_fetch_json(f"http://127.0.0.1:{port}/gz", gzip_ok=True, timeout=5)
        assert gz == sample, f"gzip fetch mismatch: {gz}"
    finally:
        server.shutdown()
        server.server_close()
        thread.join(timeout=2)


def main() -> int:
    assert flow_ingest.FLOW_DATA_ENV_MAGIC == 0x41574C46
    assert flow_ingest.FLOW_DATA_ENV_VERSION == 1
    assert flow_ingest.FLOW_DATA_ENV_HDR_FMT == "<IHHQQIIII"
    assert struct.calcsize(flow_ingest.FLOW_DATA_ENV_HDR_FMT) == 40

    cc = os.environ.get("CC", "clang")
    cxx = os.environ.get("CXX", "clang++")

    with tempfile.TemporaryDirectory(prefix="flow_oracle_") as tmp:
        tmp_dir = Path(tmp)
        c_src = tmp_dir / "oracle_harness.c"
        c_bin = tmp_dir / "oracle_harness"
        cpp_src = tmp_dir / "cpp20_probe.cpp"
        cpp_obj = tmp_dir / "cpp20_probe.o"

        c_src.write_text(ORACLE_C_SRC, encoding="utf-8")
        comp_c = subprocess.run(
            [
                cc,
                "-std=c17",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wundef",
                "-Werror",
                "-O2",
                f"-I{CORE_DIR}",
                f"-I{SDK_DIR}",
                str(c_src),
                "-o",
                str(c_bin),
            ],
            text=True,
            capture_output=True,
            check=False,
        )
        if comp_c.returncode != 0:
            raise RuntimeError(f"C17 oracle compile failed:\n{comp_c.stderr}")

        cpp_src.write_text(
            '#include "flow_data_envelope.h"\n'
            "int flow_env_cpp20_oracle_probe(void) {\n"
            "  flow_data_env_hdr_t h{};\n"
            "  const uint8_t p[4] = {1U, 2U, 3U, 4U};\n"
            "  return flow_data_env_init_hdr(&h, 1ULL, 2ULL, 4U, 1U, 4U, 0U, p) ? (int)sizeof(h) : 0;\n"
            "}\n",
            encoding="utf-8",
        )
        comp_cpp = subprocess.run(
            [
                cxx,
                "-std=c++20",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Werror",
                "-O2",
                f"-I{CORE_DIR}",
                f"-I{SDK_DIR}",
                "-c",
                str(cpp_src),
                "-o",
                str(cpp_obj),
            ],
            text=True,
            capture_output=True,
            check=False,
        )
        if comp_cpp.returncode != 0:
            raise RuntimeError(f"C++20 probe compile failed:\n{comp_cpp.stderr}")

        # 1. C CRC-32 & internal torture suite
        res_crc = _run_c(c_bin, "crc")
        if res_crc.returncode != 0:
            raise RuntimeError(f"C CRC check failed: {res_crc.stderr}")
        res_tor = _run_c(c_bin, "torture")
        if res_tor.returncode != 0:
            raise RuntimeError(f"C torture check failed: {res_tor.stderr}")

        # 2. Python -> C round-trips
        cases = [
            (0x9E3779B97F4A7C15, 1733134383, 16, 0, b"", 0),
            (0x0123456789ABCDEF, 1733134384, 24, 1, bytes((i * 17) & 0xFF for i in range(24)), 0x1234),
            (0xFEDCBA9876543210, 1733134385, 32, 17, bytes((i * 31 + 7) & 0xFF for i in range(32 * 17)), 7),
        ]
        probe_bin = tmp_dir / "probe.flwa"
        for idx, (schema_h, as_of, rsize, rcnt, payload, flags) in enumerate(cases):
            blob = flow_ingest.pack_flow_envelope(schema_h, as_of, rsize, rcnt, payload, flags=flags)
            hdr_py, pay_py = flow_ingest.unpack_flow_envelope(blob, expected_schema_hash=schema_h)
            assert pay_py == payload, f"Py roundtrip payload mismatch on case {idx}"
            assert hdr_py["crc32"] == (zlib.crc32(payload) & 0xFFFFFFFF)

            probe_bin.write_bytes(blob)
            res_val = _run_c(c_bin, "validate", str(probe_bin), hex(schema_h))
            if res_val.returncode != 0:
                raise RuntimeError(f"C validate failed on case {idx}: {res_val.stderr}")
            expected_line = (
                f"magic=0x{flow_ingest.FLOW_DATA_ENV_MAGIC:08x} "
                f"version={flow_ingest.FLOW_DATA_ENV_VERSION} "
                f"flags={flags} "
                f"schema=0x{schema_h:016x} "
                f"as_of={as_of} "
                f"rec_sz={rsize} "
                f"rec_cnt={rcnt} "
                f"pay_b={len(payload)} "
                f"crc=0x{hdr_py['crc32']:08x}"
            )
            assert res_val.stdout.strip() == expected_line, (
                f"C/Py header mismatch on case {idx}:\n  C:  {res_val.stdout.strip()}\n  Py: {expected_line}"
            )

            # Wildcard schema_hash = 0 in C
            res_wild = _run_c(c_bin, "validate", str(probe_bin), "0")
            assert res_wild.returncode == 0

        # 3. C -> Python round-trip
        c_out_bin = tmp_dir / "c_emit.flwa"
        c_schema = 0xCAFEBABE12345678
        c_as_of = 1733135000
        res_emit = _run_c(
            c_bin,
            "emit",
            str(c_out_bin),
            hex(c_schema),
            str(c_as_of),
            "16",
            "5",
            "9",
        )
        if res_emit.returncode != 0:
            raise RuntimeError(f"C emit failed: {res_emit.stderr}")
        c_blob = c_out_bin.read_bytes()
        hdr_c, pay_c = flow_ingest.unpack_flow_envelope(c_blob, expected_schema_hash=c_schema)
        assert hdr_c["magic"] == 0x41574C46
        assert hdr_c["version"] == 1
        assert hdr_c["flags"] == 9
        assert hdr_c["record_size"] == 16
        assert hdr_c["record_count"] == 5
        assert hdr_c["payload_bytes"] == 80
        assert pay_c == bytes(((i * 73 + 19) & 0xFF) for i in range(80))

        # 4. Negative / Tamper matrix (C & Python)
        neg_file = tmp_dir / "neg.flwa"
        # 4a. Bit-flip tamper across magic, version, schema_hash, framing, crc32, and payload
        for byte_off in range(len(c_blob)):
            if 6 <= byte_off < 8 or 16 <= byte_off < 24:
                continue  # flags & as_of_utc are unauthenticated metadata fields
            for bit in (0x01, 0x80):
                mut = bytearray(c_blob)
                mut[byte_off] ^= bit
                mut_bytes = bytes(mut)
                _expect_py_reject(mut_bytes, c_schema, f"py bitflip off={byte_off} bit={bit}")
                _expect_c_reject(c_bin, neg_file, mut_bytes, c_schema, f"c bitflip off={byte_off} bit={bit}")

        # 4b. Schema mismatch
        _expect_py_reject(c_blob, c_schema ^ 1, "py schema mismatch")
        _expect_c_reject(c_bin, neg_file, c_blob, c_schema ^ 1, "c schema mismatch")

        # 4c. Truncated & trailing-garbage buffers
        for trunc_len in (0, 1, 39, len(c_blob) - 1):
            _expect_py_reject(c_blob[:trunc_len], c_schema, f"py truncated len={trunc_len}")
            _expect_c_reject(c_bin, neg_file, c_blob[:trunc_len], c_schema, f"c truncated len={trunc_len}")
        _expect_py_reject(c_blob + b"\x00", c_schema, "py trailing byte")
        _expect_c_reject(c_bin, neg_file, c_blob + b"\x00", c_schema, "c trailing byte")

        # 4d. Bad magic & bad version
        bad_magic = bytearray(c_blob)
        struct.pack_into("<I", bad_magic, 0, 0x31524946)  # "FIR1"
        _expect_py_reject(bytes(bad_magic), c_schema, "py bad magic")
        _expect_c_reject(c_bin, neg_file, bytes(bad_magic), c_schema, "c bad magic")

        bad_ver = bytearray(c_blob)
        struct.pack_into("<H", bad_ver, 4, 2)
        _expect_py_reject(bytes(bad_ver), c_schema, "py bad version")
        _expect_c_reject(c_bin, neg_file, bytes(bad_ver), c_schema, "c bad version")

        # 4e. Length overflow rejection in Python
        try:
            flow_ingest.pack_flow_envelope(c_schema, c_as_of, 0x10000, 0x10001, b"\x00" * 0x10000)
            raise AssertionError("Python pack_flow_envelope allowed record_count*record_size overflow")
        except ValueError:
            pass

        overflow_pay = b"\x00" * 0x10000
        overflow_crc = zlib.crc32(overflow_pay) & 0xFFFFFFFF
        overflow_hdr = struct.pack(
            flow_ingest.FLOW_DATA_ENV_HDR_FMT,
            flow_ingest.FLOW_DATA_ENV_MAGIC,
            flow_ingest.FLOW_DATA_ENV_VERSION,
            0,
            c_schema,
            c_as_of,
            0x10000,
            0x10001,
            0x10000,
            overflow_crc,
        )
        _expect_py_reject(overflow_hdr + overflow_pay, c_schema, "py crafted 32-bit overflow")
        _expect_c_reject(c_bin, neg_file, overflow_hdr + overflow_pay, c_schema, "c crafted 32-bit overflow")

        # 5. Causal snapshot manifest verification
        snap_dir = tmp_dir / "snapshot_out"
        manifest = flow_ingest.write_causal_snapshot(
            snap_dir,
            "oracle_test",
            {"as_of_utc": c_as_of, "records": 5},
            c_blob,
            sources=["oracle_synthetic"],
            counts={"records": 5},
            extra_manifest={"schema_hash": f"0x{c_schema:016X}"},
        )
        assert manifest["wire_format"] == "FLWA"
        assert manifest["fetched_at"].endswith("Z")
        snap_json_bytes = (snap_dir / "oracle_test_snapshot.json").read_bytes()
        snap_bin_bytes = (snap_dir / "oracle_test_packed.bin").read_bytes()
        assert manifest["snapshot_sha256"] == hashlib.sha256(snap_json_bytes).hexdigest()
        assert manifest["packed_sha256"] == hashlib.sha256(snap_bin_bytes).hexdigest()
        assert json.loads((snap_dir / "MANIFEST.json").read_text(encoding="utf-8")) == manifest
        _, unpacked_pay = flow_ingest.unpack_flow_envelope(snap_bin_bytes, expected_schema_hash=c_schema)
        assert unpacked_pay == pay_c

        # 6. Local HTTP + gzip fetch verification
        _test_http_fetch_json()

    print("  [ORACLE] FLOW FLWA envelope + wire_pack + ingest SDK cross-checks PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
