#pragma once

#include "vj/symbol_table.hpp"

namespace vj::semantic {

void symbol_set_enum_decl(Symbol* symbol, ASTEnumDecl* declaration);
ASTEnumDecl* symbol_enum_decl(const Symbol* symbol);

}  // namespace vj::semantic
