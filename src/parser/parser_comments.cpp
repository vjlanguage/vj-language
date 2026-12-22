/**
 * @file parser_comments.cpp
 * @brief Comment trivia collection — C++20 compilation
 *
 * Migration of src/parser/parser_comments.c (394 LOC).
 * Strategy: recompile as C++20 with minimal changes (same logic, same ABI).
 *
 * C++20 changes vs parser_comments.c:
 *  - Explicit void* casts added (required in C++)
 *  - NULL → nullptr
 *  - #if 0 debug block retained as-is
 */

#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/parser/parser_comments_impl.hpp"
#include "vj/ast.hpp"
#include "vj/module.hpp"
#include "vj/lexer/lexer.hpp"


#include <cctype>
#include <cstdio>
#include <cstring>
#include <vector>
namespace vj::parser {


// ============================================================================
// CommentTrivia init
// ============================================================================

void comment_trivia_init_impl(CommentTrivia* trivia) {
    trivia->leading = nullptr;
    trivia->leading_count = 0;
    trivia->trailing = nullptr;
    trivia->trailing_count = 0;
}

void ast_collect_module_comments_impl(CommentTrivia* comments, const char* source, Arena* arena) {
    if (!comments) return;
    comment_trivia_init_impl(comments);
    if (!source || !arena) return;

    std::vector<Comment> collected;
    const char* cursor = source;
    size_t line = 1;
    while (*cursor) {
        if (std::isspace(static_cast<unsigned char>(*cursor))) {
            if (*cursor == '\n') ++line;
            ++cursor;
            continue;
        }
        const bool line_doc = cursor[0] == '/' && cursor[1] == '/' && cursor[2] == '!';
        const bool block_doc = cursor[0] == '/' && cursor[1] == '*' && cursor[2] == '!';
        const bool line_comment = cursor[0] == '/' && cursor[1] == '/';
        const bool block_comment = cursor[0] == '/' && cursor[1] == '*';
        if (!line_comment && !block_comment) break;
        const char* start = cursor;
        const size_t start_line = line;
        if (line_comment) {
            cursor += 2;
            while (*cursor && *cursor != '\n') ++cursor;
        } else {
            cursor += 2;
            while (*cursor && (cursor[0] != '*' || cursor[1] != '/')) {
                if (*cursor == '\n') ++line;
                ++cursor;
            }
            if (*cursor) cursor += 2;
        }
        if (line_doc || block_doc) {
            collected.push_back({start, static_cast<size_t>(cursor - start), line_doc,
                                 static_cast<int>(start_line)});
        }
    }
    if (collected.empty()) return;
    Comment* output = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * collected.size()));
    if (!output) return;
    std::memcpy(output, collected.data(), sizeof(Comment) * collected.size());
    comments->leading = output;
    comments->leading_count = collected.size();
}

// ============================================================================
// Internal types
// ============================================================================

struct SourceComment {
    char* text;
    size_t length;
    size_t line;
    bool is_line_comment;
    bool is_inline;
};

struct CommentList {
    SourceComment* comments;
    size_t count;
    size_t capacity;
};

static void comment_list_add(CommentList* list, const char* text, size_t length, size_t line,
                             bool is_line_comment, bool is_inline, Arena* arena) {
    if (list->count >= list->capacity) {
        size_t const new_cap = list->capacity == 0 ? 8 : list->capacity * 2;
        auto* new_comments =
            static_cast<SourceComment*>(arena_alloc(arena, sizeof(SourceComment) * new_cap));
        if (list->comments) {
            std::memcpy(new_comments, list->comments, sizeof(SourceComment) * list->count);
        }
        list->comments = new_comments;
        list->capacity = new_cap;
    }

    auto* text_copy = static_cast<char*>(arena_alloc(arena, length + 1));
    std::memcpy(text_copy, text, length);
    text_copy[length] = '\0';

    list->comments[list->count] = {
        text_copy, length, line, is_line_comment, is_inline,
    };
    list->count++;
}

// ============================================================================
// Comment scanner
// ============================================================================

static CommentList scan_all_comments(const char* source, Arena* arena) {
    CommentList list = {nullptr, 0, 0};

    const char* p = source;
    size_t line = 1;
    bool at_line_start = true;

    using lexer::TokenType;
    lexer::Lexer tokens(source);
    auto token = tokens.next_token();

    while (*p) {
        while (token.type != TokenType::EOF_ && token.offset < static_cast<size_t>(p - source)) {
            token = token.type == TokenType::INTERP_END ? tokens.continue_string()
                                                        : tokens.next_token();
        }
        if (token.offset == static_cast<size_t>(p - source) &&
            (token.type == TokenType::STRING || token.type == TokenType::STRING_PART ||
             token.type == TokenType::CHAR)) {
            for (char character : token.value) {
                if (character == '\n') ++line;
            }
            p += token.value.size();
            at_line_start = false;
            continue;
        }

        if (*p == '\n') {
            line++;
            at_line_start = true;
            p++;
            continue;
        }
        if (std::isspace(static_cast<unsigned char>(*p))) {
            p++;
            continue;
        }

        // Line comment
        if (p[0] == '/' && p[1] == '/') {
            const char* start = p;
            p += 2;
            while (*p && *p != '\n') {
                p++;
            }
            comment_list_add(&list, start, static_cast<size_t>(p - start), line, true,
                             !at_line_start, arena);
            continue;
        }

        // Block comment
        if (p[0] == '/' && p[1] == '*') {
            const char* start = p;
            size_t const start_line = line;
            p += 2;
            while (*p && (p[0] != '*' || p[1] != '/')) {
                if (*p == '\n') {
                    line++;
                }
                p++;
            }
            if (*p) {
                p += 2;
            }
            comment_list_add(&list, start, static_cast<size_t>(p - start), start_line, false,
                             !at_line_start, arena);
            continue;
        }

        at_line_start = false;
        p++;
    }

    return list;
}

// ============================================================================
// Forward declarations
// ============================================================================

static void attach_comments_to_stmt(ASTStmt* stmt, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena);
static void attach_comments_to_decl(ASTDecl* decl, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena);
static void attach_comments_to_expr(ASTExpr* expr, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena);

static void attach_comments_to_line_target(size_t target_line, CommentTrivia* comments,
                                           CommentList* all_comments, size_t* comment_idx,
                                           Arena* arena) {
    if (!comments || target_line == 0) {
        return;
    }
    comment_trivia_init_impl(comments);

    size_t const leading_start = *comment_idx;
    while (*comment_idx < all_comments->count) {
        SourceComment const* c = &all_comments->comments[*comment_idx];
        if (c->line >= target_line) {
            break;
        }
        if (c->is_inline) {
            break;
        }
        (*comment_idx)++;
    }
    size_t const leading_count = *comment_idx - leading_start;
    if (leading_count > 0) {
        Comment* leading =
            static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * leading_count));
        if (leading) {
            comments->leading = leading;
            comments->leading_count = leading_count;
            for (size_t j = 0; j < leading_count; j++) {
                SourceComment const* sc = &all_comments->comments[leading_start + j];
                comments->leading[j] = {sc->text, sc->length, sc->is_line_comment,
                                        static_cast<int>(sc->line)};
            }
        }
    }

    if (*comment_idx < all_comments->count &&
        all_comments->comments[*comment_idx].line == target_line &&
        all_comments->comments[*comment_idx].is_inline) {
        SourceComment const* sc = &all_comments->comments[*comment_idx];
        Comment* trailing = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment)));
        if (trailing) {
            comments->trailing = trailing;
            comments->trailing[0] = {sc->text, sc->length, sc->is_line_comment,
                                     static_cast<int>(sc->line)};
            comments->trailing_count = 1;
            (*comment_idx)++;
        }
    }
}

// ============================================================================
// Attach to statement
// ============================================================================

static void attach_comments_to_stmt(ASTStmt* stmt, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena) {
    if (!stmt) {
        return;
    }

    size_t const stmt_line = stmt->location.line;
    comment_trivia_init_impl(&stmt->comments);

    bool const is_block = (stmt->type == STMT_BLOCK);

    // Collect leading comments
    size_t const leading_start = *comment_idx;
    if (!is_block) {
        while (*comment_idx < all_comments->count) {
            SourceComment const* c = &all_comments->comments[*comment_idx];
            if (c->line >= stmt_line) {
                break;
            }
            if (c->is_inline) {
                break;
            }
            (*comment_idx)++;
        }
    }

    size_t const leading_count = *comment_idx - leading_start;
    if (leading_count > 0) {
        stmt->comments.leading =
            static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * leading_count));
        stmt->comments.leading_count = leading_count;

        for (size_t i = 0; i < leading_count; i++) {
            SourceComment const* sc = &all_comments->comments[leading_start + i];
            stmt->comments.leading[i] = {sc->text, sc->length, sc->is_line_comment,
                                         static_cast<int>(sc->line)};
        }
    }

    // Process nested statements
    bool is_container = false;
    switch (stmt->type) {
        case STMT_BLOCK:
            is_container = true;
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                attach_comments_to_stmt(stmt->as.block.statements[i], all_comments, comment_idx,
                                        arena);
            }
            if (stmt->as.block.end_line > 0) {
                size_t const inner_start = *comment_idx;
                while (*comment_idx < all_comments->count) {
                    if (all_comments->comments[*comment_idx].line >= stmt->as.block.end_line) {
                        break;
                    }
                    (*comment_idx)++;
                }
                size_t const inner_count = *comment_idx - inner_start;
                if (inner_count > 0) {
                    stmt->as.block.inner_comments =
                        static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * inner_count));
                    stmt->as.block.inner_comment_count = inner_count;
                    for (size_t i = 0; i < inner_count; i++) {
                        SourceComment const* sc = &all_comments->comments[inner_start + i];
                        stmt->as.block.inner_comments[i] = {
                            sc->text, sc->length, sc->is_line_comment, static_cast<int>(sc->line)};
                    }
                }
            }
            break;
        case STMT_IF:
            is_container = true;
            attach_comments_to_stmt(stmt->as.if_stmt.then_branch, all_comments, comment_idx, arena);
            attach_comments_to_stmt(stmt->as.if_stmt.else_branch, all_comments, comment_idx, arena);
            break;
        case STMT_WHILE:
            is_container = true;
            attach_comments_to_stmt(stmt->as.while_stmt.body, all_comments, comment_idx, arena);
            break;
        case STMT_FOR:
            is_container = true;
            attach_comments_to_stmt(stmt->as.for_stmt.body, all_comments, comment_idx, arena);
            break;
        case STMT_FOR_IN:
            is_container = true;
            attach_comments_to_stmt(stmt->as.for_in.body, all_comments, comment_idx, arena);
            break;
        case STMT_EXPRESSION:
            attach_comments_to_expr(stmt->as.expression.expr, all_comments, comment_idx, arena);
            break;
        case STMT_RETURN:
            attach_comments_to_expr(stmt->as.return_stmt.value, all_comments, comment_idx, arena);
            break;
        default:
            break;
    }

    // Trailing inline comment
    if (!is_container && *comment_idx < all_comments->count &&
        all_comments->comments[*comment_idx].line == stmt_line &&
        all_comments->comments[*comment_idx].is_inline) {
        SourceComment const* sc = &all_comments->comments[*comment_idx];
        stmt->comments.trailing = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment)));
        stmt->comments.trailing[0] = {sc->text, sc->length, sc->is_line_comment,
                                      static_cast<int>(sc->line)};
        stmt->comments.trailing_count = 1;
        (*comment_idx)++;

        // Mirror trailing comment onto inner declaration if STMT_DECL
        if (stmt->type == STMT_DECL && stmt->as.decl_stmt.decl) {
            ASTDecl* decl = stmt->as.decl_stmt.decl;
            decl->comments.trailing = stmt->comments.trailing;
            decl->comments.trailing_count = stmt->comments.trailing_count;
        }
    }
}

// ============================================================================
// Attach to declaration
// ============================================================================

static void attach_comments_to_struct_decl(ASTDecl* decl, CommentList* all_comments,
                                            size_t* comment_idx, Arena* arena) {
    for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
        ASTStructFieldDecl* field = &decl->as.struct_decl.fields[i];
        attach_comments_to_line_target(field->location.line, &field->comments, all_comments,
                                       comment_idx, arena);
    }

    for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
        attach_comments_to_decl(decl->as.struct_decl.methods[i], all_comments, comment_idx, arena);
    }

    if (decl->as.struct_decl.body_end_line == 0) {
        return;
    }

    size_t const inner_start = *comment_idx;
    while (*comment_idx < all_comments->count &&
           all_comments->comments[*comment_idx].line < decl->as.struct_decl.body_end_line) {
        (*comment_idx)++;
    }
    size_t const inner_count = *comment_idx - inner_start;
    if (inner_count == 0) {
        return;
    }

    decl->as.struct_decl.inner_comments =
        static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * inner_count));
    decl->as.struct_decl.inner_comment_count = inner_count;
    for (size_t i = 0; i < inner_count; i++) {
        SourceComment const* sc = &all_comments->comments[inner_start + i];
        decl->as.struct_decl.inner_comments[i] = {
            sc->text, sc->length, sc->is_line_comment, static_cast<int>(sc->line)};
    }
}

static void attach_comments_to_decl(ASTDecl* decl, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena) {
    if (!decl) {
        return;
    }

    size_t const decl_line = decl->location.line;
    comment_trivia_init_impl(&decl->comments);

    // Collect leading comments
    size_t const leading_start = *comment_idx;
    while (*comment_idx < all_comments->count) {
        SourceComment const* c = &all_comments->comments[*comment_idx];
        if (c->line >= decl_line) {
            break;
        }
        if (c->is_inline) {
            break;
        }
        (*comment_idx)++;
    }

    size_t const leading_count = *comment_idx - leading_start;
    if (leading_count > 0) {
        decl->comments.leading =
            static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * leading_count));
        decl->comments.leading_count = leading_count;

        for (size_t i = 0; i < leading_count; i++) {
            SourceComment const* sc = &all_comments->comments[leading_start + i];
            decl->comments.leading[i] = {sc->text, sc->length, sc->is_line_comment,
                                         static_cast<int>(sc->line)};
        }
    }

    // Trailing inline comment
    if (*comment_idx < all_comments->count &&
        all_comments->comments[*comment_idx].line == decl_line &&
        all_comments->comments[*comment_idx].is_inline) {
        SourceComment const* sc = &all_comments->comments[*comment_idx];
        decl->comments.trailing = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment)));
        decl->comments.trailing[0] = {sc->text, sc->length, sc->is_line_comment,
                                      static_cast<int>(sc->line)};
        decl->comments.trailing_count = 1;
        (*comment_idx)++;
    }

    // Recurse into function body
    if (decl->type == DECL_FUNCTION && decl->as.func.body) {
        attach_comments_to_stmt(decl->as.func.body, all_comments, comment_idx, arena);
    }

    if (decl->type == DECL_STRUCT) {
        attach_comments_to_struct_decl(decl, all_comments, comment_idx, arena);
    }

    if (decl->type == DECL_ENUM) {
        for (size_t i = 0; i < decl->as.enum_decl.variant_count; i++) {
            ASTEnumVariant* variant = &decl->as.enum_decl.variants[i];
            attach_comments_to_line_target(variant->location.line, &variant->comments, all_comments,
                                           comment_idx, arena);
            for (size_t j = 0; j < variant->field_count; j++) {
                ASTStructFieldDecl* field = &variant->fields[j];
                attach_comments_to_line_target(field->location.line, &field->comments, all_comments,
                                               comment_idx, arena);
            }
        }
    }

    if (decl->type == DECL_INTERFACE) {
        for (size_t i = 0; i < decl->as.interface_decl.method_count; i++) {
            ASTInterfaceMethod* method = &decl->as.interface_decl.methods[i];
            attach_comments_to_line_target(method->location.line, &method->comments, all_comments,
                                           comment_idx, arena);
        }
        for (size_t i = 0; i < decl->as.interface_decl.field_count; i++) {
            ASTInterfaceField* field = &decl->as.interface_decl.fields[i];
            attach_comments_to_line_target(field->location.line, &field->comments, all_comments,
                                           comment_idx, arena);
        }
    }

    // Recurse into export declaration
    if (decl->type == DECL_EXPORT && decl->as.export_decl &&
        decl->as.export_decl->kind == EXPORT_DECLARATION &&
        decl->as.export_decl->as.decl.declaration) {
        ASTDecl* inner = decl->as.export_decl->as.decl.declaration;
        // Re-run full attachment for the inner exported declaration (including
        // its body / struct fields) so comments after `export` are consumed.
        attach_comments_to_decl(inner, all_comments, comment_idx, arena);
        // The source comment belongs to the exported declaration as a whole.
        // Preserve the same trivia on the wrapped declaration after its own
        // attachment pass has initialized the trivia fields.
        if (inner->comments.leading_count == 0 && decl->comments.leading_count > 0) {
            inner->comments.leading = decl->comments.leading;
            inner->comments.leading_count = decl->comments.leading_count;
        }
        if (inner->comments.trailing_count == 0 && decl->comments.trailing_count > 0) {
            inner->comments.trailing = decl->comments.trailing;
            inner->comments.trailing_count = decl->comments.trailing_count;
        }
    }
}

static void attach_comments_to_expr(ASTExpr* expr, CommentList* all_comments, size_t* comment_idx,
                                    Arena* arena) {
    if (!expr) {
        return;
    }
    if (expr->type == EXPR_MATCH) {
        for (size_t i = 0; i < expr->as.match.arm_count; i++) {
            ASTMatchArm* arm = &expr->as.match.arms[i];
            attach_comments_to_line_target(arm->location.line, &arm->comments, all_comments,
                                           comment_idx, arena);
            if (arm->is_block) {
                attach_comments_to_stmt(arm->body, all_comments, comment_idx, arena);
            } else {
                attach_comments_to_expr(arm->value, all_comments, comment_idx, arena);
            }
        }
        return;
    }
    // Common expression shapes that wrap match / nested values.
    switch (expr->type) {
        case EXPR_BINARY:
            attach_comments_to_expr(expr->as.binary.left, all_comments, comment_idx, arena);
            attach_comments_to_expr(expr->as.binary.right, all_comments, comment_idx, arena);
            break;
        case EXPR_UNARY:
            attach_comments_to_expr(expr->as.unary.operand, all_comments, comment_idx, arena);
            break;
        case EXPR_CALL:
            attach_comments_to_expr(expr->as.call.callee, all_comments, comment_idx, arena);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                attach_comments_to_expr(expr->as.call.arguments[i], all_comments, comment_idx,
                                        arena);
            }
            break;
        case EXPR_GROUPING:
            attach_comments_to_expr(expr->as.grouping.expr, all_comments, comment_idx, arena);
            break;
        default:
            break;
    }
}

// ============================================================================
// Public API
// ============================================================================

void ast_attach_comments_impl(ASTDecl** decls, size_t decl_count, const char* source, Arena* arena) {
    if (!decls || decl_count == 0 || !source) {
        return;
    }

    CommentList all_comments = scan_all_comments(source, arena);
    if (all_comments.count == 0) {
        return;
    }

    size_t comment_idx = 0;
    for (size_t i = 0; i < decl_count; i++) {
        attach_comments_to_decl(decls[i], &all_comments, &comment_idx, arena);
    }
}

static void copy_comments_to_trivia(CommentTrivia* trivia, CommentList* all_comments,
                                    size_t start, Arena* arena) {
    if (!trivia || !all_comments || start >= all_comments->count) return;
    size_t const count = all_comments->count - start;
    Comment* copied = static_cast<Comment*>(arena_alloc(arena, sizeof(Comment) * count));
    if (!copied) return;
    for (size_t i = 0; i < count; ++i) {
        SourceComment const* source = &all_comments->comments[start + i];
        copied[i] = {source->text, source->length, source->is_line_comment,
                     static_cast<int>(source->line)};
    }
    trivia->trailing = copied;
    trivia->trailing_count = count;
}

void ast_attach_program_comments_impl(ASTProgram* program, const char* source, Arena* arena) {
    if (!program || !source || !arena) return;

    CommentList all_comments = scan_all_comments(source, arena);
    if (all_comments.count == 0) return;

    size_t comment_idx = 0;
    size_t decl_index = 0;
    size_t stmt_index = 0;
    while (decl_index < program->decl_count || stmt_index < program->stmt_count) {
        ASTDecl* decl = decl_index < program->decl_count ? program->declarations[decl_index]
                                                          : nullptr;
        ASTStmt* stmt = stmt_index < program->stmt_count ? program->statements[stmt_index]
                                                          : nullptr;
        bool const take_decl = decl &&
            (!stmt || decl->location.offset <= stmt->location.offset);
        if (take_decl) {
            attach_comments_to_decl(decl, &all_comments, &comment_idx, arena);
            ++decl_index;
        } else if (stmt) {
            attach_comments_to_stmt(stmt, &all_comments, &comment_idx, arena);
            ++stmt_index;
        }
    }

    // Comments after the final top-level node have no AST owner. Keep them as
    // program trivia so formatting cannot silently delete source documentation
    // or commented-out examples.
    copy_comments_to_trivia(&program->module_comments, &all_comments, comment_idx, arena);
}

}  // namespace vj::parser
