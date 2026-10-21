#pragma once

#include "vj/type.hpp"
#include <cstring>
#include <span>
#include <unordered_set>

namespace vj::semantic {

// Declaration binders are not substitution occurrences. A substituted signature
// retains this array until a separate concrete execution signature is published.
inline bool function_parameter_variables_valid(const TypeFunction& function) {
    if (!function.type_param_count) return !function.type_param_variables;
    if (!function.type_params || !function.type_param_variables ||
        function.type_param_count > (1u << 20)) return false;
    std::unordered_set<const Type*> variables;
    variables.reserve(function.type_param_count);
    for (std::size_t index = 0; index < function.type_param_count; ++index) {
        const auto* variable = function.type_param_variables[index];
        if (!variable || variable->kind != TypeKind::TYPE_VAR ||
            variable->as.var.origin != variable || !variables.insert(variable).second) return false;
    }
    return true;
}

// Source checking publishes once, before sharing the completed signature.
// Failed allocation or an attempted owner change cannot replace existing binders.
inline bool bind_function_parameter_variables(TypeContext& context, Type& signature,
                                              std::span<Type* const> variables) {
    if (!context.arena || signature.kind != TypeKind::TYPE_FUNCTION ||
        signature.as.function.type_param_count != variables.size()) return false;
    auto candidate = signature.as.function;
    candidate.type_param_variables = const_cast<Type**>(variables.data());
    if (!function_parameter_variables_valid(candidate)) return false;
    auto& function = signature.as.function;
    if (function.type_param_variables) {
        for (std::size_t index = 0; index < variables.size(); ++index)
            if (function.type_param_variables[index] != variables[index]) return false;
        return true;
    }
    if (variables.empty()) return true;
    auto** retained = static_cast<Type**>(arena_alloc(context.arena, variables.size_bytes()));
    if (!retained) return false;
    std::memcpy(retained, variables.data(), variables.size_bytes());
    function.type_param_variables = retained;
    return true;
}

} // namespace vj::semantic
