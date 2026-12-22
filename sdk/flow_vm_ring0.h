/* SPDX-License-Identifier: MIT */
#ifndef FLOW_VM_RING0_H
#define FLOW_VM_RING0_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * FLOW_VM_RING0 — Freestanding Pure-GPR Capability Micro-VM
 * ============================================================================
 * Zero libc, zero memcpy/memset, zero heap, zero floats/SIMD, zero udiv/sdiv,
 * zero blr/jump-tables. Suitable for -ffreestanding -mgeneral-regs-only.
 * ============================================================================ */

#define FLOW_VM_MAX_INSNS 256U
#define FLOW_VM_NUM_REGS  8U
#define FLOW_VM_MAX_CAPS  8U
#define FLOW_VM_MEM_WORDS 256U
#define FLOW_VM_LOG_CAP   64U
#define FLOW_VM_SNAP_CAP  16U

#define FLOW_CAP_R        UINT32_C(1)
#define FLOW_CAP_W        UINT32_C(2)
#define FLOW_CAP_X        UINT32_C(4)
#define FLOW_CAP_G        UINT32_C(8)

#define FLOW_OP_HALT      0U
#define FLOW_OP_MOVI      1U
#define FLOW_OP_ADD       2U
#define FLOW_OP_SUB       3U
#define FLOW_OP_XOR       4U
#define FLOW_OP_AND       5U
#define FLOW_OP_SHL       6U
#define FLOW_OP_SHR       7U
#define FLOW_OP_LOAD_CAP  8U
#define FLOW_OP_STORE_CAP 9U
#define FLOW_OP_ATTENUATE 10U
#define FLOW_OP_JNZ       11U
#define FLOW_OP_EMIT      12U

#define FLOW_FAULT_NONE   0U
#define FLOW_FAULT_FUEL   1U
#define FLOW_FAULT_CAP    2U
#define FLOW_FAULT_PC     3U
#define FLOW_FAULT_OP     4U

typedef struct {
    uint32_t region_id;
    uint32_t base;
    uint32_t len;
    uint32_t rights;
} flow_cap_t;

typedef struct {
    uint16_t op;
    uint16_t dst;
    uint16_t src1;
    uint16_t src2;
    uint64_t imm;
} flow_vm_insn_t;

typedef struct {
    flow_vm_insn_t insns[FLOW_VM_MAX_INSNS];
    uint32_t len;
    uint32_t pad;
} flow_vm_prog_t;

typedef struct {
    uint64_t regs[FLOW_VM_NUM_REGS];
    flow_cap_t caps[FLOW_VM_MAX_CAPS];
    uint64_t mem[FLOW_VM_MEM_WORDS];
    uint64_t emit_log[FLOW_VM_LOG_CAP];
    uint32_t emit_len;
    uint32_t pc;
    uint32_t fuel;
    uint32_t steps;
    uint32_t halted;
    uint32_t fault;
} flow_vm_snap_t;

typedef struct {
    flow_vm_snap_t state;
    uint32_t fuel_budget;
    uint32_t snap_count;
    uint32_t snap_head;
    uint32_t pad;
    flow_vm_snap_t snaps[FLOW_VM_SNAP_CAP];
} flow_vm_t;

/* --- Internal Volatile Zero Helper (Zero libc calls) --- */

static inline void flow_vm__zero(void *dst, size_t n) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0U; i < n; ++i) {
        p[i] = UINT8_C(0);
    }
}

/* --- Capability Micro-VM --- */

static inline void flow_vm_init(flow_vm_t *vm, uint32_t fuel_budget) {
    if (vm == NULL) {
        return;
    }
    flow_vm__zero(vm, sizeof(*vm));
    vm->state.fuel = fuel_budget;
    vm->fuel_budget = fuel_budget;
}

static inline bool flow_vm_grant_cap(flow_vm_t *vm,
                                     uint32_t slot,
                                     uint32_t region_id,
                                     uint32_t base,
                                     uint32_t len,
                                     uint32_t rights) {
    if (vm == NULL || slot >= FLOW_VM_MAX_CAPS) {
        return false;
    }
    if ((uint64_t)base > (uint64_t)FLOW_VM_MEM_WORDS ||
        (uint64_t)base + (uint64_t)len > (uint64_t)FLOW_VM_MEM_WORDS) {
        return false;
    }
    vm->state.caps[slot].region_id = region_id;
    vm->state.caps[slot].base = base;
    vm->state.caps[slot].len = len;
    vm->state.caps[slot].rights = rights;
    return true;
}

static inline bool flow_vm_attenuate_cap(flow_vm_t *vm,
                                         uint32_t dst_slot,
                                         uint32_t src_slot,
                                         uint32_t new_base,
                                         uint32_t new_len,
                                         uint32_t new_rights) {
    if (vm == NULL || dst_slot >= FLOW_VM_MAX_CAPS || src_slot >= FLOW_VM_MAX_CAPS) {
        return false;
    }
    const flow_cap_t src = vm->state.caps[src_slot];
    if ((src.rights & FLOW_CAP_G) == 0U || (new_rights & src.rights) != new_rights) {
        return false;
    }
    uint64_t src_end = (uint64_t)src.base + (uint64_t)src.len;
    if ((uint64_t)src.base > (uint64_t)FLOW_VM_MEM_WORDS ||
        src_end > (uint64_t)FLOW_VM_MEM_WORDS || new_base < src.base ||
        (uint64_t)new_base > src_end ||
        (uint64_t)new_base + (uint64_t)new_len > src_end) {
        return false;
    }
    vm->state.caps[dst_slot].region_id = src.region_id;
    vm->state.caps[dst_slot].base = new_base;
    vm->state.caps[dst_slot].len = new_len;
    vm->state.caps[dst_slot].rights = new_rights;
    return true;
}

static inline bool flow_vm__check_cap(const flow_cap_t *c, uint32_t addr, uint32_t req_right) {
    if (c == NULL || (c->rights & req_right) != req_right) {
        return false;
    }
    if (c->base > FLOW_VM_MEM_WORDS || c->len > FLOW_VM_MEM_WORDS - c->base || addr < c->base ||
        (addr - c->base) >= c->len || addr >= FLOW_VM_MEM_WORDS) {
        return false;
    }
    return true;
}

static inline void flow_vm_step(flow_vm_t *vm, const flow_vm_prog_t *prog) {
    if (vm == NULL || prog == NULL || vm->state.halted != 0U) {
        return;
    }
    if (vm->state.fuel == 0U) {
        vm->state.halted = 1U;
        vm->state.fault = FLOW_FAULT_FUEL;
        return;
    }
    vm->state.fuel--;
    vm->state.steps++;

    if (vm->state.pc >= prog->len || vm->state.pc >= FLOW_VM_MAX_INSNS) {
        vm->state.halted = 1U;
        vm->state.fault = (prog->len == 0U) ? FLOW_FAULT_NONE : FLOW_FAULT_PC;
        return;
    }

    const flow_vm_insn_t insn = prog->insns[vm->state.pc];
    uint32_t op = insn.op;
    uint32_t dst = (uint32_t)insn.dst & (FLOW_VM_NUM_REGS - 1U);
    uint32_t s1 = (uint32_t)insn.src1 & (FLOW_VM_NUM_REGS - 1U);
    uint32_t s2 = (uint32_t)insn.src2 & (FLOW_VM_NUM_REGS - 1U);

    if (op == FLOW_OP_HALT) {
        vm->state.halted = 1U;
    } else if (op == FLOW_OP_MOVI) {
        vm->state.regs[dst] = insn.imm;
        vm->state.pc++;
    } else if (op == FLOW_OP_ADD) {
        vm->state.regs[dst] = vm->state.regs[s1] + vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_SUB) {
        vm->state.regs[dst] = vm->state.regs[s1] - vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_XOR) {
        vm->state.regs[dst] = vm->state.regs[s1] ^ vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_AND) {
        vm->state.regs[dst] = vm->state.regs[s1] & vm->state.regs[s2];
        vm->state.pc++;
    } else if (op == FLOW_OP_SHL) {
        vm->state.regs[dst] = vm->state.regs[s1] << (vm->state.regs[s2] & UINT64_C(63));
        vm->state.pc++;
    } else if (op == FLOW_OP_SHR) {
        vm->state.regs[dst] = vm->state.regs[s1] >> (vm->state.regs[s2] & UINT64_C(63));
        vm->state.pc++;
    } else if (op == FLOW_OP_LOAD_CAP) {
        uint32_t cidx = (uint32_t)insn.src1;
        uint32_t off = (uint32_t)insn.imm;
        if (cidx >= FLOW_VM_MAX_CAPS || !flow_vm__check_cap(&vm->state.caps[cidx], off, FLOW_CAP_R)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.regs[dst] = vm->state.mem[off];
        vm->state.pc++;
    } else if (op == FLOW_OP_STORE_CAP) {
        uint32_t cidx = (uint32_t)insn.dst;
        uint32_t off = (uint32_t)insn.imm;
        if (cidx >= FLOW_VM_MAX_CAPS || !flow_vm__check_cap(&vm->state.caps[cidx], off, FLOW_CAP_W)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.mem[off] = vm->state.regs[s1];
        vm->state.pc++;
    } else if (op == FLOW_OP_ATTENUATE) {
        uint32_t c_dst = (uint32_t)insn.dst;
        uint32_t c_src = (uint32_t)insn.src1;
        uint32_t new_rights = (uint32_t)insn.src2;
        uint32_t new_base = (uint32_t)(insn.imm & UINT64_C(0xFFFFFFFF));
        uint32_t new_len = (uint32_t)((insn.imm >> 32U) & UINT64_C(0xFFFFFFFF));
        if (!flow_vm_attenuate_cap(vm, c_dst, c_src, new_base, new_len, new_rights)) {
            vm->state.halted = 1U;
            vm->state.fault = FLOW_FAULT_CAP;
            return;
        }
        vm->state.pc++;
    } else if (op == FLOW_OP_JNZ) {
        if (vm->state.regs[dst] != UINT64_C(0)) {
            vm->state.pc = (uint32_t)insn.imm;
        } else {
            vm->state.pc++;
        }
    } else if (op == FLOW_OP_EMIT) {
        if (vm->state.emit_len < FLOW_VM_LOG_CAP) {
            vm->state.emit_log[vm->state.emit_len++] = vm->state.regs[s1];
        }
        vm->state.pc++;
    } else {
        vm->state.halted = 1U;
        vm->state.fault = FLOW_FAULT_OP;
    }
}

static inline void flow_vm_run(flow_vm_t *vm, const flow_vm_prog_t *prog, uint32_t max_steps) {
    if (vm == NULL || prog == NULL) {
        return;
    }
    for (uint32_t i = 0U; i < max_steps; ++i) {
        if (vm->state.halted != 0U) {
            break;
        }
        flow_vm_step(vm, prog);
    }
}

#ifdef __cplusplus
}
#endif

#endif /* FLOW_VM_RING0_H */
