#!/usr/bin/env python3
"""
Independent Reference Oracle & Torture Suite for nature/Core.

Independently implements:
1. Pillar 1: Belnap B4 bilattice laws & Hohfeld Klein-V4 involution algebra.
2. Pillar 2: Cech Z4/V4 1-cochain holonomy & simplicial boundary nilpotence (d1 * d2 = 0).
3. Pillar 3: Quotient DAG passthrough collapse, 6-bit lifecycle mask preservation,
   FLWA 40B/16B encoding (zlib.crc32), and SHA-256 digest (hashlib.sha256).
4. Pillar 4: Double-entry WAL fee quote, commit, compensating rollback, conservation,
   and SHA-256 hash-chain verification.

Cross-checks bit-exact agreement against build/core_cli (--json).
"""

from __future__ import annotations

import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import zlib

ROOT = Path(__file__).resolve().parent.parent
CLI_BIN = ROOT / "build" / "core_cli"

CORE_FLWA_MAGIC = 0x41574C46
CORE_FLWA_VERSION = 1
CORE_DAG_WIRE_SCHEMA_HASH = 0x434F524531444147
CORE_DAG_WIRE_TAG = 0x31474443
CORE_WAL_GENESIS_HASH = 0x434F524557414C31


def fail(msg: str) -> None:
    raise RuntimeError(f"ORACLE_FAIL: {msg}")


def check(cond: bool, msg: str) -> None:
    if not cond:
        fail(msg)


def _splitmix64(x: int) -> int:
    x = (x + 0x9E3779B97F4A7C15) & 0xFFFFFFFFFFFFFFFF
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & 0xFFFFFFFFFFFFFFFF
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & 0xFFFFFFFFFFFFFFFF
    return (x ^ (x >> 31)) & 0xFFFFFFFFFFFFFFFF


def _fnv_mix(h: int, val: int) -> int:
    h ^= _splitmix64(val & 0xFFFFFFFFFFFFFFFF)
    return (h * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF


def run_cli_json(subcmd: str) -> dict:
    proc = subprocess.run(
        [str(CLI_BIN), subcmd, "--json"],
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        check=False,
    )
    check(proc.returncode == 0, f"core_cli {subcmd} --json exited {proc.returncode}: {proc.stderr}")
    try:
        data = json.loads(proc.stdout.strip())
    except json.JSONDecodeError as exc:
        fail(f"invalid JSON from core_cli {subcmd}: {exc}")
        raise
    check(data.get("status") == "PASS", f"core_cli {subcmd} status != PASS: {data}")
    return data


def verify_pillar1_pillar2_algebra() -> None:
    # Belnap B4 truth/knowledge lattice + Hohfeld Klein-V4 algebraic laws
    b4 = (0, 1, 2, 3)

    def tmeet(a: int, b: int) -> int:
        return ((a & b) & 2) | ((a | b) & 1)

    def tjoin(a: int, b: int) -> int:
        return ((a | b) & 2) | ((a & b) & 1)

    def neg(a: int) -> int:
        return ((a & 1) << 1) | ((a & 2) >> 1)

    for a in b4:
        check(neg(neg(a)) == a, "B4 neg involution failed")
        for b in b4:
            check(tmeet(a, b) == tmeet(b, a), "B4 tmeet commutativity failed")
            check(tjoin(a, b) == tjoin(b, a), "B4 tjoin commutativity failed")
            check(neg(tmeet(a, b)) == tjoin(neg(a), neg(b)), "B4 De Morgan failed")

    # Hohfeld Klein-V4
    for r in range(8):
        corr = r ^ 1
        opp = r ^ 2
        dual = r ^ 3
        check((corr ^ 1) == r and (opp ^ 2) == r and (dual ^ 3) == r, "Hohfeld involution failed")
        check((corr ^ 2) == dual, "Hohfeld Klein-V4 composition failed")

    # Z4 & V4 coboundary gauge invariance
    z4_cob = 0
    v4_cob = 0
    for phi0 in range(4):
        for phi1 in range(4):
            for phi2 in range(4):
                e01 = (phi1 - phi0) & 3
                e12 = (phi2 - phi1) & 3
                e02 = (phi2 - phi0) & 3
                if ((e01 + e12 - e02) & 3) == 0:
                    z4_cob += 1
                v01 = phi0 ^ phi1
                v12 = phi1 ^ phi2
                v02 = phi0 ^ phi2
                if (v01 ^ v12 ^ v02) == 0:
                    v4_cob += 1
    check(z4_cob == 64 and v4_cob == 64, "Coboundary gauge invariance failed")

    # Simplicial boundary d1 * d2 == 0
    d1 = [[-1, 0, -1], [1, -1, 0], [0, 1, 1]]
    d2 = [1, 1, -1]
    for r in range(3):
        dot = sum(d1[r][c] * d2[c] for c in range(3))
        check(dot == 0, f"Simplicial d1*d2 row {r} != 0: {dot}")


def oracle_dag_quotient_and_flwa(nodes: list[dict], edges: list[dict], as_of_utc: int) -> tuple[dict, bytes]:
    n = len(nodes)
    active = [True] * n
    node_lc = [nd["lc"] & 0x3F for nd in nodes]
    work_edges = [{"src": e["src"], "dst": e["dst"], "kind": e["kind"], "w": e["w"], "active": True} for e in edges]

    collapsed = 0
    changed = True
    while changed:
        changed = False
        for v in range(n):
            if not active[v]:
                continue
            nd = nodes[v]
            cand = (nd["pt"] != 0) or (nd["kind"] == 2 and node_lc[v] == 0 and nd["info"] <= (64 << 12))
            if not cand or nd["uf"] != 0:
                continue
            ins = [idx for idx, ed in enumerate(work_edges) if ed["active"] and ed["dst"] == v]
            outs = [idx for idx, ed in enumerate(work_edges) if ed["active"] and ed["src"] == v]
            if len(ins) != 1 or len(outs) != 1:
                continue
            in_ed = work_edges[ins[0]]
            out_ed = work_edges[outs[0]]
            if in_ed["kind"] != 0 or out_ed["kind"] != 0:
                continue
            u, w = in_ed["src"], out_ed["dst"]
            if u == w:
                continue
            node_lc[w] = (node_lc[w] | node_lc[v]) & 0x3F
            active[v] = False
            out_ed["active"] = False
            has_uw = any(ed["active"] and ed["src"] == u and ed["dst"] == w and ed["kind"] == 0 for ed in work_edges)
            if has_uw:
                in_ed["active"] = False
            else:
                in_ed["dst"] = w
            collapsed += 1
            changed = True
            break

    remap = {}
    q_nodes = []
    for i in range(n):
        if active[i]:
            nid = len(q_nodes)
            remap[i] = nid
            q_nodes.append({
                "id": nid,
                "kind": nodes[i]["kind"],
                "lc": node_lc[i],
                "uf": nodes[i]["uf"],
                "pt": nodes[i]["pt"],
                "info": nodes[i]["info"],
                "sig": nodes[i]["sig"],
            })

    q_edges = []
    for ed in work_edges:
        if ed["active"]:
            q_edges.append({
                "src": remap[ed["src"]],
                "dst": remap[ed["dst"]],
                "kind": ed["kind"],
                "w": ed["w"],
            })

    # Topological sort on q_nodes/q_edges
    qn = len(q_nodes)
    indeg = [0] * qn
    for ed in q_edges:
        indeg[ed["dst"]] += 1
    visited = [False] * qn
    topo: list[int] = []
    while len(topo) < qn:
        progressed = False
        for i in range(qn):
            if not visited[i] and indeg[i] == 0:
                visited[i] = True
                topo.append(i)
                for ed in q_edges:
                    if ed["src"] == i:
                        indeg[ed["dst"]] -= 1
                progressed = True
                break
        check(progressed, "Quotient DAG cycle detected")

    canon = [0] * qn
    for v in reversed(topo):
        csigs = [(canon[ed["dst"]], ed["kind"]) for ed in q_edges if ed["src"] == v]
        csigs.sort()
        nd = q_nodes[v]
        h = 0xCBF29CE484222325
        h = _fnv_mix(h, ((nd["kind"] & 0xFF) << 40) | ((nd["lc"] & 0x3F) << 32) | (nd["sig"] & 0xFFFFFFFF))
        h = _fnv_mix(h, len(csigs))
        for ch, k in csigs:
            h = _fnv_mix(h, ch ^ ((k & 0xFF) << 56))
        canon[v] = h

    lc_mask = 0
    for nd in q_nodes:
        lc_mask |= nd["lc"] & 0x3F
    lc_count = lc_mask.bit_count()

    acc = 0xCBF29CE484222325
    for v in topo:
        acc = _fnv_mix(acc, canon[v])
    acc = _fnv_mix(acc, (qn << 32) | (len(q_edges) << 16) | lc_mask)

    # Encode FLWA 40B header + 16B records
    rec_cnt = 1 + qn + len(q_edges)
    chunks = [struct.pack("<IIII", CORE_DAG_WIRE_TAG, qn, len(q_edges), 0)]
    for nd in q_nodes:
        chunks.append(struct.pack("<IBBBBII", nd["id"], nd["kind"], nd["lc"], nd["uf"], nd["pt"], nd["info"], nd["sig"]))
    for ed in q_edges:
        chunks.append(struct.pack("<IIII", ed["src"], ed["dst"], ed["kind"], ed["w"]))
    payload = b"".join(chunks)
    crc = zlib.crc32(payload) & 0xFFFFFFFF
    hdr = struct.pack(
        "<IHHQQIIII",
        CORE_FLWA_MAGIC,
        CORE_FLWA_VERSION,
        0,
        CORE_DAG_WIRE_SCHEMA_HASH,
        as_of_utc,
        16,
        rec_cnt,
        len(payload),
        crc,
    )
    report = {
        "raw_nodes": n,
        "raw_edges": len(edges),
        "quotient_nodes": qn,
        "quotient_edges": len(q_edges),
        "passthrough_collapsed": collapsed,
        "lifecycle_mask": lc_mask,
        "lifecycle_count": lc_count,
        "merkle_hash": acc,
    }
    return report, hdr + payload


def verify_dag_demo_oracle() -> None:
    nodes = [
        {"kind": 0, "lc": 0x01, "uf": 1, "pt": 0, "info": 4096, "sig": 0x1001},
        {"kind": 2, "lc": 0x00, "uf": 0, "pt": 1, "info": 1024, "sig": 0x1002},
        {"kind": 1, "lc": 0x02, "uf": 0, "pt": 0, "info": 8192, "sig": 0x1003},
        {"kind": 2, "lc": 0x00, "uf": 0, "pt": 1, "info": 1024, "sig": 0x1004},
        {"kind": 6, "lc": 0x04, "uf": 0, "pt": 0, "info": 4096, "sig": 0x1005},
        {"kind": 4, "lc": 0x18, "uf": 0, "pt": 0, "info": 12288, "sig": 0x1006},
        {"kind": 2, "lc": 0x00, "uf": 0, "pt": 1, "info": 512, "sig": 0x1007},
        {"kind": 5, "lc": 0x20, "uf": 0, "pt": 0, "info": 8192, "sig": 0x1008},
        {"kind": 7, "lc": 0x00, "uf": 1, "pt": 0, "info": 4096, "sig": 0x1009},
    ]
    edges = [
        {"src": 0, "dst": 1, "kind": 0, "w": 4096},
        {"src": 1, "dst": 2, "kind": 0, "w": 4096},
        {"src": 2, "dst": 3, "kind": 0, "w": 4096},
        {"src": 3, "dst": 4, "kind": 0, "w": 4096},
        {"src": 2, "dst": 5, "kind": 2, "w": 2048},
        {"src": 4, "dst": 6, "kind": 0, "w": 4096},
        {"src": 6, "dst": 7, "kind": 0, "w": 4096},
        {"src": 5, "dst": 7, "kind": 4, "w": 2048},
        {"src": 7, "dst": 8, "kind": 0, "w": 4096},
    ]
    rep, wire = oracle_dag_quotient_and_flwa(nodes, edges, 1760000000)
    sha_prefix = hashlib.sha256(wire).hexdigest()[:8]

    cli = run_cli_json("dag-demo")
    check(cli["raw_nodes"] == rep["raw_nodes"], "raw_nodes mismatch")
    check(cli["raw_edges"] == rep["raw_edges"], "raw_edges mismatch")
    check(cli["quotient_nodes"] == rep["quotient_nodes"], "quotient_nodes mismatch")
    check(cli["quotient_edges"] == rep["quotient_edges"], "quotient_edges mismatch")
    check(cli["passthrough_collapsed"] == rep["passthrough_collapsed"], "collapsed mismatch")
    check(cli["lifecycle_mask"] == rep["lifecycle_mask"], "lifecycle_mask mismatch")
    check(cli["lifecycle_count"] == rep["lifecycle_count"], "lifecycle_count mismatch")
    check(cli["wire_bytes"] == len(wire), "wire_bytes mismatch")
    check(cli["merkle_hash"] == f"0x{rep['merkle_hash']:016x}", "merkle_hash mismatch")
    check(cli["sha256_prefix"] == sha_prefix, f"sha256_prefix mismatch: {cli['sha256_prefix']} != {sha_prefix}")


def _wal_entry_hash(seq: int, tx_id: int, op: int, target_seq: int,
                    from_acct: int, to_acct: int, fee_acct: int,
                    net_amount: int, fee_amount: int, prev_hash: int) -> int:
    raw = struct.pack(
        "<QQIIIIIQQQ",
        seq, tx_id, op, target_seq, from_acct, to_acct, fee_acct,
        net_amount, fee_amount, prev_hash,
    )
    digest = hashlib.sha256(raw).digest()
    return struct.unpack("<Q", digest[:8])[0]


def verify_wal_demo_oracle() -> None:
    balances = [100000, 50000, 25000, 0]
    total_supply = sum(balances)
    last_hash = CORE_WAL_GENESIS_HASH

    # tx1: 0 -> 1, fee -> 3, bps = 250, amount = 10000, nonce = 101
    fee1 = (10000 * 250) // 10000
    net1 = 10000 - fee1
    balances[0] -= 10000
    balances[1] += net1
    balances[3] += fee1
    last_hash = _wal_entry_hash(1, 101, 1, 0, 0, 1, 3, net1, fee1, last_hash)

    # tx2: 1 -> 2, fee -> 3, bps = 100, amount = 5000, nonce = 102
    fee2 = (5000 * 100) // 10000
    net2 = 5000 - fee2
    balances[1] -= 5000
    balances[2] += net2
    balances[3] += fee2
    last_hash = _wal_entry_hash(2, 102, 1, 0, 1, 2, 3, net2, fee2, last_hash)

    # rollback tx1 (seq=1) at seq=3
    balances[1] -= net1
    balances[3] -= fee1
    balances[0] += (net1 + fee1)
    last_hash = _wal_entry_hash(3, 101, 2, 1, 0, 1, 3, net1, fee1, last_hash)

    check(sum(balances) == total_supply, "Oracle WAL conservation invariant failed")

    cli = run_cli_json("wal-demo")
    check(cli["total_supply"] == total_supply, "wal-demo total_supply mismatch")
    check(cli["observed_sum"] == total_supply, "wal-demo observed_sum mismatch")
    check(cli["entries"] == 3, "wal-demo entries mismatch")
    check(cli["rollback_seq"] == 3, "wal-demo rollback_seq mismatch")
    check(cli["balances"] == balances, f"wal-demo balances mismatch: {cli['balances']} != {balances}")
    check(cli["last_hash"] == f"0x{last_hash:016x}", "wal-demo last_hash mismatch")
    check(cli["recovery"] == "OK", "wal-demo recovery != OK")


def verify_cli_selftest_bench_and_torture() -> None:
    st = run_cli_json("selftest")
    check(st.get("pillars") == 4 and st.get("checks") == 10, f"unexpected selftest output: {st}")

    bn = run_cli_json("bench")
    check(float(bn["sha256_10k_ms"]) > 0.0 and float(bn["wal_commit_2k_ms"]) > 0.0, "bench timing invalid")

    # Negative CLI torture checks
    bad = subprocess.run([str(CLI_BIN), "nonexistent-cmd"], cwd=str(ROOT), capture_output=True, text=True, check=False)
    check(bad.returncode != 0, "unknown subcommand must fail non-zero")

    hlp = subprocess.run([str(CLI_BIN), "--help"], cwd=str(ROOT), capture_output=True, text=True, check=False)
    check(hlp.returncode == 0, "--help must exit 0")


def main() -> int:
    check(CLI_BIN.exists(), f"Missing CLI binary: {CLI_BIN}")
    verify_pillar1_pillar2_algebra()
    verify_dag_demo_oracle()
    verify_wal_demo_oracle()
    verify_cli_selftest_bench_and_torture()
    print("[verify_core_oracle] PASS (Pillar 1-4 algebra, FLWA/SHA-256 DAG oracle, WAL hash-chain oracle, CLI torture OK)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
