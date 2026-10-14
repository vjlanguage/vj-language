/** C ABI facade for the C++20 bytecode peephole optimizer implementation. */

extern "C" {
#include "vj/bc_peephole.hpp"
}
#include "vj/bc_peephole_impl.hpp"

BCPeepholeConfig bc_peephole_config_default(void) { return vj::codegen::bc_peephole_config_default_impl(); }
BCPeepholeConfig bc_peephole_config_aggressive(void) { return vj::codegen::bc_peephole_config_aggressive_impl(); }
bool bc_peephole_optimize(uint8_t* code, size_t* code_size, const BCPeepholeConfig* config, BCPeepholeStats* stats) {
    return vj::codegen::bc_peephole_optimize_impl(code, code_size, config, stats);
}
size_t bc_peephole_optimize_module(BCModule* module, const BCPeepholeConfig* config, BCPeepholeStats* stats) {
    return vj::codegen::bc_peephole_optimize_module_impl(module, config, stats);
}
void bc_peephole_stats_print(const BCPeepholeStats* stats, FILE* out) {
    vj::codegen::bc_peephole_stats_print_impl(stats, out);
}
