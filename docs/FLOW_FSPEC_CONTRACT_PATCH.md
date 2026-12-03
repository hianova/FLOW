# Phase 2 Upstream Patch Specification: Behavioral Contracts in `FLOW .fspec`

This document defines the **minimal, zero-bloat upstream patch** distilled from `Contract` into `FLOW` (and optionally `Auditor`), preserving **strictly one-way independence**: neither `FLOW` nor `Auditor` depends on `Contract`.

---

## 1. Design Constraints Derived from C++26 P2900 Failure & `Contract` Proofs

1. **No Mixed-Mode ODR Drift (`CONTRACT_HASH` Lock)**: Execution mode (`proved_static` vs. `enforced_trap`) is hashed directly into the ABI header guard/constant (`FNV-1a-64`), causing link/include mismatch to fail closed at compile time (`_Static_assert`).
2. **No Vacuous UB Guards**: `ub_guard = 1` forbids `ignore` or `observe` modes (`mode >= ENFORCE` enforced by parser + Z3).
3. **Pure-GPR Predicate Subset Only**: `.fspec` behavioral clauses only allow quantifier-free `QF_LIA` / bitvector-safe integer comparisons (`<=`, `<`, `>=`, `>`, `==`, `!=` over declared fields and `+`/`-`), eliminating heap allocation, exceptions, and side-effect Heisenberg interference.
4. **Anti-Vacuity + Static Discharge**: Z3 proves both `bounds ∧ pre` (SAT) and `bounds ∧ ¬pre` (SAT), plus `bounds ∧ pre ∧ post => inv` (UNSAT when negated). Statically discharged preconditions emit zero instructions; undischarged bounds emit branchless Ring-0 traps.

---

## 2. Minimal Upstream Patch Target Map

| Repo | Target File | Minimal Addition (~180–240 LOC total) |
| :--- | :--- | :--- |
| **`FLOW`** | `sdk/flow_schema.h` | Add `FLOW_SCHEMA_KIND_CONTRACT` (`kind = 3`), `flow_contract_mode_t`, `flow_contract_pred_t`, `flow_contract_spec_t`, plus single-pass `contract` / `var` / `pre` / `post` / `inv` / `frame` parser validating `ub_guard => mode >= ENFORCE`. |
| **`FLOW`** | `sdk/flow_schema_emit.h` | Add `flow_schema_emit_contract_c17` (emits `*_CONTRACT_HASH` + `_Static_assert` mode lock + static/trapped inline guard) and `flow_schema_emit_contract_smt2` (emits 3-check `QF_LIA` anti-vacuity + invariant obligation). |
| **`FLOW`** | `sdk/flow_cli.c` | Route `FLOW_SCHEMA_KIND_CONTRACT` cleanly inside existing `flow schema check` and `flow schema emit <c17|smt2>`. |
| **`Auditor`** | `csrc/aud_flow_hott.c` | Extend `FLOW-SCHEMA-SSOT` to recognize `FLOW_SCHEMA_KIND_CONTRACT` outputs, verify Z3 3-check `sat sat unsat` verdict, and assert C17 `CONTRACT_HASH` parity across translation units. |

---

## 3. Rollout Status

- **Phase 1**: Validated standalone prototype in private `Contract` (`*.cspec`, `build/contract_cli`) + 10-language grammar & 17-`.fspec` formatter audits.
- **Phase 2 (Upstreamed)**:
  - `FLOW`: Added `FLOW_SCHEMA_KIND_CONTRACT`, freestanding C17/Z3 `QF_LIA` behavioral contract emitters (`--discharged`), 0-knob self-verifying `flow schema fmt [--check]`, `tests/synth_contract.fspec`, and removed all `clang-format` / `.clang-format` remnants.
  - `Auditor`: Extended `FLOW-SCHEMA-SSOT` and `FLOW-HOTT-FIBER-EQUIV` to support `contract` `.fspec` specs and `(expect SAT)`/`(expect UNSAT)` Z3 checks.
  - `Contract`: Now cross-validates `corpus/flow_contract_transfer.cspec` directly against `../FLOW/build/flow` in `make bench`.
