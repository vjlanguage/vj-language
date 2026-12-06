#ifndef VJ_CPP_CHECKED_SOURCE_NOMINALS_HPP
#define VJ_CPP_CHECKED_SOURCE_NOMINALS_HPP

#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_type_graph.hpp"
#include <string_view>

namespace vj::engine::cpp {

// Admission consumes borrowed origins while checked source arenas are alive.
// No parser pointer becomes an executable type identity or owned graph edge.
inline bool authenticate_source_nominals(const vj::semantic::CheckedCompilationGraph& sources,
    const CheckedTypeGraph& graph, std::span<const SourceNominalOrigin> origins,
    std::string& error) {
    error.clear();
    const auto nodes = graph.nodes();
    if (origins.size() != nodes.size()) {
        error = "nominal admission requires complete source origins"; return false;
    }
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const auto& node = nodes[index];
        const auto& origin = origins[index];
        if (checked_type_node_is_interface_nominal(node)) {
            if (origin.declaration || origin.alternative != UINT32_MAX || origin.enum_declaration ||
                !node.has_declaration_offset ||
                (!sources.nominal_declaration_owner(node.defining_module, node.name,
                                                    node.declaration_offset) &&
                 !sources.has_external_nominal_declaration(node.defining_module, node.name,
                                                           node.declaration_offset))) {
                error = "interface type lacks an admitted canonical declaration owner: ";
                error.append(node.name.data(), node.name.size());
                error += " in ";
                error.append(node.defining_module.data(), node.defining_module.size());
                error += " at " + std::to_string(node.declaration_offset);
                return false;
            }
            continue;
        }
        if (node.kind != IR_TYPE_STRUCT) {
            if (origin.declaration || origin.alternative != UINT32_MAX || origin.enum_declaration) {
                error = "structural node has a nominal source owner"; return false;
            }
            continue;
        }
        const auto* owner = sources.declaration_owner(origin.declaration);
        bool external_owner = false;
        if (!owner && origin.declaration) {
            const auto* declaration = origin.declaration;
            const char* name = declaration->type == ASTDeclType::DECL_STRUCT
                ? declaration->as.struct_decl.name
                : declaration->type == ASTDeclType::DECL_ENUM
                    ? declaration->as.enum_decl.name : nullptr;
            const std::size_t length = declaration->type == ASTDeclType::DECL_STRUCT
                ? declaration->as.struct_decl.name_length
                : declaration->type == ASTDeclType::DECL_ENUM
                    ? declaration->as.enum_decl.name_length : 0;
            if (name && length)
                owner = sources.nominal_declaration_owner(
                    node.defining_module, std::string_view(name, length),
                    node.declaration_offset);
            if (!owner && name && length)
                external_owner = sources.has_external_nominal_declaration(
                    node.defining_module, std::string_view(name, length),
                    node.declaration_offset);
        }
        // Hydrated interface types can legitimately omit the borrowed AST
        // declaration pointer. Their checked graph still carries the
        // authenticated nominal identity, so resolve external ownership from
        // that persisted identity directly.
        if (!owner && !external_owner)
            external_owner = sources.has_external_nominal_declaration(
                node.defining_module, node.name, node.declaration_offset);
        if ((!owner && !external_owner) || (owner && (!owner->source_path || node.defining_module != owner->source_path)) ||
            !node.has_declaration_offset) {
            error = "nominal type lacks an admitted canonical declaration owner: ";
            error.append(node.name.data(), node.name.size());
            error += " in ";
            error.append(node.defining_module.data(), node.defining_module.size());
            error += " at " + std::to_string(node.declaration_offset);
            return false;
        }
        // An authenticated packed nominal has already been checked by its
        // persisted module/name/offset identity. Its borrowed AST pointer may
        // be absent or belong to the producer arena, so never dereference it
        // in the consumer admission lane.
        if (external_owner) continue;
        const auto& declaration = *origin.declaration;
        const char* name = nullptr;
        std::size_t length = 0, offset = declaration.location.offset;
        std::string payload_name;
        if (declaration.type == ASTDeclType::DECL_STRUCT && origin.alternative == UINT32_MAX) {
            if (node.is_variant || origin.enum_declaration) {
                error = "record owner cannot authenticate an enum"; return false;
            }
            name = declaration.as.struct_decl.name;
            length = declaration.as.struct_decl.name_length;
        } else if (declaration.type == ASTDeclType::DECL_ENUM) {
            const auto& enumeration = declaration.as.enum_decl;
            if (origin.enum_declaration != &enumeration) {
                error = "enum metadata lacks its canonical declaration owner"; return false;
            }
            name = enumeration.name; length = enumeration.name_length;
            if (origin.alternative == UINT32_MAX) {
                if (!node.is_variant) { error = "enum owner cannot authenticate a record"; return false; }
            } else {
                if (node.is_variant || origin.alternative >= enumeration.variant_count ||
                    !enumeration.variants) {
                    error = "enum payload has no admitted alternative"; return false;
                }
                const auto& alternative = enumeration.variants[origin.alternative];
                if (!name || !length || !alternative.name || !alternative.name_length ||
                    !alternative.has_data ||
                    (!alternative.is_struct_variant && alternative.tuple_type_count < 2) ||
                    (alternative.is_struct_variant && !alternative.field_count)) {
                    error = "enum alternative has no synthetic aggregate payload"; return false;
                }
                payload_name = std::string(name, length) + "::" +
                    std::string(alternative.name, alternative.name_length);
                name = payload_name.data(); length = payload_name.size();
                offset = alternative.location.offset;
            }
        } else {
            error = "nominal source owner has an invalid declaration kind"; return false;
        }
        if (!name || !length || node.name != std::string_view(name, length) ||
            node.declaration_offset != offset) {
            error = "nominal metadata differs from its canonical declaration"; return false;
        }
    }
    return true;
}
}
#endif
