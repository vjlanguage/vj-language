#include <doctest/doctest.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include "vj/regalloc.hpp"

// ============================================================================
// Virtual Register Tests
// ============================================================================

TEST_CASE("vreg_file_create_destroy") {
    VRegFile file;
    vreg_file_init(&file);
    
    REQUIRE(file.regs != nullptr);
    REQUIRE((file.count) == (0));
    REQUIRE(file.capacity > 0);
    
    vreg_file_destroy(&file);
    REQUIRE(file.regs == nullptr);
}

TEST_CASE("vreg_create") {
    VRegFile file;
    vreg_file_init(&file);

    uint16_t const v0 = vreg_create(&file, REG_CLASS_GPR, 8);
    REQUIRE(v0 != REG_INVALID);
    REQUIRE((file.count) == (1));

    uint16_t const v1 = vreg_create(&file, REG_CLASS_FPR, 8);
    REQUIRE(v1 != REG_INVALID);
    REQUIRE((file.count) == (2));
    REQUIRE(v0 != v1);

    VReg const* vreg = vreg_get(&file, v0);
    REQUIRE(vreg != nullptr);
    REQUIRE((vreg->reg_class) == (REG_CLASS_GPR));
    REQUIRE((vreg->size) == (8));
    REQUIRE(!vreg->is_fixed);
    
    vreg_file_destroy(&file);
}

TEST_CASE("vreg_create_fixed") {
    VRegFile file;
    vreg_file_init(&file);

    uint16_t const v0 = vreg_create_fixed(&file, 5, REG_CLASS_GPR, 8);
    REQUIRE(v0 != REG_INVALID);

    VReg const* vreg = vreg_get(&file, v0);
    REQUIRE(vreg != nullptr);
    REQUIRE(vreg->is_fixed);
    REQUIRE((vreg->fixed_preg) == (5));
    
    vreg_file_destroy(&file);
}

TEST_CASE("vreg_set_name") {
    VRegFile file;
    vreg_file_init(&file);

    uint16_t const v0 = vreg_create(&file, REG_CLASS_GPR, 8);
    vreg_set_name(&file, v0, "test_var");

    VReg const* vreg = vreg_get(&file, v0);
    REQUIRE(vreg != nullptr);
    REQUIRE(std::strcmp((vreg->name), ("test_var")) == 0);
    
    vreg_file_destroy(&file);
}

TEST_CASE("vreg_many_registers") {
    VRegFile file;
    vreg_file_init(&file);
    
    // Create many registers to test growth
    for (int i = 0; i < 200; i++) {
        uint16_t const v = vreg_create(&file, REG_CLASS_GPR, 8);
        REQUIRE(v != REG_INVALID);
    }
    
    REQUIRE((file.count) == (200));
    
    vreg_file_destroy(&file);
}

// ============================================================================
// Physical Register Tests
// ============================================================================

TEST_CASE("preg_file_generic") {
    PRegFile file;
    preg_file_init(&file, TARGET_ARCH_GENERIC);
    
    REQUIRE(file.regs != nullptr);
    REQUIRE(file.count > 0);
    REQUIRE(file.gpr_count > 0);
    REQUIRE(file.allocatable != nullptr);
    REQUIRE(file.allocatable_count > 0);
    
    preg_file_destroy(&file);
}

TEST_CASE("preg_file_x86_64") {
    PRegFile file;
    preg_file_init(&file, TARGET_ARCH_X86_64);
    
    REQUIRE((file.gpr_count) == (16));
    REQUIRE((file.fpr_count) == (16));
    
    // Check specific registers
    const PReg* rax = preg_get_by_name(&file, "rax");
    REQUIRE(rax != nullptr);
    REQUIRE((rax->id) == (0));
    REQUIRE(static_cast<bool>(rax->flags & REG_FLAG_RETURN));
    
    const PReg* rsp = preg_get_by_name(&file, "rsp");
    REQUIRE(rsp != nullptr);
    REQUIRE(static_cast<bool>(rsp->flags & REG_FLAG_RESERVED));
    
    // rsp should not be allocatable
    REQUIRE(!preg_is_allocatable(&file, rsp->id));
    
    // rax should be allocatable
    REQUIRE(preg_is_allocatable(&file, rax->id));
    
    preg_file_destroy(&file);
}

TEST_CASE("preg_file_arm64") {
    PRegFile file;
    preg_file_init(&file, TARGET_ARCH_ARM64);
    
    REQUIRE((file.gpr_count) == (32));
    REQUIRE((file.fpr_count) == (32));
    
    // Check specific registers
    const PReg* x0 = preg_get_by_name(&file, "x0");
    REQUIRE(x0 != nullptr);
    REQUIRE(static_cast<bool>(x0->flags & REG_FLAG_ARGUMENT));
    REQUIRE(static_cast<bool>(x0->flags & REG_FLAG_RETURN));
    
    const PReg* sp = preg_get_by_name(&file, "sp");
    REQUIRE(sp != nullptr);
    REQUIRE(static_cast<bool>(sp->flags & REG_FLAG_RESERVED));
    
    preg_file_destroy(&file);
}

TEST_CASE("preg_get_allocatable") {
    PRegFile file;
    preg_file_init(&file, TARGET_ARCH_X86_64);
    
    uint16_t gpr_regs[32];
    size_t const gpr_count = preg_get_allocatable(&file, REG_CLASS_GPR, gpr_regs, 32);
    REQUIRE(gpr_count > 0);
    REQUIRE(gpr_count <= 14);  // 16 - 2 reserved
    
    uint16_t fpr_regs[32];
    size_t const fpr_count = preg_get_allocatable(&file, REG_CLASS_FPR, fpr_regs, 32);
    REQUIRE((fpr_count) == (16));  // All XMM registers allocatable
    
    preg_file_destroy(&file);
}

TEST_CASE("preg_callee_saved") {
    PRegFile file;
    preg_file_init(&file, TARGET_ARCH_X86_64);
    
    // rbx should be callee-saved
    const PReg* rbx = preg_get_by_name(&file, "rbx");
    REQUIRE(rbx != nullptr);
    REQUIRE(preg_is_callee_saved(&file, rbx->id));
    
    // rax should not be callee-saved
    const PReg* rax = preg_get_by_name(&file, "rax");
    REQUIRE(rax != nullptr);
    REQUIRE(!preg_is_callee_saved(&file, rax->id));
    
    preg_file_destroy(&file);
}

// ============================================================================
// Live Interval Tests
// ============================================================================

TEST_CASE("live_interval_create") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);

    LiveInterval const* interval = live_interval_add(&intervals, 0);
    REQUIRE(interval != nullptr);
    REQUIRE((interval->vreg) == (0));
    REQUIRE((interval->segment_count) == (0));
    REQUIRE((interval->assigned_reg) == (REG_INVALID));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_add_segment") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    
    live_interval_add_segment(interval, 0, 10);
    REQUIRE((interval->segment_count) == (1));
    REQUIRE((interval->segments[0].start) == (0));
    REQUIRE((interval->segments[0].end) == (10));
    
    // Add non-overlapping segment
    live_interval_add_segment(interval, 20, 30);
    REQUIRE((interval->segment_count) == (2));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_merge_segment") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    
    live_interval_add_segment(interval, 0, 10);
    live_interval_add_segment(interval, 5, 15);  // Overlapping
    
    // Should merge into one segment
    REQUIRE((interval->segment_count) == (1));
    REQUIRE((interval->segments[0].start) == (0));
    REQUIRE((interval->segments[0].end) == (15));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_add_use") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    
    live_interval_add_use(interval, 5);
    live_interval_add_use(interval, 10);
    live_interval_add_use(interval, 2);
    
    REQUIRE((interval->use_count) == (3));
    REQUIRE((interval->first_use) == (2));
    REQUIRE((interval->last_use) == (10));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_interferes") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* a = live_interval_add(&intervals, 0);
    LiveInterval* b = live_interval_add(&intervals, 1);
    LiveInterval* c = live_interval_add(&intervals, 2);
    
    live_interval_add_segment(a, 0, 10);
    live_interval_add_segment(b, 5, 15);   // Overlaps with a
    live_interval_add_segment(c, 20, 30);  // No overlap
    
    REQUIRE(live_interval_interferes(a, b));
    REQUIRE(live_interval_interferes(b, a));
    REQUIRE(!live_interval_interferes(a, c));
    REQUIRE(!live_interval_interferes(b, c));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_covers") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    live_interval_add_segment(interval, 0, 10);
    live_interval_add_segment(interval, 20, 30);
    
    REQUIRE(live_interval_covers(interval, 0));
    REQUIRE(live_interval_covers(interval, 5));
    REQUIRE(!live_interval_covers(interval, 10));  // End is exclusive
    REQUIRE(!live_interval_covers(interval, 15));
    REQUIRE(live_interval_covers(interval, 25));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_next_use") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    live_interval_add_use(interval, 5);
    live_interval_add_use(interval, 10);
    live_interval_add_use(interval, 15);
    
    REQUIRE((live_interval_next_use(interval, 0)) == (5));
    REQUIRE((live_interval_next_use(interval, 5)) == (10));
    REQUIRE((live_interval_next_use(interval, 10)) == (15));
    REQUIRE((live_interval_next_use(interval, 15)) == (UINT32_MAX));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_split") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    LiveInterval* interval = live_interval_add(&intervals, 0);
    live_interval_add_segment(interval, 0, 20);
    live_interval_add_use(interval, 5);
    live_interval_add_use(interval, 15);

    LiveInterval const* child = live_interval_split(&intervals, interval, 10);

    REQUIRE(child != nullptr);
    REQUIRE(interval->is_split);
    REQUIRE(child->is_split);
    REQUIRE((interval->split_child) == (child));
    REQUIRE((child->split_parent) == (interval));
    
    // Original should end at split point
    REQUIRE((interval->segments[0].end) == (10));
    
    // Child should start at split point
    REQUIRE(child->segment_count > 0);
    REQUIRE((child->segments[0].start) == (10));
    
    live_intervals_destroy(&intervals);
}

TEST_CASE("live_interval_weight") {
    LiveIntervals intervals;
    live_intervals_init(&intervals);
    
    // Short interval with many uses = high weight
    LiveInterval* a = live_interval_add(&intervals, 0);
    live_interval_add_segment(a, 0, 10);
    for (int i = 0; i < 10; i++) {
        live_interval_add_use(a, i);
    }
    
    // Long interval with few uses = low weight
    LiveInterval* b = live_interval_add(&intervals, 1);
    live_interval_add_segment(b, 0, 1000);
    live_interval_add_use(b, 0);
    live_interval_add_use(b, 500);

    uint32_t const weight_a = live_interval_compute_weight(a);
    uint32_t const weight_b = live_interval_compute_weight(b);

    REQUIRE(weight_a > weight_b);
    
    live_intervals_destroy(&intervals);
}

// ============================================================================
// Interference Graph Tests
// ============================================================================

TEST_CASE("ig_create_destroy") {
    InterferenceGraph ig;
    ig_init(&ig, 10);
    
    REQUIRE(ig.nodes != nullptr);
    REQUIRE((ig.count) == (0));
    
    ig_destroy(&ig);
    REQUIRE(ig.nodes == nullptr);
}

TEST_CASE("ig_add_node") {
    InterferenceGraph ig;
    ig_init(&ig, 10);

    IGNode const* node0 = ig_add_node(&ig, 0);
    REQUIRE(node0 != nullptr);
    REQUIRE((node0->vreg) == (0));
    REQUIRE((node0->degree) == (0));

    IGNode const* node1 = ig_add_node(&ig, 1);
    REQUIRE(node1 != nullptr);
    REQUIRE((ig.count) == (2));
    
    // Adding same vreg should return existing node
    IGNode const* node0_again = ig_add_node(&ig, 0);
    REQUIRE((node0) == (node0_again));
    REQUIRE((ig.count) == (2));
    
    ig_destroy(&ig);
}

TEST_CASE("ig_add_edge") {
    InterferenceGraph ig;
    ig_init(&ig, 10);
    
    ig_add_edge(&ig, 0, 1);

    IGNode const* node0 = ig_get_node(&ig, 0);
    IGNode const* node1 = ig_get_node(&ig, 1);

    REQUIRE(node0 != nullptr);
    REQUIRE(node1 != nullptr);
    REQUIRE((node0->degree) == (1));
    REQUIRE((node1->degree) == (1));
    
    REQUIRE(ig_interferes(&ig, 0, 1));
    REQUIRE(ig_interferes(&ig, 1, 0));
    REQUIRE(!ig_interferes(&ig, 0, 2));
    
    ig_destroy(&ig);
}

TEST_CASE("ig_move_edge") {
    InterferenceGraph ig;
    ig_init(&ig, 10);
    
    ig_add_move_edge(&ig, 0, 1);

    IGNode const* node0 = ig_get_node(&ig, 0);
    IGNode const* node1 = ig_get_node(&ig, 1);

    REQUIRE(node0 != nullptr);
    REQUIRE(node1 != nullptr);
    REQUIRE((node0->move_neighbor_count) == (1));
    REQUIRE((node1->move_neighbor_count) == (1));
    
    // Move edges should not affect interference
    REQUIRE(!ig_interferes(&ig, 0, 1));
    
    ig_destroy(&ig);
}

TEST_CASE("ig_complex_graph") {
    InterferenceGraph ig;
    ig_init(&ig, 10);
    
    // Create a triangle: 0-1, 1-2, 0-2
    ig_add_edge(&ig, 0, 1);
    ig_add_edge(&ig, 1, 2);
    ig_add_edge(&ig, 0, 2);

    IGNode const* node0 = ig_get_node(&ig, 0);
    IGNode const* node1 = ig_get_node(&ig, 1);
    IGNode const* node2 = ig_get_node(&ig, 2);

    REQUIRE((node0->degree) == (2));
    REQUIRE((node1->degree) == (2));
    REQUIRE((node2->degree) == (2));
    
    REQUIRE(ig_interferes(&ig, 0, 1));
    REQUIRE(ig_interferes(&ig, 1, 2));
    REQUIRE(ig_interferes(&ig, 0, 2));
    
    ig_destroy(&ig);
}

// ============================================================================
// Spill Slot Tests
// ============================================================================

TEST_CASE("spill_slot_create") {
    SpillSlots slots;
    spill_slots_init(&slots);
    
    REQUIRE((slots.count) == (0));
    REQUIRE((slots.total_size) == (0));
    
    spill_slots_destroy(&slots);
}

TEST_CASE("spill_slot_alloc") {
    SpillSlots slots;
    spill_slots_init(&slots);

    int32_t const slot0 = spill_slot_alloc(&slots, 8, 0);
    REQUIRE(slot0 >= 0);
    REQUIRE((slots.count) == (1));
    REQUIRE((slots.total_size) == (8));

    int32_t const slot1 = spill_slot_alloc(&slots, 4, 1);
    REQUIRE(slot1 >= 0);
    REQUIRE(slot0 != slot1);
    REQUIRE((slots.count) == (2));
    REQUIRE((slots.total_size) == (16));  // Aligned to 8

    SpillSlot const* s0 = spill_slot_get(&slots, slot0);
    REQUIRE(s0 != nullptr);
    REQUIRE((s0->size) == (8));
    REQUIRE((s0->vreg) == (0));
    
    spill_slots_destroy(&slots);
}

TEST_CASE("spill_slot_reuse") {
    SpillSlots slots;
    spill_slots_init(&slots);

    int32_t const slot0 = spill_slot_alloc(&slots, 8, 0);
    int32_t const slot1 = spill_slot_alloc(&slots, 8, 1);
    (void)slot1;

    // Free slot0
    spill_slot_free(&slots, slot0);

    SpillSlot const* s0 = spill_slot_get(&slots, slot0);
    REQUIRE(s0->is_free);
    
    // Allocate new slot - should reuse slot0
    int32_t const slot2 = spill_slot_alloc(&slots, 8, 2);
    REQUIRE((slot2) == (slot0));
    
    spill_slots_destroy(&slots);
}

// ============================================================================
// Register Allocator Context Tests
// ============================================================================

TEST_CASE("regalloc_context_create") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_X86_64);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);
    REQUIRE(ctx != nullptr);
    
    // Check default options
    REQUIRE((ctx->options.algorithm) == (REG_ALLOC_LINEAR_SCAN));
    REQUIRE(ctx->options.enable_coalescing);
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

TEST_CASE("regalloc_set_options") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_X86_64);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);

    RegAllocOptions const opts = {.algorithm = REG_ALLOC_GRAPH_COLORING,
                                  .enable_coalescing = false,
                                  .enable_splitting = true,
                                  .minimize_spills = true,
                                  .optimize_for_size = false,
                                  .max_iterations = 5};

    regalloc_set_options(ctx, &opts);
    
    REQUIRE((ctx->options.algorithm) == (REG_ALLOC_GRAPH_COLORING));
    REQUIRE(!ctx->options.enable_coalescing);
    REQUIRE((ctx->options.max_iterations) == (5));
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

// ============================================================================
// Linear Scan Allocation Tests
// ============================================================================

TEST_CASE("linear_scan_simple") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_GENERIC);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);
    
    // Create a few virtual registers with non-overlapping intervals
    uint16_t const v0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v1 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v2 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);

    // Add intervals
    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    LiveInterval* i1 = live_interval_add(&ctx->intervals, v1);
    LiveInterval* i2 = live_interval_add(&ctx->intervals, v2);
    
    live_interval_add_segment(i0, 0, 10);
    live_interval_add_segment(i1, 20, 30);
    live_interval_add_segment(i2, 40, 50);
    
    // Run allocation
    bool const success = regalloc_linear_scan(ctx);
    REQUIRE(success);
    
    // All should be assigned (no spills needed)
    REQUIRE(i0->assigned_reg != REG_INVALID);
    REQUIRE(i1->assigned_reg != REG_INVALID);
    REQUIRE(i2->assigned_reg != REG_INVALID);
    REQUIRE((i0->spill_slot) == (-1));
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

TEST_CASE("linear_scan_overlapping") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_GENERIC);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);
    
    // Create overlapping intervals
    uint16_t const v0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v1 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v2 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);

    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    LiveInterval* i1 = live_interval_add(&ctx->intervals, v1);
    LiveInterval* i2 = live_interval_add(&ctx->intervals, v2);
    
    live_interval_add_segment(i0, 0, 30);
    live_interval_add_segment(i1, 10, 40);
    live_interval_add_segment(i2, 20, 50);

    bool const success = regalloc_linear_scan(ctx);
    REQUIRE(success);
    
    // All should have different registers (or some spilled)
    if (i0->assigned_reg != REG_SPILLED && 
        i1->assigned_reg != REG_SPILLED &&
        i2->assigned_reg != REG_SPILLED) {
        // If none spilled, all must have different registers
        REQUIRE(i0->assigned_reg != i1->assigned_reg);
        REQUIRE(i1->assigned_reg != i2->assigned_reg);
        REQUIRE(i0->assigned_reg != i2->assigned_reg);
    }
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

TEST_CASE("linear_scan_fixed_register") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_GENERIC);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);
    
    // Create a fixed virtual register
    uint16_t const v0 = vreg_create_fixed(&ctx->vregs, 0, REG_CLASS_GPR, 8);

    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    live_interval_add_segment(i0, 0, 10);

    bool const success = regalloc_linear_scan(ctx);
    REQUIRE(success);
    
    // Must be assigned to fixed register
    REQUIRE((i0->assigned_reg) == (0));
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

TEST_CASE("linear_scan_spill") {
    // Create a target with very few registers
    TargetMachine* tm = target_machine_create_generic(4, 0);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &tm->pregs);
    
    // Create more overlapping intervals than available registers
    // With 4 GPRs and 2 reserved, only 2 allocatable
    for (int i = 0; i < 5; i++) {
        uint16_t const v = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
        LiveInterval* interval = live_interval_add(&ctx->intervals, v);
        live_interval_add_segment(interval, 0, 100);  // All overlap
        live_interval_add_use(interval, i * 10);
    }

    bool const success = regalloc_linear_scan(ctx);
    REQUIRE(success);
    
    // Some must be spilled
    REQUIRE(ctx->result.stats.spills > 0);
    
    regalloc_destroy(ctx);
    target_machine_destroy(tm);
}

// ============================================================================
// Graph Coloring Tests
// ============================================================================

TEST_CASE("graph_coloring_simple") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_GENERIC);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);
    ctx->options.algorithm = REG_ALLOC_GRAPH_COLORING;
    
    // Create virtual registers
    uint16_t const v0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v1 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);

    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    LiveInterval* i1 = live_interval_add(&ctx->intervals, v1);
    
    live_interval_add_segment(i0, 0, 10);
    live_interval_add_segment(i1, 20, 30);  // Non-overlapping

    bool const success = regalloc_graph_coloring(ctx);
    REQUIRE(success);
    
    // Both should be assigned
    REQUIRE(static_cast<bool>(i0->assigned_reg != REG_INVALID || i0->spill_slot >= 0));
    REQUIRE(static_cast<bool>(i1->assigned_reg != REG_INVALID || i1->spill_slot >= 0));
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

TEST_CASE("graph_coloring_triangle") {
    // Create target with 3 registers
    TargetMachine* tm = target_machine_create_generic(5, 0);  // 3 allocatable
    
    RegAllocContext* ctx = regalloc_create(nullptr, &tm->pregs);
    ctx->options.algorithm = REG_ALLOC_GRAPH_COLORING;
    
    // Create 3 interfering intervals (triangle)
    uint16_t const v0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v1 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const v2 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);

    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    LiveInterval* i1 = live_interval_add(&ctx->intervals, v1);
    LiveInterval* i2 = live_interval_add(&ctx->intervals, v2);
    
    // All overlap
    live_interval_add_segment(i0, 0, 30);
    live_interval_add_segment(i1, 10, 40);
    live_interval_add_segment(i2, 20, 50);

    bool const success = regalloc_graph_coloring(ctx);
    REQUIRE(success);
    
    // Should need 3 different colors
    regalloc_destroy(ctx);
    target_machine_destroy(tm);
}

// ============================================================================
// Target Machine Tests
// ============================================================================

TEST_CASE("target_machine_create") {
    TargetMachine* tm = target_machine_create(TARGET_ARCH_X86_64);
    REQUIRE(tm != nullptr);
    REQUIRE(std::strcmp((tm->name), ("x86_64")) == 0);
    REQUIRE((tm->pointer_size) == (8));
    REQUIRE((tm->stack_alignment) == (16));
    REQUIRE(tm->has_fpu);
    REQUIRE(tm->has_simd);
    
    target_machine_destroy(tm);
}

TEST_CASE("target_machine_arm64") {
    TargetMachine* tm = target_machine_create(TARGET_ARCH_ARM64);
    REQUIRE(tm != nullptr);
    REQUIRE(std::strcmp((tm->name), ("arm64")) == 0);
    REQUIRE((tm->pregs.gpr_count) == (32));
    REQUIRE((tm->pregs.fpr_count) == (32));
    
    target_machine_destroy(tm);
}

TEST_CASE("target_machine_generic") {
    TargetMachine* tm = target_machine_create_generic(8, 8);
    REQUIRE(tm != nullptr);
    REQUIRE((tm->pregs.gpr_count) == (8));
    REQUIRE((tm->pregs.fpr_count) == (8));
    
    // Should have 6 allocatable GPRs (8 - 2 reserved)
    uint16_t gprs[16];
    size_t const count = preg_get_allocatable(&tm->pregs, REG_CLASS_GPR, gprs, 16);
    REQUIRE((count) == (6));
    
    target_machine_destroy(tm);
}

// ============================================================================
// Result Query Tests
// ============================================================================

TEST_CASE("result_queries") {
    PRegFile pregs;
    preg_file_init(&pregs, TARGET_ARCH_GENERIC);
    
    RegAllocContext* ctx = regalloc_create(nullptr, &pregs);

    uint16_t const v0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    LiveInterval* i0 = live_interval_add(&ctx->intervals, v0);
    live_interval_add_segment(i0, 0, 10);
    
    regalloc_linear_scan(ctx);
    
    const RegAllocResult* result = regalloc_get_result(ctx);
    REQUIRE(result->success);

    uint16_t const preg = regalloc_get_preg(ctx, v0);
    REQUIRE(static_cast<bool>(preg != REG_INVALID || regalloc_is_spilled(ctx, v0)));
    
    regalloc_destroy(ctx);
    preg_file_destroy(&pregs);
}

// ============================================================================
// Integration Tests
// ============================================================================

TEST_CASE("integration_mixed_classes") {
    TargetMachine* tm = target_machine_x86_64();
    
    RegAllocContext* ctx = regalloc_create(nullptr, &tm->pregs);
    
    // Create mix of GPR and FPR virtual registers
    uint16_t const gpr0 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const gpr1 = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const fpr0 = vreg_create(&ctx->vregs, REG_CLASS_FPR, 8);
    uint16_t const fpr1 = vreg_create(&ctx->vregs, REG_CLASS_FPR, 8);

    LiveInterval* i_gpr0 = live_interval_add(&ctx->intervals, gpr0);
    LiveInterval* i_gpr1 = live_interval_add(&ctx->intervals, gpr1);
    LiveInterval* i_fpr0 = live_interval_add(&ctx->intervals, fpr0);
    LiveInterval* i_fpr1 = live_interval_add(&ctx->intervals, fpr1);
    
    // All overlap
    live_interval_add_segment(i_gpr0, 0, 50);
    live_interval_add_segment(i_gpr1, 0, 50);
    live_interval_add_segment(i_fpr0, 0, 50);
    live_interval_add_segment(i_fpr1, 0, 50);

    bool const success = regalloc_run(ctx);
    REQUIRE(success);
    
    // GPRs should get GPR registers
    if (i_gpr0->assigned_reg != REG_SPILLED) {
        const PReg* preg = preg_get(&tm->pregs, i_gpr0->assigned_reg);
        REQUIRE((preg->reg_class) == (REG_CLASS_GPR));
    }
    
    // FPRs should get FPR registers
    if (i_fpr0->assigned_reg != REG_SPILLED) {
        const PReg* preg = preg_get(&tm->pregs, i_fpr0->assigned_reg);
        REQUIRE((preg->reg_class) == (REG_CLASS_FPR));
    }
    
    regalloc_destroy(ctx);
    target_machine_destroy(tm);
}

TEST_CASE("integration_many_intervals") {
    TargetMachine* tm = target_machine_x86_64();
    
    RegAllocContext* ctx = regalloc_create(nullptr, &tm->pregs);
    
    // Create many non-overlapping intervals
    for (int i = 0; i < 100; i++) {
        uint16_t const v = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
        LiveInterval* interval = live_interval_add(&ctx->intervals, v);
        live_interval_add_segment(interval, i * 10, (i + 1) * 10);
    }

    bool const success = regalloc_run(ctx);
    REQUIRE(success);
    
    // No spills should be needed (intervals don't overlap)
    REQUIRE((ctx->result.stats.spills) == (0));
    
    regalloc_destroy(ctx);
    target_machine_destroy(tm);
}

TEST_CASE("integration_full_pipeline") {
    TargetMachine* tm = target_machine_x86_64();
    
    RegAllocContext* ctx = regalloc_create(nullptr, &tm->pregs);
    
    // Simulate a simple function: add(a, b) -> a + b
    // Parameters in argument registers
    uint16_t const param_a = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const param_b = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);
    uint16_t const result = vreg_create(&ctx->vregs, REG_CLASS_GPR, 8);

    vreg_set_name(&ctx->vregs, param_a, "param_a");
    vreg_set_name(&ctx->vregs, param_b, "param_b");
    vreg_set_name(&ctx->vregs, result, "result");
    
    // Live intervals
    LiveInterval* i_a = live_interval_add(&ctx->intervals, param_a);
    LiveInterval* i_b = live_interval_add(&ctx->intervals, param_b);
    LiveInterval* i_r = live_interval_add(&ctx->intervals, result);
    
    live_interval_add_segment(i_a, 0, 5);   // param_a used at instruction 2
    live_interval_add_segment(i_b, 0, 5);   // param_b used at instruction 2
    live_interval_add_segment(i_r, 2, 10);  // result defined at 2, returned at 10
    
    live_interval_add_use(i_a, 2);
    live_interval_add_use(i_b, 2);
    live_interval_add_use(i_r, 10);

    bool const success = regalloc_run(ctx);
    REQUIRE(success);
    REQUIRE(ctx->result.success);
    
    regalloc_destroy(ctx);
    target_machine_destroy(tm);
}

