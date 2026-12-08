#ifndef VJ_CHECKED_VARIANT_PAYLOADS_HPP
#define VJ_CHECKED_VARIANT_PAYLOADS_HPP
#include "vj/checked_expression_cfg.hpp"
#include "vj/checked_source_type.hpp"
#include "vj/checked_type_graph.hpp"
#include <cstdint>
namespace vj::engine::cpp {
// Shared enum payload discovery for local-program and session-bound layouts.
template <typename LayoutFor>
std::optional<CheckedExpressionCfg::VariantPayloads> checked_variant_payloads(
    const std::unordered_map<const Type*, uint32_t>& type_ids,
    const CheckedTypeGraph& graph, LayoutFor&& layout_for, std::string& error) {
        CheckedExpressionCfg::VariantPayloads variant_payloads;
        for (const auto& [source, node] : type_ids) {
            const auto address = reinterpret_cast<std::uintptr_t>(source);
            if (!source || address < alignof(Type) || address % alignof(Type) != 0) {
                error = "direct source variant table contains an invalid semantic type pointer";
                return std::nullopt;
            }
            const auto normalized = resolve_checked_source_type(source);
            const auto* resolved = normalized ? normalized->type : nullptr;
            const auto& checked = graph.nodes()[node];
            if (!resolved || resolved->kind != TypeKind::TYPE_STRUCT || !resolved->as.structure.enum_declaration ||
                !checked.is_variant) continue;
            const auto& record = resolved->as.structure;
            const auto& enumeration = *record.enum_declaration;
            auto& payloads = variant_payloads[source];
            payloads.resize(enumeration.variant_count);
            for (size_t index = 0; index < enumeration.variant_count; ++index) {
                const auto& alternative = enumeration.variants[index];
                const auto count = alternative.is_struct_variant ? alternative.field_count : alternative.tuple_type_count;
                if (!count) continue;
                if (!record.checked_enum_constructors || index >= record.checked_enum_constructor_count) {
                    error = "direct source enum payload lacks its checked signature"; return std::nullopt;
                }
                const auto* signature = record.checked_enum_constructors[index];
                if (!signature || signature->kind != TypeKind::TYPE_FUNCTION || signature->as.function.param_count != count ||
                    !signature->as.function.param_types || index >= checked.children.size()) {
                    error = "direct source enum payload signature is inconsistent"; return std::nullopt;
                }
                auto& payload = payloads[index];
                payload.fields.assign(signature->as.function.param_types, signature->as.function.param_types + count);
                for (const auto* field_type : payload.fields) {
                    if (!field_type) {
                        error = "direct source enum payload has a missing checked field type";
                        return std::nullopt;
                    }
                    const auto field_address = reinterpret_cast<std::uintptr_t>(field_type);
                    if (field_address < alignof(Type) || field_address % alignof(Type) != 0) {
                        error = "direct source enum payload has an invalid checked field type";
                        return std::nullopt;
                    }
                    // Single-field variants do not need a synthetic record node,
                    // but nested enum payloads still need their own checked
                    // variant/layout entry for recursive pattern projection.
                    const auto field = resolve_checked_source_type(field_type);
                    if (field && field->type && field->type->kind == TypeKind::TYPE_STRUCT &&
                        field->type->as.structure.enum_declaration && !type_ids.contains(field_type) &&
                        !type_ids.contains(field->type)) {
                        error = "direct source enum payload type is outside the captured checked graph";
                        return std::nullopt;
                    }
                }
                if (alternative.is_struct_variant || count > 1) {
                    const auto child = checked.children[index];
                    const auto layout = layout_for(child);
                    if (!layout) { error = "direct source enum payload has no bound record layout"; return std::nullopt; }
                    payload.layout = *layout;
                    const auto identity = graph.identity(child);
                    if (!identity) { error = "direct source enum payload has no owned type root"; return std::nullopt; }
                    payload.type_root = *identity;
                    payload.names.clear();
                    payload.names.reserve(graph.nodes()[child].field_names.size());
                    for (const auto& name : graph.nodes()[child].field_names)
                        payload.names.emplace_back(name.data(), name.size());
                    if (payload.names.size() != count) {
                        error = "direct source enum payload field layout is incomplete"; return std::nullopt;
                    }
                }
            }
        }
        return variant_payloads;
}
} // namespace vj::engine::cpp
#endif
