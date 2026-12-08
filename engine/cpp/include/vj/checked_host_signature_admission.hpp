#ifndef VJ_CHECKED_HOST_SIGNATURE_ADMISSION_HPP
#define VJ_CHECKED_HOST_SIGNATURE_ADMISSION_HPP

#include "vj/checked_type_graph.hpp"
#include "vj/compiler_host_contract.hpp"

namespace vj::engine::cpp {

// Structural host-type matching. Nominal equality uses caller-authenticated anchors.
template<class NominalMap>
[[nodiscard]] inline bool checked_graph_matches_host_type(const CheckedTypeGraph& graph,
    std::uint32_t index, VJCompilerHostType identity,
    const NominalMap& nominal_anchors) {
    const auto nodes = graph.nodes();
    const auto matches = [&](const auto& self, std::uint32_t index, VJCompilerHostType identity) -> bool {
        const auto* expected = vj_compiler_host_type_node(identity);
        if (!expected || index >= nodes.size()) return false;
        const auto& node = nodes[index];
        switch (expected->kind) {
        case VJCompilerHostTypeKind::String: return node.kind == IR_TYPE_STRING;
        case VJCompilerHostTypeKind::Bool: return node.kind == IR_TYPE_I1;
        case VJCompilerHostTypeKind::Void: return node.kind == IR_TYPE_VOID;
        case VJCompilerHostTypeKind::Int: return node.kind == IR_TYPE_I64;
        case VJCompilerHostTypeKind::Float: return node.kind == IR_TYPE_F64;
        case VJCompilerHostTypeKind::Bytes: return node.kind == IR_TYPE_BYTES;
        case VJCompilerHostTypeKind::Any: return node.kind == IR_TYPE_ANY;
        case VJCompilerHostTypeKind::Object: return node.kind == IR_TYPE_ANY;
        case VJCompilerHostTypeKind::Nominal: case VJCompilerHostTypeKind::Enum: {
            const auto found = nominal_anchors.find(static_cast<std::uint32_t>(identity));
            if (found != nominal_anchors.end() && graph.equivalent(index, found->second)) return true;
            // A linked package can retain a second package-local node for the
            // same authenticated host nominal. The identity key proves that
            // it is the same declaration; validate its stable contract shape
            // rather than requiring package-local graph representatives to
            // be pointer-identical.
            if (found != nominal_anchors.end() && found->second < nodes.size()) {
                const auto& anchor = nodes[found->second];
                if (anchor.kind != IR_TYPE_STRUCT || anchor.is_variant !=
                        (expected->kind == VJCompilerHostTypeKind::Enum) ||
                    !expected->nominal_name || anchor.name != expected->nominal_name)
                    return false;
            }
            // A promoted source interface may carry an equivalent nominal
            // declaration whose graph node was captured from a different
            // semantic arena. The authenticated contract name and variant
            // shape remain stable across that promotion.
            if (node.kind != IR_TYPE_STRUCT || node.is_variant !=
                    (expected->kind == VJCompilerHostTypeKind::Enum) ||
                !expected->nominal_name || node.name != expected->nominal_name)
                return false;
            return true;
        }
        case VJCompilerHostTypeKind::Nullable:
            if (node.kind == IR_TYPE_NULLABLE) return self(self, node.children[0], expected->child);
            if (node.kind == IR_TYPE_UNION && node.children.size() == 2) {
                const auto left = node.children[0], right = node.children[1];
                if (nodes[left].kind == IR_TYPE_NULL) return self(self, right, expected->child);
                if (nodes[right].kind == IR_TYPE_NULL) return self(self, left, expected->child);
            }
            return false;
        case VJCompilerHostTypeKind::Array:
            return node.kind == IR_TYPE_ARRAY && !node.array_fixed_length &&
                self(self, node.children[0], expected->child);
        case VJCompilerHostTypeKind::Task:
            return node.kind == IR_TYPE_TASK && self(self, node.children[0], expected->child);
        case VJCompilerHostTypeKind::Function:
            if (node.kind != IR_TYPE_FUNCTION || node.variadic ||
                node.children.size() != expected->parameters.size() + 1 ||
                !self(self, node.children[0], expected->child)) return false;
            for (std::size_t parameter = 0; parameter < expected->parameters.size(); ++parameter)
                if (!self(self, node.children[parameter + 1], expected->parameters.begin()[parameter])) return false;
            return true;
        }
        return false;
    };
    return matches(matches, index, identity);
}

// Nominal anchors must come from an authenticated compiler/stdlib owner.
// This checks metadata against those anchors; it does not authenticate them.
// Maps hold host ABI IDs -> graph node indices, not canonical identity words.
template<class SignatureMap, class NominalMap>
[[nodiscard]] inline bool validate_host_signature_metadata(const CheckedTypeGraph& graph,
    const SignatureMap& signatures, const NominalMap& nominal_anchors,
    std::string& error) {
    error.clear();
    const auto nodes = graph.nodes();
    const auto reject = [&](const char* message) { error = message; return false; };
    for (const auto& [identity, index] : nominal_anchors) {
        const auto* expected = vj_compiler_host_type_node(static_cast<VJCompilerHostType>(identity));
        if (!expected || index >= nodes.size() || nodes[index].kind != IR_TYPE_STRUCT ||
            (expected->kind != VJCompilerHostTypeKind::Nominal && expected->kind != VJCompilerHostTypeKind::Enum) ||
            nodes[index].is_variant != (expected->kind == VJCompilerHostTypeKind::Enum))
            return reject("checked host nominal anchor has invalid identity or shape");
    }
    for (const auto& [identity, index] : signatures) {
        const auto* contract = vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(identity));
        if (!contract || index >= nodes.size()) return reject("checked host signature identity is unknown or unbounded");
        const auto& signature = nodes[index];
        if (signature.kind != IR_TYPE_FUNCTION || signature.variadic ||
            signature.children.size() != contract->parameters.size() + 1 ||
            !checked_graph_matches_host_type(graph, signature.children[0], contract->result, nominal_anchors))
            return reject(("checked host result signature differs from compiler contract: " + std::to_string(identity)).c_str());
        for (std::size_t parameter = 0; parameter < contract->parameters.size(); ++parameter)
            if (!checked_graph_matches_host_type(graph, signature.children[parameter + 1], contract->parameters.begin()[parameter], nominal_anchors)) {
                error = "checked host parameter signature differs from compiler contract: " +
                    std::to_string(identity) + "/" + std::to_string(parameter);
                return false;
            }
        for (const auto required : contract->required_nominals)
            if (!nominal_anchors.contains(static_cast<std::uint32_t>(required)))
                return reject("checked host signature lacks a required nominal anchor");
    }
    return true;
}
} // namespace vj::engine::cpp
#endif
