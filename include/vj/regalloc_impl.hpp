#pragma once

#include "vj/regalloc.hpp"

namespace vj::ir {

void vreg_file_init_impl(VRegFile* file);
void vreg_file_destroy_impl(VRegFile* file);
uint16_t vreg_create_impl(VRegFile* file, RegClass reg_class, uint8_t size);
uint16_t vreg_create_fixed_impl(VRegFile* file, uint16_t preg, RegClass reg_class, uint8_t size);
VReg* vreg_get_impl(VRegFile* file, uint16_t id);
void vreg_set_name_impl(VRegFile* file, uint16_t id, const char* name);
void vreg_set_ir_value_impl(VRegFile* file, uint16_t id, IRValue* value);
void preg_file_init_impl(PRegFile* file, TargetArch arch);
void preg_file_destroy_impl(PRegFile* file);
const PReg* preg_get_impl(const PRegFile* file, uint16_t id);
const PReg* preg_get_by_name_impl(const PRegFile* file, const char* name);
size_t preg_get_allocatable_impl(const PRegFile* file, RegClass reg_class, uint16_t* out_regs,
                                 size_t max_regs);
bool preg_is_allocatable_impl(const PRegFile* file, uint16_t id);
bool preg_is_callee_saved_impl(const PRegFile* file, uint16_t id);
void live_intervals_init_impl(LiveIntervals* intervals);
void live_intervals_destroy_impl(LiveIntervals* intervals);
LiveInterval* live_interval_add_impl(LiveIntervals* intervals, uint16_t vreg);
LiveInterval* live_interval_get_impl(LiveIntervals* intervals, uint16_t vreg);
void live_interval_add_segment_impl(LiveInterval* interval, uint32_t start, uint32_t end);
void live_interval_add_use_impl(LiveInterval* interval, uint32_t position);
bool live_interval_interferes_impl(const LiveInterval* a, const LiveInterval* b);
bool live_interval_covers_impl(const LiveInterval* interval, uint32_t position);
uint32_t live_interval_next_use_impl(const LiveInterval* interval, uint32_t after);
LiveInterval* live_interval_split_impl(LiveIntervals* intervals, LiveInterval* interval,
                                       uint32_t position);
uint32_t live_interval_compute_weight_impl(const LiveInterval* interval);
void spill_slots_init_impl(SpillSlots* slots);
void spill_slots_destroy_impl(SpillSlots* slots);
int32_t spill_slot_alloc_impl(SpillSlots* slots, uint8_t size, uint16_t vreg);
void spill_slot_free_impl(SpillSlots* slots, int32_t slot_id);
SpillSlot* spill_slot_get_impl(SpillSlots* slots, int32_t slot_id);
void vreg_file_print_impl(const VRegFile* file);
void live_intervals_print_impl(const LiveIntervals* intervals);
void ig_init_impl(InterferenceGraph* ig, size_t vreg_count);
void ig_destroy_impl(InterferenceGraph* ig);
IGNode* ig_add_node_impl(InterferenceGraph* ig, uint16_t vreg);
IGNode* ig_get_node_impl(InterferenceGraph* ig, uint16_t vreg);
void ig_add_edge_impl(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);
void ig_add_move_edge_impl(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);
bool ig_interferes_impl(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2);
void ig_print_dot_impl(const InterferenceGraph* ig, const VRegFile* vregs);
RegAllocContext* regalloc_create_impl(IRFunction* function, const PRegFile* pregs);
void regalloc_destroy_impl(RegAllocContext* ctx);
void regalloc_set_options_impl(RegAllocContext* ctx, const RegAllocOptions* options);
bool regalloc_run_impl(RegAllocContext* ctx);
const RegAllocResult* regalloc_get_result_impl(const RegAllocContext* ctx);
uint16_t regalloc_get_preg_impl(const RegAllocContext* ctx, uint16_t vreg);
bool regalloc_is_spilled_impl(const RegAllocContext* ctx, uint16_t vreg);
int32_t regalloc_get_spill_slot_impl(const RegAllocContext* ctx, uint16_t vreg);
bool regalloc_compute_liveness_impl(RegAllocContext* ctx);
bool regalloc_build_interference_graph_impl(RegAllocContext* ctx);
bool regalloc_linear_scan_impl(RegAllocContext* ctx);
void regalloc_expire_old_intervals_impl(RegAllocContext* ctx, uint32_t position);
void regalloc_spill_at_interval_impl(RegAllocContext* ctx, LiveInterval* interval);
bool regalloc_graph_coloring_impl(RegAllocContext* ctx);
void regalloc_simplify_impl(RegAllocContext* ctx);
bool regalloc_coalesce_impl(RegAllocContext* ctx);
void regalloc_freeze_impl(RegAllocContext* ctx);
void regalloc_select_spill_impl(RegAllocContext* ctx);
bool regalloc_assign_colors_impl(RegAllocContext* ctx);
void regalloc_print_result_impl(const RegAllocContext* ctx);
void regalloc_print_stats_impl(const RegAllocStats* stats);

}  // namespace vj::ir
