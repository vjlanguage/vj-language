#pragma once

#include "vj/checked_body_image.hpp"
#include <map>
#include <optional>

namespace vj::semantic::body_image {

// A declaration key belongs to the producer's admitted generation. It survives
// installation relocation; a consumer never recomputes it from a new pathname.
struct DeclarationRow final {
    Identity identity{};
    std::string module;
    Identity generation{};
    DeclarationRef enclosing;
    std::uint32_t kind = 0;
    std::uint64_t source_offset = 0, callable_offset = 0;
    TypeRef signature;
    std::uint32_t own_parameter_count = 0;
    std::vector<TypeRef> parameters;
    auto fields() { return std::tie(identity, module, generation, enclosing, kind, source_offset,
        callable_offset, signature, own_parameter_count, parameters); }
    auto fields() const { return std::tie(identity, module, generation, enclosing, kind, source_offset,
        callable_offset, signature, own_parameter_count, parameters); }
    bool operator==(const DeclarationRow&) const = default;
};

struct SymbolRow final {
    std::string name, link_name;
    std::uint32_t kind = 0, flags = 0, effects = 0, host_identity = 0, visibility = 0;
    std::uint32_t overload_index = 0;
    std::uint64_t enum_discriminant = 0, source_offset = 0;
    TypeRef type;
    DeclarationRef declaration, lexical_owner;
    auto fields() { return std::tie(name, link_name, kind, flags, effects, host_identity, visibility,
        overload_index, enum_discriminant, source_offset, type, declaration, lexical_owner); }
    auto fields() const { return std::tie(name, link_name, kind, flags, effects, host_identity, visibility,
        overload_index, enum_discriminant, source_offset, type, declaration, lexical_owner); }
    bool operator==(const SymbolRow&) const = default;
};

// TypeRef uses the ordinary semantic pack's one type table. Other references
// address this catalogue's immutable rows. Source pointer maps are not retained.
struct Catalogue final {
    Universe universe;
    std::string module;
    std::vector<DeclarationRow> declarations;
    std::vector<SymbolRow> symbols;
    std::vector<Image> bodies;
    auto fields() { return std::tie(universe, module, declarations, symbols, bodies); }
    auto fields() const { return std::tie(universe, module, declarations, symbols, bodies); }
    bool operator==(const Catalogue&) const = default;
};

// Compiler publication only: every reference has already been remapped into
// this builder's tables. An identity collision cannot silently select whichever
// dependency was encountered first. The final universe is frozen afterward.
inline std::optional<DeclarationRef> merge_declaration_row(Catalogue& catalogue,
    const DeclarationRow& row, std::map<Identity, DeclarationRef>& index, std::string& error) {
    if (index.size() != catalogue.declarations.size()) {
        error = "body catalogue declaration index mismatch"; return std::nullopt;
    }
    if (const auto same = index.find(row.identity); same != index.end()) {
        if (same->second.empty() || same->second.value > catalogue.declarations.size() ||
            catalogue.declarations[same->second.value-1] != row) {
            error = "body catalogue conflicting external declaration identity"; return std::nullopt;
        }
        return same->second;
    }
    if (catalogue.declarations.size() >= max_items) {
        error = "body catalogue declaration limit"; return std::nullopt;
    }
    const DeclarationRef result{static_cast<std::uint32_t>(catalogue.declarations.size()+1)};
    catalogue.declarations.push_back(row); index.emplace(row.identity, result); return result;
}
} // namespace vj::semantic::body_image
