export PATH := $(HOME)/.elan/bin:/opt/homebrew/opt/llvm/bin:/opt/homebrew/bin:/usr/local/bin:$(PATH)

ifeq ($(origin CC),default)
CC := clang
endif
ifeq ($(origin CXX),default)
CXX := clang++
endif
LEAN ?= false
LEAN_BIN ?= $(if $(filter true false,$(LEAN)),lean,$(if $(LEAN),$(LEAN),lean))
LEANCHECKER ?= leanchecker
PREFIX ?= /usr/local
JOBS ?= 4

CORE_DIR := core
SDK_DIR := sdk
CORE_LEAN_DIR := $(CORE_DIR)/lean
SDK_LEAN_DIR := $(SDK_DIR)/lean

BUILD_DIR := build
OLEAN_DIR := $(BUILD_DIR)/lean
FLOW_VERSION := $(shell tr -d '[:space:]' < VERSION)

CFLAGS ?= -std=c17 -Wall -Wextra -Wpedantic -Wundef -Wmissing-prototypes -Werror -O2
override CFLAGS += -DFLOW_VERSION_STRING=\"$(FLOW_VERSION)\"

FREESTANDING_CFLAGS := -std=c17 -ffreestanding -nostdlib -fno-builtin -fno-stack-protector \
                       -mgeneral-regs-only -DFLOW_EXPORT_KERNEL=1 \
                       -Wall -Wextra -Wpedantic -Wundef -Wmissing-prototypes -Werror -O2

SEARU_LIB_CFLAGS := -std=c17 -mgeneral-regs-only \
                    -fsanitize=signed-integer-overflow,shift,bounds,null,return,unreachable \
                    -fsanitize-trap=all \
                    -Wall -Wextra -Wpedantic -Wundef -Wmissing-prototypes -Werror -O2

C_SOURCES := $(CORE_DIR)/flow_opt_params.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_cholesky_sdd.h \
             $(CORE_DIR)/flow_schema_rt.h $(CORE_DIR)/flow_arena_common.h $(CORE_DIR)/searu.h \
             $(CORE_DIR)/core_ring0.h $(CORE_DIR)/core_inline.h \
             $(CORE_DIR)/core_lattice.c $(CORE_DIR)/core_topology.c \
             $(CORE_DIR)/core_envelope.c $(CORE_DIR)/core_wal.c \
             $(SDK_DIR)/flow_ir_wire.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_data_envelope.h \
             $(SDK_DIR)/flow_domain_cli.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_builder.h \
             $(SDK_DIR)/flow_ir_io.h $(SDK_DIR)/flow_sha256.h $(SDK_DIR)/flow_sha256_io.h \
             $(SDK_DIR)/flow_cert_linalg.h $(SDK_DIR)/flow_snf_ring0.h \
             $(SDK_DIR)/flow_gram_walsh_ring0.h $(SDK_DIR)/flow_lat4_holonomy_ring0.h \
             $(SDK_DIR)/searu_mc_gf2.h $(SDK_DIR)/flow_ir_synth.h $(SDK_DIR)/flow_schema.h \
             $(SDK_DIR)/flow_schema_emit.h $(SDK_DIR)/flow_ir_asm.h $(SDK_DIR)/flow_ir_emit.h \
             $(SDK_DIR)/flow_cli.c tests/ir_schema_gate.c tests/zero_lean_gate_gen.c \
             tests/test_searu_mc_sbox.c

CORE_LEAN_NAMES := Core BitAlgebra Bundle Interval FiniteSum CholeskySDD ParityCAR Math
SDK_LEAN_NAMES := Emit Schema Morphism Canonical SboxCertBundle Sdk

CORE_LEAN_SRCS := $(patsubst %,$(CORE_LEAN_DIR)/Flow/%.lean,$(CORE_LEAN_NAMES))
SDK_LEAN_SRCS := $(patsubst %,$(SDK_LEAN_DIR)/Flow/%.lean,$(SDK_LEAN_NAMES))
ALL_LEAN_SRCS := $(CORE_LEAN_SRCS) $(SDK_LEAN_SRCS) $(SDK_LEAN_DIR)/Flow.lean

CORE_OLEANS := $(patsubst %,$(OLEAN_DIR)/Flow/%.olean,$(CORE_LEAN_NAMES))
SDK_OLEANS := $(patsubst %,$(OLEAN_DIR)/Flow/%.olean,$(SDK_LEAN_NAMES))
FLOW_SUB_OLEANS := $(CORE_OLEANS) $(SDK_OLEANS)
CORE_LEAN_CHECKS := $(patsubst %,$(OLEAN_DIR)/Flow/%.checked,$(CORE_LEAN_NAMES))
SDK_LEAN_CHECKS := $(patsubst %,$(OLEAN_DIR)/Flow/%.checked,$(SDK_LEAN_NAMES))
FLOW_CHECKS := $(CORE_LEAN_CHECKS) $(SDK_LEAN_CHECKS) $(OLEAN_DIR)/Flow.checked $(OLEAN_DIR)/Core/CoreSoundness.checked

.DEFAULT_GOAL := all
ALL_DEPS := $(BUILD_DIR)/libsearu.a $(BUILD_DIR)/libflow_sdk.a $(BUILD_DIR)/libflow_core.a $(BUILD_DIR)/flow $(BUILD_DIR)/core_cli $(BUILD_DIR)/test_core_ring0
ifeq ($(LEAN),true)
ALL_DEPS += $(OLEAN_DIR)/Flow.olean $(OLEAN_DIR)/Core/CoreSoundness.olean
endif

.PHONY: all lean fast-lean core-lean core-test ring0 oracle self-opt test test-zero-lean test-lean test-all verify fast-verify install uninstall clean

all: $(ALL_DEPS)

lean: $(OLEAN_DIR)/Flow.olean $(OLEAN_DIR)/Core/CoreSoundness.olean

$(OLEAN_DIR)/Flow/%.checked: $(OLEAN_DIR)/Flow/%.olean
	LEAN_PATH=$(OLEAN_DIR) $(LEANCHECKER) Flow.$* && touch $@

$(OLEAN_DIR)/Flow.checked: $(OLEAN_DIR)/Flow.olean
	LEAN_PATH=$(OLEAN_DIR) $(LEANCHECKER) Flow && touch $@

$(OLEAN_DIR)/Core/CoreSoundness.checked: $(OLEAN_DIR)/Core/CoreSoundness.olean
	LEAN_PATH=$(OLEAN_DIR) $(LEANCHECKER) Core.CoreSoundness && touch $@

fast-lean: $(FLOW_CHECKS)
	@echo "  [Fast-Lean] All 16 Flow + CoreSoundness modules leanchecker verified (incremental)"

$(BUILD_DIR):
	@mkdir -p $(BUILD_DIR)

$(OLEAN_DIR)/Flow:
	@mkdir -p $(OLEAN_DIR)/Flow

# --- Layer 0 (`core/lean`): Pure Mathematics (zero IO, zero codegen) ---

$(OLEAN_DIR)/Flow/Core.olean: $(CORE_LEAN_DIR)/Flow/Core.lean | $(OLEAN_DIR)/Flow
	$(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/BitAlgebra.olean: $(CORE_LEAN_DIR)/Flow/BitAlgebra.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Bundle.olean: $(CORE_LEAN_DIR)/Flow/Bundle.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Interval.olean: $(CORE_LEAN_DIR)/Flow/Interval.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/FiniteSum.olean: $(CORE_LEAN_DIR)/Flow/FiniteSum.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/CholeskySDD.olean: $(CORE_LEAN_DIR)/Flow/CholeskySDD.lean $(OLEAN_DIR)/Flow/FiniteSum.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/ParityCAR.olean: $(CORE_LEAN_DIR)/Flow/ParityCAR.lean | $(OLEAN_DIR)/Flow
	$(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Math.olean: $(CORE_LEAN_DIR)/Flow/Math.lean $(OLEAN_DIR)/Flow/Core.olean $(OLEAN_DIR)/Flow/BitAlgebra.olean $(OLEAN_DIR)/Flow/Bundle.olean $(OLEAN_DIR)/Flow/Interval.olean $(OLEAN_DIR)/Flow/FiniteSum.olean $(OLEAN_DIR)/Flow/CholeskySDD.olean $(OLEAN_DIR)/Flow/ParityCAR.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

# --- Layer 1 (`sdk/lean`): Engineering Emitters, 512b Schema ABI & Morphism IR ---

$(OLEAN_DIR)/Flow/Emit.olean: $(SDK_LEAN_DIR)/Flow/Emit.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Schema.olean: $(SDK_LEAN_DIR)/Flow/Schema.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Morphism.olean: $(SDK_LEAN_DIR)/Flow/Morphism.lean $(OLEAN_DIR)/Flow/Core.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Canonical.olean: $(SDK_LEAN_DIR)/Flow/Canonical.lean $(OLEAN_DIR)/Flow/Morphism.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/SboxCertBundle.olean: $(SDK_LEAN_DIR)/Flow/SboxCertBundle.lean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow/Sdk.olean: $(SDK_LEAN_DIR)/Flow/Sdk.lean $(OLEAN_DIR)/Flow/Math.olean $(OLEAN_DIR)/Flow/Emit.olean $(OLEAN_DIR)/Flow/Schema.olean $(OLEAN_DIR)/Flow/Morphism.olean $(OLEAN_DIR)/Flow/Canonical.olean $(OLEAN_DIR)/Flow/SboxCertBundle.olean | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Flow.olean: $(SDK_LEAN_DIR)/Flow.lean $(OLEAN_DIR)/Flow/Sdk.olean $(FLOW_SUB_OLEANS) | $(OLEAN_DIR)/Flow
	LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --root=$(SDK_LEAN_DIR) -o $@ $<

$(OLEAN_DIR)/Core:
	@mkdir -p $(OLEAN_DIR)/Core

$(OLEAN_DIR)/Core/CoreSoundness.olean: $(CORE_LEAN_DIR)/Core/CoreSoundness.lean | $(OLEAN_DIR)/Core
	$(LEAN_BIN) -DwarningAsError=true --root=$(CORE_LEAN_DIR) -o $@ $<

# --- Layer 0 C Ring-0 Objects (`-Icore` only; ZERO `-Isdk`) ---

$(BUILD_DIR)/flow_ring0.o: $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "flow.h"\n' | $(CC) $(FREESTANDING_CFLAGS) -x c -I$(CORE_DIR) -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding Ring-0 object:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](b\.(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)|cbn?z|tbn?z|j(e|ne|z|nz|g|ge|l|le|a|ae|b|be|s|ns|o|no))[[:space:]]' || \
		(echo "ERROR: Conditional branch instruction emitted in Ring-0 kernel!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in Ring-0 kernel!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in Ring-0 kernel!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/searu_ring0.o: $(CORE_DIR)/searu.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "searu.h"\n' | $(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -DSEARU_EXPORT_RING0=1 -x c -I$(CORE_DIR) -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding SEARU Ring-0 object:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](b\.(eq|ne|cs|hs|cc|lo|mi|pl|vs|vc|hi|ls|ge|lt|gt|le)|cbn?z|tbn?z|j(e|ne|z|nz|g|ge|l|le|a|ae|b|be|s|ns|o|no))[[:space:]]' || \
		(echo "ERROR: Conditional branch instruction emitted in SEARU Ring-0 kernel!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in SEARU Ring-0 kernel!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in SEARU Ring-0 kernel!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/searu_solvers.o: $(CORE_DIR)/searu.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "searu.h"\n' | $(CC) $(SEARU_LIB_CFLAGS) -DSEARU_EXPORT_SOLVERS=1 -x c -I$(CORE_DIR) -c - -o $@

$(BUILD_DIR)/libsearu.a: $(BUILD_DIR)/searu_ring0.o $(BUILD_DIR)/searu_solvers.o
	rm -f $@
	ar rcs $@ $(BUILD_DIR)/searu_ring0.o $(BUILD_DIR)/searu_solvers.o
	@! nm -u $@ | grep -Eq '(^|[^A-Za-z0-9_])(_?malloc|_?calloc|_?realloc|_?free|_?strtod|_?strtof|_?atof|__u?divti3|__u?modti3)(@|$$)' || \
		(echo "ERROR: Forbidden runtime/heap/float symbol in libsearu.a!" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in libsearu.a!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in libsearu.a!" && objdump -d $@ && exit 1)

# --- Layer 1 SDK Objects (Freestanding `flow_ir_wire.h` + `flow_ir.h` + `searu_mc_gf2.h`) ---

$(BUILD_DIR)/flow_ir_wire_ring0.o: $(SDK_DIR)/flow_ir_wire.h | $(BUILD_DIR)
	printf '#include "flow_ir_wire.h"\nsize_t flow_ir_wire_ring0_probe(uint8_t *buf, const uint32_t ins[3]);\nsize_t flow_ir_wire_ring0_probe(uint8_t *buf, const uint32_t ins[3]) { flow_ir_wire_write_header(buf, FLOW_IR_MULT_LINEAR, FLOW_IR_FLAG_CLEAN, 4U, 2U, 1U, 2U, 0U, "ring0_wire"); flow_ir_wire_write_val(buf + FLOW_IR_HEADER_BYTES, 8U, 0U, "v0"); flow_ir_wire_write_op(buf + FLOW_IR_HEADER_BYTES + FLOW_IR_VAL_WIRE_B, FLOW_IR_OP_XOR_VEC, 2U, 2U, ins, 0U, 0U, 0ULL, 0ULL, 0ULL, 0ULL); return flow_ir_wire_seal_trailer(buf, FLOW_IR_WIRE_BODY_BYTES(4U, 2U, 1U, 2U, 0U)); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_ir_wire_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_ir_wire_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_ir_wire_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_wire_pack_ring0.o: $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_ir_wire.h | $(BUILD_DIR)
	printf '#include "flow_wire_pack.h"\nbool flow_wire_pack_ring0_probe(const uint64_t (*in_cells)[8], uint32_t n, uint8_t *wire, size_t cap, size_t *wlen, uint64_t (*out_cells)[8], uint32_t *out_n);\nbool flow_wire_pack_ring0_probe(const uint64_t (*in_cells)[8], uint32_t n, uint8_t *wire, size_t cap, size_t *wlen, uint64_t (*out_cells)[8], uint32_t *out_n) { return flow_arena_pack_cells(in_cells, n, wire, cap, wlen) && flow_arena_unpack_cells(wire, *wlen, out_cells, n, out_n); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_wire_pack_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_wire_pack_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_wire_pack_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_data_envelope_ring0.o: $(SDK_DIR)/flow_data_envelope.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_ir_wire.h | $(BUILD_DIR)
	printf '#include "flow_data_envelope.h"\nbool flow_data_envelope_ring0_probe(flow_data_env_hdr_t *hdr, const uint8_t *raw, size_t total_len, const flow_data_env_hdr_t **out_hdr, const uint8_t **out_pay);\nbool flow_data_envelope_ring0_probe(flow_data_env_hdr_t *hdr, const uint8_t *raw, size_t total_len, const flow_data_env_hdr_t **out_hdr, const uint8_t **out_pay) { return flow_data_env_init_hdr(hdr, UINT64_C(1), UINT64_C(2), 4U, 1U, 4U, 0U, raw) && flow_data_env_validate(raw, total_len, UINT64_C(1), out_hdr, out_pay); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_data_envelope_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_data_envelope_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_data_envelope_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_ir_ring0.o: $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_ir_wire.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "flow_ir.h"\nbool flow_ir_ring0_probe(flow_ir_prog_t *p, const uint8_t *buf, size_t len, uint8_t *pk_buf, size_t pk_cap, size_t *pk_len, const uint64_t *inv, uint64_t *outv, flow_ir_dag_stats_t *st);\nbool flow_ir_ring0_probe(flow_ir_prog_t *p, const uint8_t *buf, size_t len, uint8_t *pk_buf, size_t pk_cap, size_t *pk_len, const uint64_t *inv, uint64_t *outv, flow_ir_dag_stats_t *st) { return flow_ir_load_bytes(p, buf, len) && flow_ir_validate(p) && flow_ir_encode_packed_bytes(p, pk_buf, pk_cap, pk_len) && flow_ir_admits_unitary(p) && flow_ir_analyze_dag(p, st) && flow_ir_eval_u64(p, inv, outv); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_ir_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_ir_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_ir_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/searu_mc_gf2.o: $(SDK_DIR)/searu_mc_gf2.h $(CORE_DIR)/searu.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "searu_mc_gf2.h"\n' | $(CC) $(SEARU_LIB_CFLAGS) -DSEARU_EXPORT_MC_GF2=1 -x c -I$(CORE_DIR) -I$(SDK_DIR) -c - -o $@

$(BUILD_DIR)/libflow_sdk.a: $(BUILD_DIR)/searu_mc_gf2.o
	rm -f $@
	ar rcs $@ $(BUILD_DIR)/searu_mc_gf2.o
	@! nm -u $@ | grep -Eq '(^|[^A-Za-z0-9_])(_?malloc|_?calloc|_?realloc|_?free|_?strtod|_?strtof|_?atof|__u?divti3|__u?modti3)(@|$$)' || \
		(echo "ERROR: Forbidden runtime/heap/float symbol in libflow_sdk.a!" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in libflow_sdk.a!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in libflow_sdk.a!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_cholesky_sdd_ring0.o: $(CORE_DIR)/flow_cholesky_sdd.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "flow_cholesky_sdd.h"\nint flow_chol_probe(int n, const int64_t *A, const int64_t *L, int64_t *mu);\nint flow_chol_probe(int n, const int64_t *A, const int64_t *L, int64_t *mu) { return flow_cholesky_sdd_floor_i64(n, 64, A, L, mu); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in flow_cholesky_sdd_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_cholesky_sdd_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_cholesky_sdd_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_ir_builder_ring0.o: $(SDK_DIR)/flow_ir_builder.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_wire.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "flow_ir_builder.h"\nbool flow_builder_probe(flow_ir_builder_ws_t *ws, uint64_t c);\nbool flow_builder_probe(flow_ir_builder_ws_t *ws, uint64_t c) { flow_ir_builder_init(ws, "probe"); uint32_t v = flow_ir_emit_const(&ws->ir_prog, 16U, c, "c0"); ws->ir_prog.outputs[0] = v; ws->ir_prog.num_outputs = 1U; return flow_ir_builder_seal(ws); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in flow_ir_builder_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_ir_builder_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_ir_builder_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_sha256_ring0.o: $(SDK_DIR)/flow_sha256.h | $(BUILD_DIR)
	printf '#include "flow_sha256.h"\nvoid flow_sha_probe(const void *d, size_t len, char out[65]);\nvoid flow_sha_probe(const void *d, size_t len, char out[65]) { flow_sha256_bytes_hex(d, len, out); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in flow_sha256_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_sha256_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_sha256_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_schema_ring0.o: $(SDK_DIR)/flow_schema.h $(SDK_DIR)/flow_schema_emit.h $(CORE_DIR)/flow_schema_rt.h | $(BUILD_DIR)
	printf '#include "flow_schema.h"\n#include "flow_schema_emit.h"\nflow_schema_fiber_t p_ar(const char *s, size_t n, flow_arena_spec_t *a, char *b, size_t c);\nflow_schema_fiber_t p_ar(const char *s, size_t n, flow_arena_spec_t *a, char *b, size_t c) { flow_schema_fiber_t f = flow_schema_parse_arena(s, n, a); if (f.code == FLOW_SCHEMA_OK) { (void)flow_schema_emit_arena_c17(a, b, c, 0); } return f; }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in flow_schema_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_schema_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_schema_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_ir_asm_ring0.o: $(SDK_DIR)/flow_ir_asm.h $(SDK_DIR)/flow_ir_emit.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_wire.h $(SDK_DIR)/flow_schema.h $(SDK_DIR)/flow_schema_emit.h $(CORE_DIR)/flow.h $(CORE_DIR)/flow_opt_params.h | $(BUILD_DIR)
	printf '#include "flow_ir_asm.h"\n#include "flow_ir_emit.h"\nflow_ir_asm_status_t p_ir(const char *s, size_t n, flow_ir_prog_t *p, flow_ir_asm_ctx_t *ctx, char *b, size_t c);\nflow_ir_asm_status_t p_ir(const char *s, size_t n, flow_ir_prog_t *p, flow_ir_asm_ctx_t *ctx, char *b, size_t c) { flow_ir_asm_status_t st = flow_ir_asm_parse(s, n, p, ctx); if (st.code == FLOW_IR_ASM_OK) { (void)flow_ir_emit_c17(p, "k", b, c, 0); } return st; }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in flow_ir_asm_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_ir_asm_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_ir_asm_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_snf_ring0.o: $(SDK_DIR)/flow_snf_ring0.h | $(BUILD_DIR)
	printf '#include "flow_snf_ring0.h"\nint flow_snf_probe(const int64_t *m, uint32_t r, uint32_t c, uint32_t *rk, uint32_t *tc, int64_t inv[FLOW_SNF_MAX_N], uint64_t tor[FLOW_SNF_MAX_N]);\nint flow_snf_probe(const int64_t *m, uint32_t r, uint32_t c, uint32_t *rk, uint32_t *tc, int64_t inv[FLOW_SNF_MAX_N], uint64_t tor[FLOW_SNF_MAX_N]) { (void)flow_sdiv_i64(inv[0], (int64_t)flow_gcd_u64(r + 1U, c + 1U)); return flow_snf_i64_raw(m, r, c, FLOW_SNF_MAX_N, rk, tc, inv, tor); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_snf_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_snf_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_snf_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_gram_walsh_ring0.o: $(SDK_DIR)/flow_gram_walsh_ring0.h | $(BUILD_DIR)
	printf '#include "flow_gram_walsh_ring0.h"\nint flow_gw_probe(uint32_t n, const int64_t *q, const int64_t *u, const int64_t *v, flow_gram_res_t *out, uint64_t tt, int32_t w[64], int32_t *ma, uint64_t *p, uint64_t *u2);\nint flow_gw_probe(uint32_t n, const int64_t *q, const int64_t *u, const int64_t *v, flow_gram_res_t *out, uint64_t tt, int32_t w[64], int32_t *ma, uint64_t *p, uint64_t *u2) { int r1 = flow_gram_congruence_i128(n, q, u, v, out); int r2 = flow_fwht_u64_tt(n, tt, w, ma, p, u2); return r1 + r2; }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_gram_walsh_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_gram_walsh_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_gram_walsh_ring0.o!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/flow_lat4_holonomy_ring0.o: $(SDK_DIR)/flow_lat4_holonomy_ring0.h | $(BUILD_DIR)
	printf '#include "flow_lat4_holonomy_ring0.h"\nuint32_t flow_lat4_probe(uint8_t x, uint8_t y, uint8_t z);\nuint32_t flow_lat4_probe(uint8_t x, uint8_t y, uint8_t z) { return (uint32_t)flow_lat4_flip(x) + (uint32_t)flow_lat4_dual(x) + (uint32_t)flow_lat4_meet_t(x, y) + (uint32_t)flow_lat4_join_t(x, y) + (uint32_t)flow_lat4_meet_k(x, y) + (uint32_t)flow_lat4_join_k(x, y) + (uint32_t)flow_lat4_le_t(x, y) + (uint32_t)flow_lat4_le_k(x, y) + (uint32_t)flow_z4_cycle3(x, y, z) + (uint32_t)flow_z4_path_defect3(x, y, z) + (uint32_t)flow_v4_cycle3(x, y, z) + (uint32_t)flow_z4_is_coboundary3(x, y, z) + (uint32_t)flow_v4_is_coboundary3(x, y, z); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(SDK_DIR) -x c -c - -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in freestanding flow_lat4_holonomy_ring0.o:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in flow_lat4_holonomy_ring0.o!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in flow_lat4_holonomy_ring0.o!" && objdump -d $@ && exit 1)

CORE_RING0_OBJS := $(BUILD_DIR)/core_lattice_ring0.o $(BUILD_DIR)/core_topology_ring0.o \
                  $(BUILD_DIR)/core_envelope_ring0.o $(BUILD_DIR)/core_wal_ring0.o

$(BUILD_DIR)/core_%_ring0.o: $(CORE_DIR)/core_%.c $(CORE_DIR)/core_ring0.h $(CORE_DIR)/core_inline.h | $(BUILD_DIR)
	$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -Wconversion -I$(CORE_DIR) -c $< -o $@
	@test -z "$$(nm -u $@)" || (echo "ERROR: Undefined symbols in $@:" && nm -u $@ && exit 1)
	@! objdump -d $@ | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in $@!" && objdump -d $@ && exit 1)
	@! objdump -d $@ | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in $@!" && objdump -d $@ && exit 1)

$(BUILD_DIR)/libflow_core.a: $(CORE_RING0_OBJS)
	rm -f $@
	ar rcs $@ $(CORE_RING0_OBJS)
	@! nm -u $@ | grep -Eq '(^|[^A-Za-z0-9_])(_?malloc|_?calloc|_?realloc|_?free|_?strtod|_?strtof|_?atof|__u?divti3|__u?modti3)(@|$$)' || \
		(echo "ERROR: Forbidden runtime/heap/float symbol in libflow_core.a!" && nm -u $@ && exit 1)

$(BUILD_DIR)/core_cli: tests/core_cli.c $(BUILD_DIR)/libflow_core.a $(CORE_DIR)/core_ring0.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -Wconversion -I$(CORE_DIR) tests/core_cli.c $(BUILD_DIR)/libflow_core.a -o $@

$(BUILD_DIR)/test_core_ring0: tests/test_core_ring0.c $(BUILD_DIR)/libflow_core.a $(CORE_DIR)/core_ring0.h | $(BUILD_DIR)
	$(CC) $(CFLAGS) -Wconversion -I$(CORE_DIR) tests/test_core_ring0.c $(BUILD_DIR)/libflow_core.a -o $@

ring0: $(BUILD_DIR)/flow_ring0.o $(BUILD_DIR)/searu_ring0.o $(BUILD_DIR)/libsearu.a $(BUILD_DIR)/libflow_core.a $(BUILD_DIR)/flow_cholesky_sdd_ring0.o $(BUILD_DIR)/flow_ir_wire_ring0.o $(BUILD_DIR)/flow_wire_pack_ring0.o $(BUILD_DIR)/flow_data_envelope_ring0.o $(BUILD_DIR)/flow_ir_ring0.o $(BUILD_DIR)/flow_ir_builder_ring0.o $(BUILD_DIR)/flow_sha256_ring0.o $(BUILD_DIR)/flow_schema_ring0.o $(BUILD_DIR)/flow_ir_asm_ring0.o $(BUILD_DIR)/flow_snf_ring0.o $(BUILD_DIR)/flow_gram_walsh_ring0.o $(BUILD_DIR)/flow_lat4_holonomy_ring0.o $(BUILD_DIR)/libflow_sdk.a
	@rm -rf $(BUILD_DIR)/no_opt_probe && mkdir -p $(BUILD_DIR)/no_opt_probe && cp $(CORE_DIR)/flow.h $(BUILD_DIR)/no_opt_probe/
	@if (cd $(BUILD_DIR)/no_opt_probe && printf '#include "flow.h"\n' | $(CC) -std=c17 -I. -x c -fsyntax-only - 2>/dev/null); then rm -rf $(BUILD_DIR)/no_opt_probe; echo "ERROR: flow.h silently compiled without flow_opt_params.h!" >&2; exit 1; fi
	@rm -rf $(BUILD_DIR)/no_opt_probe
	@echo "=== [Gate 1] Freestanding Core & IR Pure-GPR Gate (0 undef, 0 branches, 0 udiv, 0 BLR, 0 FPU/SIMD) ==="

$(BUILD_DIR)/flow: $(SDK_DIR)/flow_cli.c $(CORE_DIR)/flow.h $(CORE_DIR)/flow_schema_rt.h $(CORE_DIR)/searu.h $(CORE_DIR)/flow_opt_params.h $(SDK_DIR)/flow_ir_wire.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_io.h $(SDK_DIR)/searu_mc_gf2.h $(SDK_DIR)/flow_ir_synth.h $(SDK_DIR)/flow_schema.h $(SDK_DIR)/flow_schema_emit.h $(SDK_DIR)/flow_ir_asm.h $(SDK_DIR)/flow_ir_emit.h $(BUILD_DIR)/libsearu.a $(BUILD_DIR)/libflow_sdk.a | $(BUILD_DIR)
	$(CC) $(CFLAGS) -mgeneral-regs-only -fsanitize=signed-integer-overflow,shift,bounds,null,return,unreachable -fsanitize-trap=all -DSEARU_EXPORT_RING0=1 -DSEARU_EXPORT_SOLVERS=1 -I$(CORE_DIR) -I$(SDK_DIR) $(SDK_DIR)/flow_cli.c $(BUILD_DIR)/libsearu.a $(BUILD_DIR)/libflow_sdk.a -o $@
	@! nm -u $@ | grep -Eq '(^|[^A-Za-z0-9_])(_?malloc|_?calloc|_?realloc|_?free|_?strtod|_?strtof|_?atof)(@|$$)' || \
		(echo "ERROR: Heap or float symbol leaked into universal flow CLI!" && nm -u $@ && exit 1)

self-opt: $(BUILD_DIR)/flow
	./$(BUILD_DIR)/flow self-opt $(CORE_DIR)/flow_opt_params.h
	$(MAKE) test

oracle: $(BUILD_DIR)/flow $(BUILD_DIR)/core_cli
	@echo "=== [Gate 4] External Oracle Verification (FLWA Data-Envelope + Wire Pack + Core Primitives) ==="
	@CC="$(CC)" CXX="$(CXX)" python3 oracles/verify_flow_oracle.py
	@python3 oracles/verify_core_oracle.py

core-test: $(BUILD_DIR)/test_core_ring0 $(BUILD_DIR)/core_cli
	@./$(BUILD_DIR)/test_core_ring0
	@./$(BUILD_DIR)/core_cli selftest
	@./$(BUILD_DIR)/core_cli wal-demo
	@./$(BUILD_DIR)/core_cli dag-demo

core-lean: $(OLEAN_DIR)/Core/CoreSoundness.olean
	@LEAN_PATH=$(OLEAN_DIR) $(LEANCHECKER) Core.CoreSoundness
	@! grep -Eq '\b(sorry|axiom|native_decide)\b' $(CORE_LEAN_DIR)/Core/CoreSoundness.lean || \
		(echo "ERROR: proof hole detected in CoreSoundness.lean!" >&2 && exit 1)
	@echo "  [Core-Lean] Core.CoreSoundness leanchecker PASS (0 sorry/axiom/native_decide)"

test-zero-lean: all ring0 oracle
	@echo "=== [Gate 0] Strict Layer Isolation (core vs sdk) & Anti-Domain-Laundering Gate ==="
	@! grep -En '<stdio\.h>|#ifdef[[:space:]]+SEARU_H|searu_mc|SEARU_MC' $(CORE_DIR)/*.h || \
		(echo "ERROR: stdio, #ifdef SEARU_H, or MC synthesizer leaked into core/*.h!" >&2 && exit 1)
	@! grep -En '<stdio\.h>|#ifdef[[:space:]]+SEARU_H' $(SDK_DIR)/flow_ir_wire.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_data_envelope.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_builder.h $(SDK_DIR)/flow_sha256.h $(SDK_DIR)/flow_snf_ring0.h $(SDK_DIR)/flow_gram_walsh_ring0.h $(SDK_DIR)/flow_lat4_holonomy_ring0.h $(SDK_DIR)/flow_schema.h $(SDK_DIR)/flow_schema_emit.h $(SDK_DIR)/flow_ir_asm.h $(SDK_DIR)/flow_ir_emit.h || \
		(echo "ERROR: host stdio.h or SEARU_H guard leaked into freestanding SDK header" >&2 && exit 1)
	@! grep -En '#ifdef[[:space:]]+SEARU_H' $(SDK_DIR)/flow_ir_synth.h || \
		(echo "ERROR: Order-dependent #ifdef SEARU_H guard leaked into sdk/flow_ir_synth.h!" >&2 && exit 1)
	@! grep -Eiq '\b(Silicon|Quantum|Spatial|Market|TAIFEX|Sky130|Euv7|Sic800v|Flexbox|BeerLambert|Bloom|Hohfeld|Hume|Bilattice|Penumbra|straddle|posLots|netPnl|roundtripFriction|bidQ16|askQ16|maxQuote|kurtosis|contrast_ducking|GuardBatch|admitGuard)\b' $(CORE_DIR)/*.h $(SDK_DIR)/*.h $(SDK_DIR)/*.c || \
		(echo "ERROR: Domain-specific or domain-laundered identifier leaked into FLOW C core/sdk!" >&2 && exit 1)
	@echo "=== [Gate 2/3 Zero-Lean] SEARU Self-Verify, Freestanding Schema (.fspec -> C17/WGSL/SMT2/Lean), FIR Asm (.fasm -> .fir -> synth -> C17/SMT2) ==="
	@./$(BUILD_DIR)/flow --version | grep -q 'FLOW $(FLOW_VERSION)'
	@./$(BUILD_DIR)/flow searu-verify
	@mkdir -p $(BUILD_DIR)/ir_gate
	@./$(BUILD_DIR)/flow schema check tests/synth_arena.fspec
	@./$(BUILD_DIR)/flow schema check tests/synth_bundle.fspec
	@./$(BUILD_DIR)/flow schema check tests/synth_contract.fspec
	@./$(BUILD_DIR)/flow schema fmt --check tests/synth_arena.fspec
	@./$(BUILD_DIR)/flow schema fmt --check tests/synth_bundle.fspec
	@./$(BUILD_DIR)/flow schema fmt --check tests/synth_contract.fspec
	@./$(BUILD_DIR)/flow schema emit c17 tests/synth_arena.fspec $(BUILD_DIR)/ir_gate/synth_arena_abi.h
	@./$(BUILD_DIR)/flow schema emit wgsl tests/synth_arena.fspec $(BUILD_DIR)/ir_gate/synth_arena.wgsl
	@./$(BUILD_DIR)/flow schema emit smt2 tests/synth_arena.fspec $(BUILD_DIR)/ir_gate/synth_arena.smt2
	@./$(BUILD_DIR)/flow schema emit lean tests/synth_arena.fspec $(BUILD_DIR)/ir_gate/SynthArenaCert.lean
	@./$(BUILD_DIR)/flow schema emit c17 tests/synth_bundle.fspec $(BUILD_DIR)/ir_gate/synth_bundle_abi.h
	@./$(BUILD_DIR)/flow schema emit smt2 tests/synth_bundle.fspec $(BUILD_DIR)/ir_gate/synth_bundle.smt2
	@./$(BUILD_DIR)/flow schema emit c17 tests/synth_contract.fspec $(BUILD_DIR)/ir_gate/synth_contract_abi.h --discharged
	@./$(BUILD_DIR)/flow schema emit smt2 tests/synth_contract.fspec $(BUILD_DIR)/ir_gate/synth_contract.smt2
	@printf '#include "synth_contract_abi.h"\nint synth_contract_probe(int64_t bal, int64_t amt, int64_t next);\nint synth_contract_probe(int64_t bal, int64_t amt, int64_t next) { return flow_contract_synth_transfer_pre_holds(bal, amt, next) ? 1 : 0; }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(BUILD_DIR)/ir_gate -x c -c - -o $(BUILD_DIR)/ir_gate/synth_contract_ring0.o
	@! grep -Eq '(<string\.h>|memcpy)' $(BUILD_DIR)/ir_gate/synth_arena_abi.h || \
		(echo "ERROR: <string.h> or memcpy leaked into freestanding synth_arena_abi.h!" >&2 && exit 1)
	@! grep -Eq '\b(u64|i64)\b' $(BUILD_DIR)/ir_gate/synth_arena.wgsl || \
		(echo "ERROR: Forbidden 64-bit WGSL type emitted by flow_schema_emit!" >&2 && exit 1)
	@if command -v naga >/dev/null 2>&1; then \
		naga $(BUILD_DIR)/ir_gate/synth_arena.wgsl $(BUILD_DIR)/ir_gate/synth_arena.spv && rm -f $(BUILD_DIR)/ir_gate/synth_arena.spv; \
		echo "  [WGSL] naga shader validation PASS"; \
	fi
	@printf '#include "synth_arena_abi.h"\nvoid schema_ring0_probe(uint8_t out_pkt[64], const synth_pkt_t *in_pkt, synth_pkt_t *out_s, const synth_pkt_p_t *in_pp, synth_pkt_p_t *out_pp);\nvoid schema_ring0_probe(uint8_t out_pkt[64], const synth_pkt_t *in_pkt, synth_pkt_t *out_s, const synth_pkt_p_t *in_pp, synth_pkt_p_t *out_pp) { uint8_t tmp[64]; synth_arena_pkt_pack_bytes(out_pkt, in_pkt); synth_arena_pkt_unpack_bytes(out_pkt, out_s); synth_arena_pkt_p_pack_bytes(tmp, in_pp); synth_arena_pkt_p_unpack_bytes(tmp, out_pp); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -I$(BUILD_DIR)/ir_gate -x c -c - -o $(BUILD_DIR)/ir_gate/synth_schema_ring0.o
	@test -z "$$(nm -u $(BUILD_DIR)/ir_gate/synth_schema_ring0.o)" || \
		(echo "ERROR: Undefined symbols in freestanding synth_schema_ring0.o:" && nm -u $(BUILD_DIR)/ir_gate/synth_schema_ring0.o && exit 1)
	@! objdump -d $(BUILD_DIR)/ir_gate/synth_schema_ring0.o | grep -Eq '[[:space:]](udiv|sdiv|divq?|idivq?|blr|br)[[:space:]]' || \
		(echo "ERROR: Division or indirect jump/call emitted in synth_schema_ring0.o!" && objdump -d $(BUILD_DIR)/ir_gate/synth_schema_ring0.o && exit 1)
	@! objdump -d $(BUILD_DIR)/ir_gate/synth_schema_ring0.o | grep -Eq '([[:space:]]|%)(fadd|fsub|fmul|fdiv|scvtf|ucvtf|fcvtzs|fcvtzu|fcmp|fmov|addsd|subsd|mulsd|divsd|cvtsi2sd|cvttsd2si|xmm[0-9]|ymm[0-9]|zmm[0-9])' || \
		(echo "ERROR: FPU/SIMD instruction emitted in synth_schema_ring0.o!" && objdump -d $(BUILD_DIR)/ir_gate/synth_schema_ring0.o && exit 1)
	@./$(BUILD_DIR)/flow fir asm tests/synth_mul4.fasm $(BUILD_DIR)/ir_gate/synth_mul4.fir
	@./$(BUILD_DIR)/flow fir asm tests/synth_inv4.fasm $(BUILD_DIR)/ir_gate/synth_inv4.fir
	@./$(BUILD_DIR)/flow fir asm tests/synth_lut5.fasm $(BUILD_DIR)/ir_gate/synth_lut5.fir
	@./$(BUILD_DIR)/flow fir asm tests/synth_lin.fasm $(BUILD_DIR)/ir_gate/synth_lin.fir
	@$(CC) $(SEARU_LIB_CFLAGS) -fno-jump-tables -mstack-probe-size=65536 -I$(CORE_DIR) -I$(SDK_DIR) -I$(BUILD_DIR)/ir_gate -DIR_GATE_DIR=\"$(BUILD_DIR)/ir_gate\" tests/zero_lean_gate_gen.c $(BUILD_DIR)/libflow_sdk.a -o $(BUILD_DIR)/ir_gate/zero_lean_gate_gen
	@$(BUILD_DIR)/ir_gate/zero_lean_gate_gen
	@./$(BUILD_DIR)/flow verify $(BUILD_DIR)/ir_gate/synth_bundle.flow > /dev/null
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_mul4.fir $(BUILD_DIR)/ir_gate/synth_mul4_opt.fir
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_inv4.fir $(BUILD_DIR)/ir_gate/synth_inv4_a5.fir
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_inv4.fir $(BUILD_DIR)/ir_gate/synth_inv4_d2.fir --max-depth 2
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_lut5.fir $(BUILD_DIR)/ir_gate/synth_lut5_opt.fir
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_quad_inv.fir $(BUILD_DIR)/ir_gate/synth_quad_a32.fir --name synth_quad_a32
	@./$(BUILD_DIR)/flow fir-synth $(BUILD_DIR)/ir_gate/synth_quad_inv.fir $(BUILD_DIR)/ir_gate/synth_quad_d4.fir --name synth_quad_d4 --max-depth 2
	@./$(BUILD_DIR)/flow fir emit c17 $(BUILD_DIR)/ir_gate/synth_mul4_opt.fir $(BUILD_DIR)/ir_gate/mul4_opt_kernel.h --name mul4_opt_k
	@printf '#include "mul4_opt_kernel.h"\nvoid mul4_probe(const uint64_t in[2], uint64_t out[1]);\nvoid mul4_probe(const uint64_t in[2], uint64_t out[1]) { mul4_opt_k(in, out); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -fno-jump-tables -I$(BUILD_DIR)/ir_gate -x c -c - -o $(BUILD_DIR)/ir_gate/mul4_opt_kernel.o
	@./$(BUILD_DIR)/flow fir equiv $(BUILD_DIR)/ir_gate/synth_mul4.fir $(BUILD_DIR)/ir_gate/synth_mul4_opt.fir $(BUILD_DIR)/ir_gate/equiv_mul4.smt2
	@./$(BUILD_DIR)/flow fir equiv $(BUILD_DIR)/ir_gate/synth_inv4.fir $(BUILD_DIR)/ir_gate/synth_inv4_a5.fir $(BUILD_DIR)/ir_gate/equiv_inv4.smt2
	@./$(BUILD_DIR)/flow fir equiv $(BUILD_DIR)/ir_gate/synth_lut5.fir $(BUILD_DIR)/ir_gate/synth_lut5_opt.fir $(BUILD_DIR)/ir_gate/equiv_lut5.smt2
	@./$(BUILD_DIR)/flow fir pack $(BUILD_DIR)/ir_gate/synth_quad_a32.fir $(BUILD_DIR)/ir_gate/synth_quad_a32.fir2 > /dev/null
	@./$(BUILD_DIR)/flow fir unpack $(BUILD_DIR)/ir_gate/synth_quad_a32.fir2 $(BUILD_DIR)/ir_gate/synth_quad_a32.rt.fir > /dev/null
	@cmp -s $(BUILD_DIR)/ir_gate/synth_quad_a32.fir $(BUILD_DIR)/ir_gate/synth_quad_a32.rt.fir || \
		(echo "ERROR: FIR2 pack/unpack roundtrip mismatch!" >&2 && exit 1)
	@./$(BUILD_DIR)/flow fir equiv $(BUILD_DIR)/ir_gate/synth_quad_a32.fir $(BUILD_DIR)/ir_gate/synth_quad_a32.fir2 $(BUILD_DIR)/ir_gate/equiv_fir2.smt2
	@./$(BUILD_DIR)/flow arena pack $(BUILD_DIR)/ir_gate/synth_bundle.flow $(BUILD_DIR)/ir_gate/synth_bundle.flwa > /dev/null
	@./$(BUILD_DIR)/flow arena unpack $(BUILD_DIR)/ir_gate/synth_bundle.flwa $(BUILD_DIR)/ir_gate/synth_bundle.rt.flow > /dev/null
	@cmp -s $(BUILD_DIR)/ir_gate/synth_bundle.flow $(BUILD_DIR)/ir_gate/synth_bundle.rt.flow || \
		(echo "ERROR: FLWA arena pack/unpack roundtrip mismatch!" >&2 && exit 1)
	@if command -v z3 >/dev/null 2>&1; then \
		for f in synth_arena.smt2 synth_bundle.smt2 equiv_mul4.smt2 equiv_inv4.smt2 equiv_lut5.smt2 equiv_fir2.smt2; do \
			res=$$(z3 "$(BUILD_DIR)/ir_gate/$$f"); \
			if [ "$$res" != "unsat" ]; then echo "Z3 PROOF FAILED on $$f: $$res"; exit 1; fi; \
		done; \
		res_c=$$(z3 "$(BUILD_DIR)/ir_gate/synth_contract.smt2" | tr '\n' ' '); \
		if [ "$$res_c" != "sat sat unsat " ]; then echo "Z3 CONTRACT FAILED: $$res_c"; exit 1; fi; \
		echo "  [Z3 SMT2] All schema + contract + QF_BV miter proofs PASS"; \
	else \
		echo "  [Z3 SMT2] z3 not found on PATH, skipped"; \
	fi
	@printf '#include "flow.h"\n#include "flow_cholesky_sdd.h"\n#include "flow_schema_rt.h"\n#include "flow_arena_common.h"\n#include "searu.h"\n#include "core_ring0.h"\n#include "core_inline.h"\nint core_cpp20_probe(void) { flow_cell c; flow_arena_cell_zero(c); return (int)sizeof(flow_cell) + (int)sizeof(flow_arena_cert_cell_t) + (int)sizeof(searu_result) + (int)flow_schema__u16_to_i16(1U) + (int)core_inline_b4_neg(CORE_B4_T) + (int)sizeof(core_wal_ledger_t); }\n' | \
		$(CXX) -x c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -iquote $(CORE_DIR) -c - -o $(BUILD_DIR)/ir_gate/cpp_core_probe.o
	@printf '#include "flow_domain_cli.h"\nint cli_c17_probe(void);\nint cli_c17_probe(void) { int64_t v = 0; uint8_t b[2] = {0x0AU, 0xFFU}; char hex[5]; flow_cli_format_hex(b, 2U, hex); (void)flow_cli_write_file_bytes("", b, 0U); (void)flow_cli_write_file_atomic_backup("", b, 0U, NULL); (void)flow_cli_restore_file_backup("", ""); return (flow_cli_parse_i64("42", &v) && hex[0] == '\''0'\'') ? (int)v : -1; }\n' | \
		$(CC) $(CFLAGS) -Wconversion -iquote $(SDK_DIR) -x c -c - -o $(BUILD_DIR)/ir_gate/c_domain_cli_probe.o
	@printf '#include "flow_domain_cli.h"\nint cli_cpp20_probe(void) { int64_t v = 0; uint8_t b[2] = {0x0AU, 0xFFU}; char hex[5]; flow_cli_format_hex(b, 2U, hex); (void)flow_cli_write_file_bytes("", b, 0U); (void)flow_cli_write_file_atomic_backup("", b, 0U, nullptr); (void)flow_cli_restore_file_backup("", ""); return (flow_cli_parse_i64("42", &v) && hex[0] == '\''0'\'') ? (int)v : -1; }\n' | \
		$(CXX) -x c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -iquote $(SDK_DIR) -c - -o $(BUILD_DIR)/ir_gate/cpp_domain_cli_probe.o
	@printf '#include "flow_arena_common.h"\nvoid flow_arena_common_probe(uint8_t out[64], const flow_arena_cert_cell_t *in, flow_arena_cert_cell_t *dst);\nvoid flow_arena_common_probe(uint8_t out[64], const flow_arena_cert_cell_t *in, flow_arena_cert_cell_t *dst) { flow_arena_cert_cell_pack_bytes(out, in); flow_arena_cert_cell_unpack_bytes(out, dst); }\n' | \
		$(CC) $(FREESTANDING_CFLAGS) -UFLOW_EXPORT_KERNEL -fno-jump-tables -I$(CORE_DIR) -x c -c - -o $(BUILD_DIR)/ir_gate/flow_arena_common_ring0.o
	@test -z "$$(nm -u $(BUILD_DIR)/ir_gate/flow_arena_common_ring0.o)" || \
		(echo "ERROR: Undefined symbols in freestanding flow_arena_common_ring0.o!" >&2 && exit 1)
	@printf '#include "flow_ir_wire.h"\n#include "flow_wire_pack.h"\n#include "flow_data_envelope.h"\nint wire_cpp20_probe(void) { return (int)FLOW_IR_WIRE_BYTES(23U, 5U, 4U, 18U, 0U) + (int)flow_arena_pack_max_bytes(4U) + (int)sizeof(flow_data_env_hdr_t); }\n' | \
		$(CXX) -x c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -iquote $(SDK_DIR) -c - -o $(BUILD_DIR)/ir_gate/cpp_wire_probe.o
	@printf '#include "flow_ir_synth.h"\n#include "flow_ir_builder.h"\n#include "flow_ir_io.h"\n#include "flow_sha256_io.h"\n#include "flow_cert_linalg.h"\n#include "flow_snf_ring0.h"\n#include "flow_gram_walsh_ring0.h"\n#include "flow_lat4_holonomy_ring0.h"\n#include "flow_schema.h"\n#include "flow_schema_emit.h"\n#include "flow_ir_asm.h"\n#include "flow_ir_emit.h"\n#include "synth_arena_abi.h"\n#include "synth_bundle_abi.h"\n#include "synth_contract_abi.h"\nint sdk_cpp20_probe(void) { return (int)sizeof(synth_pkt_t) + (int)sizeof(synth_arena_t) + (int)sizeof(synth_bundle_abi_t) + (int)flow_contract_synth_transfer_pre_holds(10, 5, 5) + (int)sizeof(flow_ir_prog_t) + (int)sizeof(flow_ir_builder_ws_t) + (int)sizeof(flow_ir_synth_ws_t) + (int)sizeof(flow_sha256_ctx_t) + (int)sizeof(searu_mc_plan) + (int)sizeof(searu_mc_slp_plan) + (int)sizeof(searu_mc_slp_ws) + (int)sizeof(flow_arena_spec_t) + (int)sizeof(flow_bundle_spec_t) + (int)sizeof(flow_contract_spec_t) + (int)sizeof(flow_ir_asm_ctx_t) + (int)sizeof(flow_wire_rec4_t) + (int)sizeof(flow_gram_res_t) + (int)flow_lat4_flip(1U) + (int)flow_z4_cycle3(1U, 2U, 3U); }\n' | \
		$(CXX) -x c++ -std=c++20 -Wall -Wextra -Wpedantic -Werror -iquote $(CORE_DIR) -iquote $(SDK_DIR) -I$(BUILD_DIR)/ir_gate -c - -o $(BUILD_DIR)/ir_gate/cpp_sdk_probe.o
	@printf '#include "searu_mc_gf2.h"\nint mc_export_cpp20_probe(searu_mc_slp_plan *slp, const searu_mc_spec *spec, const searu_mc_plan *plan, searu_mc_slp_ws *ws);\nint mc_export_cpp20_probe(searu_mc_slp_plan *slp, const searu_mc_spec *spec, const searu_mc_plan *plan, searu_mc_slp_ws *ws) { return (int)searu_mc_optimize_xor_slp(slp, spec, plan, 1U, ws); }\n' | \
		$(CXX) -x c++ -std=c++20 -DSEARU_EXPORT_MC_GF2=1 -Wall -Wextra -Wpedantic -Werror -iquote $(CORE_DIR) -iquote $(SDK_DIR) -c - -o $(BUILD_DIR)/ir_gate/cpp_mc_export_probe.o
	@$(CC) $(SEARU_LIB_CFLAGS) -fno-jump-tables -mstack-probe-size=65536 -DIR_GATE_DIR=\"$(BUILD_DIR)/ir_gate\" -I$(CORE_DIR) -I$(SDK_DIR) -I$(BUILD_DIR)/ir_gate -c tests/ir_schema_gate.c -o $(BUILD_DIR)/ir_gate/ir_test.o
	@! objdump -d $(BUILD_DIR)/ir_gate/ir_test.o | grep -Eq '[[:space:]](blr|br|udiv|sdiv)[[:space:]]' || (echo "ERROR: Forbidden br/blr/div in flow_ir!" >&2 && exit 1)
	@$(CC) $(SEARU_LIB_CFLAGS) $(BUILD_DIR)/ir_gate/ir_test.o -o $(BUILD_DIR)/ir_gate/ir_test
	@$(BUILD_DIR)/ir_gate/ir_test
	@$(CC) $(SEARU_LIB_CFLAGS) -fno-jump-tables -mstack-probe-size=65536 -DSEARU_EXPORT_MC_GF2=1 -I$(CORE_DIR) -I$(SDK_DIR) -c tests/test_searu_mc_sbox.c -o $(BUILD_DIR)/ir_gate/test_searu_mc_sbox.o
	@! objdump -d $(BUILD_DIR)/ir_gate/test_searu_mc_sbox.o | grep -Eq '[[:space:]](blr|br|udiv|sdiv)[[:space:]]' || (echo "ERROR: Forbidden br/blr/div in test_searu_mc_sbox!" >&2 && exit 1)
	@$(CC) $(SEARU_LIB_CFLAGS) $(BUILD_DIR)/ir_gate/test_searu_mc_sbox.o $(BUILD_DIR)/libflow_sdk.a -o $(BUILD_DIR)/ir_gate/test_searu_mc_sbox
	@$(BUILD_DIR)/ir_gate/test_searu_mc_sbox
	@$(CC) $(CFLAGS) -Wconversion -DDOMAIN_CLI_TEST_DIR=\"$(BUILD_DIR)/ir_gate\" -iquote $(SDK_DIR) tests/test_domain_cli.c -o $(BUILD_DIR)/ir_gate/test_domain_cli
	@$(BUILD_DIR)/ir_gate/test_domain_cli
	@$(MAKE) core-test
	@echo "================================================================================"
	@echo "   ALL FLOW v$(FLOW_VERSION) ZERO-LEAN VERIFICATION GATES PASSED"
	@echo "================================================================================"

test-lean: $(OLEAN_DIR)/Flow.olean core-lean test-zero-lean
	@echo "=== [Opt-In Lean 4 Track] Layer Isolation, Atlas, Duality, leanchecker, Hash Parity ==="
	@! grep -En 'IO\.|(:|→|->)[[:space:]]*IO\b|System\.FilePath|import Flow\.(Emit|Schema|Morphism|Canonical|SboxCertBundle|Sdk)' $(CORE_LEAN_SRCS) || \
		(echo "ERROR: IO or SDK import leaked into core/lean/!" >&2 && exit 1)
	@! grep -Eiq '\b(Silicon|Quantum|Spatial|Market|TAIFEX|Sky130|Euv7|Sic800v|Flexbox|BeerLambert|Bloom|Hohfeld|Hume|Bilattice|Penumbra|straddle|posLots|netPnl|roundtripFriction|bidQ16|askQ16|maxQuote|kurtosis|contrast_ducking|GuardBatch|admitGuard)\b' $(CORE_LEAN_SRCS) $(SDK_LEAN_SRCS) || \
		(echo "ERROR: Domain-specific or domain-laundered identifier leaked into FLOW Lean core/sdk!" >&2 && exit 1)
	@mkdir -p $(BUILD_DIR)/capsules
	@LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --run tests/atlas_gate.lean $(BUILD_DIR)/capsules
	@./$(BUILD_DIR)/flow verify $(BUILD_DIR)/capsules/surge.flow > /dev/null
	@long_comment="$$(printf '#%01100d9.0' 0)" && \
		out="$$(printf '%s\n4.0\n12.0\n9.0 0x0000\n1.0\n@swap 1 2 %s/harbor.cell\n@swap 1 3 %s/foreign.cell\n@swap 1 5 %s/harbor.cell\nq16:786432 0x0003\n-0.0000\n' "$$long_comment" "$(BUILD_DIR)/capsules" "$(BUILD_DIR)/capsules" "$(BUILD_DIR)/capsules" | \
		./$(BUILD_DIR)/flow run $(BUILD_DIR)/capsules/surge.flow)" && \
		printf '%s\n' "$$out" | grep -q 'step=1 chart=0 x=4.0000 dt=4.0000 r0=0.0000 mode=0x0001 epoch=1 status=0x01' && \
		printf '%s\n' "$$out" | grep -q 'step=2 chart=1 x=12.0000 dt=8.0000 r0=0.0000 mode=0x0001 epoch=2 status=0x01' && \
		printf '%s\n' "$$out" | grep -q 'step=3 chart=1 x=3.0000 dt=9.0000 r0=0.0000 mode=0x0001 epoch=3 status=0x01' && \
		printf '%s\n' "$$out" | grep -q 'step=4 chart=0 x=1.0000 dt=2.0000 r0=0.0000 mode=0x0001 epoch=4 status=0x01' && \
		printf '%s\n' "$$out" | grep -q '# swap slot=1 epoch=2 rejected' && \
		printf '%s\n' "$$out" | grep -q '# swap slot=1 epoch=3 rejected' && \
		printf '%s\n' "$$out" | grep -q '# swap slot=1 epoch=5 ok' && \
		printf '%s\n' "$$out" | grep -q 'step=5 chart=1 x=11.0000 dt=10.0000 r0=-1.0000 mode=0x0003 epoch=5 status=0x00' && \
		printf '%s\n' "$$out" | grep -q 'step=6 chart=1 x=1.0000 dt=10.0000 r0=2.0000 mode=0x0003 epoch=6 status=0x00'
	@LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --run docs/SymbioticDuality.lean
	@printf '%s\n' Flow $(patsubst %,Flow.%,$(CORE_LEAN_NAMES) $(SDK_LEAN_NAMES)) | \
		xargs -P $(JOBS) -I {} sh -c 'LEAN_PATH="$(OLEAN_DIR)" "$(LEANCHECKER)" "$$1" || exit 255' _ {}
	@awk 'index($$0,"sorry") && !index($$0,"sorryAx") {print "ERROR: sorry found in " FILENAME " at line " NR > "/dev/stderr"; bad=1} END {exit bad}' $(ALL_LEAN_SRCS)
	@printf 'import Flow.Math\n#check @Flow.Bundle.symbiotic_duality_complete\n' | \
		LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --stdin > /dev/null
	@python3 -c 'import glob, re; thms=[]; files=sorted(glob.glob("$(CORE_LEAN_DIR)/Flow/*.lean")+glob.glob("$(SDK_LEAN_DIR)/Flow/*.lean")); [ (ns:=[], [ (ns.append(m.group(1).split(".")) if (m:=re.match(r"^\s*namespace\s+(\S+)",l)) else (ns.pop() if (me:=re.match(r"^\s*end\s+(\S+)",l)) and ns and me.group(1)==".".join(ns[-1]) else (thms.append(".".join([x for xs in ns for x in xs]+[m2.group(1)])) if (m2:=re.match(r"^\s*theorem\s+(\S+)",l)) else None))) for l in open(p) ]) for p in files ]; assert len(thms) >= 50, f"Expected >=50 theorems, got {len(thms)}"; open("$(BUILD_DIR)/ir_gate/AxiomAuditFlow.lean","w").write("import Flow\n" + "".join(f"#print axioms {t}\n" for t in thms)); print(f"  [AUDIT] Collected {len(thms)} modular Flow core+sdk theorems for axiom verification")'
	@ax_f="$$(LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true $(BUILD_DIR)/ir_gate/AxiomAuditFlow.lean)" && \
		! printf '%s\n' "$$ax_f" | grep -q 'sorryAx' || (echo "ERROR: sorryAx detected in Flow modules!" >&2 && exit 1)
	@mkdir -p $(BUILD_DIR)/ir_gate_lean
	@LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true --run tests/ir_schema_gate.lean $(BUILD_DIR)/ir_gate_lean
	@h_c=$$($(BUILD_DIR)/flow schema hash tests/synth_arena.fspec) && \
		h_l=$$(grep '^#define SYNTH_ARENA_SCHEMA_HASH' $(BUILD_DIR)/ir_gate_lean/synth_arena_abi.h | sed -E 's/.*UINT64_C\((0x[0-9A-Fa-f]+)\).*/\1/') && \
		if [ "$$h_c" != "$$h_l" ]; then echo "ARENA HASH MISMATCH: C=$$h_c Lean=$$h_l" >&2; exit 1; fi
	@h_c2=$$($(BUILD_DIR)/flow schema hash tests/synth_bundle.fspec) && \
		h_l2=$$(grep '^#define SYNTH_BUNDLE_ABI_SCHEMA_HASH' $(BUILD_DIR)/ir_gate_lean/synth_bundle_abi.h | sed -E 's/.*UINT64_C\((0x[0-9A-Fa-f]+)\).*/\1/') && \
		if [ "$$h_c2" != "$$h_l2" ]; then echo "SPEC HASH MISMATCH: C=$$h_c2 Lean=$$h_l2" >&2; exit 1; fi
	@LEAN_PATH=$(OLEAN_DIR) $(LEAN_BIN) -DwarningAsError=true $(BUILD_DIR)/ir_gate/SynthArenaCert.lean
	@echo "================================================================================"
	@echo "   ALL FLOW v$(FLOW_VERSION) (CORE + SDK + LEAN PARITY) GATES PASSED"
	@echo "================================================================================"

test-all: test-lean

verify: test-lean

fast-verify: all fast-lean core-test
	@! grep -En '<stdio\.h>|#ifdef[[:space:]]+SEARU_H|searu_mc|SEARU_MC' $(CORE_DIR)/*.h || \
		(echo "ERROR: stdio, #ifdef SEARU_H, or MC synthesizer leaked into core/*.h!" >&2 && exit 1)
	@! grep -En '<stdio\.h>|#ifdef[[:space:]]+SEARU_H' $(SDK_DIR)/flow_ir_wire.h $(SDK_DIR)/flow_wire_pack.h $(SDK_DIR)/flow_data_envelope.h $(SDK_DIR)/flow_ir.h $(SDK_DIR)/flow_ir_builder.h $(SDK_DIR)/flow_sha256.h $(SDK_DIR)/flow_snf_ring0.h $(SDK_DIR)/flow_gram_walsh_ring0.h $(SDK_DIR)/flow_lat4_holonomy_ring0.h $(SDK_DIR)/flow_schema.h $(SDK_DIR)/flow_schema_emit.h $(SDK_DIR)/flow_ir_asm.h $(SDK_DIR)/flow_ir_emit.h || \
		(echo "ERROR: host stdio.h or SEARU_H guard leaked into freestanding SDK header" >&2 && exit 1)
	@! grep -En 'IO\.|(:|→|->)[[:space:]]*IO\b|System\.FilePath|import Flow\.(Emit|Schema|Morphism|Canonical|SboxCertBundle|Sdk)' $(CORE_LEAN_SRCS) || \
		(echo "ERROR: IO or SDK import leaked into core/lean/!" >&2 && exit 1)
	@awk 'index($$0,"sorry") && !index($$0,"sorryAx") {print "ERROR: sorry found in " FILENAME " at line " NR > "/dev/stderr"; bad=1} END {exit bad}' $(ALL_LEAN_SRCS)
	@./$(BUILD_DIR)/flow --version | grep -q 'FLOW $(FLOW_VERSION)'
	@./$(BUILD_DIR)/flow searu-verify
	@echo "================================================================================"
	@echo "   ALL FLOW v$(FLOW_VERSION) INCREMENTAL FAST-VERIFY GATES PASSED"
	@echo "================================================================================"

ifeq ($(LEAN),true)
test: test-lean
else
test: test-zero-lean
endif

install: $(ALL_DEPS)
	mkdir -p $(DESTDIR)$(PREFIX)/bin $(DESTDIR)$(PREFIX)/include/flow/core $(DESTDIR)$(PREFIX)/include/flow/sdk $(DESTDIR)$(PREFIX)/lib/flow/Flow
	install -m 755 $(BUILD_DIR)/flow $(DESTDIR)$(PREFIX)/bin/flow
	install -m 644 $(CORE_DIR)/flow_opt_params.h $(DESTDIR)$(PREFIX)/include/flow/core/flow_opt_params.h
	install -m 644 $(CORE_DIR)/flow.h $(DESTDIR)$(PREFIX)/include/flow/core/flow.h
	install -m 644 $(CORE_DIR)/flow_cholesky_sdd.h $(DESTDIR)$(PREFIX)/include/flow/core/flow_cholesky_sdd.h
	install -m 644 $(CORE_DIR)/flow_schema_rt.h $(DESTDIR)$(PREFIX)/include/flow/core/flow_schema_rt.h
	install -m 644 $(CORE_DIR)/flow_arena_common.h $(DESTDIR)$(PREFIX)/include/flow/core/flow_arena_common.h
	install -m 644 $(CORE_DIR)/searu.h $(DESTDIR)$(PREFIX)/include/flow/core/searu.h
	install -m 644 $(SDK_DIR)/flow_ir_wire.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_wire.h
	install -m 644 $(SDK_DIR)/flow_wire_pack.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_wire_pack.h
	install -m 644 $(SDK_DIR)/flow_data_envelope.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_data_envelope.h
	install -m 644 $(SDK_DIR)/flow_domain_cli.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_domain_cli.h
	install -m 644 $(SDK_DIR)/flow_ir.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir.h
	install -m 644 $(SDK_DIR)/flow_ir_builder.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_builder.h
	install -m 644 $(SDK_DIR)/flow_ir_io.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_io.h
	install -m 644 $(SDK_DIR)/flow_sha256.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_sha256.h
	install -m 644 $(SDK_DIR)/flow_sha256_io.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_sha256_io.h
	install -m 644 $(SDK_DIR)/flow_cert_linalg.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_cert_linalg.h
	install -m 644 $(SDK_DIR)/flow_snf_ring0.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_snf_ring0.h
	install -m 644 $(SDK_DIR)/flow_gram_walsh_ring0.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_gram_walsh_ring0.h
	install -m 644 $(SDK_DIR)/flow_lat4_holonomy_ring0.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_lat4_holonomy_ring0.h
	install -m 644 $(SDK_DIR)/searu_mc_gf2.h $(DESTDIR)$(PREFIX)/include/flow/sdk/searu_mc_gf2.h
	install -m 644 $(SDK_DIR)/flow_ir_synth.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_synth.h
	install -m 644 $(SDK_DIR)/flow_schema.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_schema.h
	install -m 644 $(SDK_DIR)/flow_schema_emit.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_schema_emit.h
	install -m 644 $(SDK_DIR)/flow_ir_asm.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_asm.h
	install -m 644 $(SDK_DIR)/flow_ir_emit.h $(DESTDIR)$(PREFIX)/include/flow/sdk/flow_ir_emit.h
	install -m 644 $(BUILD_DIR)/libsearu.a $(DESTDIR)$(PREFIX)/lib/flow/libsearu.a
	install -m 644 $(BUILD_DIR)/libflow_sdk.a $(DESTDIR)$(PREFIX)/lib/flow/libflow_sdk.a
	if [ -f $(OLEAN_DIR)/Flow.olean ]; then \
		install -m 644 $(SDK_LEAN_DIR)/Flow.lean $(DESTDIR)$(PREFIX)/lib/flow/Flow.lean && \
		install -m 644 $(OLEAN_DIR)/Flow.olean $(DESTDIR)$(PREFIX)/lib/flow/Flow.olean && \
		install -m 644 $(CORE_LEAN_SRCS) $(SDK_LEAN_SRCS) $(DESTDIR)$(PREFIX)/lib/flow/Flow/ && \
		install -m 644 $(OLEAN_DIR)/Flow/*.olean $(DESTDIR)$(PREFIX)/lib/flow/Flow/; \
	fi

uninstall:
	rm -f $(DESTDIR)$(PREFIX)/bin/flow
	rm -rf $(DESTDIR)$(PREFIX)/include/flow $(DESTDIR)$(PREFIX)/lib/flow

clean:
	rm -rf $(BUILD_DIR)
