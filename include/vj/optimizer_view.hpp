#pragma once

/**
 * @file optimizer_view.hpp
 * @brief C++20 typed enums for the unified optimizer ABI.
 */

#include "vj/optimizer.hpp"

namespace vj::codegen {

enum class OptimizerLevel : int {
    O0 = VJ_OPT_O0,
    O1 = VJ_OPT_O1,
    O2 = VJ_OPT_O2,
    O3 = VJ_OPT_O3,
    Size = VJ_OPT_OS,
    MinSize = VJ_OPT_OZ,
};

enum class OptimizerPass : int {
    ConstantFold = VJ_PASS_CONSTANT_FOLD,
    ConstantProp = VJ_PASS_CONSTANT_PROP,
    DeadCodeElim = VJ_PASS_DEAD_CODE_ELIM,
    CommonSubexprElim = VJ_PASS_COMMON_SUBEXPR_ELIM,
    CopyProp = VJ_PASS_COPY_PROP,
    AlgebraicSimplify = VJ_PASS_ALGEBRAIC_SIMP,
    StrengthReduce = VJ_PASS_STRENGTH_REDUCE,
    Inline = VJ_PASS_INLINE,
    LoopInvariant = VJ_PASS_LOOP_INVARIANT,
    LoopUnroll = VJ_PASS_LOOP_UNROLL,
    TailCall = VJ_PASS_TAIL_CALL,
    EscapeAnalysis = VJ_PASS_ESCAPE_ANALYSIS,
    Devirtualize = VJ_PASS_DEVIRTUALIZE,
    PartialEval = VJ_PASS_PARTIAL_EVAL,
    Mem2Reg = VJ_PASS_MEM2REG,
    BytecodePeephole = VJ_PASS_BC_PEEPHOLE,
    BytecodeJumpOpt = VJ_PASS_BC_JUMP_OPT,
    BytecodeConstPool = VJ_PASS_BC_CONST_POOL,
    Count = VJ_PASS_COUNT,
};

[[nodiscard]] constexpr VjOptLevel to_c(OptimizerLevel level) noexcept {
    return static_cast<VjOptLevel>(level);
}

[[nodiscard]] constexpr VjOptPass to_c(OptimizerPass pass) noexcept {
    return static_cast<VjOptPass>(pass);
}

}  // namespace vj::codegen

const char* vj_opt_pass_name(vj::codegen::OptimizerPass pass);
bool vj_opt_pass_is_ir(vj::codegen::OptimizerPass pass);
bool vj_opt_pass_is_bytecode(vj::codegen::OptimizerPass pass);
void vj_optimizer_enable_pass(VjOptimizerConfig* config, vj::codegen::OptimizerPass pass);
void vj_optimizer_disable_pass(VjOptimizerConfig* config, vj::codegen::OptimizerPass pass);
bool vj_optimizer_run_ir_pass(VjOptimizer* opt, IRFunction* func,
                              vj::codegen::OptimizerPass pass);
bool vj_optimizer_run_bytecode_pass(VjOptimizer* opt, BCModule* chunk,
                                    vj::codegen::OptimizerPass pass);
