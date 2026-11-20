#ifndef VJ_CHECKED_CFG_PROGRAM_ADMISSION_HPP
#define VJ_CHECKED_CFG_PROGRAM_ADMISSION_HPP

#include "vj/checked_cfg_admission.hpp"
#include "vj/checked_cfg_local_initialization.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

// Function and global-type accessors borrow immutable numeric admission data.
// All functions must already have passed structural admission. Accessors cover
// their declared counts and return stable Function references / scalar types.
// This preserves existing cross-function checks; nominal signatures, SSA
// dominance, host authority and literal/layout admission remain separate gates.
template <typename FunctionAt, typename GlobalTypeAt>
[[nodiscard]] bool admit_cfg_program_body(const Function& caller,
    std::size_t caller_index, std::size_t function_count, FunctionAt&& function_at,
    std::size_t global_count, GlobalTypeAt&& global_type_at, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto fail = [&](std::string message) { error = std::move(message); return false; };
    if (caller_index >= function_count) return fail("checked CFG caller is outside the function catalogue");
    std::pmr::unordered_set<std::uint32_t> parameter_slots{scratch};
    for (const auto& parameter : caller.parameters) {
        if (parameter.local_slot >= caller.local_count ||
            !parameter_slots.insert(parameter.local_slot).second) {
            return fail("typed-slot program parameter local slot is invalid or duplicated");
        }
    }
    if (!caller.body_materialized) return true;
    for (const auto& capture : caller.captures) {
        if (capture.local_slot >= caller.local_types.size() ||
            !caller.local_types[capture.local_slot].has_value() ||
            *caller.local_types[capture.local_slot] != capture.type ||
            !parameter_slots.insert(capture.local_slot).second) {
            return fail("typed-slot body capture layout differs from its registered locals");
        }
    }
    std::pmr::vector<std::optional<std::uint32_t>> function_targets(
        caller.value_count, std::nullopt, scratch);
    // Imported package bodies are represented during source lowering by a
    // disjoint symbolic range. Their owner and signature are authenticated by
    // the package closure; local CFG admission must not reject them merely
    // because they are not in this package's function table.
    static constexpr std::uint32_t external_function_base = 1u << 24;
    // Definition identity is independent of block serialization order. Structural
    // and SSA admission establish bounds and dominance separately.
    for (const auto& block : caller.blocks) {
        for (const auto& instruction : block.instructions) {
            if (instruction.opcode == Opcode::FunctionId) {
                const auto target = static_cast<std::uint64_t>(instruction.immediate);
                if (target >= function_count) {
                    if (target < external_function_base)
                        return fail("typed-slot function identity points outside the program table");
                    continue;
                }
                if (function_at(static_cast<std::size_t>(target)).closure_code) {
                    return fail("typed-slot function identity points outside the program table");
                }
                function_targets[instruction.result] = static_cast<std::uint32_t>(target);
            }
        }
    }
    for (const auto& block : caller.blocks) {
        for (const auto& instruction : block.instructions) {
            if (instruction.opcode == Opcode::MakeClosure) {
                if (instruction.target_function >= function_count) {
                    return fail("typed-slot closure code identity is outside the function table");
                }
                const auto& target = function_at(instruction.target_function);
                if (!target.closure_code || instruction.captures.size() != target.captures.size()) {
                    return fail("typed-slot closure constructor lacks its registered capture layout");
                }
                for (std::size_t index = 0; index < instruction.captures.size(); ++index) {
                    const auto& capture = instruction.captures[index];
                    const auto& expected = target.captures[index];
                    if (capture.source_local_slot >= caller.local_types.size() ||
                        !caller.local_types[capture.source_local_slot].has_value() ||
                        *caller.local_types[capture.source_local_slot] != capture.type ||
                        capture.target_local_slot != expected.local_slot ||
                        capture.type != expected.type || capture.mode != expected.mode) {
                        return fail("typed-slot closure constructor differs from its registered capture layout");
                    }
                }
            }
            if ((instruction.opcode == Opcode::LoadGlobal ||
                 instruction.opcode == Opcode::StoreGlobal) &&
                (instruction.local_slot >= global_count ||
                 global_type_at(instruction.local_slot) !=
                     instruction.result_type ||
                 (instruction.opcode == Opcode::StoreGlobal &&
                  (instruction.left >= caller.value_types.size() ||
                   caller.value_types[instruction.left] !=
                       instruction.result_type)))) {
                return fail("typed-slot global operation has an invalid slot or type");
            }
            if (instruction.opcode == Opcode::HostFunctionId &&
                (instruction.result_type != ScalarType::Function ||
                 instruction.left != 0 || instruction.right != 0 ||
                 instruction.host_module_index >= 0x40000000u)) {
                return fail("typed-slot host function identity is invalid");
            }
            if (instruction.opcode == Opcode::CallHost && instruction.left != 0)
                return fail("typed-slot direct host call has a nonzero reserved target field");
            if (instruction.opcode == Opcode::CallIndirect) {
                if (instruction.left >= caller.value_types.size() ||
                    caller.value_types[instruction.left] !=
                        ScalarType::Function) {
                    return fail("typed-slot indirect call target or result type is invalid");
                }
                // This gate owns structural operand validity, not callable
                // target-set inference. Complete checked type flow authenticates
                // the signature; untyped ABI execution validates its actual target.
                // Native callables need no matching language function body.
                for (const auto argument : instruction.call_arguments) {
                    if (argument >= caller.value_types.size()) {
                        return fail("typed-slot indirect call argument is outside the value table");
                    }
                }
                continue;
            }
            if (instruction.opcode != Opcode::CallDirect) {
                if (instruction.opcode != Opcode::CallHost) {
                    continue;
                }
                for (const auto argument : instruction.call_arguments) {
                    if (argument >= caller.value_types.size())
                        return fail("typed-slot host call argument type is unsupported (caller=" +
                            std::to_string(caller_index) + ", argument=" +
                            std::to_string(argument) + ", values=" +
                            std::to_string(caller.value_types.size()) + ")");
                }
                continue;
            }
            if (instruction.target_function >= function_count) {
                if (instruction.target_function < external_function_base)
                    return fail("typed-slot direct call target points outside the program table");
                // The package closure validates the imported target's
                // signature, argument shape, and asynchronous contract.
                continue;
            }
            if (function_at(instruction.target_function).closure_code) {
                return fail("typed-slot direct call cannot target closure code");
            }
            if (instruction.left >= function_targets.size() ||
                function_targets[instruction.left] != instruction.target_function) {
                return fail("typed-slot call target does not match its checked function value");
            }
            const Function& callee =
                function_at(instruction.target_function);
            const ScalarType expected_result = callee.asynchronous
                ? ScalarType::Task : callee.result_type;
            if (callee.parameters.size() != instruction.call_arguments.size() ||
                instruction.result_type != expected_result) {
                return fail("typed-slot direct call signature mismatch: caller=" +
                                std::to_string(caller_index) + " target=" +
                                std::to_string(instruction.target_function) + " arguments=" +
                                std::to_string(instruction.call_arguments.size()) +
                                " parameters=" + std::to_string(callee.parameters.size()) +
                                " result=" + std::to_string(static_cast<unsigned>(instruction.result_type)) +
                                " target-result=" +
                                std::to_string(static_cast<unsigned>(callee.result_type)));
            }
            for (std::size_t argument_index = 0;
                 argument_index < instruction.call_arguments.size(); ++argument_index) {
                const auto value = instruction.call_arguments[argument_index];
                if (value >= caller.value_types.size() ||
                    caller.value_types[value] != callee.parameters[argument_index].type) {
                    const auto actual = value < caller.value_types.size()
                        ? static_cast<unsigned>(caller.value_types[value]) : 0xffffffffu;
                    return fail("typed-slot direct call argument type does not match its parameter: caller=" +
                        std::to_string(caller_index) + " target=" +
                        std::to_string(instruction.target_function) + " argument=" +
                        std::to_string(argument_index) + " actual=" + std::to_string(actual) +
                        " expected=" + std::to_string(static_cast<unsigned>(callee.parameters[argument_index].type)));
                }
            }
        }
    }
    return validate_cfg_local_initialization(caller, error, scratch);
}

} // namespace vj::engine::cpp
#endif
