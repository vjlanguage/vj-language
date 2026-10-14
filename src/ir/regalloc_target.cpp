/**
 * VJ Language Register Allocation - Target Machines
 *
 * This file implements:
 * - Target machine descriptions
 * - Architecture-specific register configurations
 * - Register usage optimization
 */

#include "../utils/vj_alloc.hpp"
#include "vj/regalloc.hpp"

#include "vj/regalloc_target_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>

#define target_machine_create target_machine_create_impl
#define target_machine_destroy target_machine_destroy_impl
#define target_machine_name target_machine_name_impl
#define target_machine_create_generic target_machine_create_generic_impl
#define target_machine_x86_64 target_machine_x86_64_impl
#define target_machine_arm64 target_machine_arm64_impl
#define target_machine_riscv64 target_machine_riscv64_impl
#define target_machine_vj_reg_vm target_machine_vj_reg_vm_impl

namespace vj::ir {


// ============================================================================
// Target Machine Implementation
// ============================================================================

TargetMachine* target_machine_create(TargetArch arch) {
    TargetMachine* tm = static_cast<TargetMachine*>(vj_heap_calloc(1, sizeof(TargetMachine)));
    if (!tm) {
        return nullptr;
    }

    tm->arch = arch;

    switch (arch) {
        case TARGET_ARCH_X86_64:
            tm->name = "x86_64";
            tm->pointer_size = 8;
            tm->stack_alignment = 16;
            tm->has_fpu = true;
            tm->has_simd = true;
            preg_file_init(&tm->pregs, TARGET_ARCH_X86_64);
            break;

        case TARGET_ARCH_ARM64:
            tm->name = "arm64";
            tm->pointer_size = 8;
            tm->stack_alignment = 16;
            tm->has_fpu = true;
            tm->has_simd = true;
            preg_file_init(&tm->pregs, TARGET_ARCH_ARM64);
            break;

        case TARGET_ARCH_RISCV64:
            tm->name = "riscv64";
            tm->pointer_size = 8;
            tm->stack_alignment = 16;
            tm->has_fpu = true;
            tm->has_simd = false;
            preg_file_init(&tm->pregs, TARGET_ARCH_RISCV64);
            break;

        case TARGET_ARCH_VJ_REG_VM:
            tm->name = "vj_reg_vm";
            tm->pointer_size = 8;
            tm->stack_alignment = 8;
            tm->has_fpu = true;
            tm->has_simd = false;
            preg_file_init(&tm->pregs, TARGET_ARCH_VJ_REG_VM);
            break;

        case TARGET_ARCH_GENERIC:
        default:
            tm->name = "generic";
            tm->pointer_size = 8;
            tm->stack_alignment = 8;
            tm->has_fpu = true;
            tm->has_simd = false;
            preg_file_init(&tm->pregs, TARGET_ARCH_GENERIC);
            break;
    }

    return tm;
}

void target_machine_destroy(TargetMachine* tm) {
    if (!tm) {
        return;
    }
    preg_file_destroy(&tm->pregs);
    vj_heap_free(tm);
}

const char* target_machine_name(const TargetMachine* tm) {
    return tm ? tm->name : "unknown";
}

TargetMachine* target_machine_create_generic(size_t gpr_count, size_t fpr_count) {
    TargetMachine* tm = static_cast<TargetMachine*>(vj_heap_calloc(1, sizeof(TargetMachine)));
    if (!tm) {
        return nullptr;
    }

    tm->arch = TARGET_ARCH_GENERIC;
    tm->name = "generic";
    tm->pointer_size = 8;
    tm->stack_alignment = 8;
    tm->has_fpu = fpr_count > 0;
    tm->has_simd = false;

    // Custom register file initialization
    PRegFile* file = &tm->pregs;
    size_t const total = gpr_count + fpr_count;

    file->regs = static_cast<PReg*>(vj_heap_calloc(total, sizeof(PReg)));
    file->count = total;
    file->gpr_count = gpr_count;
    file->fpr_count = fpr_count;
    file->vec_count = 0;

    // Initialize GPRs
    static char gpr_names[64][8];
    for (size_t i = 0; i < gpr_count; i++) {
        snprintf(gpr_names[i], 8, "r%zu", i);
        PReg* reg = &file->regs[i];
        reg->id = (uint16_t)i;
        reg->name = gpr_names[i];
        reg->reg_class = REG_CLASS_GPR;
        reg->size = 8;
        reg->flags = (i < gpr_count / 2) ? REG_FLAG_CALLER_SAVED : REG_FLAG_CALLEE_SAVED;
        reg->alias_of = REG_INVALID;
    }

    // Initialize FPRs
    static char fpr_names[64][8];
    for (size_t i = 0; i < fpr_count; i++) {
        snprintf(fpr_names[i], 8, "f%zu", i);
        PReg* reg = &file->regs[gpr_count + i];
        reg->id = (uint16_t)(gpr_count + i);
        reg->name = fpr_names[i];
        reg->reg_class = REG_CLASS_FPR;
        reg->size = 8;
        reg->flags = REG_FLAG_CALLER_SAVED;
        reg->alias_of = REG_INVALID;
    }

    // Reserve last 2 GPRs for SP/FP
    if (gpr_count >= 2) {
        file->regs[gpr_count - 2].flags =
            (gpr_count - 2 < gpr_count / 2) ? REG_FLAG_CALLER_SAVED_RESERVED
                                            : REG_FLAG_CALLEE_SAVED_RESERVED;
        file->regs[gpr_count - 1].flags =
            (gpr_count - 1 < gpr_count / 2) ? REG_FLAG_CALLER_SAVED_RESERVED
                                            : REG_FLAG_CALLEE_SAVED_RESERVED;
    }

    // Build allocatable list
    file->allocatable_count = 0;
    for (size_t i = 0; i < total; i++) {
        if (!(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->allocatable_count++;
        }
    }
    file->allocatable = static_cast<uint16_t*>(vj_heap_calloc(file->allocatable_count, sizeof(uint16_t)));
    size_t idx = 0;
    for (size_t i = 0; i < total; i++) {
        if (!(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->allocatable[idx++] = (uint16_t)i;
        }
    }

    // Build callee-saved list
    file->callee_saved_count = 0;
    for (size_t i = 0; i < total; i++) {
        if (file->regs[i].flags & REG_FLAG_CALLEE_SAVED) {
            file->callee_saved_count++;
        }
    }
    file->callee_saved = static_cast<uint16_t*>(vj_heap_calloc(file->callee_saved_count, sizeof(uint16_t)));
    idx = 0;
    for (size_t i = 0; i < total; i++) {
        if (file->regs[i].flags & REG_FLAG_CALLEE_SAVED) {
            file->callee_saved[idx++] = (uint16_t)i;
        }
    }

    return tm;
}

// Predefined targets
TargetMachine* target_machine_x86_64(void) {
    return target_machine_create(TARGET_ARCH_X86_64);
}

TargetMachine* target_machine_arm64(void) {
    return target_machine_create(TARGET_ARCH_ARM64);
}

TargetMachine* target_machine_riscv64(void) {
    return target_machine_create(TARGET_ARCH_RISCV64);
}

TargetMachine* target_machine_vj_reg_vm(void) {
    return target_machine_create(TARGET_ARCH_VJ_REG_VM);
}

// ============================================================================
// Register Usage Optimization
// ============================================================================

/**
 * Optimize register assignment by preferring:
 * 1. Caller-saved registers for short-lived values
 * 2. Callee-saved registers for values live across calls
 * 3. Argument registers for function parameters
 * 4. Return registers for return values
 */
struct RegOptInfo {
    uint16_t vreg;
    uint32_t priority;  // Lower = allocate first
    bool crosses_call;  // Lives across a call
    bool is_param;      // Function parameter
    bool is_return;     // Return value
};

static int compare_opt_info(const void* a, const void* b) {
    const RegOptInfo* ia = (const RegOptInfo*)a;
    const RegOptInfo* ib = (const RegOptInfo*)b;

    // Parameters get highest priority
    if (ia->is_param && !ib->is_param) {
        return -1;
    }
    if (!ia->is_param && ib->is_param) {
        return 1;
    }

    // Return values next
    if (ia->is_return && !ib->is_return) {
        return -1;
    }
    if (!ia->is_return && ib->is_return) {
        return 1;
    }

    // Then by priority
    if (ia->priority < ib->priority) {
        return -1;
    }
    if (ia->priority > ib->priority) {
        return 1;
    }

    return 0;
}

/**
 * Analyze register usage patterns
 */
static void analyze_register_usage(RegAllocContext* ctx, RegOptInfo* info) {
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        VReg const* vreg = &ctx->vregs.regs[i];
        RegOptInfo* opt = &info[i];

        opt->vreg = vreg->id;
        opt->priority = 100;  // Default priority
        opt->crosses_call = false;
        opt->is_param = false;
        opt->is_return = false;

        // Check for special roles
        if (vreg->name) {
            if (strncmp(vreg->name, "param", 5) == 0) {
                opt->is_param = true;
                opt->priority = 10;
            } else if (strncmp(vreg->name, "ret", 3) == 0) {
                opt->is_return = true;
                opt->priority = 20;
            }
        }

        // Compute priority from spill weight
        LiveInterval const* interval = live_interval_get(&ctx->intervals, vreg->id);
        if (interval) {
            uint32_t const weight = live_interval_compute_weight(interval);
            // Higher weight = more uses per unit length = higher priority
            opt->priority = (weight > 0) ? (1000 / weight) : 1000;
        }
    }
}

/**
 * Prefer argument registers for function parameters
 */
static void assign_param_registers(RegAllocContext* ctx, RegOptInfo* info) {
    size_t param_count = 0;

    // Count and collect parameters
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        if (info[i].is_param) {
            param_count++;
        }
    }

    if (param_count == 0) {
        return;
    }

    // Get argument registers
    uint16_t arg_regs[16];
    size_t arg_count = 0;

    for (size_t i = 0; i < ctx->pregs->allocatable_count && arg_count < 16; i++) {
        uint16_t const preg = ctx->pregs->allocatable[i];
        if (ctx->pregs->regs[preg].flags & REG_FLAG_ARGUMENT) {
            arg_regs[arg_count++] = preg;
        }
    }

    // Assign parameters to argument registers
    size_t arg_idx = 0;
    for (size_t i = 0; i < ctx->vregs.count && arg_idx < arg_count; i++) {
        if (info[i].is_param) {
            VReg* vreg = vreg_get(&ctx->vregs, info[i].vreg);
            if (vreg && !vreg->is_fixed) {
                vreg->is_fixed = true;
                vreg->fixed_preg = arg_regs[arg_idx++];
            }
        }
    }
}

/**
 * Prefer return register for return values
 */
static void assign_return_register(RegAllocContext* ctx, RegOptInfo* info) {
    // Find return register
    uint16_t ret_reg = REG_INVALID;

    for (size_t i = 0; i < ctx->pregs->allocatable_count; i++) {
        uint16_t const preg = ctx->pregs->allocatable[i];
        if (ctx->pregs->regs[preg].flags & REG_FLAG_RETURN) {
            ret_reg = preg;
            break;
        }
    }

    if (ret_reg == REG_INVALID) {
        return;
    }

    // Assign return values to return register
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        if (info[i].is_return) {
            VReg* vreg = vreg_get(&ctx->vregs, info[i].vreg);
            if (vreg && !vreg->is_fixed) {
                // Check if return register is compatible class
                if (vreg->reg_class == ctx->pregs->regs[ret_reg].reg_class) {
                    vreg->is_fixed = true;
                    vreg->fixed_preg = ret_reg;
                    break;  // Only one return value
                }
            }
        }
    }
}

/**
 * Prefer callee-saved registers for values that cross calls
 */
static void prefer_callee_saved_for_call_crossing(RegAllocContext* ctx, RegOptInfo* info) {
    // Mark intervals that cross calls
    // (In real implementation, this would analyze IR for call instructions)

    for (size_t i = 0; i < ctx->vregs.count; i++) {
        if (info[i].crosses_call) {
            // Boost priority to get callee-saved register
            info[i].priority /= 2;
        }
    }
}

/**
 * Apply register usage optimizations before allocation
 */
void regalloc_optimize_usage(RegAllocContext* ctx) {
    if (ctx->vregs.count == 0) {
        return;
    }

    // Analyze usage patterns
    RegOptInfo* info = static_cast<RegOptInfo*>(vj_heap_calloc(ctx->vregs.count, sizeof(RegOptInfo)));
    if (!info) {
        return;
    }

    analyze_register_usage(ctx, info);

    // Apply optimizations
    assign_param_registers(ctx, info);
    assign_return_register(ctx, info);
    prefer_callee_saved_for_call_crossing(ctx, info);

    // Sort by priority for allocation order
    qsort(info, ctx->vregs.count, sizeof(RegOptInfo), compare_opt_info);

    // Reorder virtual registers for allocation
    // (This affects allocation order in linear scan)
    VReg* sorted_regs = static_cast<VReg*>(vj_heap_calloc(ctx->vregs.count, sizeof(VReg)));
    for (size_t i = 0; i < ctx->vregs.count; i++) {
        VReg const* vreg = vreg_get(&ctx->vregs, info[i].vreg);
        if (vreg) {
            sorted_regs[i] = *vreg;
        }
    }

    memcpy(ctx->vregs.regs, sorted_regs, ctx->vregs.count * sizeof(VReg));

    vj_heap_free(sorted_regs);
    vj_heap_free(info);
}

// ============================================================================
// Move Coalescing Optimization
// ============================================================================

/**
 * Try to coalesce copy instructions by assigning same register
 */
bool regalloc_try_coalesce_move(RegAllocContext* ctx, uint16_t dest_vreg, uint16_t src_vreg) {
    // Check if both exist
    VReg* dest = vreg_get(&ctx->vregs, dest_vreg);
    VReg* src = vreg_get(&ctx->vregs, src_vreg);

    if (!dest || !src) {
        return false;
    }

    // Must be same register class
    if (dest->reg_class != src->reg_class) {
        return false;
    }

    // Can't coalesce if either is fixed and different
    if (dest->is_fixed && src->is_fixed && dest->fixed_preg != src->fixed_preg) {
        return false;
    }

    // Check for interference
    LiveInterval const* dest_interval = live_interval_get(&ctx->intervals, dest_vreg);
    LiveInterval const* src_interval = live_interval_get(&ctx->intervals, src_vreg);

    if (dest_interval && src_interval) {
        if (live_interval_interferes(dest_interval, src_interval)) {
            return false;  // Can't coalesce - overlapping lifetimes
        }
    }

    // Coalesce: make dest use same register as src
    if (src->is_fixed) {
        dest->is_fixed = true;
        dest->fixed_preg = src->fixed_preg;
    } else if (dest->is_fixed) {
        src->is_fixed = true;
        src->fixed_preg = dest->fixed_preg;
    }

    // Record coalescing in interference graph
    ig_add_move_edge(&ctx->ig, dest_vreg, src_vreg);

    return true;
}

// ============================================================================
// Rematerialization
// ============================================================================

/**
 * Check if a value can be rematerialized instead of spilled
 * (e.g., constants, simple expressions)
 */
bool regalloc_can_rematerialize(const RegAllocContext* ctx, uint16_t vreg) {
    VReg const* v = vreg_get((VRegFile*)&ctx->vregs, vreg);
    if (!v) {
        return false;
    }

    // Check name hints for rematerializable values
    if (v->name) {
        if (strncmp(v->name, "const", 5) == 0) {
            return true;
        }
        if (strncmp(v->name, "addr", 4) == 0) {
            return true;
        }
    }

    // Would need IR value analysis for full implementation
    return false;
}

/**
 * Get rematerialization cost (in cycles/instructions)
 */
uint32_t regalloc_remat_cost(const RegAllocContext* ctx, uint16_t vreg) {
    if (!regalloc_can_rematerialize(ctx, vreg)) {
        return UINT32_MAX;  // Can't rematerialize
    }

    // Simple values are cheap to rematerialize
    VReg const* v = vreg_get((VRegFile*)&ctx->vregs, vreg);
    if (v && v->name) {
        if (strncmp(v->name, "const_small", 11) == 0) {
            return 1;  // mov imm
        }
        if (strncmp(v->name, "const", 5) == 0) {
            return 2;  // load from constant pool
        }
        if (strncmp(v->name, "addr", 4) == 0) {
            return 1;  // lea
        }
    }

    return 3;  // Default cost
}

// ============================================================================
// Spill Cost Analysis
// ============================================================================

/**
 * Compute spill cost for a virtual register
 */
uint32_t regalloc_compute_spill_cost(const RegAllocContext* ctx, uint16_t vreg) {
    LiveInterval const* interval = live_interval_get((LiveIntervals*)&ctx->intervals, vreg);
    if (!interval) {
        return UINT32_MAX;
    }

    // Base cost: number of uses (each use needs reload)
    uint32_t cost = (uint32_t)interval->use_count * 2;  // 2 cycles per use

    // Add cost for defs (each def needs store)
    // Simplified: assume one def
    cost += 2;

    // Reduce cost if can rematerialize
    if (regalloc_can_rematerialize(ctx, vreg)) {
        uint32_t const remat_cost = regalloc_remat_cost(ctx, vreg);
        cost = (uint32_t)interval->use_count * remat_cost;
    }

    // Scale by loop depth (would need IR analysis)
    // For now, use interval length as proxy
    uint32_t length = 0;
    for (size_t i = 0; i < interval->segment_count; i++) {
        length += interval->segments[i].end - interval->segments[i].start;
    }

    // Longer intervals = more beneficial to keep in register
    if (length > 100) {
        cost *= 2;
    }

    return cost;
}

/**
 * Select best spill candidate from active intervals
 */
uint16_t regalloc_select_spill_candidate(RegAllocContext* ctx) {
    uint16_t best = REG_INVALID;
    uint32_t best_cost = 0;  // Want highest cost (most beneficial to spill)

    for (size_t i = 0; i < ctx->active_count; i++) {
        uint16_t const vreg = ctx->active[i];

        // Can't spill fixed registers
        VReg const* v = vreg_get(&ctx->vregs, vreg);
        if (v && v->is_fixed) {
            continue;
        }

        // Compute spill cost (inverted - higher = more likely to spill)
        uint32_t cost = regalloc_compute_spill_cost(ctx, vreg);
        if (cost == UINT32_MAX) {
            continue;
        }

        // Invert: we want to spill the one with LOWEST usefulness
        cost = UINT32_MAX - cost;

        if (cost > best_cost) {
            best = vreg;
            best_cost = cost;
        }
    }

    return best;
}

// ============================================================================
// Post-Allocation Verification
// ============================================================================

/**
 * Verify allocation result is valid
 */
bool regalloc_verify_result(const RegAllocContext* ctx) {
    if (!ctx->result.success) {
        return false;
    }

    // Check for register conflicts
    for (size_t i = 0; i < ctx->intervals.count; i++) {
        const LiveInterval* interval_i = &ctx->intervals.intervals[i];
        if (interval_i->assigned_reg == REG_INVALID || interval_i->assigned_reg == REG_SPILLED) {
            continue;
        }

        for (size_t j = i + 1; j < ctx->intervals.count; j++) {
            const LiveInterval* interval_j = &ctx->intervals.intervals[j];
            if (interval_j->assigned_reg == REG_INVALID ||
                interval_j->assigned_reg == REG_SPILLED) {
                continue;
            }

            // Check if same physical register
            if (interval_i->assigned_reg == interval_j->assigned_reg) {
                // Must not interfere
                if (live_interval_interferes(interval_i, interval_j)) {
                    fprintf(stderr,
                            "Allocation error: v%u and v%u both assigned to r%u but interfere\n",
                            interval_i->vreg, interval_j->vreg, interval_i->assigned_reg);
                    return false;
                }
            }
        }
    }

    // Check register class compatibility
    for (size_t i = 0; i < ctx->intervals.count; i++) {
        const LiveInterval* interval = &ctx->intervals.intervals[i];
        if (interval->assigned_reg == REG_INVALID || interval->assigned_reg == REG_SPILLED) {
            continue;
        }

        VReg const* vreg = vreg_get((VRegFile*)&ctx->vregs, interval->vreg);
        if (!vreg) {
            continue;
        }

        const PReg* preg = preg_get(ctx->pregs, interval->assigned_reg);
        if (!preg) {
            fprintf(stderr, "Allocation error: v%u assigned to invalid register %u\n",
                    interval->vreg, interval->assigned_reg);
            return false;
        }

        if (preg->reg_class != vreg->reg_class) {
            fprintf(stderr, "Allocation error: v%u (class %d) assigned to %s (class %d)\n",
                    vreg->id, vreg->reg_class, preg->name, preg->reg_class);
            return false;
        }
    }

    return true;
}

}  // namespace vj::ir
