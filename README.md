# FLOW (v10.2.0)

**FLOW** is a freestanding, zero-allocation, Pure-GPR 64-byte (`flow_cell = uint64_t[8]`) algebraic & verification substrate featuring a **Lean-free default toolchain**, SMT-LIB2 (`Z3`) formal miter equivalence proofs, WGSL 32-bit emission, SEARU GF(2)/AIG circuit synthesis, and compact `"FIR2"` / `"FLWA"` wire codecs.

## Architecture (`v10.2.0`)

```
tests/*.fspec, *.fasm  ──► sdk/flow_cli.c (Pure-C17 freestanding toolchain)
                              ├──► sdk/flow_schema.h + flow_schema_emit.h
                              │      ├─ C17/C++20 0-memcpy ABI (.h)
                              │      ├─ WebGPU 32-bit WGSL (.wgsl)
                              │      ├─ Z3 QF_LIA bound/overlap proof (.smt2)
                              │      └─ Opt-in Lean 4 certificate (.lean)
                              ├──► sdk/flow_ir_asm.h + flow_ir_emit.h + flow_wire_pack.h
                              │      ├─ "FIR1" canonical & "FIR2" packed wire (.fir/.fir2)
                              │      ├─ "FLWA" sparse 64B cell arena codec (.flwa)
                              │      ├─ Pure-GPR C17 kernel (.h)
                              │      ├─ Z3 QF_BV formal miter proof (equiv -> unsat)
                              │      └─ Opt-in Lean 4 BitVec witness (.lean)
                              └──► sdk/flow_ir_synth.h + searu_mc_gf2.h
                                     ├─ Depth-bounded SA/Tabu + Boyar-Peralta HW seeding
                                     ├─ Dual-basis + gate-drop MC compression
                                     └─ Paar causal XOR-SLP optimizer (`searu_mc_optimize_xor_slp`)

core/   Freestanding 64B GPR arithmetic + SEARU optimizers (no libc/malloc/SIMD)
sdk/    C17/WGSL/SMT2/Lean ABI/IR/Wire SDK + `Flow.SboxCertBundle`
```

## Build & Verification

### Zero-Lean Default Build (CI Primary Track)

```sh
make all LEAN=false      # Compiles libsearu.a, libflow_sdk.a, and build/flow with zero Lean
make test LEAN=false     # Runs Gate 0-5 (Ring-0 nm/objdump, schema C17/WGSL/SMT2, FIR asm/synth/equiv Z3)
```

### Opt-In Lean 4 Track (Backward-Compatible)

```sh
make lean                # Builds build/lean/Flow.olean for downstream Lean repos
make test-lean           # Verifies Flow core+sdk with leanchecker & 0 sorryAx audit
make test-all            # Runs zero-Lean gates + Lean verification + C17/Lean SCHEMA_HASH parity
```

### Key CLI Commands (`build/flow`)

- `flow schema check <in.fspec>` — Parse & validate `[arena]`, `[spec]`, or `[contract]`, print deterministic FNV-1a-64 `SCHEMA_HASH`.
- `flow schema fmt <in.fspec> [out.fspec|--check]` — 0-knob LL(1) canonical `.fspec` formatter with self-verified `SCHEMA_HASH` invariance.
- `flow schema emit <c17|wgsl|smt2|lean> <in.fspec> <out> [--discharged]` — Emit C17 0-memcpy ABI/contract header, 32-bit WGSL, Z3 `QF_LIA` proof, or opt-in Lean certificate.
- `flow fir asm <in.fasm> <out.fir>` — Assemble SSA IR text into FNV-1a-64 sealed `"FIR1"` wire binary.
- `flow fir emit <c17|smt2|lean> <in.fir> <out> [--name <sym>]` — Lower `"FIR1"` / `"FIR2"` into Pure-GPR C17 kernel, Z3 `QF_BV` SMT2, or Lean `BitVec`.
- `flow fir equiv <a.fir> <b.fir> <out.smt2>` — Generate formal `QF_BV` miter proof (`z3 <out.smt2>` prints `unsat` iff bit-exact across all inputs).
- `flow fir pack <in.fir> <out.fir2>` / `flow fir unpack <in.fir2> <out.fir>` — Freestanding zero-heap `"FIR1"` ↔ `"FIR2"` canonical varint compression.
- `flow arena pack <in.bin> <out.flwa>` / `flow arena unpack <in.flwa> <out.bin>` — Freestanding `"FLWA"` sparse 64B cell arena codec.
- `flow fir-synth <in.fir> <out.fir> [--name <mod>] [--max-depth <D>] [--max-and <K>]` — SEARU GF(2)/AIG circuit optimization.
- `flow self-opt [out_params.h]` / `flow searu-verify` / `flow verify <bundle.flow>` / `flow run <bundle.flow>`.
