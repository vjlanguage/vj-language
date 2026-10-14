#pragma once

#include "vj/bc_peephole.hpp"

namespace vj::codegen {

BCPeepholeConfig bc_peephole_config_default_impl(void);
BCPeepholeConfig bc_peephole_config_aggressive_impl(void);
bool bc_peephole_optimize_impl(uint8_t* code, size_t* code_size, const BCPeepholeConfig* config, BCPeepholeStats* stats);
size_t bc_peephole_optimize_module_impl(BCModule* module, const BCPeepholeConfig* config, BCPeepholeStats* stats);
void bc_peephole_stats_print_impl(const BCPeepholeStats* stats, FILE* out);

} // namespace vj::codegen
