# FLOW (v10.2.0)

**FLOW** is a freestanding, zero-allocation, Pure-GPR 64-byte (`flow_cell = uint64_t[8]`) algebraic & verification substrate featuring a **Lean-free default toolchain**, SMT-LIB2 (`Z3`) formal miter equivalence proofs, WGSL 32-bit emission, SEARU GF(2)/AIG circuit synthesis, Layer-0 C Ring-0 pillars (`libflow_core.a`), and compact `"FIR2"` / `"FLWA"` wire codecs.

## Architecture (`v10.2.0`)

```
core/   Layer 0 Freestanding Pure-GPR 64B Arithmetic, SEARU & Core Pillars (no libc/malloc/SIMD)
        ├─ flow.h, searu.h, flow_cholesky_sdd.h, flow_schema_rt.h, flow_arena_common.h, flow_opt_params.h
        ├─ core_ring0.h + core_inline.h + core_{lattice,topology,envelope,wal}.c -> libflow_core.a
        └─ core/lean/{Flow/*.lean, Core/CoreSoundness.lean} (Pure-Init mathematics, zero IO)

sdk/    Layer 1 C17/WGSL/SMT2/Lean ABI/IR/Wire Toolchain & Fleet Utilities
        ├─ flow_schema.h + flow_schema_emit.h (C17/C++20 0-memcpy ABI, WGSL, Z3 QF_LIA, Lean)
        ├─ flow_ir*.h + flow_wire_pack.h + flow_data_envelope.h ("FIR1"/"FIR2" & "FLWA" codecs)
        ├─ searu_mc_gf2.h + flow_ir_synth.h (Depth-bounded MC & Paar XOR-SLP optimizer -> libflow_sdk.a)
        ├─ flow_sha256*.h, flow_prim.h, flow_cert_linalg.h, flow_*_ring0.h (`flow_unitary_ring0.h` Z[i]/Z[ω]/FWHT), flow_domain_cli.h
        ├─ flow_cli.c -> build/flow (Pure-C17 zero-heap CLI)
        ├─ flow_ingest.py (Shared FLWA 40B Python encoder/decoder)
        └─ sdk/lean/{Flow.lean, Flow/*.lean} (Emit, Schema, Morphism, Canonical, SboxCertBundle)

tools/  flow_self_opt.c (Offline 0-ULP Horner & SEARU hyperparameter synthesis via `make self-opt`)
        flow_sabotage_runner.py (Shared multi-repo gate-6 mutant verification harness)

tests/  test_core_ring0.c, core_cli.c, test_searu_verify.c, test_searu_mc_sbox.c,
        test_domain_cli.c, ir_schema_gate.{c,lean}, atlas_gate.lean
```

## Build & Verification

### Zero-Lean Default Build (CI Primary Track)

```sh
make all LEAN=false        # Compiles libsearu.a, libflow_sdk.a, libflow_core.a, build/flow, core_cli, test_core_ring0
make test LEAN=false       # Runs Gate 0-5 (Ring-0 nm/objdump, core/flow oracles, test_searu_verify, schema, FIR/Z3)
```

### Opt-In & Incremental Lean 4 Verification

```sh
make lean                  # Builds Flow.olean + Core/CoreSoundness.olean for downstream repos
make test-lean             # Full Lean verification + leanchecker + 0 sorryAx audit + C17/Lean SCHEMA_HASH parity
make fast-verify           # Incremental build + leanchecker stamp checks + core-test + test_searu_verify
make verify                # Alias for test-lean (strict full verification)
make self-opt              # Builds build/flow_self_opt and regenerates core/flow_opt_params.h + runs full test
```

### Key CLI Commands (`build/flow`)

- `flow schema check <in.fspec>` — Parse & validate `[arena]`, `[spec]`, or `[contract]`, print deterministic FNV-1a-64 `SCHEMA_HASH`.
- `flow schema fmt <in.fspec> [out.fspec|--check]` — 0-knob LL(1) canonical `.fspec` formatter with self-verified `SCHEMA_HASH` invariance.
- `flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]` — Emit C17 0-memcpy ABI/contract header, 32-bit WGSL, Z3 `QF_LIA` proof, or opt-in Lean certificate.
- `flow fir asm <in.fasm> <out.fir>` — Assemble SSA IR text into FNV-1a-64 sealed `"FIR1"` wire binary.
- `flow fir emit <c17|smt2|lean> <in.fir> <out> [--name <ident>]` — Lower `"FIR1"` / `"FIR2"` into Pure-GPR C17 kernel, Z3 `QF_BV` SMT2, or Lean `BitVec`.
- `flow fir equiv <a.fir> <b.fir> <out.smt2>` — Generate formal `QF_BV` miter proof (`z3 <out.smt2>` prints `unsat` iff bit-exact across all inputs).
- `flow fir pack <in.fir> <out.fir2>` / `flow fir unpack <in.fir2> <out.fir>` — Freestanding zero-heap `"FIR1"` ↔ `"FIR2"` canonical varint compression.
- `flow arena pack <in.bin> <out.flwa>` / `flow arena unpack <in.flwa> <out.bin>` — Freestanding `"FLWA"` sparse 64B cell arena codec.
- `flow fir-synth <in.fir> <out.fir> [--name <mod>] [--max-depth <D>] [--max-and <K>]` — SEARU GF(2)/AIG circuit optimization.
- `flow verify <bundle.flow>` / `flow run <bundle.flow>` — Bundle verification & stdin streaming atlas execution.
