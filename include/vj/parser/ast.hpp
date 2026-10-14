#ifndef VJ_PARSER_AST_HPP
#define VJ_PARSER_AST_HPP

#include "vj/ast.hpp"

#include <cstddef>
#include <cstring>

namespace vj::parser::ast {

using ExprNode = ASTExpr;
using StmtNode = ASTStmt;
using DeclNode = ASTDecl;
using ProgramNode = ASTProgram;
using TypeExprNode = ASTTypeExpr;

// Arena-backed typed allocation helper that preserves the project's
// existing allocation model while improving C++ call-site type safety.
template <typename T>
inline T* arena_alloc_t(Arena* arena) {
    T* node = static_cast<T*>(arena_alloc(arena, sizeof(T)));
    if (node) {
        std::memset(node, 0, sizeof(T));
    }
    return node;
}

}  // namespace vj::parser::ast

#endif  // VJ_PARSER_AST_HPP
