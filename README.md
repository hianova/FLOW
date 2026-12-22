# FLOW (v10.2.0)

**FLOW** is a freestanding, zero-allocation, Pure-GPR 64-byte (`flow_cell = uint64_t[8]`) algebraic & verification substrate featuring a **zero-Lean, zero-Python default toolchain**, Lean 4 flat POD ABI emission (`flow pod`), SEARU GF(2)/AIG circuit synthesis, and Pure-GPR wire/IR/VM SDK headers.

## Architecture (`v10.2.0`)

### 1. Layer 0 — Core (`core/`, `tools/`)
Freestanding Pure-GPR 64-byte arithmetic, SDD Cholesky lower-bound certificates, and SEARU circuit synthesis (no libc/malloc/SIMD):
- `core/flow.h`, `core/searu.h`, `core/flow_cholesky_sdd.h`, `core/flow_opt_params.h`
- `tools/flow_self_opt.c` — Offline 0-ULP Horner & SEARU hyperparameter synthesis via `make self-opt`

### 2. Layer 1 — WASM/POD & Wire/IR SDK (`sdk/`)
Freestanding Ring-0 primitives, Pure-`Init` Lean 4 flat POD ABI compiler, capability/guard kernels, and wire/IR codecs backing `civil` pure-WASM & `nature` engines:
- `sdk/flow_pod.h` (`flow pod`) — Pure-`Init` Lean 4 flat POD `structure` validator & emitter (`C17` `_Static_assert` header + zero-dependency `JS`/`TS` `DataView` ES modules)
- `sdk/flow_prim.h`, `sdk/flow_sha256.h` — Shared freestanding Ring-0 primitives & SHA-256
- `sdk/flow_vm_ring0.h` — Pure-GPR Capability Micro-VM
- `sdk/flow_agent_guard_ring0.h`, `sdk/flow_obs_guard_ring0.h`, `sdk/flow_norm_ring0.h`, `sdk/flow_lat4_holonomy_ring0.h` — Ring-0 guard, ingestion scrubber, and Z4/V4 lattice holonomy kernels
- `sdk/flow_ir.h`, `sdk/flow_ir_wire.h`, `sdk/flow_ir_builder.h`, `sdk/flow_ir_io.h`, `sdk/flow_wire_pack.h`, `sdk/flow_data_envelope.h` — Freestanding `"FIR1"`/`"FIR2"` IR, `"FLWA"` sparse arena/data envelope, and `rec4` codecs
- `sdk/flow_cli.c` → `build/flow` — Pure-C17 zero-heap CLI (`pod`, `arena`, `verify`, `run`)

### 3. Lean 4 Modules (`Flow.lean`, `Flow/*.lean`)
Standard single-level Lean 4 root matching `INFO/Info/`, `MATH/Math/`, and `SOUND/Sound/` (opt-in `.olean` build via `make lean`):
- Pure-`Init` mathematics (statically isolated from `IO` and SDK imports by `GATE0_ISOLATION_CHECKS`): `Core`, `BitAlgebra`, `Bundle`, `Interval`, `FiniteSum`, `CholeskySDD`, `ParityCAR`, `Math`
- Downstream engineering modules: `Emit`, `Schema`, `Morphism`, `Canonical`, `Sdk`

### Tests (`tests/`)
- `tests/test_searu_verify.c` — Layer 0 `flow.h` / `searu.h` self-verification
- `tests/test_flow_pod.c`, `tests/synth_pod.lean` — Layer 1 `flow_pod.h` C17/JS/TS emit & fail-closed matrix
- `tests/test_flow_sdk.c` — Layer 1 FLWA data envelope, sparse wire pack, and `rec4` oracle suite
- `tests/test_flow_ir_vm.c` — Layer 1 `flow_ir`, `flow_ir_builder`, `FIR2`, `FLWA`, `Lat4`/Z4/V4 holonomy, and Ring-0 VM suite
- `tests/test_flow_sdk_absorbed.c` — Absorbed Ring-0 SDK (`flow_norm_ring0`, `flow_agent_guard_ring0`, `flow_obs_guard_ring0`)

## Build & Verification

### Zero-Lean Default Build & Verification (Zero `.olean`, Zero Python)

```sh
make all                   # Compiles build/libsearu.a and build/flow
make ring0                 # Freestanding Pure-GPR nm/objdump + auditor asm --ring0-gate
make test                  # Runs test-zero-lean (Gate 0-4, flow pod, IR/VM, bug-check)
make verify                # Alias for test-zero-lean
make bug-check             # Runs auditor bug --check-nsw --strict on all 6 Layer-1 C files
make self-opt              # Builds build/flow_self_opt, updates core/flow_opt_params.h + runs make test
make lean                  # Opt-in: builds build/lean/Flow.olean for downstream repos
```

### Key CLI Commands (`build/flow`)

- `flow pod check <in.lean>` / `flow pod hash <in.lean>` — Validate zero-import Pure-`Init` Lean 4 flat POD `structure` layout (strict natural alignment, zero implicit padding) and print deterministic FNV-1a-64 ABI hash.
- `flow pod emit <c17|js|ts> <in.lean> <out> [--prefix <NAME>]` — Emit freestanding C17/C++20 `_Static_assert` header or zero-dependency JS/TS `DataView` ES module from a Pure-`Init` `.lean` POD spec.
- `flow arena pack <in.bin> <out.flwa>` / `flow arena unpack <in.flwa> <out.bin>` — Freestanding `"FLWA"` sparse 64B cell arena codec.
- `flow verify <bundle.flow>` / `flow run <bundle.flow>` — Bundle verification & stdin streaming atlas execution.
