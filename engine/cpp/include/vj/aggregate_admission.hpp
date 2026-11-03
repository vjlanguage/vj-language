#ifndef VJ_CPP_AGGREGATE_ADMISSION_HPP
#define VJ_CPP_AGGREGATE_ADMISSION_HPP

#include "vj/component_execution_types.hpp"

namespace vj::engine::cpp {

[[nodiscard]] inline bool is_aggregate_primitive(Opcode opcode) noexcept {
    return opcode == Opcode::RecordPrimitive || opcode == Opcode::ArrayPrimitive;
}

// Layout membership and dynamic values are checked by the instance-owned heap.
// Admission checks the operation shape independently of every execution tier.
template <typename OperandType>
[[nodiscard]] bool validate_aggregate_primitive(const Instruction& instruction,
    OperandType&& operand_type, std::string& error) {
    const bool array = instruction.opcode == Opcode::ArrayPrimitive;
    const auto operation = instruction.immediate;
    const auto fail = [&] {
        error = "checked aggregate primitive has an invalid operation, layout or signature";
        return false;
    };
    if (!is_aggregate_primitive(instruction.opcode) || instruction.local_slot == 0 ||
        operation < 1 || operation > (array ? 8 : 5) || instruction.left ||
        instruction.right || instruction.target_function || instruction.host_module_index ||
        instruction.host_function_ordinal || instruction.host_result_type_index ||
        !instruction.incoming.empty()) return fail();
    const auto& arguments = instruction.call_arguments;
    for (const auto value : arguments) {
        const auto type = operand_type(value);
        if (!type || *type == ScalarType::Void || *type == ScalarType::Task ||
            static_cast<unsigned>(*type) > static_cast<unsigned>(ScalarType::NullableHandle))
            return fail();
    }
    if (operation == 1) return instruction.result_type == ScalarType::Handle || fail();
    const bool copy = operation == 4;
    const bool length = array && operation == 5;
    const bool append = array && operation == 6;
    const bool extend = array && operation == 8;
    const bool write = operation == 3;
    const auto expected = copy || length ? 1U : write ? 3U : 2U;
    if (arguments.size() != expected || operand_type(arguments[0]) != ScalarType::Handle)
        return fail();
    if (!copy && !length && !append && !extend && operand_type(arguments[1]) != ScalarType::Int)
        return fail();
    if (copy) return instruction.result_type == ScalarType::Handle || fail();
    if (length) return instruction.result_type == ScalarType::Int || fail();
    if (write || append || extend) return instruction.result_type == ScalarType::Handle || fail();
    return (instruction.result_type != ScalarType::Void &&
        instruction.result_type != ScalarType::Task) || fail();
}

} // namespace vj::engine::cpp

#endif
