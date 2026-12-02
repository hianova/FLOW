"""FLOW unified packed data-envelope ("FLWA") & pure-stdlib external ingest SDK."""

from __future__ import annotations

from datetime import datetime, timezone
import gzip
import hashlib
import json
from pathlib import Path
import struct
from typing import Any
from urllib.parse import urlsplit
import urllib.request
import zlib

FLOW_DATA_ENV_MAGIC: int = 0x41574C46  # "FLWA" (matches FLOW_ARENA_PACK_MAGIC)
FLOW_DATA_ENV_VERSION: int = 1
FLOW_DATA_ENV_HDR_FMT: str = "<IHHQQIIII"
FLOW_DATA_ENV_HDR_BYTES: int = struct.calcsize(FLOW_DATA_ENV_HDR_FMT)


def _check_uint(name: str, value: int, max_val: int) -> int:
    if isinstance(value, bool) or not isinstance(value, int):
        raise ValueError(f"{name} must be an integer")
    if value < 0 or value > max_val:
        raise ValueError(f"{name} out of range [0, {max_val}]: {value}")
    return value


def http_fetch_json(
    url: str,
    headers: dict[str, str] | None = None,
    gzip_ok: bool = True,
    timeout: float = 15,
) -> Any:
    """Fetch JSON over HTTP/HTTPS with optional gzip Content-Encoding handling."""
    if not isinstance(url, str):
        raise ValueError("url must be a string")
    parsed = urlsplit(url)
    if parsed.scheme not in ("https", "http") or not parsed.netloc:
        raise ValueError(f"unsupported or invalid HTTP URL: {url!r}")

    req_headers: dict[str, str] = {}
    if headers:
        for k, v in headers.items():
            req_headers[str(k)] = str(v)

    lower_keys = {k.lower() for k in req_headers}
    if "accept" not in lower_keys:
        req_headers["Accept"] = "application/json"
    if "user-agent" not in lower_keys:
        req_headers["User-Agent"] = "flow-ingest/1.0"
    if gzip_ok and "accept-encoding" not in lower_keys:
        req_headers["Accept-Encoding"] = "gzip"

    req = urllib.request.Request(url, headers=req_headers, method="GET")
    with urllib.request.urlopen(req, timeout=timeout) as resp:  # noqa: S310 (scheme validated above)
        raw = resp.read()
        content_enc = (resp.headers.get("Content-Encoding") or "").lower()
        if "gzip" in content_enc or (gzip_ok and raw[:2] == b"\x1f\x8b"):
            raw = gzip.decompress(raw)
    return json.loads(raw.decode("utf-8"))


def pack_flow_envelope(
    schema_hash: int,
    as_of_utc: int,
    record_size: int,
    record_count: int,
    payload_bytes: bytes | bytearray | memoryview,
    flags: int = 0,
) -> bytes:
    """Pack binary payload into a 40-byte FLWA data envelope with IEEE 802.3 CRC-32."""
    schema_h = _check_uint("schema_hash", schema_hash, 0xFFFFFFFFFFFFFFFF)
    as_of = _check_uint("as_of_utc", as_of_utc, 0xFFFFFFFFFFFFFFFF)
    rec_size = _check_uint("record_size", record_size, 0xFFFFFFFF)
    rec_count = _check_uint("record_count", record_count, 0xFFFFFFFF)
    hdr_flags = _check_uint("flags", flags, 0xFFFF)

    payload = bytes(payload_bytes)
    payload_len = len(payload)
    if payload_len > 0xFFFFFFFF:
        raise ValueError(f"payload_bytes exceeds uint32 max: {payload_len}")
    if rec_count * rec_size != payload_len:
        raise ValueError(
            f"record_count * record_size ({rec_count} * {rec_size}) != len(payload_bytes) ({payload_len})"
        )

    crc32 = zlib.crc32(payload) & 0xFFFFFFFF
    hdr = struct.pack(
        FLOW_DATA_ENV_HDR_FMT,
        FLOW_DATA_ENV_MAGIC,
        FLOW_DATA_ENV_VERSION,
        hdr_flags,
        schema_h,
        as_of,
        rec_size,
        rec_count,
        payload_len,
        crc32,
    )
    return hdr + payload


def unpack_flow_envelope(
    blob: bytes | bytearray | memoryview,
    expected_schema_hash: int | None = None,
) -> tuple[dict[str, int], bytes]:
    """Validate and unpack a 40-byte FLWA data envelope into (header_dict, payload_bytes)."""
    raw = memoryview(blob)
    if len(raw) < FLOW_DATA_ENV_HDR_BYTES:
        raise ValueError(
            f"truncated envelope: got {len(raw)} bytes, need at least {FLOW_DATA_ENV_HDR_BYTES}"
        )

    (
        magic,
        version,
        flags,
        schema_hash,
        as_of_utc,
        record_size,
        record_count,
        payload_bytes,
        crc32,
    ) = struct.unpack_from(FLOW_DATA_ENV_HDR_FMT, raw, 0)

    if magic != FLOW_DATA_ENV_MAGIC:
        raise ValueError(f"bad envelope magic: 0x{magic:08X} != 0x{FLOW_DATA_ENV_MAGIC:08X}")
    if version != FLOW_DATA_ENV_VERSION:
        raise ValueError(f"unsupported envelope version: {version} != {FLOW_DATA_ENV_VERSION}")
    if expected_schema_hash is not None and schema_hash != expected_schema_hash:
        raise ValueError(
            f"schema_hash mismatch: 0x{schema_hash:016X} != 0x{expected_schema_hash:016X}"
        )
    if record_count * record_size != payload_bytes:
        raise ValueError(
            f"length overflow/mismatch: {record_count} * {record_size} != {payload_bytes}"
        )
    if len(raw) - FLOW_DATA_ENV_HDR_BYTES != payload_bytes:
        raise ValueError(
            f"envelope size mismatch: total={len(raw)}, expected={FLOW_DATA_ENV_HDR_BYTES + payload_bytes}"
        )

    payload = bytes(raw[FLOW_DATA_ENV_HDR_BYTES:])
    actual_crc = zlib.crc32(payload) & 0xFFFFFFFF
    if actual_crc != crc32:
        raise ValueError(f"CRC-32 mismatch: got 0x{actual_crc:08X}, expected 0x{crc32:08X}")

    hdr_dict = {
        "magic": magic,
        "version": version,
        "flags": flags,
        "schema_hash": schema_hash,
        "as_of_utc": as_of_utc,
        "record_size": record_size,
        "record_count": record_count,
        "payload_bytes": payload_bytes,
        "crc32": crc32,
    }
    return hdr_dict, payload


def write_causal_snapshot(
    data_dir: str | Path,
    name: str,
    snapshot_obj: Any,
    envelope_bytes: bytes | bytearray | memoryview,
    sources: Any,
    counts: Any,
    extra_manifest: dict[str, Any] | None = None,
) -> dict[str, Any]:
    """Write <name>_snapshot.json, <name>_packed.bin, and causal MANIFEST.json."""
    if not isinstance(name, str) or not name or "/" in name or "\\" in name or ".." in name:
        raise ValueError(f"invalid snapshot name: {name!r}")

    out_dir = Path(data_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    snapshot_file = f"{name}_snapshot.json"
    packed_file = f"{name}_packed.bin"

    json_bytes = (json.dumps(snapshot_obj, indent=2, sort_keys=True) + "\n").encode("utf-8")
    bin_bytes = bytes(envelope_bytes)

    (out_dir / snapshot_file).write_bytes(json_bytes)
    (out_dir / packed_file).write_bytes(bin_bytes)

    manifest: dict[str, Any] = {}
    if extra_manifest is not None:
        if not isinstance(extra_manifest, dict):
            raise ValueError("extra_manifest must be a dict when provided")
        manifest.update(extra_manifest)

    manifest.update(
        {
            "fetched_at": datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
            "name": name,
            "wire_format": "FLWA",
            "wire_magic": f"0x{FLOW_DATA_ENV_MAGIC:08X}",
            "wire_version": FLOW_DATA_ENV_VERSION,
            "snapshot_file": snapshot_file,
            "snapshot_sha256": hashlib.sha256(json_bytes).hexdigest(),
            "snapshot_bytes": len(json_bytes),
            "packed_file": packed_file,
            "packed_sha256": hashlib.sha256(bin_bytes).hexdigest(),
            "packed_bytes": len(bin_bytes),
            "sources": sources,
            "counts": counts,
        }
    )

    manifest_bytes = (json.dumps(manifest, indent=2, sort_keys=True) + "\n").encode("utf-8")
    (out_dir / "MANIFEST.json").write_bytes(manifest_bytes)
    return manifest
