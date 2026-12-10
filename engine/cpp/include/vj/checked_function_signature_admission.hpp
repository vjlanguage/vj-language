#ifndef VJ_CHECKED_FUNCTION_SIGNATURE_ADMISSION_HPP
#define VJ_CHECKED_FUNCTION_SIGNATURE_ADMISSION_HPP

#include "vj/checked_type_graph.hpp"
#include "vj/checked_function_tables.hpp"
#include <memory_resource>

namespace vj::engine::cpp {

// Representation only; equal storage does not establish nominal type equality.
[[nodiscard]] inline std::optional<std::uint32_t> checked_type_storage(
    const CheckedTypeGraph& graph, std::uint32_t index) {
    const auto nodes = graph.nodes();
    if (index >= nodes.size()) return std::nullopt;
    const auto* node = &nodes[index];
    bool nullable = node->kind == IR_TYPE_NULLABLE;
    if (nullable) node = &nodes[node->children[0]];
    else if (node->kind == IR_TYPE_UNION && node->children.size() == 2) {
        const auto left = node->children[0], right = node->children[1];
        if (nodes[left].kind == IR_TYPE_NULL || nodes[right].kind == IR_TYPE_NULL) {
            nullable = true;
            node = &nodes[nodes[left].kind == IR_TYPE_NULL ? right : left];
        }
    }
    if (nullable) {
        switch (node->kind) {
        case IR_TYPE_I1: case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64:
        case IR_TYPE_STRING: case IR_TYPE_BYTES: case IR_TYPE_ARRAY: case IR_TYPE_STRUCT:
            return VJ_CPP_SCALAR_NULLABLE_HANDLE;
        case IR_TYPE_PTR:
            return checked_type_node_is_interface_nominal(*node)
                ? std::optional<std::uint32_t>{VJ_CPP_SCALAR_NULLABLE_HANDLE} : std::nullopt;
        default: return std::nullopt;
        }
    }
    switch (node->kind) {
    case IR_TYPE_VOID: return VJ_CPP_SCALAR_VOID;
    case IR_TYPE_NULL: return VJ_CPP_SCALAR_NULLABLE_HANDLE;
    case IR_TYPE_I1: return VJ_CPP_SCALAR_BOOL;
    case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64: return VJ_CPP_SCALAR_INT;
    case IR_TYPE_F32: case IR_TYPE_F64: return VJ_CPP_SCALAR_FLOAT;
    case IR_TYPE_STRING: return VJ_CPP_SCALAR_STRING;
    case IR_TYPE_FUNCTION: return VJ_CPP_SCALAR_FUNCTION;
    case IR_TYPE_TASK: return VJ_CPP_SCALAR_TASK;
    case IR_TYPE_BYTES: case IR_TYPE_ARRAY: case IR_TYPE_STRUCT: case IR_TYPE_ANY:
    case IR_TYPE_UNION: return VJ_CPP_SCALAR_HANDLE;
    case IR_TYPE_PTR:
        return checked_type_node_is_interface_nominal(*node)
            ? std::optional<std::uint32_t>{VJ_CPP_SCALAR_HANDLE} : std::nullopt;
    default: return std::nullopt;
    }
}

// Check owned callable catalogue metadata, before binding any runtime values.
// Identity words are graph-local canonical identities (representative + 1),
// not arbitrary node indices or serialized cached equivalence claims.
[[nodiscard]] inline bool validate_function_signatures(const CheckedTypeGraph& graph,
    std::span<const CheckedFunctionTables> functions,
    std::span<const std::uint32_t> signatures,
    std::span<const std::uint32_t> completions, std::string& error,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    error.clear();
    const auto reject = [&](const char* message) { error = message; return false; };
    if (functions.size() != signatures.size() || functions.size() != completions.size())
        return reject("checked callable catalogue metadata count mismatch");
    const auto nodes = graph.nodes();
    constexpr auto absent = std::numeric_limits<std::uint32_t>::max();
    std::pmr::vector<std::uint32_t> identity_nodes(nodes.size(), absent, scratch);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto identity = graph.identity(static_cast<std::uint32_t>(index));
        if (!identity || !*identity || *identity > nodes.size())
            return reject("checked callable catalogue has invalid type identities");
        identity_nodes[*identity - 1] = static_cast<std::uint32_t>(index);
    }
    const auto resolve = [&](std::uint32_t identity) -> const CheckedTypeNode* {
        if (!identity || identity > identity_nodes.size()) return nullptr;
        const auto node = identity_nodes[identity - 1];
        return node == absent ? nullptr : &nodes[node];
    };
    for (std::size_t index = 0; index < functions.size(); ++index) {
        const auto& function = functions[index];
        const auto* signature = resolve(signatures[index]);
        if (!signature || signature->kind != IR_TYPE_FUNCTION ||
            function.descriptor.asynchronous > 1 ||
            (signature->variadic && signature->children.size() < 2) ||
            (signature->variadic && (signature->children.back() >= nodes.size() ||
                nodes[signature->children.back()].kind != IR_TYPE_ANY)) ||
            signature->children.size() - 1 != function.parameters.size())
            return reject("checked callable signature shape or variadic rest contract is inconsistent");
        auto completion = signature->children[0];
        if (function.descriptor.asynchronous) {
            if (nodes[completion].kind != IR_TYPE_TASK)
                return reject("checked async signature lacks task result");
            completion = nodes[completion].children[0];
        }
        const auto expected_identity = graph.identity(completion);
        const auto completion_scalar = checked_type_storage(graph, completion);
        if (!resolve(completions[index]) || !expected_identity || *expected_identity != completions[index] ||
            !completion_scalar || *completion_scalar != function.descriptor.result_type)
            return reject("checked callable completion identity or storage type mismatch");
        for (std::size_t parameter = 0; parameter < function.parameters.size(); ++parameter) {
            const auto expected = checked_type_storage(graph, signature->children[parameter + 1]);
            if (!expected || *expected == VJ_CPP_SCALAR_VOID ||
                *expected != function.parameters[parameter].scalar_type)
                return reject("checked callable parameter storage type mismatch");
        }
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
