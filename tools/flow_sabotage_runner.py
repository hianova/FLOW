#!/usr/bin/env python3
"""
FLOW Shared C17 Single-Fault Sabotage Suite Runner
==================================================
Executes parallel source-level single-fault mutation campaigns against Ring-0
freestanding C17 kernels + host self-test binaries. Shared across domain repos
(INFO, MATH, NODE, PHY, SOUND, UNIFY) via `FLOW_DIR/tools/flow_sabotage_runner.py`.
"""

from __future__ import annotations

import argparse
import concurrent.futures
import os
import subprocess
import sys
import tempfile
import time
from dataclasses import dataclass
from pathlib import Path
from typing import Sequence


@dataclass(frozen=True)
class FlowMutant:
    name: str
    category: str
    target: str
    replacement: str
    relpath: str | None = None
    reason: str = ""


Mutant = FlowMutant


def resolve_flow_dir(repo_root: Path | None = None) -> Path:
    env_dir = os.environ.get("FLOW_DIR")
    if env_dir:
        return Path(env_dir).resolve()
    here_flow = Path(__file__).resolve().parents[1]
    if (here_flow / "core").is_dir() and (here_flow / "sdk").is_dir():
        return here_flow
    if repo_root is not None:
        return (repo_root.parent / "FLOW").resolve()
    return here_flow


def resolve_llvm_cc() -> str:
    cc = os.environ.get("CC", "clang")
    if not Path(cc).exists() and Path("/opt/homebrew/opt/llvm/bin/clang").exists():
        return "/opt/homebrew/opt/llvm/bin/clang"
    return cc


def coerce_mutants(mutants: Sequence[FlowMutant | dict[str, str] | Sequence[str]]) -> list[FlowMutant]:
    out: list[FlowMutant] = []
    for item in mutants:
        if isinstance(item, FlowMutant):
            out.append(item)
        elif isinstance(item, dict):
            out.append(FlowMutant(**item))
        else:
            out.append(FlowMutant(*item))
    return out


def validate_mutants(
    mutants: Sequence[FlowMutant | dict[str, str] | Sequence[str]],
    *,
    expected_total: int | None = None,
    expected_per_category: int | None = None,
) -> dict[str, int]:
    norm = coerce_mutants(mutants)
    cat_counts: dict[str, int] = {}
    for m in norm:
        cat_counts[m.category] = cat_counts.get(m.category, 0) + 1
    if expected_total is not None and len(norm) != expected_total:
        raise AssertionError(f"Expected {expected_total} mutants, got {len(norm)}")
    if expected_per_category is not None:
        bad = {k: v for k, v in cat_counts.items() if v != expected_per_category}
        if bad:
            raise AssertionError(
                f"Expected {expected_per_category} mutants per category, mismatched: {bad}"
            )
    return cat_counts


def _run_one_mutant(
    mutant: FlowMutant,
    ring0_src: str,
    cli_path: Path,
    repo_root: Path,
    flow_core: Path,
    flow_sdk: Path,
    cc: str,
    extra_ring0_flags: Sequence[str],
    extra_cli_flags: Sequence[str],
    selftest_args: Sequence[str],
    prefix: str,
    timeout: int = 15,
) -> tuple[FlowMutant, int, int, int, str]:
    count = ring0_src.count(mutant.target)
    if count != 1:
        return (mutant, count, -1, -1, f"target match count={count}, expected 1")

    mutated = ring0_src.replace(mutant.target, mutant.replacement, 1)
    with tempfile.TemporaryDirectory(prefix=prefix) as td:
        tmp_dir = Path(td)
        mut_c = tmp_dir / f"{mutant.name}.c"
        mut_o = tmp_dir / f"{mutant.name}.o"
        exe_path = tmp_dir / f"{mutant.name}.bin"
        mut_c.write_text(mutated, encoding="utf-8")

        c1 = subprocess.run(
            [
                cc,
                "-std=c17",
                "-O2",
                "-ffreestanding",
                "-nostdlib",
                "-fno-builtin",
                "-fno-stack-protector",
                "-fno-jump-tables",
                "-mgeneral-regs-only",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wconversion",
                "-Wundef",
                "-Wmissing-prototypes",
                "-Werror",
                "-I",
                str(repo_root / "include"),
                "-I",
                str(repo_root / "build"),
                "-isystem",
                str(flow_core),
                "-isystem",
                str(flow_sdk),
                *extra_ring0_flags,
                "-c",
                str(mut_c),
                "-o",
                str(mut_o),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        if c1.returncode != 0:
            return (mutant, count, c1.returncode, -1, f"ring0 compile failed:\n{c1.stderr.strip()}")

        c2 = subprocess.run(
            [
                cc,
                "-std=c17",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wconversion",
                "-Wundef",
                "-Wmissing-prototypes",
                "-Werror",
                "-I",
                str(repo_root / "include"),
                "-I",
                str(repo_root / "build"),
                "-isystem",
                str(flow_core),
                "-isystem",
                str(flow_sdk),
                *extra_cli_flags,
                str(cli_path),
                str(mut_o),
                "-o",
                str(exe_path),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        if c2.returncode != 0:
            return (mutant, count, c2.returncode, -1, f"cli link failed:\n{c2.stderr.strip()}")

        try:
            run = subprocess.run(
                [str(exe_path), *selftest_args],
                capture_output=True,
                text=True,
                timeout=timeout,
                check=False,
            )
            detail = (run.stdout or run.stderr).strip()
            return (mutant, count, 0, run.returncode, detail)
        except subprocess.TimeoutExpired:
            return (mutant, count, 0, -9, f"timeout>{timeout}s (killed)")


def run_sabotage_suite(
    ring0_path: Path,
    cli_path: Path,
    schema_hdr: Path,
    mutants: Sequence[FlowMutant],
    repo_root: Path,
    extra_ring0_flags: Sequence[str] = (),
    extra_cli_flags: Sequence[str] = (),
    selftest_args: Sequence[str] = ("selftest",),
    prefix: str = "flow_mut_",
    timeout: int = 15,
    jobs: int | None = None,
) -> int:
    flow_dir = resolve_flow_dir(repo_root)
    flow_core = flow_dir / "core"
    flow_sdk = flow_dir / "sdk"
    cc = resolve_llvm_cc()

    if not schema_hdr.is_file():
        print(f"ERROR: missing {schema_hdr}; run `make all` first.", file=sys.stderr)
        return 1

    ring0_src = ring0_path.read_text(encoding="utf-8")
    t0 = time.monotonic()

    with tempfile.TemporaryDirectory(prefix=f"{prefix}base_") as td:
        tmp_dir = Path(td)
        base_obj = tmp_dir / "base_ring0.o"
        base_exe = tmp_dir / "base.bin"
        b1 = subprocess.run(
            [
                cc,
                "-std=c17",
                "-O2",
                "-ffreestanding",
                "-nostdlib",
                "-fno-builtin",
                "-fno-stack-protector",
                "-fno-jump-tables",
                "-mgeneral-regs-only",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wconversion",
                "-Wundef",
                "-Wmissing-prototypes",
                "-Werror",
                "-I",
                str(repo_root / "include"),
                "-I",
                str(repo_root / "build"),
                "-isystem",
                str(flow_core),
                "-isystem",
                str(flow_sdk),
                *extra_ring0_flags,
                "-c",
                str(ring0_path),
                "-o",
                str(base_obj),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        assert b1.returncode == 0, f"Baseline ring0 compile failed:\n{b1.stderr}"
        b2 = subprocess.run(
            [
                cc,
                "-std=c17",
                "-O2",
                "-Wall",
                "-Wextra",
                "-Wpedantic",
                "-Wconversion",
                "-Wundef",
                "-Wmissing-prototypes",
                "-Werror",
                "-I",
                str(repo_root / "include"),
                "-I",
                str(repo_root / "build"),
                "-isystem",
                str(flow_core),
                "-isystem",
                str(flow_sdk),
                *extra_cli_flags,
                str(cli_path),
                str(base_obj),
                "-o",
                str(base_exe),
            ],
            capture_output=True,
            text=True,
            check=False,
        )
        assert b2.returncode == 0, f"Baseline CLI build failed:\n{b2.stderr}"
        br = subprocess.run(
            [str(base_exe), *selftest_args], capture_output=True, text=True, check=False
        )
        assert br.returncode == 0, f"Baseline selftest failed:\n{br.stdout}\n{br.stderr}"

    workers = jobs if (jobs is not None and jobs > 0) else min(8, max(1, (os.cpu_count() or 4)))
    results: list[tuple[FlowMutant, int, int, int, str]] = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as ex:
        futs = [
            ex.submit(
                _run_one_mutant,
                m,
                ring0_src,
                cli_path,
                repo_root,
                flow_core,
                flow_sdk,
                cc,
                extra_ring0_flags,
                extra_cli_flags,
                selftest_args,
                prefix,
                timeout,
            )
            for m in mutants
        ]
        for f in futs:
            results.append(f.result())

    killed = 0
    bad = 0
    cat_counts: dict[str, list[int]] = {}
    for m, count, comp_rc, run_rc, detail in results:
        cat_counts.setdefault(m.category, [0, 0])
        cat_counts[m.category][1] += 1
        if count == 1 and comp_rc == 0 and run_rc != 0:
            killed += 1
            cat_counts[m.category][0] += 1
            print(f"  [KILLED] {m.category:22s} | {m.name:34s} (rc={run_rc})")
        else:
            bad += 1
            print(
                f"  [SURVIVED/ERR] {m.category:22s} | {m.name:34s} "
                f"(count={count} cc={comp_rc} rc={run_rc})\n    {detail}"
            )

    dt = time.monotonic() - t0
    pct = (100.0 * killed / len(mutants)) if mutants else 0.0
    print("  --- Category Summary ---")
    for cat, (k, tot) in cat_counts.items():
        print(f"    {cat:22s}: {k}/{tot}")
    print(f"  [SABOTAGE-GATE] killed={killed}/{len(mutants)} ({pct:.1f}%) in {dt:.2f}s")
    return 0 if (bad == 0 and killed == len(mutants)) else 1


def run_multifile_sabotage_suite(
    repo_root: Path,
    ring0_rel: str,
    cli_rel: str,
    extra_header_rels: Sequence[str],
    mutants: Sequence[FlowMutant],
    selftest_args: Sequence[str] = ("selftest", "--fail-fast"),
    timeout: int = 15,
    prefix: str = "flow_sab_",
    ring0_include_sdk: bool = False,
    extra_ring0_flags: Sequence[str] = (),
    extra_cli_flags: Sequence[str] = (),
    jobs: int | None = None,
) -> int:
    flow_dir = resolve_flow_dir(repo_root)
    flow_core = flow_dir / "core"
    flow_sdk = flow_dir / "sdk"
    build_dir = repo_root / "build"
    cc = resolve_llvm_cc()

    tracked_rels = [ring0_rel, cli_rel, *extra_header_rels]
    sources: dict[str, str] = {
        rel: (repo_root / rel).read_text(encoding="utf-8") for rel in tracked_rels
    }
    for m in mutants:
        if not m.relpath or m.relpath not in sources:
            raise AssertionError(f"Mutant {m.name}: unknown relpath {m.relpath!r}")
        cnt = sources[m.relpath].count(m.target)
        assert cnt == 1, f"Mutant {m.name}: expected 1 match in {m.relpath}, found {cnt}"

    ring0_incs = [f"-I{repo_root / 'include'}", f"-I{build_dir}", f"-I{flow_core}"]
    if ring0_include_sdk:
        ring0_incs.append(f"-I{flow_sdk}")

    base_ring0_flags = [
        cc,
        "-std=c17",
        "-O2",
        "-ffreestanding",
        "-nostdlib",
        "-fno-builtin",
        "-fno-stack-protector",
        "-fno-jump-tables",
        "-mgeneral-regs-only",
        "-Wall",
        "-Wextra",
        "-Werror",
        *ring0_incs,
        *extra_ring0_flags,
    ]
    base_cli_flags = [
        cc,
        "-std=c17",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        *extra_cli_flags,
    ]
    cli_tail_incs = [
        f"-I{repo_root / 'include'}",
        f"-I{build_dir}",
        f"-I{flow_core}",
        f"-I{flow_sdk}",
    ]

    with tempfile.TemporaryDirectory(prefix=prefix) as td:
        tmp_path = Path(td)
        clean_ring0_c = tmp_path / Path(ring0_rel).name
        clean_cli_c = tmp_path / Path(cli_rel).name
        clean_ring0_o = tmp_path / "clean_ring0.o"
        clean_cli_o = tmp_path / "clean_cli.o"
        clean_ring0_c.write_text(sources[ring0_rel], encoding="utf-8")
        clean_cli_c.write_text(sources[cli_rel], encoding="utf-8")
        for hrel in extra_header_rels:
            (tmp_path / Path(hrel).name).write_text(sources[hrel], encoding="utf-8")

        subprocess.run(
            [*base_ring0_flags, "-c", str(clean_ring0_c), "-o", str(clean_ring0_o)],
            capture_output=True,
            text=True,
            check=True,
        )
        subprocess.run(
            [
                *base_cli_flags,
                f"-I{tmp_path}",
                *cli_tail_incs,
                "-c",
                str(clean_cli_c),
                "-o",
                str(clean_cli_o),
            ],
            capture_output=True,
            text=True,
            check=True,
        )

        def _eval(m: FlowMutant) -> str:
            mdir = tmp_path / m.name
            mdir.mkdir(parents=True, exist_ok=True)
            bin_p = mdir / "mut_bin"
            assert m.relpath is not None
            mutated = sources[m.relpath].replace(m.target, m.replacement, 1)

            if m.relpath == ring0_rel:
                r0_c = mdir / Path(ring0_rel).name
                r0_o = mdir / "ring0.o"
                r0_c.write_text(mutated, encoding="utf-8")
                c1 = subprocess.run(
                    [*base_ring0_flags, "-c", str(r0_c), "-o", str(r0_o)],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                if c1.returncode != 0:
                    return "COMPILE_ERR"
                link_objs = [str(r0_o), str(clean_cli_o)]
            elif m.relpath in extra_header_rels:
                for hrel in extra_header_rels:
                    txt = mutated if hrel == m.relpath else sources[hrel]
                    (mdir / Path(hrel).name).write_text(txt, encoding="utf-8")
                cli_c = mdir / Path(cli_rel).name
                cli_o = mdir / "cli.o"
                cli_c.write_text(sources[cli_rel], encoding="utf-8")
                c1 = subprocess.run(
                    [
                        *base_cli_flags,
                        f"-I{mdir}",
                        *cli_tail_incs,
                        "-c",
                        str(cli_c),
                        "-o",
                        str(cli_o),
                    ],
                    capture_output=True,
                    text=True,
                    check=False,
                )
                if c1.returncode != 0:
                    return "COMPILE_ERR"
                link_objs = [str(clean_ring0_o), str(cli_o)]
            else:
                return "COMPILE_ERR"

            c2 = subprocess.run(
                [cc, "-std=c17", "-O2", "-Wall", "-Wextra", "-Werror", *link_objs, "-o", str(bin_p)],
                capture_output=True,
                text=True,
                check=False,
            )
            if c2.returncode != 0:
                return "COMPILE_ERR"

            try:
                run = subprocess.run(
                    [str(bin_p), *selftest_args],
                    capture_output=True,
                    text=True,
                    timeout=timeout,
                    check=False,
                )
            except subprocess.TimeoutExpired:
                return "KILLED"
            return "SURVIVED" if run.returncode == 0 else "KILLED"

        workers = jobs if (jobs is not None and jobs > 0) else min(8, os.cpu_count() or 4)
        with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
            statuses = list(pool.map(_eval, mutants))

    killed = 0
    compile_errors = 0
    survived: list[str] = []
    for m, status in zip(mutants, statuses):
        if status == "KILLED":
            killed += 1
            print(f"  [KILLED]   {m.name:30s} ({m.category})")
        elif status == "COMPILE_ERR":
            compile_errors += 1
            print(f"  [COMP_ERR] {m.name:30s} ({m.category})")
        else:
            survived.append(m.name)
            print(f"  [SURVIVED] {m.name:30s} ({m.category}) -- {m.reason}")

    pct = (100.0 * killed) / len(mutants) if mutants else 0.0
    print(
        f"SABOTAGE SUMMARY: killed={killed}/{len(mutants)} ({pct:.1f}%), "
        f"compile_errors={compile_errors}, survived={len(survived)}"
    )
    return 0 if (compile_errors == 0 and killed == len(mutants)) else 1


def build_sabotage_arg_parser(domain: str) -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        description=f"{domain.upper()} Ring-0 single-fault sabotage gate runner"
    )
    parser.add_argument("--category", default=None, help="Run only mutants in this category")
    parser.add_argument("--filter", dest="name_filter", default=None, help="Substring filter on mutant name")
    parser.add_argument("--list", action="store_true", help="List configured mutants and exit")
    parser.add_argument("--timeout", type=int, default=15, help="Per-mutant execution timeout (s)")
    parser.add_argument("--jobs", type=int, default=None, help="Worker thread count")
    return parser


def filter_mutants(
    mutants: Sequence[FlowMutant],
    *,
    category: str | None = None,
    name_filter: str | None = None,
) -> list[FlowMutant]:
    selected = list(mutants)
    if category:
        selected = [m for m in selected if m.category == category]
    if name_filter:
        selected = [m for m in selected if name_filter in m.name]
    return selected


def run_domain_sabotage_main(
    domain: str,
    mutants: Sequence[FlowMutant | dict[str, str] | Sequence[str]],
    *,
    repo_root: Path | None = None,
    caller_file: str | Path | None = None,
    ring0_rel: str | None = None,
    cli_rel: str | None = None,
    schema_hdr_rel: str | None = None,
    extra_header_rels: Sequence[str] = (),
    prefix: str | None = None,
    selftest_args: Sequence[str] | None = None,
    timeout: int = 15,
    expected_total: int | None = None,
    expected_per_category: int | None = None,
    ring0_include_sdk: bool = False,
    extra_ring0_flags: Sequence[str] = (),
    extra_cli_flags: Sequence[str] = (),
    argv: Sequence[str] | None = None,
) -> int:
    if repo_root is None:
        if caller_file is None:
            raise ValueError("Either repo_root or caller_file must be provided")
        repo_root = Path(caller_file).resolve().parents[1]

    norm_mutants = coerce_mutants(mutants)
    validate_mutants(
        norm_mutants,
        expected_total=expected_total,
        expected_per_category=expected_per_category,
    )

    args = build_sabotage_arg_parser(domain).parse_args(argv)
    selected = filter_mutants(norm_mutants, category=args.category, name_filter=args.name_filter)
    if args.list:
        for m in selected:
            loc = f" [{m.relpath}]" if m.relpath else ""
            print(f"{m.category:26s} | {m.name}{loc}")
        print(f"Total: {len(selected)} mutants")
        return 0
    if not selected:
        print("ERROR: no mutants matched filter", file=sys.stderr)
        return 1

    eff_ring0_rel = ring0_rel or f"src/{domain}_ring0.c"
    eff_cli_rel = cli_rel or f"src/{domain}_cli.c"
    eff_schema_rel = schema_hdr_rel or f"build/{domain}_schema_abi.h"
    eff_prefix = prefix or f"{domain}_mut_"
    eff_timeout = args.timeout if args.timeout else timeout

    if extra_header_rels or any(m.relpath is not None for m in selected):
        return run_multifile_sabotage_suite(
            repo_root=repo_root,
            ring0_rel=eff_ring0_rel,
            cli_rel=eff_cli_rel,
            extra_header_rels=extra_header_rels,
            mutants=selected,
            selftest_args=selftest_args or ("selftest", "--fail-fast"),
            timeout=eff_timeout,
            prefix=eff_prefix,
            ring0_include_sdk=ring0_include_sdk,
            extra_ring0_flags=extra_ring0_flags,
            extra_cli_flags=extra_cli_flags,
            jobs=args.jobs,
        )

    return run_sabotage_suite(
        ring0_path=repo_root / eff_ring0_rel,
        cli_path=repo_root / eff_cli_rel,
        schema_hdr=repo_root / eff_schema_rel,
        mutants=selected,
        repo_root=repo_root,
        extra_ring0_flags=extra_ring0_flags,
        extra_cli_flags=extra_cli_flags,
        selftest_args=selftest_args or ("selftest",),
        prefix=eff_prefix,
        timeout=eff_timeout,
        jobs=args.jobs,
    )


def run_sabotage_spec_file(spec_path: Path, argv: Sequence[str] | None = None) -> int:
    if spec_path.suffix == ".json":
        import json

        data = json.loads(spec_path.read_text(encoding="utf-8"))
        cfg = dict(data.get("config", data))
        muts = data["mutants"] if "mutants" in data else cfg.pop("mutants")
        cfg.pop("mutants", None)
    else:
        import runpy

        ns = runpy.run_path(str(spec_path.resolve()), run_name="_sabotage_spec")
        cfg = dict(ns["SABOTAGE_CFG"])
        muts = ns["MUTANTS"] if "MUTANTS" in ns else ns[cfg.pop("mutants_attr", "MUTANTS")]
    domain = cfg.pop("domain")
    return run_domain_sabotage_main(domain, muts, caller_file=spec_path, argv=argv, **cfg)


if __name__ == "__main__":
    if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
        print("usage: flow_sabotage_runner.py <spec_script.py> [runner_args...]", file=sys.stderr)
        raise SystemExit(2 if len(sys.argv) < 2 else 0)
    raise SystemExit(run_sabotage_spec_file(Path(sys.argv[1]), sys.argv[2:]))
