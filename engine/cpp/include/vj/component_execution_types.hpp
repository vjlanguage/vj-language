#ifndef VJ_COMPONENT_EXECUTION_TYPES_HPP
#define VJ_COMPONENT_EXECUTION_TYPES_HPP

#include "vj/component_scalar_cfg_abi.h"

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
    IntToFloat, RegisterCleanup, TaskClose,
};
struct PhiInput { std::uint32_t predecessor; std::uint32_t value; };
struct CallArgument { std::uint32_t value; };
struct Instruction {
    Opcode opcode; std::uint32_t result; ScalarType result_type;
    std::uint32_t left = 0, right = 0, local_slot = 0, global_slot = 0;
    std::int64_t immediate = 0;
    std::uint32_t target_function = 0;
    std::uint32_t host_module_index = 0, host_function_ordinal = 0,
        host_result_type_index = 0, source_module_index = 0, source_start = 0,
        source_end = 0;
    std::vector<std::uint32_t> call_arguments;
    std::vector<CaptureSource> captures;
    std::vector<PhiInput> incoming;
};
enum class TerminatorKind : std::uint8_t { Branch, ConditionalBranch, Return, Suspend, Failure };
struct Terminator {
    TerminatorKind kind; std::uint32_t value = 0, first_block = 0, second_block = 0;
    ScalarType result_type = ScalarType::Void; std::uint32_t result_type_index = 0;
};
struct CfgBlock { std::uint32_t id; std::vector<Instruction> instructions; Terminator terminator; };
struct Parameter { std::uint32_t value; ScalarType type; std::uint32_t local_slot = 0; };
struct Function {
    std::uint32_t value_count; std::uint32_t local_count = 0, entry_block;
    ScalarType result_type; bool asynchronous = false, closure_code = false;
    std::vector<Parameter> parameters; std::vector<CaptureLayout> captures;
    std::vector<CfgBlock> blocks; std::vector<ScalarType> value_types;
    std::vector<std::optional<ScalarType>> local_types; bool body_materialized = true;
};
class ProgramStateLayout;
struct Program { std::uint32_t entry_function; std::vector<Function> functions; std::shared_ptr<const ProgramStateLayout> state_layout; };

} // namespace vj::engine::cpp

#endif
