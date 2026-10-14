#include "vj/regalloc.hpp"
#include "vj/regalloc_impl.hpp"

void vreg_file_init(VRegFile* file) { vj::ir::vreg_file_init_impl(file); }
void vreg_file_destroy(VRegFile* file) { vj::ir::vreg_file_destroy_impl(file); }
uint16_t vreg_create(VRegFile* file, RegClass reg_class, uint8_t size) {
    return vj::ir::vreg_create_impl(file, reg_class, size);
}
uint16_t vreg_create_fixed(VRegFile* file, uint16_t preg, RegClass reg_class, uint8_t size) {
    return vj::ir::vreg_create_fixed_impl(file, preg, reg_class, size);
}
VReg* vreg_get(VRegFile* file, uint16_t id) { return vj::ir::vreg_get_impl(file, id); }
void vreg_set_name(VRegFile* file, uint16_t id, const char* name) {
    vj::ir::vreg_set_name_impl(file, id, name);
}
void vreg_set_ir_value(VRegFile* file, uint16_t id, IRValue* value) {
    vj::ir::vreg_set_ir_value_impl(file, id, value);
}
void preg_file_init(PRegFile* file, TargetArch arch) {
    vj::ir::preg_file_init_impl(file, arch);
}
void preg_file_destroy(PRegFile* file) { vj::ir::preg_file_destroy_impl(file); }
const PReg* preg_get(const PRegFile* file, uint16_t id) {
    return vj::ir::preg_get_impl(file, id);
}
const PReg* preg_get_by_name(const PRegFile* file, const char* name) {
    return vj::ir::preg_get_by_name_impl(file, name);
}
size_t preg_get_allocatable(const PRegFile* file, RegClass reg_class, uint16_t* out_regs,
                            size_t max_regs) {
    return vj::ir::preg_get_allocatable_impl(file, reg_class, out_regs, max_regs);
}
bool preg_is_allocatable(const PRegFile* file, uint16_t id) {
    return vj::ir::preg_is_allocatable_impl(file, id);
}
bool preg_is_callee_saved(const PRegFile* file, uint16_t id) {
    return vj::ir::preg_is_callee_saved_impl(file, id);
}
void live_intervals_init(LiveIntervals* intervals) {
    vj::ir::live_intervals_init_impl(intervals);
}
void live_intervals_destroy(LiveIntervals* intervals) {
    vj::ir::live_intervals_destroy_impl(intervals);
}
LiveInterval* live_interval_add(LiveIntervals* intervals, uint16_t vreg) {
    return vj::ir::live_interval_add_impl(intervals, vreg);
}
LiveInterval* live_interval_get(LiveIntervals* intervals, uint16_t vreg) {
    return vj::ir::live_interval_get_impl(intervals, vreg);
}
void live_interval_add_segment(LiveInterval* interval, uint32_t start, uint32_t end) {
    vj::ir::live_interval_add_segment_impl(interval, start, end);
}
void live_interval_add_use(LiveInterval* interval, uint32_t position) {
    vj::ir::live_interval_add_use_impl(interval, position);
}
bool live_interval_interferes(const LiveInterval* a, const LiveInterval* b) {
    return vj::ir::live_interval_interferes_impl(a, b);
}
bool live_interval_covers(const LiveInterval* interval, uint32_t position) {
    return vj::ir::live_interval_covers_impl(interval, position);
}
uint32_t live_interval_next_use(const LiveInterval* interval, uint32_t after) {
    return vj::ir::live_interval_next_use_impl(interval, after);
}
LiveInterval* live_interval_split(LiveIntervals* intervals, LiveInterval* interval,
                                  uint32_t position) {
    return vj::ir::live_interval_split_impl(intervals, interval, position);
}
uint32_t live_interval_compute_weight(const LiveInterval* interval) {
    return vj::ir::live_interval_compute_weight_impl(interval);
}
void spill_slots_init(SpillSlots* slots) { vj::ir::spill_slots_init_impl(slots); }
void spill_slots_destroy(SpillSlots* slots) { vj::ir::spill_slots_destroy_impl(slots); }
int32_t spill_slot_alloc(SpillSlots* slots, uint8_t size, uint16_t vreg) {
    return vj::ir::spill_slot_alloc_impl(slots, size, vreg);
}
void spill_slot_free(SpillSlots* slots, int32_t slot_id) {
    vj::ir::spill_slot_free_impl(slots, slot_id);
}
SpillSlot* spill_slot_get(SpillSlots* slots, int32_t slot_id) {
    return vj::ir::spill_slot_get_impl(slots, slot_id);
}
void vreg_file_print(const VRegFile* file) { vj::ir::vreg_file_print_impl(file); }
void live_intervals_print(const LiveIntervals* intervals) {
    vj::ir::live_intervals_print_impl(intervals);
}
