#!/usr/bin/env python3
"""Compatibility shim re-exporting FLOW/tools/flow_sabotage_runner.py."""

from __future__ import annotations

import importlib.util
from pathlib import Path

_CANONICAL_PATH = Path(__file__).resolve().parents[2] / "tools" / "flow_sabotage_runner.py"
_SPEC = importlib.util.spec_from_file_location("_flow_tools_sabotage_runner", _CANONICAL_PATH)
assert _SPEC is not None and _SPEC.loader is not None
_MOD = importlib.util.module_from_spec(_SPEC)
_SPEC.loader.exec_module(_MOD)

FlowMutant = _MOD.FlowMutant
Mutant = _MOD.Mutant
build_sabotage_arg_parser = _MOD.build_sabotage_arg_parser
filter_mutants = _MOD.filter_mutants
resolve_flow_dir = _MOD.resolve_flow_dir
resolve_llvm_cc = _MOD.resolve_llvm_cc
run_domain_sabotage_main = _MOD.run_domain_sabotage_main
run_multifile_sabotage_suite = _MOD.run_multifile_sabotage_suite
run_sabotage_suite = _MOD.run_sabotage_suite
validate_mutants = _MOD.validate_mutants

__all__ = [
    "FlowMutant",
    "Mutant",
    "build_sabotage_arg_parser",
    "filter_mutants",
    "resolve_flow_dir",
    "resolve_llvm_cc",
    "run_domain_sabotage_main",
    "run_multifile_sabotage_suite",
    "run_sabotage_suite",
    "validate_mutants",
]
