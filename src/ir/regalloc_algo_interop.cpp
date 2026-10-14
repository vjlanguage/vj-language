#include "vj/regalloc.hpp"
#include "vj/regalloc_impl.hpp"

void ig_init(InterferenceGraph* ig, size_t vreg_count) { vj::ir::ig_init_impl(ig, vreg_count); }
void ig_destroy(InterferenceGraph* ig) { vj::ir::ig_destroy_impl(ig); }
IGNode* ig_add_node(InterferenceGraph* ig, uint16_t vreg) {
    return vj::ir::ig_add_node_impl(ig, vreg);
}
IGNode* ig_get_node(InterferenceGraph* ig, uint16_t vreg) {
    return vj::ir::ig_get_node_impl(ig, vreg);
}
void ig_add_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    vj::ir::ig_add_edge_impl(ig, vreg1, vreg2);
}
void ig_add_move_edge(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    vj::ir::ig_add_move_edge_impl(ig, vreg1, vreg2);
}
bool ig_interferes(InterferenceGraph* ig, uint16_t vreg1, uint16_t vreg2) {
    return vj::ir::ig_interferes_impl(ig, vreg1, vreg2);
}
void ig_print_dot(const InterferenceGraph* ig, const VRegFile* vregs) {
    vj::ir::ig_print_dot_impl(ig, vregs);
}
RegAllocContext* regalloc_create(IRFunction* function, const PRegFile* pregs) {
    return vj::ir::regalloc_create_impl(function, pregs);
}
void regalloc_destroy(RegAllocContext* ctx) { vj::ir::regalloc_destroy_impl(ctx); }
void regalloc_set_options(RegAllocContext* ctx, const RegAllocOptions* options) {
    vj::ir::regalloc_set_options_impl(ctx, options);
}
bool regalloc_run(RegAllocContext* ctx) { return vj::ir::regalloc_run_impl(ctx); }
const RegAllocResult* regalloc_get_result(const RegAllocContext* ctx) {
    return vj::ir::regalloc_get_result_impl(ctx);
}
uint16_t regalloc_get_preg(const RegAllocContext* ctx, uint16_t vreg) {
    return vj::ir::regalloc_get_preg_impl(ctx, vreg);
}
bool regalloc_is_spilled(const RegAllocContext* ctx, uint16_t vreg) {
    return vj::ir::regalloc_is_spilled_impl(ctx, vreg);
}
int32_t regalloc_get_spill_slot(const RegAllocContext* ctx, uint16_t vreg) {
    return vj::ir::regalloc_get_spill_slot_impl(ctx, vreg);
}
bool regalloc_compute_liveness(RegAllocContext* ctx) {
    return vj::ir::regalloc_compute_liveness_impl(ctx);
}
bool regalloc_build_interference_graph(RegAllocContext* ctx) {
    return vj::ir::regalloc_build_interference_graph_impl(ctx);
}
bool regalloc_linear_scan(RegAllocContext* ctx) {
    return vj::ir::regalloc_linear_scan_impl(ctx);
}
void regalloc_expire_old_intervals(RegAllocContext* ctx, uint32_t position) {
    vj::ir::regalloc_expire_old_intervals_impl(ctx, position);
}
void regalloc_spill_at_interval(RegAllocContext* ctx, LiveInterval* interval) {
    vj::ir::regalloc_spill_at_interval_impl(ctx, interval);
}
bool regalloc_graph_coloring(RegAllocContext* ctx) {
    return vj::ir::regalloc_graph_coloring_impl(ctx);
}
void regalloc_simplify(RegAllocContext* ctx) { vj::ir::regalloc_simplify_impl(ctx); }
bool regalloc_coalesce(RegAllocContext* ctx) {
    return vj::ir::regalloc_coalesce_impl(ctx);
}
void regalloc_freeze(RegAllocContext* ctx) { vj::ir::regalloc_freeze_impl(ctx); }
void regalloc_select_spill(RegAllocContext* ctx) { vj::ir::regalloc_select_spill_impl(ctx); }
bool regalloc_assign_colors(RegAllocContext* ctx) {
    return vj::ir::regalloc_assign_colors_impl(ctx);
}
void regalloc_print_result(const RegAllocContext* ctx) {
    vj::ir::regalloc_print_result_impl(ctx);
}
void regalloc_print_stats(const RegAllocStats* stats) {
    vj::ir::regalloc_print_stats_impl(stats);
}
