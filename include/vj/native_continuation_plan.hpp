#pragma once

#include <cstddef>
#include <vector>

#include "vj/ir.hpp"

namespace vj::codegen {

// Compiler-owned description of one suspension point.  The plan is built
// before LLVM lowering and is intentionally independent of LLVM basic-block
// handles.  It is the native counterpart of the bytecode emitter's async
// resume-point table.
struct NativeContinuationState {
    IRInstruction* await = nullptr;
    IRBasicBlock* block = nullptr;
    // Until IR splitting is applied, the resume block is the owning block.
    // A lowering transform must replace this with the post-await block and
    // preserve source_successors when it materializes the split edge.
    IRBasicBlock* resume_block = nullptr;
    std::vector<IRBasicBlock*> source_successors;
    std::vector<IRValue*> live_values;
};

struct NativeContinuationSlot {
    IRValue* value = nullptr;
    IRType* type = nullptr;
    std::size_t index = 0;
};

struct NativeContinuationPlan {
    bool valid = false;
    bool cfg_valid = false;
    bool multi_block = false;
    std::vector<NativeContinuationState> states;
    std::vector<NativeContinuationSlot> slots;
};

// Build a conservative continuation plan.  Slot indices are stable across
// states and are owned by the compiler contract, not inferred by the Promise
// implementation.  The emitter still checks the supported CFG and
// representation shape before admission.
NativeContinuationPlan native_build_continuation_plan(IRFunction* function);

}  // namespace vj::codegen
