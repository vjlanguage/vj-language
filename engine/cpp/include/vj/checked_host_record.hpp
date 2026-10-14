#ifndef VJ_CPP_CHECKED_HOST_RECORD_HPP
#define VJ_CPP_CHECKED_HOST_RECORD_HPP
#include "vj/session_aggregate_layouts.hpp"
#include "vj/ir_host_contract.hpp"
#include <array>
namespace vj::engine::cpp {
inline const IRType* checked_host_nominal_anchor(const IRModule& module,
    VJCompilerHostType identity, std::string& error) {
    const IRType* anchor = nullptr;
    bool found = false;
    if (module.compiler_host_nominals)
        for (std::size_t i = 0; i < module.compiler_host_nominal_count; ++i) {
            const auto& entry = module.compiler_host_nominals[i];
            if (entry.type_identity != static_cast<std::uint32_t>(identity)) continue;
            if (found) { error = "checked host nominal anchors are duplicated"; return nullptr; }
            found = true;
            anchor = entry.type;
        }
    if (!vj_ir_matches_host_type(module, anchor, identity)) {
        error = "checked host nominal declaration is absent or invalid";
        return nullptr;
    }
    return anchor;
}
template<std::size_t N>
bool checked_host_record_fields(const CheckedTypeNode& node,
    const std::array<std::string_view, N>& names, std::array<std::size_t, N>& indices) {
    if (node.children.size() != N || node.field_names.size() != N) return false;
    for (std::size_t i = 0; i < N; ++i) {
        const auto found = std::find(node.field_names.begin(), node.field_names.end(), names[i]);
        if (found == node.field_names.end() || std::count(node.field_names.begin(), node.field_names.end(), names[i]) != 1)
            return false;
        indices[i] = static_cast<std::size_t>(found - node.field_names.begin());
    }
    return true;
}
inline bool checked_host_record_provenance(const CheckedTypeNode& node, const IRType& anchor) {
    if (!anchor.name || !anchor.name_length || !anchor.defining_module_path ||
        !anchor.has_declaration_offset || anchor.kind != IR_TYPE_STRUCT) return false;
    return node.kind == IR_TYPE_STRUCT && node.name == std::string_view(anchor.name, anchor.name_length) &&
        node.defining_module == anchor.defining_module_path && node.has_declaration_offset &&
        node.declaration_offset == anchor.declaration_offset && node.nominal_arguments.empty();
}
template<std::size_t N>
struct CheckedHostRecordBinding {
    std::uint32_t node = 0, layout = 0;
    std::array<std::size_t, N> fields{};
    // The caller supplies the nominal node selected by its checked host contract.
    // Shape validation cannot establish that a user-defined record is a host type.
    static std::optional<CheckedHostRecordBinding> bind_node(std::uint32_t node_index,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, const std::array<std::string_view, N>& names,
        const std::array<IRTypeKind, N>& kinds, std::string& error) {
        if (!values.arena_id()) {
            error = "checked host record requires a live value owner"; return std::nullopt;
        }
        return bind_layout(node_index, graph, layouts.layout(node_index, values), names, kinds, error);
    }
    // Metadata only: the caller retains this binding privately until the enclosing
    // source transaction commits its layout lease. It grants no value-allocation
    // authority and still requires a compiler-authenticated nominal node.
    static std::optional<CheckedHostRecordBinding> bind_prepared_node(std::uint32_t node_index,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts,
        const std::array<std::string_view, N>& names,
        const std::array<IRTypeKind, N>& kinds, std::string& error) {
        error.clear();
        if (!owner.values().arena_id() || !layouts.belongs_to(graph, owner)) {
            error = "checked host record requires its exact prepared graph and layout owner";
            return std::nullopt;
        }
        return bind_layout(node_index, graph, layouts.layout(node_index), names, kinds, error);
    }
private:
    static std::optional<CheckedHostRecordBinding> bind_layout(std::uint32_t node_index,
        const CheckedTypeGraph& graph, std::optional<std::uint32_t> layout,
        const std::array<std::string_view, N>& names,
        const std::array<IRTypeKind, N>& kinds, std::string& error) {
        error.clear();
        const auto nodes = graph.nodes();
        if (node_index >= nodes.size()) {
            error = "checked host record requires a valid graph node and live owner"; return std::nullopt;
        }
        const auto& node = nodes[node_index];
        if (node.kind != IR_TYPE_STRUCT || node.is_variant || node.name.empty() ||
            node.defining_module.empty() || !node.has_declaration_offset || !node.nominal_arguments.empty()) {
            error = "checked host record requires concrete nominal record provenance"; return std::nullopt;
        }
        CheckedHostRecordBinding result; result.node = node_index;
        if (!layout || !checked_host_record_fields(node, names, result.fields)) {
            error = "checked host record has invalid fields or no layout"; return std::nullopt;
        }
        for (std::size_t field = 0; field < N; ++field) {
            const auto child = node.children[result.fields[field]];
            if (child >= nodes.size() || nodes[child].kind != kinds[field]) {
                error = "checked host record field type is invalid"; return std::nullopt;
            }
        }
        result.layout = *layout;
        return result;
    }
public:
    static std::optional<CheckedHostRecordBinding> bind(const IRType& anchor,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, const std::array<std::string_view, N>& names,
        const std::array<IRTypeKind, N>& kinds, std::string& error) {
        if (!anchor.name || !anchor.defining_module_path || !anchor.has_declaration_offset ||
            anchor.kind != IR_TYPE_STRUCT || !values.arena_id()) {
            error = "checked host record binding requires canonical provenance and a live owner";
            return std::nullopt;
        }
        std::optional<CheckedHostRecordBinding> result;
        const auto nodes = graph.nodes();
        for (std::uint32_t i = 0; i < nodes.size(); ++i) {
            if (!checked_host_record_provenance(nodes[i], anchor)) continue;
            auto candidate = bind_node(i, graph, layouts, values, names, kinds, error);
            if (!candidate || (result && result->layout != candidate->layout)) {
                if (candidate) error = "checked host record has conflicting layouts";
                return std::nullopt;
            }
            result = *candidate;
        }
        if (!result) error = "checked host record has no runtime layout";
        return result;
    }
};
}
#endif
