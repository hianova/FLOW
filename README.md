# FLOW (v10.2.0)

**FLOW** is a freestanding, zero-allocation, Pure-GPR 64-byte (`flow_cell = uint64_t[8]`) algebraic & verification substrate featuring a **zero-Lean, zero-Python default toolchain**, Lean 4 flat POD ABI emission (`flow pod`), SEARU GF(2)/AIG circuit synthesis, and a frozen legacy transition layer for downstream `.fspec` / `"FIR1"` / `"FIR2"` / `"FLWA"` consumers.

## Architecture (`v10.2.0`)

### 1. Active Layer 0 — Core (`core/`, `tools/`)
Freestanding Pure-GPR 64-byte arithmetic, SDD Cholesky lower-bound certificates, and SEARU circuit synthesis (no libc/malloc/SIMD):
- `core/flow.h`, `core/searu.h`, `core/flow_cholesky_sdd.h`, `core/flow_opt_params.h`, `core/flow_schema_rt.h`, `core/flow_arena_common.h`
- `tools/flow_self_opt.c` — Offline 0-ULP Horner & SEARU hyperparameter synthesis via `make self-opt`
- `core/lean/Flow/*.lean` — Pure-`Init` mathematics (zero IO, zero codegen)

### 2. Active Layer 1 — WASM/POD SDK (`sdk/`)
Freestanding Ring-0 primitives, Pure-`Init` Lean 4 flat POD ABI compiler, and capability/guard kernels backing `civil` pure-WASM & `nature` engines:
- `sdk/flow_pod.h` (`flow pod`) — Pure-`Init` Lean 4 flat POD `structure` validator & emitter (`C17` `_Static_assert` header + zero-dependency `JS`/`TS` `DataView` ES modules)
- `sdk/flow_prim.h`, `sdk/flow_sha256.h` — Shared freestanding Ring-0 primitives & SHA-256
- `sdk/flow_vm_ring0.h` — Pure-GPR Capability Micro-VM
- `sdk/flow_agent_guard_ring0.h`, `sdk/flow_obs_guard_ring0.h`, `sdk/flow_norm_ring0.h`, `sdk/flow_lat4_holonomy_ring0.h` — Ring-0 guard, ingestion scrubber, and Z4/V4 lattice holonomy kernels
- `sdk/flow_cli.c` → `build/flow` — Pure-C17 zero-heap CLI

### 3. Legacy Transition Layer (Frozen for Downstream Compatibility)
Preserved intact for sibling repos (`Crystal`, `ECON`, `ROBO`) and gated via `make legacy-ir-gate`:
- `.fspec` schema compiler: `sdk/flow_schema.h`, `sdk/flow_schema_emit.h`
- `"FIR1"` / `"FIR2"` SSA IR & `"FLWA"` wire codecs: `sdk/flow_ir.h`, `sdk/flow_ir_wire.h`, `sdk/flow_ir_builder.h`, `sdk/flow_ir_io.h`, `sdk/flow_ir_asm.h`, `sdk/flow_ir_emit.h`, `sdk/flow_wire_pack.h`, `sdk/flow_data_envelope.h`
- Host CLI & Python wire helpers: `sdk/flow_domain_cli.h`, `sdk/flow_ingest.py`
- Opt-in Lean emitters: `sdk/lean/Flow.lean`, `sdk/lean/Flow/*.lean`

### Tests (`tests/`)
- `tests/test_searu_verify.c` — Layer 0 `flow.h` / `searu.h` self-verification
- `tests/test_flow_pod.c`, `tests/synth_pod.lean` — Layer 1 `flow_pod.h` C17/JS/TS emit & fail-closed matrix
- `tests/test_flow_sdk.c` — Consolidated Layer 1 FLWA envelope, sparse wire pack, `rec4`, and `flow_domain_cli.h` suite
- `tests/test_flow_sdk_absorbed.c` — Absorbed Ring-0 SDK (`flow_norm_ring0`, `flow_agent_guard_ring0`, `flow_obs_guard_ring0`)
- `tests/ir_schema_gate.c`, `tests/zero_lean_gate_gen.c`, `tests/synth_*.{fspec,fasm}` — Legacy transition gate fixtures

## Build & Verification

### Zero-Lean Default Build & Verification (Zero `.olean`, Zero Python)

```sh
make all                   # Compiles build/libsearu.a and build/flow
make ring0                 # Freestanding Pure-GPR nm/objdump + auditor asm --ring0-gate
make test                  # Runs test-zero-lean (Gate 0-4, legacy-ir-gate, flow pod, bug-check)
make verify                # Alias for test-zero-lean
make bug-check             # Runs auditor bug --check-nsw --strict on all 5 Layer-1 C files
make legacy-ir-gate        # Runs legacy .fspec / .fasm / FIR / FLWA / Z3 transition gate
make self-opt              # Builds build/flow_self_opt, updates core/flow_opt_params.h + runs make test
make lean                  # Opt-in: builds build/lean/Flow.olean for downstream repos
```

### Key CLI Commands (`build/flow`)

- `flow pod check <in.lean>` / `flow pod hash <in.lean>` — Validate zero-import Pure-`Init` Lean 4 flat POD `structure` layout (strict natural alignment, zero implicit padding) and print deterministic FNV-1a-64 ABI hash.
- `flow pod emit <c17|js|ts> <in.lean> <out> [--prefix <NAME>]` — Emit freestanding C17/C++20 `_Static_assert` header or zero-dependency JS/TS `DataView` ES module from a Pure-`Init` `.lean` POD spec.
- `flow schema check <in.fspec>` — Parse & validate `[arena]`, `[spec]`, or `[contract]`, print deterministic FNV-1a-64 `SCHEMA_HASH`.
- `flow schema fmt <in.fspec> [out.fspec|--check]` — 0-knob LL(1) canonical `.fspec` formatter with self-verified `SCHEMA_HASH` invariance.
- `flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]` — Emit C17 0-memcpy ABI/contract header, 32-bit WGSL, Z3 `QF_LIA` proof, or opt-in Lean certificate.
- `flow fir asm <in.fasm> <out.fir>` — Assemble SSA IR text into FNV-1a-64 sealed `"FIR1"` wire binary.
- `flow fir emit <c17|smt2|lean> <in.fir> <out> [--name <ident>]` — Lower `"FIR1"` / `"FIR2"` into Pure-GPR C17 kernel, Z3 `QF_BV` SMT2, or Lean `BitVec`.
- `flow fir equiv <a.fir> <b.fir> <out.smt2>` — Generate formal `QF_BV` miter proof (`z3 <out.smt2>` prints `unsat` iff bit-exact across all inputs).
- `flow fir pack <in.fir> <out.fir2>` / `flow fir unpack <in.fir2> <out.fir>` — Freestanding zero-heap `"FIR1"` ↔ `"FIR2"` canonical varint compression.
- `flow arena pack <in.bin> <out.flwa>` / `flow arena unpack <in.flwa> <out.bin>` — Freestanding `"FLWA"` sparse 64B cell arena codec.
- `flow verify <bundle.flow>` / `flow run <bundle.flow>` — Bundle verification & stdin streaming atlas execution.
