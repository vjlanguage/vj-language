#ifndef VJ_CHECKED_FORWARDING_CALLS_HPP
#define VJ_CHECKED_FORWARDING_CALLS_HPP

#include "vj/checked_function_tables.hpp"
#include <algorithm>
#include <functional>
#include <memory_resource>
#include <optional>
#include <span>

namespace vj::engine::cpp {

// Operates only after complete CFG/type admission. A transparent delegate may
// load immutable scalar parameters, name a callable, invoke it once, and return
// its exact result. Copying, capture, conversion, suspension and branching are
// deliberately outside this proof, not silently dropped from an inline body.
struct CheckedForwardingCall {
    VjCppScalarCfgInstruction call{};
    std::pmr::vector<uint32_t> argument_parameters;

    explicit CheckedForwardingCall(
        std::pmr::memory_resource* scratch = std::pmr::get_default_resource())
        : argument_parameters(scratch) {}
    CheckedForwardingCall(VjCppScalarCfgInstruction operation,
        std::pmr::memory_resource* scratch)
        : call(operation), argument_parameters(scratch) {}
};

inline std::optional<CheckedForwardingCall> checked_forwarding_call(
    const CheckedFunctionTables& function,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    constexpr std::size_t kMaximumForwardingValues = 1u << 16;
    if (function.descriptor.asynchronous || function.blocks.size() != 1 ||
        function.parameters.size() > 32 || function.instructions.size() > 40 ||
        function.descriptor.value_count > kMaximumForwardingValues)
        return std::nullopt;
    const auto& block = function.blocks.front();
    if (block.terminator.kind != VJ_CPP_TERMINATOR_RETURN ||
        block.terminator.value == UINT32_MAX || block.instruction_count == 0)
        return std::nullopt;
    const auto first_instruction = static_cast<size_t>(block.first_instruction);
    const auto instruction_count = static_cast<size_t>(block.instruction_count);
    if (first_instruction > function.instructions.size() ||
        instruction_count > function.instructions.size() - first_instruction)
        return std::nullopt;
    const auto end = first_instruction + instruction_count;
    const auto& call = function.instructions[end - 1];
    if ((call.opcode != VJ_CPP_OPCODE_CALL_DIRECT && call.opcode != VJ_CPP_OPCODE_CALL_HOST) ||
        call.result != block.terminator.value || call.result_type != function.descriptor.result_type)
        return std::nullopt;
    std::pmr::vector<uint32_t> parameters(function.descriptor.value_count, UINT32_MAX, scratch);
    for (size_t index = 0; index < function.parameters.size(); ++index) {
        const auto& parameter = function.parameters[index];
        switch (parameter.scalar_type) {
            case VJ_CPP_SCALAR_BOOL: case VJ_CPP_SCALAR_INT:
            case VJ_CPP_SCALAR_FLOAT: case VJ_CPP_SCALAR_STRING: break;
            default: return std::nullopt;
        }
        if (parameter.value != UINT32_MAX) {
            if (parameter.value >= parameters.size()) return std::nullopt;
            parameters[parameter.value] = static_cast<uint32_t>(index);
        }
    }
    bool authenticated_target = call.opcode == VJ_CPP_OPCODE_CALL_HOST;
    for (size_t index = block.first_instruction; index + 1 < end; ++index) {
        const auto& instruction = function.instructions[index];
        if (instruction.opcode == VJ_CPP_OPCODE_LOAD_LOCAL) {
            if (instruction.result >= parameters.size()) return std::nullopt;
            const auto parameter = std::find_if(function.parameters.begin(), function.parameters.end(),
                [&](const auto& value) { return value.local_slot == instruction.local_slot; });
            if (parameter == function.parameters.end()) return std::nullopt;
            parameters[instruction.result] = static_cast<uint32_t>(parameter - function.parameters.begin());
        } else if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID) {
            if (instruction.result == call.left && instruction.target_function == call.target_function &&
                instruction.immediate == call.target_function) authenticated_target = true;
        } else if (instruction.opcode != VJ_CPP_OPCODE_HOST_FUNCTION_ID) {
            return std::nullopt;
        }
    }
    if (!authenticated_target) return std::nullopt;
    CheckedForwardingCall result{call, scratch};
    const auto call_begin = static_cast<size_t>(call.first_call_argument);
    const auto call_count = static_cast<size_t>(call.call_argument_count);
    if (call_begin > function.call_arguments.size() ||
        call_count > function.call_arguments.size() - call_begin)
        return std::nullopt;
    for (size_t index = call_begin; index < call_begin + call_count; ++index) {
        const auto value = function.call_arguments[index].value;
        if (value >= parameters.size() || parameters[value] == UINT32_MAX) return std::nullopt;
        result.argument_parameters.push_back(parameters[value]);
    }
    return result;
}

// Resolve only transparent direct-call edges. A forwarding wrapper may end at
// either a host operation or a non-forwarding language body. In the latter
// case the wrapper itself can still be removed at its callers; the target body
// remains the semantic and collection boundary. Recursive edges are rejected.
// Removing frames can change the point of physical activation-limit exhaustion,
// just as ordinary inlining changes stack consumption. It is not a logical
// source-call-depth guarantee (see the checked call boundary design contract).
inline std::optional<CheckedForwardingCall> resolve_checked_forwarding_call(
    std::span<const std::optional<CheckedForwardingCall>> delegates, uint32_t function,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    std::pmr::vector<uint32_t> visited{scratch};
    std::optional<CheckedForwardingCall> result;
    while (visited.size() < 32) {
        if (function >= delegates.size() || !delegates[function] ||
            std::find(visited.begin(), visited.end(), function) != visited.end()) return std::nullopt;
        visited.push_back(function);
        const auto& next = *delegates[function];
        if (!result) {
            result.emplace(next.call, scratch);
            result->argument_parameters.assign(next.argument_parameters.begin(), next.argument_parameters.end());
        }
        else {
            std::pmr::vector<uint32_t> arguments{scratch};
            for (const auto parameter : next.argument_parameters) {
                if (parameter >= result->argument_parameters.size()) return std::nullopt;
                arguments.push_back(result->argument_parameters[parameter]);
            }
            result->call = next.call;
            result->argument_parameters.assign(arguments.begin(), arguments.end());
        }
        if (next.call.opcode == VJ_CPP_OPCODE_CALL_HOST) return result;
        if (next.call.opcode != VJ_CPP_OPCODE_CALL_DIRECT ||
            next.call.target_function >= delegates.size()) return std::nullopt;
        // A direct call to a body that is not itself a transparent delegate is
        // the terminal target. The current wrapper can be forwarded to it,
        // while that target keeps its own activation and effect boundaries.
        if (!delegates[next.call.target_function]) return result;
        function = next.call.target_function;
    }
    return std::nullopt;
}

// Declaration tables remain intact for first-class callable identity. Only
// proven direct callsites are rewritten, with exact argument evaluation/order
// already represented by caller SSA values. The caller retains its result type
// anchor and the host retains its original source and nominal-result metadata.
inline size_t fold_checked_forwarding_calls(std::span<CheckedFunctionTables> functions,
    const std::function<bool()>& cancelled = {},
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource(),
    std::span<std::uint8_t> rewritten_callers = {}) {
    // Forwarding is an admission-time rewrite, so it must have a bounded
    // memory cost even when the source contains a large number of aliases.
    // The limit is derived from the admitted artifact rather than from a
    // benchmark fixture.  A caller may duplicate an argument list once per
    // proven forwarding edge, but cannot grow without bound across repeated
    // admission passes.
    constexpr std::size_t kMaximumArgumentWords = 1u << 20;
    std::pmr::vector<std::optional<CheckedForwardingCall>> delegates{scratch};
    delegates.reserve(functions.size());
    for (const auto& function : functions) {
        if (cancelled && cancelled()) return 0;
        delegates.push_back(checked_forwarding_call(function, scratch));
    }
    std::pmr::vector<std::optional<CheckedForwardingCall>> plans{scratch};
    plans.reserve(functions.size());
    for (size_t index = 0; index < functions.size(); ++index) {
        if (cancelled && cancelled()) return 0;
        plans.push_back(resolve_checked_forwarding_call(delegates, static_cast<uint32_t>(index), scratch));
    }
    size_t changed = 0;
    for (std::size_t function_index = 0; function_index < functions.size(); ++function_index) {
        if (cancelled && cancelled()) return changed;
        auto& function = functions[function_index];
        const auto initial_argument_words = function.call_arguments.size();
        const auto growth_limit = std::min<std::size_t>(
            kMaximumArgumentWords,
            initial_argument_words > kMaximumArgumentWords / 2
                ? kMaximumArgumentWords
                : initial_argument_words * 2 + 1024);
        std::pmr::vector<uint32_t> targets(function.descriptor.value_count, UINT32_MAX, scratch);
        std::pmr::vector<std::uint32_t> instruction_blocks(function.instructions.size(), UINT32_MAX, scratch);
        for (const auto& block : function.blocks) {
            const auto end = static_cast<std::size_t>(block.first_instruction) + block.instruction_count;
            if (end > function.instructions.size()) continue;
            for (std::size_t index = block.first_instruction; index < end; ++index)
                instruction_blocks[index] = block.id;
        }
        for (const auto& instruction : function.instructions)
            if (instruction.opcode == VJ_CPP_OPCODE_FUNCTION_ID &&
                instruction.result < targets.size() &&
                instruction.immediate == instruction.target_function)
                targets[instruction.result] = instruction.target_function;
        for (std::size_t instruction_index = 0; instruction_index < function.instructions.size(); ++instruction_index) {
            auto& instruction = function.instructions[instruction_index];
            if (instruction.opcode != VJ_CPP_OPCODE_CALL_DIRECT || instruction.target_function >= plans.size() ||
                instruction.left >= targets.size() || targets[instruction.left] != instruction.target_function ||
                !plans[instruction.target_function]) continue;
            const auto call_begin = static_cast<std::size_t>(instruction.first_call_argument);
            const auto call_count = static_cast<std::size_t>(instruction.call_argument_count);
            if (call_begin > function.call_arguments.size() ||
                call_count > function.call_arguments.size() - call_begin)
                continue;
            const auto& plan = *plans[instruction.target_function];
            if (plan.argument_parameters.size() > UINT32_MAX - function.call_arguments.size() ||
                plan.argument_parameters.size() > growth_limit -
                    std::min(growth_limit, function.call_arguments.size()))
                continue;
            std::uint32_t target_identity = 0;
            if (plan.call.opcode == VJ_CPP_OPCODE_CALL_DIRECT) {
                if (plan.call.target_function >= functions.size() ||
                    functions[plan.call.target_function].descriptor.asynchronous) continue;
                const auto block = instruction_blocks[instruction_index];
                if (block == UINT32_MAX) continue;
                const auto found = std::find_if(function.instructions.begin(),
                    function.instructions.begin() + static_cast<std::ptrdiff_t>(instruction_index),
                    [&](const auto& candidate) {
                        const auto candidate_index = static_cast<std::size_t>(&candidate - function.instructions.data());
                        return instruction_blocks[candidate_index] == block &&
                            candidate.opcode == VJ_CPP_OPCODE_FUNCTION_ID &&
                            candidate.immediate == plan.call.target_function &&
                            candidate.target_function == plan.call.target_function;
                    });
                // A direct call must retain an authenticated FunctionId SSA
                // operand. Creating one here would require renumbering all
                // following values and phi/call references, so decline the
                // rewrite when the caller has no existing identity value.
                if (found == function.instructions.begin() + static_cast<std::ptrdiff_t>(instruction_index)) continue;
                target_identity = found->result;
            }
            std::pmr::vector<VjCppScalarCfgCallArgument> arguments{scratch};
            for (const auto parameter : plan.argument_parameters) {
                if (parameter >= call_count) { arguments.clear(); break; }
                arguments.push_back(function.call_arguments[call_begin + parameter]);
            }
            if (arguments.size() != plan.argument_parameters.size()) continue;
            auto replacement = plan.call;
            replacement.result = instruction.result;
            replacement.result_type = instruction.result_type;
            replacement.left = plan.call.opcode == VJ_CPP_OPCODE_CALL_DIRECT ? target_identity : 0;
            replacement.first_call_argument = static_cast<uint32_t>(function.call_arguments.size());
            replacement.call_argument_count = static_cast<uint32_t>(arguments.size());
            if (arguments.size() > growth_limit - function.call_arguments.size()) continue;
            function.call_arguments.insert(function.call_arguments.end(), arguments.begin(), arguments.end());
            instruction = replacement;
            if (function_index < rewritten_callers.size()) rewritten_callers[function_index] = 1;
            ++changed;
        }
    }
    return changed;
}

} // namespace vj::engine::cpp
#endif
