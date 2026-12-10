#ifndef VJ_COMPONENT_EXECUTION_TYPES_HPP
#define VJ_COMPONENT_EXECUTION_TYPES_HPP

#include "vj/component_scalar_cfg_abi.h"
#include "vj/component_candidate_allocator.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// Immutable semantic execution types shared by component admission, frames,
// and the checked job scheduler. This header declares no backend selector.
enum class ScalarType : std::uint8_t { Bool, Int, Function, String, Void, Float, Handle, Task, NullableHandle };
enum class CaptureMode : std::uint8_t { Value, SharedCell };
struct CaptureLayout { std::uint32_t local_slot; ScalarType type; CaptureMode mode; };
struct CaptureSource { std::uint32_t source_local_slot; std::uint32_t target_local_slot; ScalarType type; CaptureMode mode; };
enum class Opcode : std::uint8_t {
    BoolConstant, IntConstant, AddInt, SubtractInt, MultiplyInt, NegateInt,
    LessThanInt, EqualInt, Phi, LoadLocal, StoreLocal, FunctionId, CallDirect,
    CallHost, HostFunctionId, StringConstant, LoadGlobal, StoreGlobal,
    ResumeValue, CallIndirect, MakeClosure, NotBool, EqualBool, RecordPrimitive,
    ArrayPrimitive, FloatConstant, AddFloat, SubtractFloat, MultiplyFloat,
    DivideFloat, NegateFloat, LessThanFloat, EqualFloat,
    IntToFloat, RegisterCleanup, TaskClose, CatchValue, RunCleanup, RegisterScopeCleanup, TaskIsReady,
    EventLoopNextTick, EventLoopNextTickAwait, EventLoopExternalCallback,
};
struct PhiInput { std::uint32_t predecessor; std::uint32_t value; };
struct CallArgument { std::uint32_t value; };
struct Instruction {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    Opcode opcode; std::uint32_t result; ScalarType result_type;
    std::uint32_t left = 0, right = 0, local_slot = 0, global_slot = 0;
    std::int64_t immediate = 0;
    std::uint32_t target_function = 0;
    std::uint32_t host_module_index = 0, host_function_ordinal = 0,
        host_result_type_index = 0, source_module_index = 0, source_start = 0,
        source_end = 0;
    CandidateVector<std::uint32_t> call_arguments;
    CandidateVector<CaptureSource> captures;
    CandidateVector<PhiInput> incoming;
};
enum class TerminatorKind : std::uint8_t {
    Branch, ConditionalBranch, Return, Suspend, Failure, Try, CatchMatch, Rethrow, ReturnFromCleanup,
};
struct Terminator {
    TerminatorKind kind; std::uint32_t value = 0, first_block = 0, second_block = 0;
    ScalarType result_type = ScalarType::Void; std::uint32_t result_type_index = 0;
};
struct CfgBlock {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    std::uint32_t id;
    CandidateVector<Instruction> instructions;
    Terminator terminator;
    std::uint32_t exception_handler = 0;
};
struct Parameter { std::uint32_t value; ScalarType type; std::uint32_t local_slot = 0; };
struct Function {
    template<class T> using CandidateVector = std::vector<T, ComponentCandidateAllocator<T>>;
    std::uint32_t value_count; std::uint32_t local_count = 0, entry_block;
    ScalarType result_type; bool asynchronous = false, closure_code = false;
    CandidateVector<Parameter> parameters; CandidateVector<CaptureLayout> captures;
    CandidateVector<CfgBlock> blocks; CandidateVector<ScalarType> value_types;
    CandidateVector<std::optional<ScalarType>> local_types; bool body_materialized = true;
};

using FunctionRows = Function::CandidateVector<Function>;

[[nodiscard]] inline Function clone_candidate_function(const Function& source,
    const std::shared_ptr<ComponentCandidateMemory>& memory) {
    Function result{source.value_count, source.local_count, source.entry_block,
        source.result_type, source.asynchronous, source.closure_code,
        Function::CandidateVector<Parameter>{ComponentCandidateAllocator<Parameter>{memory}},
        Function::CandidateVector<CaptureLayout>{ComponentCandidateAllocator<CaptureLayout>{memory}},
        Function::CandidateVector<CfgBlock>{ComponentCandidateAllocator<CfgBlock>{memory}},
        Function::CandidateVector<ScalarType>{ComponentCandidateAllocator<ScalarType>{memory}},
        Function::CandidateVector<std::optional<ScalarType>>{
            ComponentCandidateAllocator<std::optional<ScalarType>>{memory}},
        source.body_materialized};
    result.parameters.assign(source.parameters.begin(), source.parameters.end());
    result.captures.assign(source.captures.begin(), source.captures.end());
    result.value_types.assign(source.value_types.begin(), source.value_types.end());
    result.local_types.assign(source.local_types.begin(), source.local_types.end());
    result.blocks.reserve(source.blocks.size());
    for (const auto& source_block : source.blocks) {
        CfgBlock block{source_block.id,
            CfgBlock::CandidateVector<Instruction>{ComponentCandidateAllocator<Instruction>{memory}},
            source_block.terminator, source_block.exception_handler};
        block.instructions.reserve(source_block.instructions.size());
        for (const auto& source_instruction : source_block.instructions) {
            Instruction instruction{source_instruction.opcode, source_instruction.result,
                source_instruction.result_type, source_instruction.left, source_instruction.right,
                source_instruction.local_slot, source_instruction.global_slot,
                source_instruction.immediate, source_instruction.target_function,
                source_instruction.host_module_index, source_instruction.host_function_ordinal,
                source_instruction.host_result_type_index, source_instruction.source_module_index,
                source_instruction.source_start, source_instruction.source_end,
                Instruction::CandidateVector<std::uint32_t>{ComponentCandidateAllocator<std::uint32_t>{memory}},
                Instruction::CandidateVector<CaptureSource>{ComponentCandidateAllocator<CaptureSource>{memory}},
                Instruction::CandidateVector<PhiInput>{ComponentCandidateAllocator<PhiInput>{memory}}};
            instruction.call_arguments.assign(source_instruction.call_arguments.begin(),
                source_instruction.call_arguments.end());
            instruction.captures.assign(source_instruction.captures.begin(),
                source_instruction.captures.end());
            instruction.incoming.assign(source_instruction.incoming.begin(),
                source_instruction.incoming.end());
            block.instructions.push_back(std::move(instruction));
        }
        result.blocks.push_back(std::move(block));
    }
    return result;
}

[[nodiscard]] inline bool candidate_function_uses_memory(const Function& function,
    const std::shared_ptr<ComponentCandidateMemory>& memory) noexcept {
    const auto same_owner = [&](const auto& values) {
        return values.get_allocator().memory() == memory;
    };
    if (!memory || !same_owner(function.parameters) || !same_owner(function.captures) ||
        !same_owner(function.blocks) || !same_owner(function.value_types) ||
        !same_owner(function.local_types)) return false;
    for (const auto& block : function.blocks) {
        if (!same_owner(block.instructions)) return false;
        for (const auto& instruction : block.instructions)
            if (!same_owner(instruction.call_arguments) || !same_owner(instruction.captures) ||
                !same_owner(instruction.incoming)) return false;
    }
    return true;
}
class ProgramStateLayout;
struct Program { std::uint32_t entry_function; std::vector<Function> functions; std::shared_ptr<const ProgramStateLayout> state_layout; };

} // namespace vj::engine::cpp

#endif
