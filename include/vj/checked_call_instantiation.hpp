#pragma once

#include "vj/ast.hpp"
#include "vj/type.hpp"
#include <unordered_set>
#include <vector>

// Immutable after semantic publication. Arrays are owned; type and callee
// identities borrow the retained checked generation, never the AST call arrays.
struct CheckedCallInstantiation final {
    struct ReceiverArgument final {
        const Type* parameter = nullptr;
        const Type* value = nullptr;
    };
    const ASTExpr* callee = nullptr;
    std::vector<const Type*> own_arguments;
    std::vector<ReceiverArgument> receiver_arguments;
    bool published = false;

    [[nodiscard]] bool valid() const {
        if (!published || own_arguments.size() > (1U << 20) ||
            receiver_arguments.size() > (1U << 20)) return false;
        for (const auto* argument : own_arguments) if (!argument) return false;
        std::unordered_set<const Type*> keys;
        for (const auto& argument : receiver_arguments)
            if (!argument.parameter || !argument.value ||
                argument.parameter->kind != TypeKind::TYPE_VAR ||
                argument.parameter->as.var.origin != argument.parameter ||
                !keys.insert(argument.parameter).second) return false;
        return true;
    }

    // Only semantic checking may read AST call payloads to publish this product.
    static CheckedCallInstantiation publish(const ASTCallExpr& call, bool retain_callee) {
        CheckedCallInstantiation result;
        if (!call.callee || call.checked_generic_argument_count > (1U << 20) ||
            (call.checked_generic_argument_count && !call.checked_generic_arguments)) return result;
        result.callee = retain_callee ? call.callee : nullptr;
        for (std::size_t index = 0; index < call.checked_generic_argument_count; ++index)
            result.own_arguments.push_back(call.checked_generic_arguments[index]);
        if (const auto* receiver = call.checked_receiver_substitution) {
            if (receiver->count > (1U << 20) ||
                (receiver->count && (!receiver->parameter_variables || !receiver->param_types))) return {};
            for (std::size_t index = 0; index < receiver->count; ++index)
                result.receiver_arguments.push_back({receiver->parameter_variables[index], receiver->param_types[index]});
        }
        result.published = true;
        if (!result.valid()) return {};
        return result;
    }
};
