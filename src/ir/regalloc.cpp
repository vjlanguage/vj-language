/**
 * VJ Language Register Allocation - Core Implementation
 *
 * This file implements:
 * - Virtual register system
 * - Physical register management
 * - Live interval data structures
 * - Spill slot management
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ir.hpp"
#include "vj/regalloc.hpp"

#include "vj/regalloc_impl.hpp"

#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>

#include <algorithm>

#define vreg_file_init vreg_file_init_impl
#define vreg_file_destroy vreg_file_destroy_impl
#define vreg_create vreg_create_impl
#define vreg_create_fixed vreg_create_fixed_impl
#define vreg_get vreg_get_impl
#define vreg_set_name vreg_set_name_impl
#define vreg_set_ir_value vreg_set_ir_value_impl
#define preg_file_init preg_file_init_impl
#define preg_file_destroy preg_file_destroy_impl
#define preg_get preg_get_impl
#define preg_get_by_name preg_get_by_name_impl
#define preg_get_allocatable preg_get_allocatable_impl
#define preg_is_allocatable preg_is_allocatable_impl
#define preg_is_callee_saved preg_is_callee_saved_impl
#define live_intervals_init live_intervals_init_impl
#define live_intervals_destroy live_intervals_destroy_impl
#define live_interval_add live_interval_add_impl
#define live_interval_get live_interval_get_impl
#define live_interval_add_segment live_interval_add_segment_impl
#define live_interval_add_use live_interval_add_use_impl
#define live_interval_interferes live_interval_interferes_impl
#define live_interval_covers live_interval_covers_impl
#define live_interval_next_use live_interval_next_use_impl
#define live_interval_split live_interval_split_impl
#define live_interval_compute_weight live_interval_compute_weight_impl
#define spill_slots_init spill_slots_init_impl
#define spill_slots_destroy spill_slots_destroy_impl
#define spill_slot_alloc spill_slot_alloc_impl
#define spill_slot_free spill_slot_free_impl
#define spill_slot_get spill_slot_get_impl
#define vreg_file_print vreg_file_print_impl
#define live_intervals_print live_intervals_print_impl

namespace vj::ir {


// ============================================================================
// Virtual Register File Implementation
// ============================================================================

void vreg_file_init(VRegFile* file) {
    file->capacity = 64;
    file->regs = static_cast<VReg*>(vj_heap_calloc(file->capacity, sizeof(VReg)));
    file->count = 0;
    file->next_id = 0;
}

void vreg_file_destroy(VRegFile* file) {
    if (file->regs) {
        vj_heap_free(file->regs);
        file->regs = nullptr;
    }
    file->count = 0;
    file->capacity = 0;
    file->next_id = 0;
}

static void vreg_file_grow(VRegFile* file) {
    size_t const new_capacity = file->capacity * 2;
    VReg* new_regs = static_cast<VReg*>(vj_heap_realloc(file->regs, new_capacity * sizeof(VReg)));
    if (new_regs) {
        file->regs = new_regs;
        file->capacity = new_capacity;
    }
}

uint16_t vreg_create(VRegFile* file, RegClass reg_class, uint8_t size) {
    if (file->count >= file->capacity) {
        vreg_file_grow(file);
    }

    if (file->count >= REG_MAX_VIRTUAL) {
        return REG_INVALID;
    }

    uint16_t const id = file->next_id++;
    VReg* vreg = &file->regs[file->count++];

    vreg->id = id;
    vreg->reg_class = reg_class;
    vreg->size = size;
    vreg->is_fixed = false;
    vreg->fixed_preg = REG_INVALID;
    vreg->ir_value = nullptr;
    vreg->name = nullptr;

    return id;
}

uint16_t vreg_create_fixed(VRegFile* file, uint16_t preg, RegClass reg_class, uint8_t size) {
    uint16_t const id = vreg_create(file, reg_class, size);
    if (id != REG_INVALID) {
        VReg* vreg = vreg_get(file, id);
        vreg->is_fixed = true;
        vreg->fixed_preg = preg;
    }
    return id;
}

VReg* vreg_get(VRegFile* file, uint16_t id) {
    for (size_t i = 0; i < file->count; i++) {
        if (file->regs[i].id == id) {
            return &file->regs[i];
        }
    }
    return nullptr;
}

void vreg_set_name(VRegFile* file, uint16_t id, const char* name) {
    VReg* vreg = vreg_get(file, id);
    if (vreg) {
        vreg->name = name;
    }
}

void vreg_set_ir_value(VRegFile* file, uint16_t id, IRValue* value) {
    VReg* vreg = vreg_get(file, id);
    if (vreg) {
        vreg->ir_value = value;
    }
}

// ============================================================================
// Physical Register File Implementation
// ============================================================================

// Generic register names
static const char* generic_gpr_names[] = {"r0", "r1", "r2",  "r3",  "r4",  "r5",  "r6",  "r7",
                                          "r8", "r9", "r10", "r11", "r12", "r13", "r14", "r15"};

static const char* generic_fpr_names[] = {"f0", "f1", "f2",  "f3",  "f4",  "f5",  "f6",  "f7",
                                          "f8", "f9", "f10", "f11", "f12", "f13", "f14", "f15"};

// x86-64 register names
static const char* x86_64_gpr_names[] = {"rax", "rcx", "rdx", "rbx", "rsp", "rbp", "rsi", "rdi",
                                         "r8",  "r9",  "r10", "r11", "r12", "r13", "r14", "r15"};

static const char* x86_64_fpr_names[] = {"xmm0",  "xmm1",  "xmm2",  "xmm3", "xmm4",  "xmm5",
                                         "xmm6",  "xmm7",  "xmm8",  "xmm9", "xmm10", "xmm11",
                                         "xmm12", "xmm13", "xmm14", "xmm15"};

// ARM64 register names
static const char* arm64_gpr_names[] = {"x0",  "x1",  "x2",  "x3",  "x4",  "x5",  "x6",  "x7",
                                        "x8",  "x9",  "x10", "x11", "x12", "x13", "x14", "x15",
                                        "x16", "x17", "x18", "x19", "x20", "x21", "x22", "x23",
                                        "x24", "x25", "x26", "x27", "x28", "x29", "x30", "sp"};

static const char* arm64_fpr_names[] = {"v0",  "v1",  "v2",  "v3",  "v4",  "v5",  "v6",  "v7",
                                        "v8",  "v9",  "v10", "v11", "v12", "v13", "v14", "v15",
                                        "v16", "v17", "v18", "v19", "v20", "v21", "v22", "v23",
                                        "v24", "v25", "v26", "v27", "v28", "v29", "v30", "v31"};

static void preg_file_init_generic(PRegFile* file, size_t gpr_count, size_t fpr_count) {
    size_t const total = gpr_count + fpr_count;
    file->regs = static_cast<PReg*>(vj_heap_calloc(total, sizeof(PReg)));
    file->count = total;
    file->gpr_count = gpr_count;
    file->fpr_count = fpr_count;
    file->vec_count = 0;

    // Initialize GPRs
    for (size_t i = 0; i < gpr_count && i < 16; i++) {
        PReg* reg = &file->regs[i];
        reg->id = (uint16_t)i;
        reg->name = generic_gpr_names[i];
        reg->reg_class = REG_CLASS_GPR;
        reg->size = 8;
        reg->flags = REG_FLAG_CALLER_SAVED;
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;
    }

    // Initialize FPRs
    for (size_t i = 0; i < fpr_count && i < 16; i++) {
        PReg* reg = &file->regs[gpr_count + i];
        reg->id = (uint16_t)(gpr_count + i);
        reg->name = generic_fpr_names[i];
        reg->reg_class = REG_CLASS_FPR;
        reg->size = 8;
        reg->flags = REG_FLAG_CALLER_SAVED;
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;
    }

    // Mark some as callee-saved
    size_t const callee_saved_start = gpr_count / 2;
    for (size_t i = callee_saved_start; i < gpr_count; i++) {
        file->regs[i].flags = REG_FLAG_CALLEE_SAVED;
    }

    // Build allocatable list (all except last 2 GPRs reserved)
    file->allocatable_count = gpr_count - 2 + fpr_count;
    file->allocatable = static_cast<uint16_t*>(vj_heap_calloc(file->allocatable_count, sizeof(uint16_t)));
    size_t idx = 0;
    for (size_t i = 0; i < gpr_count - 2; i++) {
        file->allocatable[idx++] = (uint16_t)i;
    }
    for (size_t i = 0; i < fpr_count; i++) {
        file->allocatable[idx++] = (uint16_t)(gpr_count + i);
    }

    // Mark last 2 GPRs as reserved (SP, FP)
    file->regs[gpr_count - 2].flags = static_cast<RegFlags>(file->regs[gpr_count - 2].flags |
                                                            REG_FLAG_RESERVED);  // Frame pointer
    file->regs[gpr_count - 1].flags = static_cast<RegFlags>(file->regs[gpr_count - 1].flags |
                                                            REG_FLAG_RESERVED);  // Stack pointer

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
}

static void preg_file_init_x86_64(PRegFile* file) {
    size_t const gpr_count = 16;
    size_t const fpr_count = 16;
    size_t const total = gpr_count + fpr_count;

    file->regs = static_cast<PReg*>(vj_heap_calloc(total, sizeof(PReg)));
    file->count = total;
    file->gpr_count = gpr_count;
    file->fpr_count = fpr_count;
    file->vec_count = 0;

    // x86-64 GPRs
    for (size_t i = 0; i < gpr_count; i++) {
        PReg* reg = &file->regs[i];
        reg->id = (uint16_t)i;
        reg->name = x86_64_gpr_names[i];
        reg->reg_class = REG_CLASS_GPR;
        reg->size = 8;
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;
    }

    // x86-64 calling convention:
    // Caller-saved: rax, rcx, rdx, rsi, rdi, r8-r11
    // Callee-saved: rbx, rbp, r12-r15
    // Reserved: rsp (4), rbp (5)
    file->regs[0].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_RETURN);    // rax
    file->regs[1].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // rcx
    file->regs[2].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // rdx
    file->regs[3].flags = REG_FLAG_CALLEE_SAVED;                                             // rbx
    file->regs[4].flags = REG_FLAG_RESERVED;                                                 // rsp
    file->regs[5].flags = static_cast<RegFlags>(REG_FLAG_RESERVED | REG_FLAG_CALLEE_SAVED);  // rbp
    file->regs[6].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // rsi
    file->regs[7].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // rdi
    file->regs[8].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // r8
    file->regs[9].flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);  // r9
    file->regs[10].flags = REG_FLAG_CALLER_SAVED;                                            // r10
    file->regs[11].flags = REG_FLAG_CALLER_SAVED;                                            // r11
    file->regs[12].flags = REG_FLAG_CALLEE_SAVED;                                            // r12
    file->regs[13].flags = REG_FLAG_CALLEE_SAVED;                                            // r13
    file->regs[14].flags = REG_FLAG_CALLEE_SAVED;                                            // r14
    file->regs[15].flags = REG_FLAG_CALLEE_SAVED;                                            // r15

    // x86-64 XMM registers (all caller-saved)
    for (size_t i = 0; i < fpr_count; i++) {
        PReg* reg = &file->regs[gpr_count + i];
        reg->id = (uint16_t)(gpr_count + i);
        reg->name = x86_64_fpr_names[i];
        reg->reg_class = REG_CLASS_FPR;
        reg->size = 16;  // 128-bit XMM
        reg->flags = REG_FLAG_CALLER_SAVED;
        if (i < 8) {
            reg->flags =
                static_cast<RegFlags>(reg->flags | REG_FLAG_ARGUMENT);  // xmm0-xmm7 for FP args
        }
        if (i == 0) {
            reg->flags = static_cast<RegFlags>(reg->flags | REG_FLAG_RETURN);  // xmm0 for FP return
        }
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;
    }

    // Build allocatable list (excluding rsp, rbp)
    file->allocatable_count = 14 + fpr_count;  // 14 GPRs + 16 XMMs
    file->allocatable = static_cast<uint16_t*>(vj_heap_calloc(file->allocatable_count, sizeof(uint16_t)));
    size_t idx = 0;
    for (size_t i = 0; i < gpr_count; i++) {
        if (!(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->allocatable[idx++] = (uint16_t)i;
        }
    }
    for (size_t i = 0; i < fpr_count; i++) {
        file->allocatable[idx++] = (uint16_t)(gpr_count + i);
    }
    file->allocatable_count = idx;

    // Build callee-saved list
    file->callee_saved_count = 0;
    for (size_t i = 0; i < total; i++) {
        if ((file->regs[i].flags & REG_FLAG_CALLEE_SAVED) &&
            !(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->callee_saved_count++;
        }
    }
    file->callee_saved = static_cast<uint16_t*>(vj_heap_calloc(file->callee_saved_count, sizeof(uint16_t)));
    idx = 0;
    for (size_t i = 0; i < total; i++) {
        if ((file->regs[i].flags & REG_FLAG_CALLEE_SAVED) &&
            !(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->callee_saved[idx++] = (uint16_t)i;
        }
    }
}

static void preg_file_init_arm64(PRegFile* file) {
    size_t const gpr_count = 32;
    size_t const fpr_count = 32;
    size_t const total = gpr_count + fpr_count;

    file->regs = static_cast<PReg*>(vj_heap_calloc(total, sizeof(PReg)));
    file->count = total;
    file->gpr_count = gpr_count;
    file->fpr_count = fpr_count;
    file->vec_count = 0;

    // ARM64 GPRs (x0-x30, sp)
    for (size_t i = 0; i < gpr_count; i++) {
        PReg* reg = &file->regs[i];
        reg->id = (uint16_t)i;
        reg->name = arm64_gpr_names[i];
        reg->reg_class = REG_CLASS_GPR;
        reg->size = 8;
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;
    }

    // ARM64 calling convention (AAPCS64):
    // x0-x7: argument/result registers (caller-saved)
    // x8: indirect result location (caller-saved)
    // x9-x15: caller-saved temporaries
    // x16-x17: intra-procedure-call scratch (reserved)
    // x18: platform register (reserved)
    // x19-x28: callee-saved
    // x29: frame pointer (callee-saved)
    // x30: link register (caller-saved)
    // sp: stack pointer (reserved)
    for (size_t i = 0; i <= 15; i++) {
        file->regs[i].flags = REG_FLAG_CALLER_SAVED;
        if (i <= 7) {
            file->regs[i].flags = static_cast<RegFlags>(file->regs[i].flags | REG_FLAG_ARGUMENT);
        }
    }
    file->regs[0].flags = static_cast<RegFlags>(file->regs[0].flags | REG_FLAG_RETURN);
    file->regs[16].flags = REG_FLAG_RESERVED;  // IP0
    file->regs[17].flags = REG_FLAG_RESERVED;  // IP1
    file->regs[18].flags = REG_FLAG_RESERVED;  // Platform register
    for (size_t i = 19; i <= 28; i++) {
        file->regs[i].flags = REG_FLAG_CALLEE_SAVED;
    }
    file->regs[29].flags = REG_FLAG_CALLEE_SAVED;  // FP
    file->regs[30].flags = REG_FLAG_CALLER_SAVED;  // LR
    file->regs[31].flags = REG_FLAG_RESERVED;      // SP

    // ARM64 SIMD/FP registers (v0-v31)
    for (size_t i = 0; i < fpr_count; i++) {
        PReg* reg = &file->regs[gpr_count + i];
        reg->id = (uint16_t)(gpr_count + i);
        reg->name = arm64_fpr_names[i];
        reg->reg_class = REG_CLASS_FPR;
        reg->size = 16;  // 128-bit NEON
        reg->alias_of = REG_INVALID;
        reg->aliases = nullptr;
        reg->alias_count = 0;

        if (i <= 7) {
            reg->flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED | REG_FLAG_ARGUMENT);
        } else if (i <= 15) {
            reg->flags = static_cast<RegFlags>(REG_FLAG_CALLER_SAVED);
        } else {
            reg->flags = static_cast<RegFlags>(REG_FLAG_CALLEE_SAVED);
        }
    }
    file->regs[gpr_count].flags =
        static_cast<RegFlags>(file->regs[gpr_count].flags | REG_FLAG_RETURN);  // v0 for FP return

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
        if ((file->regs[i].flags & REG_FLAG_CALLEE_SAVED) &&
            !(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->callee_saved_count++;
        }
    }
    file->callee_saved = static_cast<uint16_t*>(vj_heap_calloc(file->callee_saved_count, sizeof(uint16_t)));
    idx = 0;
    for (size_t i = 0; i < total; i++) {
        if ((file->regs[i].flags & REG_FLAG_CALLEE_SAVED) &&
            !(file->regs[i].flags & REG_FLAG_RESERVED)) {
            file->callee_saved[idx++] = (uint16_t)i;
        }
    }
}

void preg_file_init(PRegFile* file, TargetArch arch) {
    memset(file, 0, sizeof(PRegFile));

    switch (arch) {
        case TARGET_ARCH_X86_64:
            preg_file_init_x86_64(file);
            break;
        case TARGET_ARCH_ARM64:
            preg_file_init_arm64(file);
            break;
        case TARGET_ARCH_GENERIC:
        case TARGET_ARCH_RISCV64:
        case TARGET_ARCH_VJ_REG_VM:
        default:
            preg_file_init_generic(file, 16, 16);
            break;
    }
}

void preg_file_destroy(PRegFile* file) {
    if (file->regs) {
        for (size_t i = 0; i < file->count; i++) {
            if (file->regs[i].aliases) {
                vj_heap_free(file->regs[i].aliases);
            }
        }
        vj_heap_free(file->regs);
        file->regs = nullptr;
    }
    if (file->allocatable) {
        vj_heap_free(file->allocatable);
        file->allocatable = nullptr;
    }
    if (file->callee_saved) {
        vj_heap_free(file->callee_saved);
        file->callee_saved = nullptr;
    }
    file->count = 0;
}

const PReg* preg_get(const PRegFile* file, uint16_t id) {
    if (id < file->count) {
        return &file->regs[id];
    }
    return nullptr;
}

const PReg* preg_get_by_name(const PRegFile* file, const char* name) {
    for (size_t i = 0; i < file->count; i++) {
        if (strcmp(file->regs[i].name, name) == 0) {
            return &file->regs[i];
        }
    }
    return nullptr;
}

size_t preg_get_allocatable(const PRegFile* file, RegClass reg_class, uint16_t* out_regs,
                            size_t max_count) {
    size_t count = 0;
    for (size_t i = 0; i < file->allocatable_count && count < max_count; i++) {
        uint16_t const id = file->allocatable[i];
        if (file->regs[id].reg_class == reg_class) {
            out_regs[count++] = id;
        }
    }
    return count;
}

bool preg_is_allocatable(const PRegFile* file, uint16_t id) {
    for (size_t i = 0; i < file->allocatable_count; i++) {
        if (file->allocatable[i] == id) {
            return true;
        }
    }
    return false;
}

bool preg_is_callee_saved(const PRegFile* file, uint16_t id) {
    if (id < file->count) {
        return (file->regs[id].flags & REG_FLAG_CALLEE_SAVED) != 0;
    }
    return false;
}

// ============================================================================
// Live Interval Implementation
// ============================================================================

void live_intervals_init(LiveIntervals* intervals) {
    intervals->capacity = 64;
    intervals->intervals =
        static_cast<LiveInterval*>(vj_heap_calloc(intervals->capacity, sizeof(LiveInterval)));
    intervals->count = 0;
}

void live_intervals_destroy(LiveIntervals* intervals) {
    for (size_t i = 0; i < intervals->count; i++) {
        LiveInterval const* interval = &intervals->intervals[i];
        if (interval->segments) {
            vj_heap_free(interval->segments);
        }
        if (interval->use_positions) {
            vj_heap_free(interval->use_positions);
        }
    }
    if (intervals->intervals) {
        vj_heap_free(intervals->intervals);
        intervals->intervals = nullptr;
    }
    intervals->count = 0;
    intervals->capacity = 0;
}

static void live_intervals_grow(LiveIntervals* intervals) {
    size_t const new_capacity = intervals->capacity * 2;
    LiveInterval* new_intervals = static_cast<LiveInterval*>(
        vj_heap_realloc(intervals->intervals, new_capacity * sizeof(LiveInterval)));
    if (new_intervals) {
        intervals->intervals = new_intervals;
        intervals->capacity = new_capacity;
    }
}

LiveInterval* live_interval_add(LiveIntervals* intervals, uint16_t vreg) {
    if (intervals->count >= intervals->capacity) {
        live_intervals_grow(intervals);
    }

    LiveInterval* interval = &intervals->intervals[intervals->count++];
    memset(interval, 0, sizeof(LiveInterval));

    interval->vreg = vreg;
    interval->segment_capacity = 4;
    interval->segments =
        static_cast<LiveSegment*>(vj_heap_calloc(interval->segment_capacity, sizeof(LiveSegment)));
    interval->use_capacity = 8;
    interval->use_positions =
        static_cast<uint32_t*>(vj_heap_calloc(interval->use_capacity, sizeof(uint32_t)));
    interval->first_use = UINT32_MAX;
    interval->last_use = 0;
    interval->assigned_reg = REG_INVALID;
    interval->spill_slot = -1;

    return interval;
}

LiveInterval* live_interval_get(LiveIntervals* intervals, uint16_t vreg) {
    for (size_t i = 0; i < intervals->count; i++) {
        if (intervals->intervals[i].vreg == vreg) {
            return &intervals->intervals[i];
        }
    }
    return nullptr;
}

void live_interval_add_segment(LiveInterval* interval, uint32_t start, uint32_t end) {
    if (interval->segment_count >= interval->segment_capacity) {
        interval->segment_capacity *= 2;
        interval->segments = static_cast<LiveSegment*>(
            vj_heap_realloc(interval->segments, interval->segment_capacity * sizeof(LiveSegment)));
    }

    // Try to merge with existing segment
    for (size_t i = 0; i < interval->segment_count; i++) {
        LiveSegment* seg = &interval->segments[i];
        if (start <= seg->end && end >= seg->start) {
            // Overlapping or adjacent - merge
            seg->start = (start < seg->start) ? start : seg->start;
            seg->end = (end > seg->end) ? end : seg->end;
            return;
        }
    }

    // Add new segment
    interval->segments[interval->segment_count].start = start;
    interval->segments[interval->segment_count].end = end;
    interval->segment_count++;
}

void live_interval_add_use(LiveInterval* interval, uint32_t position) {
    if (interval->use_count >= interval->use_capacity) {
        interval->use_capacity *= 2;
        interval->use_positions = static_cast<uint32_t*>(
            vj_heap_realloc(interval->use_positions, interval->use_capacity * sizeof(uint32_t)));
    }

    interval->use_positions[interval->use_count++] = position;

    interval->first_use = std::min(position, interval->first_use);
    interval->last_use = std::max(position, interval->last_use);
}

bool live_interval_interferes(const LiveInterval* a, const LiveInterval* b) {
    for (size_t i = 0; i < a->segment_count; i++) {
        for (size_t j = 0; j < b->segment_count; j++) {
            // Check overlap
            if (a->segments[i].start < b->segments[j].end &&
                a->segments[i].end > b->segments[j].start) {
                return true;
            }
        }
    }
    return false;
}

bool live_interval_covers(const LiveInterval* interval, uint32_t position) {
    for (size_t i = 0; i < interval->segment_count; i++) {
        if (position >= interval->segments[i].start && position < interval->segments[i].end) {
            return true;
        }
    }
    return false;
}

uint32_t live_interval_next_use(const LiveInterval* interval, uint32_t after) {
    uint32_t next = UINT32_MAX;
    for (size_t i = 0; i < interval->use_count; i++) {
        if (interval->use_positions[i] > after && interval->use_positions[i] < next) {
            next = interval->use_positions[i];
        }
    }
    return next;
}

LiveInterval* live_interval_split(LiveIntervals* intervals, LiveInterval* interval,
                                  uint32_t position) {
    LiveInterval* child = live_interval_add(intervals, interval->vreg);

    // Mark as split
    interval->is_split = true;
    child->is_split = true;
    interval->split_child = child;
    child->split_parent = interval;

    // Split segments at position
    for (size_t i = 0; i < interval->segment_count; i++) {
        LiveSegment* seg = &interval->segments[i];
        if (seg->end > position) {
            if (seg->start >= position) {
                // Entire segment moves to child
                live_interval_add_segment(child, seg->start, seg->end);
                // Remove from parent by swapping with last
                interval->segments[i] = interval->segments[--interval->segment_count];
                i--;  // Recheck this index
            } else {
                // Split segment
                live_interval_add_segment(child, position, seg->end);
                seg->end = position;
            }
        }
    }

    // Split use positions
    for (size_t i = 0; i < interval->use_count; i++) {
        if (interval->use_positions[i] >= position) {
            live_interval_add_use(child, interval->use_positions[i]);
        }
    }

    return child;
}

uint32_t live_interval_compute_weight(const LiveInterval* interval) {
    // Weight based on:
    // - Number of uses (more uses = higher weight = less likely to spill)
    // - Length of interval (shorter = higher weight)
    // - Whether fixed (fixed = infinite weight)

    if (interval->segment_count == 0) {
        return 0;
    }

    uint32_t length = 0;
    for (size_t i = 0; i < interval->segment_count; i++) {
        length += interval->segments[i].end - interval->segments[i].start;
    }

    if (length == 0) {
        return UINT32_MAX;
    }

    // Use count * 1000 / length (scaled)
    return (uint32_t)(interval->use_count * 1000 / length);
}

// ============================================================================
// Spill Slot Implementation
// ============================================================================

void spill_slots_init(SpillSlots* slots) {
    slots->capacity = 16;
    slots->slots = static_cast<SpillSlot*>(vj_heap_calloc(slots->capacity, sizeof(SpillSlot)));
    slots->count = 0;
    slots->next_offset = -8;  // Start below frame pointer
    slots->total_size = 0;
}

void spill_slots_destroy(SpillSlots* slots) {
    if (slots->slots) {
        vj_heap_free(slots->slots);
        slots->slots = nullptr;
    }
    slots->count = 0;
    slots->capacity = 0;
}

static bool spill_slots_grow(SpillSlots* slots) {
    size_t const new_capacity = slots->capacity == 0 ? 8 : slots->capacity * 2;
    SpillSlot* new_slots =
        static_cast<SpillSlot*>(vj_heap_realloc(slots->slots, new_capacity * sizeof(SpillSlot)));
    if (!new_slots) {
        return false;
    }
    slots->slots = new_slots;
    slots->capacity = new_capacity;
    return true;
}

int32_t spill_slot_alloc(SpillSlots* slots, uint8_t size, uint16_t vreg) {
    // Try to reuse a free slot of same size
    for (size_t i = 0; i < slots->count; i++) {
        if (slots->slots[i].is_free && slots->slots[i].size >= size) {
            slots->slots[i].is_free = false;
            slots->slots[i].vreg = vreg;
            return (int32_t)i;
        }
    }

    // Allocate new slot
    if (slots->count >= slots->capacity && !spill_slots_grow(slots)) {
        return -1;
    }

    // Align size
    uint8_t const aligned_size = (size + 7) & ~7;

    SpillSlot* slot = &slots->slots[slots->count];
    slot->offset = slots->next_offset;
    slot->size = aligned_size;
    slot->vreg = vreg;
    slot->is_free = false;

    slots->next_offset -= aligned_size;
    slots->total_size += aligned_size;

    return (int32_t)slots->count++;
}

void spill_slot_free(SpillSlots* slots, int32_t slot_id) {
    if (slot_id >= 0 && (size_t)slot_id < slots->count) {
        slots->slots[slot_id].is_free = true;
        slots->slots[slot_id].vreg = REG_INVALID;
    }
}

SpillSlot* spill_slot_get(SpillSlots* slots, int32_t slot_id) {
    if (slot_id >= 0 && (size_t)slot_id < slots->count) {
        return &slots->slots[slot_id];
    }
    return nullptr;
}

// ============================================================================
// Debug Output
// ============================================================================

void vreg_file_print(const VRegFile* file) {
    printf("Virtual Registers (%zu):\n", file->count);
    for (size_t i = 0; i < file->count; i++) {
        const VReg* vreg = &file->regs[i];
        printf("  v%u: class=%d size=%d", vreg->id, vreg->reg_class, vreg->size);
        if (vreg->is_fixed) {
            printf(" fixed=r%u", vreg->fixed_preg);
        }
        if (vreg->name) {
            printf(" name=%s", vreg->name);
        }
        printf("\n");
    }
}

void live_intervals_print(const LiveIntervals* intervals) {
    printf("Live Intervals (%zu):\n", intervals->count);
    for (size_t i = 0; i < intervals->count; i++) {
        const LiveInterval* interval = &intervals->intervals[i];
        printf("  v%u: ", interval->vreg);
        for (size_t j = 0; j < interval->segment_count; j++) {
            if (j > 0) {
                printf(", ");
            }
            printf("[%u-%u)", interval->segments[j].start, interval->segments[j].end);
        }
        if (interval->assigned_reg != REG_INVALID) {
            printf(" -> r%u", interval->assigned_reg);
        }
        if (interval->spill_slot >= 0) {
            printf(" -> spill[%d]", interval->spill_slot);
        }
        printf("\n");
    }
}

}  // namespace vj::ir
