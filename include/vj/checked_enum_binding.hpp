#pragma once

#include "vj/symbol_table.hpp"
#include "vj/type.hpp"
#include <string>

// Restore links only from the admitted nominal type and its ordered constructor
// signatures. No enum declaration or variant syntax is synthesized here.
inline bool bind_checked_enum_symbol(Symbol& symbol, std::string& error) {
    if (symbol.kind != SYMBOL_ENUM_MEMBER) return true;
    const auto fail = [&](const char* message) { error = message; return false; };
    const Type* owner = type_resolve(symbol.type);
    if (owner && owner->kind == TypeKind::TYPE_FUNCTION) owner = type_resolve(owner->as.function.return_type);
    if (!owner || owner->kind != TypeKind::TYPE_STRUCT || !owner->as.structure.enum_declaration)
        return fail("checked enum symbol lacks its admitted nominal declaration");
    const auto& type = owner->as.structure;
    const auto* declaration = type.enum_declaration;
    if (!declaration->name || !declaration->variants ||
        type.checked_enum_constructor_count != declaration->variant_count ||
        !type.checked_enum_constructors || symbol.enum_discriminant >= declaration->variant_count)
        return fail("checked enum symbol lacks its admitted constructor index");
    const auto& variant = declaration->variants[symbol.enum_discriminant];
    if (!variant.name || !type_equal(symbol.type, type.checked_enum_constructors[symbol.enum_discriminant]))
        return fail("checked enum symbol constructor signature mismatch");
    const std::string expected = std::string(declaration->name, declaration->name_length) + "::" +
        std::string(variant.name, variant.name_length);
    const auto* name = symbol.link_name && symbol.link_name[0] ? symbol.link_name : symbol.name;
    if (!name || expected != name) return fail("checked enum symbol constructor name/index mismatch");
    symbol.enum_decl = const_cast<ASTEnumDecl*>(declaration);
    symbol.enum_variant = const_cast<ASTEnumVariant*>(&variant);
    return true;
}
