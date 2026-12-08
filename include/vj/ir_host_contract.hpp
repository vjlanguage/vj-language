#ifndef VJ_IR_HOST_CONTRACT_HPP
#define VJ_IR_HOST_CONTRACT_HPP

#include "vj/compiler_host_contract.hpp"
#include "vj/ir.hpp"
#include <cstring>

struct IRBuilder;
namespace vj::ir {
bool publish_compiler_host_type(IRBuilder*, VJModuleLoader*, VJCompilerHostType);
}

// Canonical anchors are supplied by checked source publication, never inferred
// from the name of a runtime declaration or a filesystem suffix.
inline bool vj_ir_matches_host_type(const IRModule& module, const IRType* type,
                                   VJCompilerHostType identity) {
    const auto matches = [&](const auto& self, const IRType* actual,
                             VJCompilerHostType current) -> bool {
        const auto* node = vj_compiler_host_type_node(current);
        if (!actual || !node) return false;
        switch (node->kind) {
        case VJCompilerHostTypeKind::Any: return actual->kind == IR_TYPE_ANY;
        case VJCompilerHostTypeKind::Object: return actual->kind == IR_TYPE_ANY;
        case VJCompilerHostTypeKind::String: return actual->kind == IR_TYPE_STRING;
        case VJCompilerHostTypeKind::Bool: return actual->kind == IR_TYPE_I1;
        case VJCompilerHostTypeKind::Void: return actual->kind == IR_TYPE_VOID;
        case VJCompilerHostTypeKind::Int: return actual->kind == IR_TYPE_I64;
        case VJCompilerHostTypeKind::Float: return actual->kind == IR_TYPE_F64;
        case VJCompilerHostTypeKind::Bytes: return actual->kind == IR_TYPE_BYTES;
        case VJCompilerHostTypeKind::Array:
            return actual->kind == IR_TYPE_ARRAY && !actual->array.fixed_length &&
                self(self, actual->array.element_type, node->child);
        case VJCompilerHostTypeKind::Nullable:
            return actual->kind == IR_TYPE_NULLABLE && self(self, actual->nullable_inner, node->child);
        case VJCompilerHostTypeKind::Task:
            return actual->kind == IR_TYPE_TASK && self(self, actual->task_result, node->child);
        case VJCompilerHostTypeKind::Function:
            if (actual->kind != IR_TYPE_FUNCTION || actual->function.is_variadic ||
                actual->function.param_count != node->parameters.size() ||
                (actual->function.param_count && !actual->function.param_types) ||
                !self(self, actual->function.return_type, node->child)) return false;
            for (size_t index = 0; index < node->parameters.size(); ++index)
                if (!self(self, actual->function.param_types[index], node->parameters.begin()[index])) return false;
            return true;
        case VJCompilerHostTypeKind::Nominal:
        case VJCompilerHostTypeKind::Enum: {
            if (actual->kind != IR_TYPE_STRUCT || !module.compiler_host_nominals) return false;
            const IRType* expected = nullptr;
            bool found = false;
            for (size_t index = 0; index < module.compiler_host_nominal_count; ++index) {
                const auto& anchor = module.compiler_host_nominals[index];
                if (anchor.type_identity != static_cast<uint32_t>(current)) continue;
                if (found) return false;
                found = true;
                expected = anchor.type;
            }
            if (!expected || expected->kind != IR_TYPE_STRUCT || !expected->name ||
                !actual->name || !expected->defining_module_path || !actual->defining_module_path ||
                !expected->has_declaration_offset || !actual->has_declaration_offset ||
                expected->nominal_type_arg_count || actual->nominal_type_arg_count) return false;
            return expected->is_checked_variant == (node->kind == VJCompilerHostTypeKind::Enum) &&
                actual->is_checked_variant == expected->is_checked_variant &&
                expected->name_length == std::strlen(node->nominal_name) &&
                actual->name_length == expected->name_length &&
                std::memcmp(expected->name, node->nominal_name, expected->name_length) == 0 &&
                std::memcmp(actual->name, expected->name, expected->name_length) == 0 &&
                std::strcmp(actual->defining_module_path, expected->defining_module_path) == 0 &&
                actual->declaration_offset == expected->declaration_offset;
        }
        }
        return false;
    };
    return matches(matches, type, identity);
}
#endif
