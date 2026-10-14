#pragma once

/**
 * @file llvm_backend_view.hpp
 * @brief C++20 enum mappings for the LLVM backend configuration ABI.
 */

#include "vj/llvm_backend.hpp"

#include <type_traits>

namespace vj {

enum class LLVMTargetArchitecture : int {
    X86_64 = LLVM_TARGET_X86_64,
    AArch64 = LLVM_TARGET_AARCH64,
    Arm = LLVM_TARGET_ARM,
    Wasm32 = LLVM_TARGET_WASM32,
    Wasm64 = LLVM_TARGET_WASM64,
    Host = LLVM_TARGET_HOST,
};

enum class LLVMOptimizationLevel : int {
    None = LLVM_OPT_NONE,
    Less = LLVM_OPT_LESS,
    Default = LLVM_OPT_DEFAULT,
    Aggressive = LLVM_OPT_AGGRESSIVE,
    Size = LLVM_OPT_SIZE,
    SizeMin = LLVM_OPT_SIZE_MIN,
};

enum class LLVMRelocationModel : int {
    Default = VJ_RELOC_DEFAULT,
    Static = VJ_RELOC_STATIC,
    Pic = VJ_RELOC_PIC,
    DynamicNoPic = VJ_RELOC_DYNAMIC_NO_PIC,
};

enum class LLVMCodeModel : int {
    Default = VJ_CODE_MODEL_DEFAULT,
    Small = VJ_CODE_MODEL_SMALL,
    Kernel = VJ_CODE_MODEL_KERNEL,
    Medium = VJ_CODE_MODEL_MEDIUM,
    Large = VJ_CODE_MODEL_LARGE,
};

enum class LLVMOutputFileType : int {
    Assembly = LLVM_OUTPUT_ASSEMBLY,
    Object = LLVM_OUTPUT_OBJECT,
    LLVMIR = LLVM_OUTPUT_LLVM_IR,
    LLVMBitcode = LLVM_OUTPUT_LLVM_BC,
};

enum class LLVMOptimizationPass : int {
    AlwaysInline = LLVM_PASS_ALWAYS_INLINE,
    ArgPromotion = LLVM_PASS_ARGPROMOTION,
    CfgSimplify = LLVM_PASS_CFG_SIMPLIFY,
    DeadArgElimination = LLVM_PASS_DEAD_ARG_ELIM,
    DeadStoreElimination = LLVM_PASS_DEAD_STORE_ELIM,
    EarlyCse = LLVM_PASS_EARLY_CSE,
    FunctionInline = LLVM_PASS_FUNCTION_INLINE,
    Gvn = LLVM_PASS_GVN,
    InstCombine = LLVM_PASS_INST_COMBINE,
    JumpThreading = LLVM_PASS_JUMP_THREADING,
    Licm = LLVM_PASS_LICM,
    LoopRotate = LLVM_PASS_LOOP_ROTATE,
    LoopUnroll = LLVM_PASS_LOOP_UNROLL,
    LoopVectorize = LLVM_PASS_LOOP_VECTORIZE,
    Mem2Reg = LLVM_PASS_MEM2REG,
    MemcpyOpt = LLVM_PASS_MEMCPY_OPT,
    Reassociate = LLVM_PASS_REASSOCIATE,
    Sccp = LLVM_PASS_SCCP,
    SlpVectorize = LLVM_PASS_SLP_VECTORIZE,
    Sroa = LLVM_PASS_SROA,
    TailCallElimination = LLVM_PASS_TAIL_CALL_ELIM,
};

static_assert(static_cast<int>(LLVMTargetArchitecture::Host) == LLVM_TARGET_HOST);
static_assert(static_cast<int>(LLVMOptimizationLevel::Default) == LLVM_OPT_DEFAULT);
static_assert(std::is_trivially_copyable_v<LLVMTargetArchitecture>);
static_assert(std::is_trivially_copyable_v<LLVMOptimizationLevel>);
static_assert(static_cast<int>(LLVMRelocationModel::Pic) == VJ_RELOC_PIC);
static_assert(static_cast<int>(LLVMCodeModel::Large) == VJ_CODE_MODEL_LARGE);
static_assert(static_cast<int>(LLVMOutputFileType::Object) == LLVM_OUTPUT_OBJECT);
static_assert(static_cast<int>(LLVMOptimizationPass::Mem2Reg) == LLVM_PASS_MEM2REG);

}  // namespace vj
