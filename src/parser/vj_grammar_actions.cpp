/**
 * @file vj_grammar_actions.cpp
 * @brief VJ Language grammar - Complete AST action implementations (Phase 5.4)
 *
 * Full implementations with proper token extraction from parser history.
 */

#include "vj/token.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/arena.hpp"
#include "vj/parser/ast_expr_impl.hpp"
#include "vj/parser/ast_patterns_impl.hpp"
#include "vj/parser/ast_stmt_impl.hpp"
#include "vj/parser/token_view.hpp"
#include "vj/lexer/token.hpp"
#include "vj/parser/llstar_util_impl.hpp"
#include "vj/llstar_view.hpp"
#include "vj/parser/vj_grammar_actions_impl.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/platform.hpp"
#include "vj/template_string.hpp"

using enum Visibility;
using enum ASTGrammarPayloadKind;
using enum ASTTypeExprKind;

#include <cstdio>
#include <cstring>
#include <cstdlib>  // For strtoll, strtod
#include <cstdint>
#include <cerrno>
#include <climits>

namespace vj::parser {

static ASTExpr* make_integer_literal(LLStarParser* parser, const char* digits, int base,
                                     ParserTokenLocation loc) {
    errno = 0;
    char* end = nullptr;
    unsigned long long const magnitude = strtoull(digits, &end, base);
    ASTExpr* expr = nullptr;
    if (errno == ERANGE || !end || *end != '\0' || magnitude > (1ULL << 63)) {
        expr = ast_integer_lit_impl(parser->arena, 0, loc);
        if (expr) expr->as.integer_lit.requires_unary_minus = true;
        return expr;
    }
    if (magnitude == (1ULL << 63)) {
        expr = ast_integer_lit_impl(parser->arena, LLONG_MIN, loc);
        if (expr) expr->as.integer_lit.requires_unary_minus = true;
        return expr;
    }
    return ast_integer_lit_impl(parser->arena, static_cast<long long>(magnitude), loc);
}


// ============================================================================
// Helper Functions
// ============================================================================

/**
 * Find function keyword token ('func' or 'fn') in parser's token history
 */
static ParserTokenView find_function_keyword_token(LLStarParser* parser) {
    if (!parser) return {};

    // Look through recent tokens for func or fn keywords
    int const history_size = llstar_get_token_history_size_impl(parser);
    for (int i = history_size - 1; i >= 0; i--) {
        ParserTokenView const view = llstar_history_token_view(parser, history_size - 1 - i);
        if (view.is(TOKEN_KW_FUNC) || view.is(TOKEN_KW_FN)) {
            return view;
        }
    }
    return {};
}

/**
 * Get location from current token position
 */
static ParserTokenLocation get_location(LLStarParser* parser) {
    ParserTokenView const current = llstar_current_token_view(parser);
    if (current.is_valid()) {
        return current.location;
    }

    ParserTokenLocation loc = {};
    return loc;
}

/**
 * Find most recent token of a specific type in history
 */
static ParserTokenView find_recent_token(LLStarParser* parser, ParserTokenKind type,
                                         int max_search) {
    if (!parser) return {};
    int const history_size = llstar_get_token_history_size(parser);
    int const search_limit = (max_search < history_size) ? max_search : history_size;

    for (int i = 0; i < search_limit; i++) {
        ParserTokenView const view = llstar_history_token_view(parser, i);
        if (view.is(type)) {
            return view;
        }
    }

    return {};
}

/**
 * Find identifier token in recent history
 */
static ParserTokenView find_identifier_token(LLStarParser* parser) {
    return find_recent_token(parser, parser_token_kind(TOKEN_IDENTIFIER), 10);
}

/**
 * Check if recent history contains a specific keyword
 */
static bool has_keyword_in_history(LLStarParser* parser, ParserTokenKind keyword, int max_search) {
    return find_recent_token(parser, keyword, max_search).is_valid();
}

static bool is_leading_null_union(const ASTTypeExpr* type) {
    if (!type || type->kind != AST_TYPE_UNION || type->as.union_type.member_count < 2) {
        return false;
    }
    ASTTypeExpr const* first = type->as.union_type.members[0];
    return first && first->kind == AST_TYPE_PRIMITIVE && first->as.named.name &&
           first->as.named.length == 4 &&
           std::memcmp(first->as.named.name, "null", 4) == 0;
}

static bool is_nested_inside_block(LLStarParser* parser) {
    int const stack_size = llstar_rule_stack_size_impl(parser);
    if (stack_size <= 0) {
        return false;
    }

    // Actions run while the current rule is still on the stack. Include the
    // full stack so declarations parsed from a block are wrapped consistently.
    for (int i = stack_size - 1; i >= 0; i--) {
        if (llstar_rule_stack_at_impl(parser, i) == RULE_BLOCK) {
            return true;
        }
    }

    return false;
}

static bool is_sentinel_node(ASTNode* node) {
    return node == (ASTNode*)1;
}

static bool arena_contains_node(const Arena* arena, const ASTNode* node) {
    if (!arena || !node || is_sentinel_node(const_cast<ASTNode*>(node))) {
        return false;
    }
    uintptr_t const address = reinterpret_cast<uintptr_t>(node);
    for (const ArenaBlock* block = arena->current; block; block = block->next) {
        uintptr_t const begin = reinterpret_cast<uintptr_t>(block->memory);
        if (address >= begin && address - begin < block->used) {
            return true;
        }
    }
    return false;
}

static ASTGrammarPayloadKind grammar_payload_kind(ASTNode* node) {
    if (!node || is_sentinel_node(node)) return AST_GRAMMAR_INVALID;
    uint32_t raw = 0;
    memcpy(&raw, node, sizeof(raw));
    switch (raw) {
        case static_cast<uint32_t>(AST_GRAMMAR_GENERIC_PARAMS):
        case static_cast<uint32_t>(AST_GRAMMAR_GENERIC_ARGS):
        case static_cast<uint32_t>(AST_GRAMMAR_INTERFACE_METHOD):
        case static_cast<uint32_t>(AST_GRAMMAR_INTERFACE_FIELD):
        case static_cast<uint32_t>(AST_GRAMMAR_ENUM_VARIANT):
        case static_cast<uint32_t>(AST_GRAMMAR_PARAM):
        case static_cast<uint32_t>(AST_GRAMMAR_PARAM_LIST):
            return static_cast<ASTGrammarPayloadKind>(raw);
        default:
            return AST_GRAMMAR_INVALID;
    }
}

static int current_rule_id(LLStarParser* parser) {
    int const stack_size = llstar_rule_stack_size_impl(parser);
    if (stack_size <= 0) {
        return -1;
    }
    return llstar_rule_stack_at_impl(parser, stack_size - 1);
}

static bool binary_chain_debug_enabled(void) {
    const char* enabled = vj_platform_getenv("VJ_DEBUG_LLSTAR_BINARY_CHAIN");
    return (enabled != nullptr) && strcmp(enabled, "1") == 0;
}

static bool token_is_assignment_operator(ParserTokenKind type) {
    switch (type) {
        case vj::lexer::TokenType::ASSIGN:
        case vj::lexer::TokenType::PLUS_ASSIGN:
        case vj::lexer::TokenType::MINUS_ASSIGN:
        case vj::lexer::TokenType::STAR_ASSIGN:
        case vj::lexer::TokenType::SLASH_ASSIGN:
        case vj::lexer::TokenType::MODULO_ASSIGN:
            return true;
        default:
            return false;
    }
}

static bool token_matches_binary_chain_rule(int rule_id, ParserTokenKind type) {
    switch (rule_id) {
        case RULE_ASSIGN_EXPR:
            return token_is_assignment_operator(type);
        case RULE_LOGIC_OR:
            return type == vj::lexer::TokenType::OR;
        case RULE_LOGIC_AND:
            return type == vj::lexer::TokenType::AND;
        case RULE_EQUALITY:
            return type == vj::lexer::TokenType::EQUAL || type == vj::lexer::TokenType::NOT_EQUAL;
        case RULE_COMPARISON:
            return type == vj::lexer::TokenType::LESS || type == vj::lexer::TokenType::LESS_EQUAL ||
                   type == vj::lexer::TokenType::GREATER || type == vj::lexer::TokenType::GREATER_EQUAL;
        case RULE_BIT_OR:
            return type == vj::lexer::TokenType::BIT_OR;
        case RULE_BIT_XOR:
            return type == vj::lexer::TokenType::BIT_XOR;
        case RULE_BIT_AND:
            return type == vj::lexer::TokenType::BIT_AND;
        case RULE_SHIFT:
            return type == vj::lexer::TokenType::LEFT_SHIFT || type == vj::lexer::TokenType::RIGHT_SHIFT;
        case RULE_ADDITIVE:
            return type == vj::lexer::TokenType::PLUS || type == vj::lexer::TokenType::MINUS;
        case RULE_MULTIPLICATIVE:
            return type == vj::lexer::TokenType::STAR || type == vj::lexer::TokenType::SLASH ||
                   type == vj::lexer::TokenType::MODULO;
        default:
            return false;
    }
}

static ASTNode* first_non_sentinel(ASTNode** elements, int count, int start_index) {
    if (!elements) {
        return nullptr;
    }
    for (int i = start_index; i < count; i++) {
        if (elements[i] && !is_sentinel_node(elements[i])) {
            return elements[i];
        }
    }
    return nullptr;
}

static ASTNode* last_non_sentinel(ASTNode** elements, int count) {
    if (!elements) {
        return nullptr;
    }
    for (int i = count - 1; i >= 0; i--) {
        if (elements[i] && !is_sentinel_node(elements[i])) {
            return elements[i];
        }
    }
    return nullptr;
}

static ASTTypeExpr* require_type_expr_node(LLStarParser* parser, ASTNode* node,
                                           const char* owner) {
    if (!parser) {
        return nullptr;
    }
    if (!node || is_sentinel_node(node)) {
        llstar_error(parser, owner ? owner : "Expected type expression");
        return nullptr;
    }

    // Type-rule actions already return ASTTypeExpr nodes. Do not inspect the
    // leading enum as ASTExpr: AST_TYPE_NULLABLE currently shares the numeric
    // value of EXPR_IDENTIFIER and would be corrupted into a named type.
    ASTTypeExpr* type = (ASTTypeExpr*)node;
    if (type->kind >= AST_TYPE_PRIMITIVE && type->kind <= AST_TYPE_REFERENCE) {
        return type;
    }

    llstar_error(parser, owner ? owner : "Expected type expression");
    return nullptr;
}

static bool extract_identifier_expr(ASTNode* node, const char** name, size_t* name_len,
                                    ParserTokenLocation* loc) {
    if (!node || is_sentinel_node(node) || !name || !name_len) {
        return false;
    }

    ASTExpr const* expr = (ASTExpr*)node;
    if (expr->type != EXPR_IDENTIFIER) {
        return false;
    }

    *name = expr->as.identifier.name;
    *name_len = expr->as.identifier.length;
    if (loc) {
        *loc = ParserTokenLocation::from_legacy(expr->location);
    }
    return true;
}

static bool node_looks_like_decl(ASTNode* node) {
    if (!node || is_sentinel_node(node)) {
        return false;
    }

    ASTDecl* decl = (ASTDecl*)node;

    unsigned char raw_decl_type = 0xff;
    unsigned char raw_visibility = 0xff;
    memcpy(&raw_decl_type, &decl->type, sizeof(raw_decl_type));
    memcpy(&raw_visibility, &decl->visibility.level, sizeof(raw_visibility));

    if (raw_decl_type < static_cast<unsigned char>(DECL_VARIABLE) ||
        raw_decl_type > static_cast<unsigned char>(DECL_TYPE_ALIAS)) {
        return false;
    }
    if (raw_visibility < static_cast<unsigned char>(VISIBILITY_PRIVATE) ||
        raw_visibility > static_cast<unsigned char>(VISIBILITY_MODULE)) {
        return false;
    }

    switch (decl->type) {
        case DECL_VARIABLE:
            return decl->as.var.name != nullptr || decl->as.var.initializer != nullptr;
        case DECL_FUNCTION:
            return decl->as.func.name != nullptr || decl->as.func.body != nullptr;
        case DECL_STRUCT:
            return decl->as.struct_decl.name != nullptr;
        case DECL_ENUM:
            return decl->as.enum_decl.name != nullptr;
        case DECL_INTERFACE:
            return decl->as.interface_decl.name != nullptr;
        case DECL_IMPL:
            return decl->as.impl.type_name != nullptr || decl->as.impl.target_type != nullptr;
        case DECL_DESTRUCTURE:
            return decl->as.destruct.pattern != nullptr;
        case DECL_MACRO:
            return decl->as.macro.name != nullptr;
        case DECL_IMPORT:
            return decl->as.import != nullptr;
        case DECL_EXPORT:
            return decl->as.export_decl != nullptr;
        case DECL_MODULE:
            return decl->as.module.name != nullptr;
        case DECL_TYPE_ALIAS:
            return decl->as.type_alias.name != nullptr && decl->as.type_alias.aliased_type != nullptr;
        default:
            return false;
    }
}

static ASTDecl* function_decl_from_node(ASTNode* node) {
    if (node_looks_like_decl(node)) {
        ASTDecl* decl = (ASTDecl*)node;
        return decl && decl->type == DECL_FUNCTION ? decl : nullptr; // NOLINT(clang-analyzer-core.FixedAddressDereference): node_looks_like_decl validates the sentinel/type shape before this access.
    }
    if (!node || is_sentinel_node(node)) return nullptr;
    int raw_stmt_type = -1;
    memcpy(&raw_stmt_type, node, sizeof(raw_stmt_type));
    if (raw_stmt_type != static_cast<int>(STMT_DECL)) return nullptr;
    ASTStmt const* stmt = (ASTStmt*)node;
    ASTDecl* decl = stmt->as.decl_stmt.decl;
    return decl && node_looks_like_decl((ASTNode*)decl) && decl->type == DECL_FUNCTION ? decl : nullptr;
}

using ParamListPayload = ASTParamListPayload;

static ParamListPayload* as_param_list_payload(ASTNode* node) {
    if (!node || is_sentinel_node(node)) {
        return nullptr;
    }
    return grammar_payload_kind(node) == AST_GRAMMAR_PARAM_LIST
               ? (ParamListPayload*)node
               : nullptr;
}

/**
 * Process escape sequences in a string literal.
 * Returns an unescaped copy allocated in the arena.
 */
static int unicode_hex_value(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static bool parse_unicode_escape(const char* src, size_t src_len, size_t index, uint32_t* value) {
    if (index + 4 > src_len || src[index] != 'u') return false;
    uint32_t codepoint = 0;
    for (size_t i = 1; i <= 4; i++) {
        int const digit = unicode_hex_value(src[index + i]);
        if (digit < 0) return false;
        codepoint = (codepoint << 4) | static_cast<uint32_t>(digit);
    }
    *value = codepoint;
    return true;
}

static size_t utf8_encoded_length(uint32_t codepoint) {
    if (codepoint <= 0x7f) return 1;
    if (codepoint <= 0x7ff) return 2;
    if (codepoint <= 0xffff) return 3;
    return 4;
}

static void append_utf8(char* result, size_t* index, uint32_t codepoint) {
    if (codepoint <= 0x7f) {
        result[(*index)++] = static_cast<char>(codepoint);
    } else if (codepoint <= 0x7ff) {
        result[(*index)++] = static_cast<char>(0xc0 | (codepoint >> 6));
        result[(*index)++] = static_cast<char>(0x80 | (codepoint & 0x3f));
    } else if (codepoint <= 0xffff) {
        result[(*index)++] = static_cast<char>(0xe0 | (codepoint >> 12));
        result[(*index)++] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        result[(*index)++] = static_cast<char>(0x80 | (codepoint & 0x3f));
    } else {
        result[(*index)++] = static_cast<char>(0xf0 | (codepoint >> 18));
        result[(*index)++] = static_cast<char>(0x80 | ((codepoint >> 12) & 0x3f));
        result[(*index)++] = static_cast<char>(0x80 | ((codepoint >> 6) & 0x3f));
        result[(*index)++] = static_cast<char>(0x80 | (codepoint & 0x3f));
    }
}

static const char* unescape_string_lit(Arena* arena, const char* src, size_t src_len, size_t* out_len) {
    if (!src || src_len == 0) {
        *out_len = 0;
        return "";
    }

    size_t unescaped_len = 0;
    for (size_t i = 0; i < src_len; i++) {
        if (src[i] == '\\' && i + 1 < src_len) {
            if (src[i + 1] == 'u') {
                uint32_t codepoint = 0;
                if (parse_unicode_escape(src, src_len, i + 1, &codepoint)) {
                    unescaped_len += utf8_encoded_length(codepoint);
                    i += 5;
                    continue;
                }
            }
            i++;
        }
        unescaped_len++;
    }

    // Allocate space for unescaped string
    char* result = static_cast<char*>(arena_alloc(arena, unescaped_len + 1));
    if (!result) {
        *out_len = 0;
        return nullptr;
    }

    // Second pass: unescape
    size_t j = 0;
    for (size_t i = 0; i < src_len; i++) {
        if (src[i] == '\\' && i + 1 < src_len) {
            i++;
            if (src[i] == 'u') {
                uint32_t codepoint = 0;
                if (parse_unicode_escape(src, src_len, i, &codepoint)) {
                    append_utf8(result, &j, codepoint);
                    i += 4;
                    continue;
                }
            }
            switch (src[i]) {
                case 'n':  result[j++] = '\n'; break;
                case 'r':  result[j++] = '\r'; break;
                case 't':  result[j++] = '\t'; break;
                case '0':  result[j++] = '\0'; break;
                case '\\': result[j++] = '\\'; break;
                case '"':  result[j++] = '"';  break;
                case '\'': result[j++] = '\''; break;
                default:   result[j++] = src[i]; break;
            }
        } else {
            result[j++] = src[i];
        }
    }
    result[j] = '\0';

    *out_len = j;
    return result;
}

// ============================================================================
// AST Action Functions - Fully Implemented
// ============================================================================

/**
 * program : statement* EOF
 *
 * Elements array contains all matched statements
 */
ASTNode* action_build_program_with_statement_flags_cpp_impl(LLStarParser* parser,
                                                    ASTNode** elements,
                                                    const bool* statement_flags,
                                                    int count) {
    if (!parser) {
        return nullptr;
    }

    ASTProgram* program = ast_program_create(parser->arena);
    if (!program) {
        return nullptr;
    }

    // Route each top-level item to the correct program collection.
    for (int i = 0; i < count; i++) {
        if (!elements[i] || is_sentinel_node(elements[i])) continue;

        if (!statement_flags || !statement_flags[i]) {
            if (node_looks_like_decl(elements[i])) {
            ASTDecl* decl = (ASTDecl*)elements[i];
            ast_program_add_decl(program, decl, parser->arena);

            if (decl->type == DECL_IMPORT && decl->as.import) {
                ast_program_add_import(program, decl->as.import, parser->arena);
            } else if (decl->type == DECL_EXPORT && decl->as.export_decl) {
                ast_program_add_export(program, decl->as.export_decl, parser->arena);
            }
            continue;
            }
        }

        ASTStmt* stmt = (ASTStmt*)elements[i];
        if (stmt->type == STMT_DECL && stmt->as.decl_stmt.decl) {
            ast_program_add_decl(program, stmt->as.decl_stmt.decl, parser->arena);
            continue;
        }
        ast_program_add_stmt(program, stmt, parser->arena);
    }

    return (ASTNode*)program;
}

ASTNode* action_build_program_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    return action_build_program_with_statement_flags_cpp_impl(parser, elements, nullptr, count);
}

/**
 * var_decl : visibility ('let' | 'mut') identifier (':' type)? ('=' expr)? ';'
 */
ASTNode* action_build_var_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    const char* name = "var";
    size_t name_len = 3;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, &loc);

    // The initializer can consume more than five tokens, so token history is
    // not sufficient to recover the declaration modifier.
    bool const is_mutable = llstar_var_decl_saw_mut_impl(parser);
    ASTExpr* init = nullptr;
    if (llstar_var_decl_has_initializer_impl(parser)) {
        init = (ASTExpr*)last_non_sentinel(elements, count);
        if ((ASTNode*)init == name_node || is_sentinel_node((ASTNode*)init)) {
            init = nullptr;
        } else if (!arena_contains_node(parser->arena, (ASTNode*)init)) {
            llstar_error(parser, "Invalid initializer node in variable declaration");
            return nullptr;
        }
    }

    ASTDecl* decl = ast_var_decl(parser->arena, name, name_len, init, is_mutable,
                                 loc.to_legacy());
    if (decl) {
        if (llstar_var_decl_has_type_annotation_impl(parser)) {
            ASTTypeExpr* const type_expr = llstar_var_decl_type_expr_impl(parser);
            decl->as.var.type_expr = type_expr;
            if (type_expr &&
                (type_expr->kind == AST_TYPE_NAMED ||
                 type_expr->kind == AST_TYPE_PRIMITIVE ||
                 type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
                decl->as.var.type_name = type_expr->as.named.name;
                decl->as.var.type_name_length = type_expr->as.named.length;
            }
        }
    }
    // The no-semicolon rule is an initializer component, not a standalone
    // statement. Keep its payload stable regardless of the enclosing block;
    // the owning for-statement action wraps it in STMT_DECL exactly once.
    if (current_rule_id(parser) == RULE_VAR_DECL_NO_SEMI) {
        return (ASTNode*)decl;
    }
    if (is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt(parser->arena, decl, loc.to_legacy());
    }
    return (ASTNode*)decl;
}

/**
 * func_decl : visibility 'func'/'fn' identifier generic_params? param_list ('->' type)? block
 */
ASTNode* action_build_func_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    // Find function keyword in history
    ParserTokenView const func_token = find_function_keyword_token(parser);
    const char* original_keyword = func_token.is_valid() ? func_token.lexeme.data() : "func";
    size_t const original_keyword_len = func_token.is_valid() ? func_token.lexeme.size() : 4;

    const char* name = "func";
    size_t name_len = 4;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, &loc);

    ASTParam* params = nullptr;
    size_t param_count = 0;
    const char* return_type = nullptr;
    size_t return_type_len = 0;
    ASTTypeExpr* return_type_expr = nullptr;
    ASTStmt* body = (ASTStmt*)last_non_sentinel(elements, count);

    for (int i = 0; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node) || node == name_node || node == (ASTNode*)body) {
            continue;
        }
        if (ParamListPayload const* payload = as_param_list_payload(node)) {
            params = payload->params;
            param_count = payload->count;
            continue;
        }
        if (grammar_payload_kind(node) == AST_GRAMMAR_GENERIC_PARAMS) {
            continue;
        }
        return_type_expr = require_type_expr_node(parser, node, "Invalid function return type");
        if (!return_type_expr) return nullptr;
        if (return_type_expr &&
            (return_type_expr->kind == AST_TYPE_PRIMITIVE ||
             return_type_expr->kind == AST_TYPE_NAMED ||
             return_type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
            return_type = return_type_expr->as.named.name;
            return_type_len = return_type_expr->as.named.length;
        }
    }

    bool const is_variadic = param_count > 0 && params[param_count - 1].is_variadic;
    ASTDecl* decl = ast_func_decl(parser->arena, name, name_len, params, param_count,
                                    body, return_type, return_type_len, is_variadic, false, TOKEN_EOF,
                                    original_keyword, original_keyword_len, loc.to_legacy());
    if (decl) {
        ASTTypeParam* generic_params = nullptr;
        size_t generic_count = 0;
        decl->as.func.return_type_expr = return_type_expr;
        for (int i = 0; i < count; i++) {
            if (grammar_payload_kind(elements[i]) == AST_GRAMMAR_GENERIC_PARAMS) {
                ASTGenericParamList const* generics = (ASTGenericParamList*)elements[i];
                if (generics) {
                    generic_params = generics->params; // NOLINT(clang-analyzer-core.FixedAddressDereference): grammar_payload_kind established the concrete payload kind.
                    generic_count = generics->count;
                }
                break;
            }
        }
        decl->as.func.type_params = generic_params;
        decl->as.func.type_param_count = generic_count;
        ast_bind_generic_type_param_metadata(generic_params, generic_count);
        for (size_t i = 0; i < param_count; i++) {
            ast_bind_generic_type_params(params[i].type_expr, generic_params, generic_count);
        }
        ast_bind_generic_type_params(return_type_expr, generic_params, generic_count);
        if (return_type_expr && return_type_expr->kind == AST_TYPE_GENERIC_PARAM) {
            decl->as.func.return_type = return_type_expr->as.named.name;
            decl->as.func.return_type_length = return_type_expr->as.named.length;
        }
    }
    if (is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt(parser->arena, decl, loc.to_legacy());
    }
    return (ASTNode*)decl;
}

ASTNode* action_build_struct_field_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    ASTStructFieldDecl* field = static_cast<ASTStructFieldDecl*>(
        arena_alloc(parser->arena, sizeof(ASTStructFieldDecl)));
    if (!field) {
        return nullptr;
    }
    memset(field, 0, sizeof(*field));

    const char* name = "field";
    size_t name_len = 5;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, &loc);
    field->name = name;
    field->name_length = name_len;
    field->location = loc.to_legacy();

    ASTNode* type_node = first_non_sentinel(elements, count, 3);
    field->type_expr = require_type_expr_node(parser, type_node, "Invalid struct field type");
    if (!field->type_expr) return nullptr;
    if (field->type_expr->kind == AST_TYPE_PRIMITIVE ||
        field->type_expr->kind == AST_TYPE_NAMED ||
        field->type_expr->kind == AST_TYPE_GENERIC_PARAM) {
        field->type_name = field->type_expr->as.named.name;
        field->type_name_length = field->type_expr->as.named.length;
    }
    ASTNode* default_node = first_non_sentinel(elements, count, 5);
    field->default_value = default_node ? (ASTExpr*)default_node : nullptr;
    field->is_public = has_keyword_in_history(parser, parser_token_kind(TOKEN_KW_PUB), 6);
    field->is_readonly = has_keyword_in_history(parser, parser_token_kind(TOKEN_KW_READONLY), 6);
    return (ASTNode*)field;
}

ASTNode* action_build_struct_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    const char* name = "Struct";
    size_t name_len = 6;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, &loc);

    int name_index = -1;
    for (int i = 0; i < count; i++) {
        if (elements[i] == name_node) {
            name_index = i;
            break;
        }
    }
    int field_start = name_index >= 0 ? name_index + 1 : count;
    if (has_keyword_in_history(parser, parser_token_kind(TOKEN_LESS), 12)) {
        ASTNode const* maybe_generic = first_non_sentinel(elements, count, field_start);
        if (maybe_generic) {
            field_start++;
        }
    }

    size_t field_count = 0;
    for (int i = field_start; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node)) {
            continue;
        }
        field_count++;
    }

    ASTStructFieldDecl* fields = nullptr;
    if (field_count > 0) {
        fields = static_cast<ASTStructFieldDecl*>(
            arena_alloc(parser->arena, field_count * sizeof(ASTStructFieldDecl)));
        if (!fields) {
            return nullptr;
        }

        size_t out = 0;
        for (int i = field_start; i < count; i++) {
            ASTNode* node = elements[i];
            if (!node || is_sentinel_node(node)) {
                continue;
            }
            fields[out++] = *(ASTStructFieldDecl*)node;
        }
    }

    ASTDecl* decl = ast_struct_decl(parser->arena, name, name_len, nullptr, 0, fields, field_count,
                                    nullptr, 0, nullptr, 0, loc.to_legacy());
    if (!decl) {
        return nullptr;
    }
    return (ASTNode*)decl;
}

ASTNode* action_build_type_alias_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    const char* name = "Alias";
    size_t name_len = 5;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, &loc);

    ASTNode* type_node = last_non_sentinel(elements, count);
    if (type_node == name_node) {
        type_node = nullptr;
    }
    ASTTypeExpr* aliased_type = require_type_expr_node(parser, type_node, "Invalid aliased type");
    if (!aliased_type) return nullptr;
    if (is_leading_null_union(aliased_type)) {
        llstar_error(parser, "Leading 'null | T' type aliases are not supported; use 'T?'");
        return nullptr;
    }
    ASTTypeParam* type_params = nullptr;
    size_t type_param_count = 0;
    for (int i = 0; i < count; i++) {
        if (grammar_payload_kind(elements[i]) == AST_GRAMMAR_GENERIC_PARAMS) {
            ASTGenericParamList const* generics = (ASTGenericParamList*)elements[i];
            type_params = generics->params;
            type_param_count = generics->count;
            break;
        }
    }
    ASTDecl* decl = ast_type_alias_decl(parser->arena, name, name_len, type_params,
                                        type_param_count, aliased_type, loc.to_legacy());
    ast_bind_generic_type_param_metadata(type_params, type_param_count);
    ast_bind_generic_type_params(aliased_type, type_params, type_param_count);
    return (ASTNode*)decl;
}

ASTNode* action_build_const_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    const char* name = "constValue";
    size_t name_len = 10;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ParserTokenLocation extracted_loc = loc;
    ASTNode const* name_node = nullptr;
    for (int i = 0; i < count; i++) {
        if (elements[i] && !is_sentinel_node(elements[i]) &&
            extract_identifier_expr(elements[i], &name, &name_len, &extracted_loc)) {
            loc = extracted_loc;
            name_node = elements[i];
            break;
        }
    }

    ASTExpr* init = (ASTExpr*)last_non_sentinel(elements, count);
    if ((ASTNode*)init == name_node || is_sentinel_node((ASTNode*)init)) {
        init = nullptr;
    }

    if (!init) {
        llstar_error(parser, "const declaration requires an initializer");
        return nullptr;
    }

    ASTDecl* decl = ast_var_decl(parser->arena, name, name_len, init, false,
                                 loc.to_legacy());
    ast_decl_set_binding_kind(decl, ASTBindingKind::AST_BINDING_CONST);
    if (decl && llstar_var_decl_has_type_annotation_impl(parser)) {
        ASTTypeExpr* const type_expr = llstar_var_decl_type_expr_impl(parser);
        decl->as.var.type_expr = type_expr;
        if (type_expr &&
            (type_expr->kind == AST_TYPE_NAMED ||
             type_expr->kind == AST_TYPE_PRIMITIVE ||
             type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
            decl->as.var.type_name = type_expr->as.named.name;
            decl->as.var.type_name_length = type_expr->as.named.length;
        }
    }
    if (is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt(parser->arena, decl, loc.to_legacy());
    }
    return (ASTNode*)decl;
}

ASTNode* action_build_module_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    const char* name = "module";
    size_t name_len = 6;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ParserTokenLocation extracted_loc = loc;
    ASTNode const* name_node = nullptr;
    for (int i = 0; i < count; i++) {
        if (elements[i] && !is_sentinel_node(elements[i]) &&
            extract_identifier_expr(elements[i], &name, &name_len, &extracted_loc)) {
            loc = extracted_loc;
            name_node = elements[i];
            break;
        }
    }

    size_t declaration_count = 0;
    for (int i = 0; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node) || node == name_node) continue;
        if (node_looks_like_decl(node)) {
            declaration_count++;
            continue;
        }
        ASTStmt const* stmt = (ASTStmt*)node;
        if (stmt->type == STMT_DECL &&
            node_looks_like_decl((ASTNode*)stmt->as.decl_stmt.decl)) {
            declaration_count++;
            continue;
        }
        llstar_error(parser, "Module body only accepts declarations");
        return nullptr;
    }

    ASTDecl** declarations = declaration_count
        ? static_cast<ASTDecl**>(
              arena_alloc(parser->arena, declaration_count * sizeof(ASTDecl*)))
        : nullptr;
    if (declaration_count && !declarations) return nullptr;

    size_t declaration_index = 0;
    for (int i = 0; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node) || node == name_node) continue;
        if (node_looks_like_decl(node)) {
            declarations[declaration_index++] = (ASTDecl*)node;
            continue;
        }
        ASTStmt const* stmt = (ASTStmt*)node;
        declarations[declaration_index++] = stmt->as.decl_stmt.decl;
    }

    return (ASTNode*)ast_module_decl(parser->arena, name, name_len,
                                     declarations, declaration_count, loc.to_legacy());
}

/**
 * param_list : '(' (param (',' param)*)? ')'
 */
ASTNode* action_build_param_list_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    size_t param_count = 0;
    for (int i = 0; i < count; i++) {
        if (elements[i] && !is_sentinel_node(elements[i])) {
            param_count++;
        }
    }

    ParamListPayload* payload = static_cast<ParamListPayload*>(
        arena_alloc(parser->arena, sizeof(ParamListPayload)));
    if (!payload) {
        return nullptr;
    }

    payload->kind = AST_GRAMMAR_PARAM_LIST;
    payload->count = param_count;
    payload->params = nullptr;
    payload->is_variadic = false;
    payload->location =
        ParserTokenLocation::from_legacy(get_location(parser)).to_legacy();

    if (param_count > 0) {
        payload->params = static_cast<ASTParam*>(
            arena_alloc(parser->arena, sizeof(ASTParam) * param_count));
        if (!payload->params) {
            return nullptr;
        }

        size_t out = 0;
        for (int i = 0; i < count; i++) {
            if (!elements[i] || is_sentinel_node(elements[i])) {
                continue;
            }
            payload->params[out++] = *(ASTParam*)elements[i];
        }
    }

    return (ASTNode*)payload;
}

/**
 * param : identifier ':' type
 */
ASTNode* action_build_param_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    ASTParam* param = static_cast<ASTParam*>(arena_alloc(parser->arena, sizeof(ASTParam)));
    if (!param) {
        return nullptr;
    }
    memset(param, 0, sizeof(ASTParam));

    const char* name = "param";
    size_t name_len = 5;
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    extract_identifier_expr(name_node, &name, &name_len, nullptr);

    ASTNode* type_node = first_non_sentinel(elements, count, 1);
    ASTTypeExpr* type_expr = require_type_expr_node(parser, type_node, "Invalid parameter type");
    if (!type_expr) return nullptr;

    param->name = name;
    param->name_length = name_len;
    param->type_expr = type_expr;
    param->is_variadic = false;
    param->default_expr = nullptr;
    if (type_expr &&
        (type_expr->kind == AST_TYPE_PRIMITIVE || type_expr->kind == AST_TYPE_NAMED ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
        param->type_name = type_expr->as.named.name;
        param->type_name_length = type_expr->as.named.length;
    }

    return (ASTNode*)param;
}

/**
 * generic_params : '<' type_param (',' type_param)* '>'
 * Builds an arena-owned grammar payload containing the parsed parameter names
 * and constraints. Declaration actions consume this payload when assembling
 * the owning declaration AST.
 */
ASTNode* action_build_generic_params_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }
    size_t param_count = 0;
    for (int i = 0; i < count; i++) {
        const char* name = nullptr;
        size_t length = 0;
        if (extract_identifier_expr(elements[i], &name, &length, nullptr)) param_count++;
    }
    if (param_count == 0) {
        llstar_error(parser, "Generic parameter list requires at least one parameter");
        return nullptr;
    }
    ASTGenericParamList* list = static_cast<ASTGenericParamList*>(
        arena_alloc(parser->arena, sizeof(ASTGenericParamList)));
    ASTTypeParam* params = static_cast<ASTTypeParam*>(
        arena_alloc(parser->arena, param_count * sizeof(ASTTypeParam)));
    if (!list || !params) return nullptr;
    memset(params, 0, param_count * sizeof(ASTTypeParam));
    size_t out = 0;
    for (int i = 0; i < count; i++) {
        const char* name = nullptr;
        size_t length = 0;
        if (extract_identifier_expr(elements[i], &name, &length, nullptr)) {
            params[out].name = name;
            params[out++].name_length = length;
        }
    }
    list->kind = AST_GRAMMAR_GENERIC_PARAMS;
    list->params = params;
    list->count = param_count;
    list->location =
        ParserTokenLocation::from_legacy(get_location(parser)).to_legacy();
    return (ASTNode*)list;
}

/**
 * generic_args : '<' type (',' type)* '>'
 * Builds an arena-owned grammar payload containing the parsed AST type
 * arguments. Type/declaration actions consume this payload without borrowing
 * parser-local temporary storage.
 */
ASTNode* action_build_generic_args_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }
    size_t arg_count = 0;
    for (int i = 0; i < count; i++) {
        if (elements[i] && !is_sentinel_node(elements[i])) arg_count++;
    }
    if (arg_count == 0) {
        llstar_error(parser, "Generic argument list requires at least one type");
        return nullptr;
    }
    ASTGenericArgList* list = static_cast<ASTGenericArgList*>(
        arena_alloc(parser->arena, sizeof(ASTGenericArgList)));
    ASTTypeExpr** args = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, arg_count * sizeof(ASTTypeExpr*)));
    if (!list || !args) return nullptr;
    size_t out = 0;
    for (int i = 0; i < count; i++) {
        if (!elements[i] || is_sentinel_node(elements[i])) continue;
        ASTTypeExpr* type = require_type_expr_node(parser, elements[i], "Invalid generic argument");
        if (!type) return nullptr;
        args[out++] = type;
    }
    list->kind = AST_GRAMMAR_GENERIC_ARGS;
    list->args = args;
    list->count = arg_count;
    list->location =
        ParserTokenLocation::from_legacy(get_location(parser)).to_legacy();
    return (ASTNode*)list;
}

/**
 * trait_item : method_sig | field_sig
 * Returns an arena-owned interface method or field payload.
 */
ASTNode* action_build_trait_item_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    ASTInterfaceItem* item = static_cast<ASTInterfaceItem*>(
        arena_alloc(parser->arena, sizeof(ASTInterfaceItem)));
    if (!item) return nullptr;
    memset(item, 0, sizeof(ASTInterfaceItem));
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ParserTokenLocation extracted_loc = loc;
    const char* name = nullptr;
    size_t name_length = 0;
    ASTNode* name_node = first_non_sentinel(elements, count, 0);
    if (!extract_identifier_expr(name_node, &name, &name_length, &extracted_loc)) {
        llstar_error(parser, "Interface item requires a name");
        return nullptr;
    }
    loc = extracted_loc;
    item->location = loc.to_legacy();
    ParamListPayload const* params = nullptr;
    ASTTypeExpr* type = nullptr;
    for (int i = 0; i < count; i++) {
        if (ParamListPayload const* payload = as_param_list_payload(elements[i])) {
            params = payload;
        } else if (elements[i] && elements[i] != name_node && !is_sentinel_node(elements[i])) {
            type = require_type_expr_node(parser, elements[i], "Invalid interface item type");
            if (!type) return nullptr;
        }
    }
    if (params) {
        item->kind = AST_GRAMMAR_INTERFACE_METHOD;
        item->as.method = ASTInterfaceMethod{name, name_length, params->params, params->count, type,
                                              false, item->location, {}};
    } else {
        if (!type) {
            llstar_error(parser, "Interface field requires a type");
            return nullptr;
        }
        item->kind = AST_GRAMMAR_INTERFACE_FIELD;
        item->as.field = ASTInterfaceField{name, name_length, type,
                                           has_keyword_in_history(parser, parser_token_kind(TOKEN_KW_READONLY), 12),
                                           item->location, {}};
    }
    return (ASTNode*)item;
}

/**
 * impl_item : visibility? func identifier generic_params? param_list ('->' type)? block
 * Returns the canonical function declaration used by impl blocks.
 */
ASTNode* action_build_impl_item_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    return action_build_func_decl_cpp_impl(parser, elements, count);
}

static bool type_expr_base_name(ASTTypeExpr* type, const char** name, size_t* length) {
    if (!type || !name || !length) return false;
    while (type->kind == AST_TYPE_APPLIED) type = type->as.applied.base;
    if (type->kind != AST_TYPE_NAMED && type->kind != AST_TYPE_PRIMITIVE &&
        type->kind != AST_TYPE_GENERIC_PARAM) {
        return false;
    }
    *name = type->as.named.name;
    *length = type->as.named.length;
    return true;
}

static void bind_trait_decl_types(ASTGenericParamList* generics, ASTTypeExpr** bases,
                                  size_t base_count, ASTInterfaceMethod* methods,
                                  size_t method_count, ASTInterfaceField* fields,
                                  size_t field_count) {
    ASTTypeParam* params = generics ? generics->params : nullptr;
    size_t const param_count = generics ? generics->count : 0;
    for (size_t i = 0; i < base_count; i++) {
        ast_bind_generic_type_params(bases[i], params, param_count);
    }
    ast_bind_generic_type_param_metadata(params, param_count);
    for (size_t i = 0; i < method_count; i++) {
        for (size_t j = 0; j < methods[i].param_count; j++) {
            ast_bind_generic_type_params(methods[i].params[j].type_expr, params, param_count);
        }
        ast_bind_generic_type_params(methods[i].return_type, params, param_count);
    }
    for (size_t i = 0; i < field_count; i++) {
        ast_bind_generic_type_params(fields[i].type, params, param_count);
    }
}

ASTNode* action_build_trait_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) return nullptr;
    const char* name = nullptr;
    size_t name_length = 0;
    ASTNode const* name_node = nullptr;
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(get_location(parser));
    ParserTokenLocation extracted_loc = loc;
    ASTGenericParamList* generics = nullptr;
    size_t method_count = 0;
    size_t field_count = 0;
    size_t base_count = 0;
    for (int i = 0; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node)) continue;
        ASTGrammarPayloadKind const kind = grammar_payload_kind(node);
        if (kind == AST_GRAMMAR_GENERIC_PARAMS) {
            generics = (ASTGenericParamList*)node;
        } else if (kind == AST_GRAMMAR_INTERFACE_METHOD) {
            method_count++;
        } else if (kind == AST_GRAMMAR_INTERFACE_FIELD) {
            field_count++;
        } else if (!name && extract_identifier_expr(node, &name, &name_length, &extracted_loc)) {
            loc = extracted_loc;
            name_node = node;
        } else {
            ASTTypeExpr const* base =
                require_type_expr_node(parser, node, "Invalid base interface type");
            if (!base) return nullptr;
            base_count++;
        }
    }
    if (!name) {
        llstar_error(parser, "Interface declaration requires a name");
        return nullptr;
    }
    ASTInterfaceMethod* methods = method_count
        ? static_cast<ASTInterfaceMethod*>(arena_alloc(parser->arena,
                                                       method_count * sizeof(ASTInterfaceMethod)))
        : nullptr;
    ASTInterfaceField* fields = field_count
        ? static_cast<ASTInterfaceField*>(arena_alloc(parser->arena,
                                                      field_count * sizeof(ASTInterfaceField)))
        : nullptr;
    ASTTypeExpr** bases = base_count
        ? static_cast<ASTTypeExpr**>(arena_alloc(parser->arena,
                                                base_count * sizeof(ASTTypeExpr*)))
        : nullptr;
    if ((method_count > 0 && !methods) || (field_count > 0 && !fields) ||
        (base_count > 0 && !bases)) {
        return nullptr;
    }
    size_t method_index = 0;
    size_t field_index = 0;
    size_t base_index = 0;
    for (int i = 0; i < count; i++) {
        ASTGrammarPayloadKind const kind = grammar_payload_kind(elements[i]);
        if (kind == AST_GRAMMAR_INTERFACE_METHOD) {
            if (!methods || method_index >= method_count) return nullptr;
            ASTInterfaceItem const* item = (ASTInterfaceItem*)elements[i];
            if (!item) return nullptr;
            methods[method_index++] = item->as.method;
        } else if (kind == AST_GRAMMAR_INTERFACE_FIELD) {
            if (!fields || field_index >= field_count) return nullptr;
            ASTInterfaceItem const* item = (ASTInterfaceItem*)elements[i];
            if (!item) return nullptr;
            fields[field_index++] = item->as.field;
        } else if (elements[i] && elements[i] != name_node &&
                   !is_sentinel_node(elements[i]) &&
                   kind != AST_GRAMMAR_GENERIC_PARAMS) {
            ASTTypeExpr* base = require_type_expr_node(
                parser, elements[i], "Invalid base interface type");
            if (!base) return nullptr;
            if (!bases || base_index >= base_count) return nullptr;
            bases[base_index++] = base;
        }
    }
    bind_trait_decl_types(generics, bases, base_count, methods, method_count, fields, field_count);
    return (ASTNode*)ast_interface_decl(
        parser->arena, name, name_length, generics ? generics->params : nullptr,
        generics ? generics->count : 0, bases, base_count, methods, method_count,
        fields, field_count, loc.to_legacy());
}

ASTNode* action_build_impl_decl_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) return nullptr;
    ASTGenericParamList const* generics = nullptr;
    ASTTypeExpr* first_type = nullptr;
    ASTTypeExpr* second_type = nullptr;
    size_t method_count = 0;
    for (int i = 0; i < count; i++) {
        ASTNode* node = elements[i];
        if (!node || is_sentinel_node(node)) continue;
        if (grammar_payload_kind(node) == AST_GRAMMAR_GENERIC_PARAMS) {
            generics = (ASTGenericParamList*)node;
        } else if (function_decl_from_node(node)) {
            method_count++;
        } else {
            ASTTypeExpr* type = require_type_expr_node(parser, node, "Invalid impl target type");
            if (!type) return nullptr;
            if (!first_type) {
                first_type = type;
            } else if (!second_type) {
                second_type = type;
            } else {
                llstar_error(parser, "Impl declaration has too many target types");
                return nullptr;
            }
        }
    }
    if (!first_type) {
        llstar_error(parser, "Impl declaration requires a target type");
        return nullptr;
    }
    ASTDecl** methods = method_count
        ? static_cast<ASTDecl**>(arena_alloc(parser->arena, method_count * sizeof(ASTDecl*)))
        : nullptr;
    if (method_count > 0 && !methods) return nullptr;
    size_t method_index = 0;
    for (int i = 0; i < count; i++) {
        if (ASTDecl* method = function_decl_from_node(elements[i])) {
            if (!methods || method_index >= method_count) return nullptr;
            ast_bind_generic_type_params_to_decl(
                method, generics ? generics->params : nullptr,
                generics ? generics->count : 0);
            for (size_t j = 0; j < method->as.func.param_count; j++) {
                ast_bind_generic_type_params(method->as.func.params[j].type_expr,
                                             generics ? generics->params : nullptr,
                                             generics ? generics->count : 0);
            }
            ast_bind_generic_type_params(method->as.func.return_type_expr,
                                         generics ? generics->params : nullptr,
                                         generics ? generics->count : 0);
            methods[method_index++] = method;
        }
    }
    ASTTypeExpr* interface_type = second_type ? first_type : nullptr;
    ASTTypeExpr* target_type = second_type ? second_type : first_type;
    ast_bind_generic_type_params(target_type, generics ? generics->params : nullptr,
                                 generics ? generics->count : 0);
    ast_bind_generic_type_params(interface_type, generics ? generics->params : nullptr,
                                 generics ? generics->count : 0);
    const char* type_name = nullptr;
    size_t type_name_length = 0;
    const char* interface_name = nullptr;
    size_t interface_name_length = 0;
    if (!type_expr_base_name(target_type, &type_name, &type_name_length) ||
        (interface_type && !type_expr_base_name(interface_type, &interface_name,
                                                &interface_name_length))) {
        llstar_error(parser, "Impl types must have named bases");
        return nullptr;
    }
    return (ASTNode*)ast_impl_decl(
        parser->arena, type_name, type_name_length, generics ? generics->params : nullptr,
        generics ? generics->count : 0, target_type, interface_name, interface_name_length,
        interface_type, methods, method_count, target_type->location);
}

/**
 * if_stmt : 'if' expr block ('else' (if_stmt | block))?
 */
ASTNode* action_build_if_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 2) {
        return nullptr;
    }

    ASTExpr* cond = (ASTExpr*)elements[0];
    ASTStmt* then_br = (ASTStmt*)elements[1];
    ASTStmt* else_br = (count > 2) ? (ASTStmt*)elements[2] : nullptr;

    if (!cond || !then_br) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* stmt = ast_if_stmt_impl(parser->arena, cond, then_br, else_br, loc);
    return (ASTNode*)stmt;
}

/**
 * while_stmt : 'while' expr block
 */
ASTNode* action_build_while_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 2) {
        return nullptr;
    }

    ASTExpr* cond = (ASTExpr*)elements[0];
    ASTStmt* body = (ASTStmt*)elements[1];

    if (!cond || !body) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* stmt = ast_while_stmt_impl(parser->arena, cond, body, loc);
    return (ASTNode*)stmt;
}

/**
 * for_c_style : 'for' '(' for_init ';' expr ';' expr ')' block
 */
ASTNode* action_build_for_c_style_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 4) {
        return nullptr;
    }

    ASTStmt* init = (ASTStmt*)elements[0];
    ASTExpr* cond = (ASTExpr*)elements[1];
    ASTExpr* inc = (ASTExpr*)elements[2];
    ASTStmt* body = (ASTStmt*)elements[3];

    if (!body) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* stmt = ast_for_stmt_impl(parser->arena, init, cond, inc, body, loc);
    return (ASTNode*)stmt;
}

/**
 * for_in : 'for' pattern 'in' expr block
 */
ASTNode* action_build_for_in_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 3) {
        return nullptr;
    }

    ASTPattern* pattern = (ASTPattern*)elements[0];
    ASTExpr* iterable = (ASTExpr*)elements[1];
    ASTStmt* body = (ASTStmt*)elements[count - 1];
    if (!pattern || !iterable || !body) {
        return nullptr;
    }

    ASTExpr* range_end = nullptr;
    bool range_inclusive = false;
    if (iterable->type == EXPR_BINARY) {
        if (iterable->as.binary.op == ASTTokenKind::DOT_DOT) {
            range_end = iterable->as.binary.right;
            iterable = iterable->as.binary.left;
        } else if (iterable->as.binary.op == ASTTokenKind::DOT_DOT_EQ) {
            range_end = iterable->as.binary.right;
            iterable = iterable->as.binary.left;
            range_inclusive = true;
        }
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* stmt = ast_for_in_stmt_pattern_impl(parser->arena, pattern, iterable, range_end,
                                                 range_inclusive, body, loc);
    return (ASTNode*)stmt;
}

/**
 * match_arm : pattern (if expr)? '=>' (expr | block) ','?
 *
 * Elements layout:
 * - elements[0] = pattern (ASTPattern*)
 * - If guard present: elements[1] = guard condition (ASTExpr*)
 * - elements[count-1] = body (ASTExpr* or ASTStmt*)
 */
ASTNode* action_build_match_arm_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 2) {
        return nullptr;
    }

    ASTPattern* pattern = (ASTPattern*)elements[0];
    if (!pattern) {
        return nullptr;
    }

    // Determine if we have a guard condition
    // With guard: count >= 3 (pattern, guard_expr, body)
    // Without guard: count == 2 (pattern, body)
    ASTExpr* guard_condition = nullptr;
    int body_index = 1;

    if (count >= 3) {
        // We have a guard - check if elements[1] looks like an expression (guard)
        // and elements[2] is the body
        ASTNode* potential_guard = elements[1];
        ASTNode const* potential_body = elements[2];

        // If potential_body is non-null, then elements[1] is the guard
        if (potential_body != nullptr) {
            guard_condition = (ASTExpr*)potential_guard;
            body_index = 2;
        }
    }

    // Get the body - can be expression or block
    ASTNode* body_node = elements[body_index];
    if (!body_node) {
        return nullptr;
    }

    ASTExpr* value = nullptr;
    ASTStmt* body = nullptr;
    bool is_block = false;

    // Determine if body is a block statement or expression
    // Block statements have type STMT_BLOCK
    ASTStmt* maybe_stmt = (ASTStmt*)body_node;
    if (maybe_stmt->type == STMT_BLOCK) {
        is_block = true;
        body = maybe_stmt;
    } else {
        // Treat as expression
        value = (ASTExpr*)body_node;
    }

    // If we have a guard, wrap the pattern in a guard pattern
    if (guard_condition) {
        ParserTokenLocation const loc = ParserTokenLocation::from_legacy(pattern->location);
        pattern = ast_pattern_guard_impl(parser->arena, pattern, guard_condition, loc);
    }

    ASTMatchArm* arm = ast_match_arm_impl(parser->arena, pattern, value, body, is_block);
    return (ASTNode*)arm;
}

/**
 * match_stmt : 'match' expr '{' match_arm* '}'
 *
 * Elements layout:
 * - elements[0] = subject expression (ASTExpr*)
 * - elements[1..count-1] = match arms (ASTMatchArm*)
 */
ASTNode* action_build_match_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    // First element is the subject expression
    ASTExpr* subject = (ASTExpr*)elements[0];
    if (!subject) {
        return nullptr;
    }

    // Remaining elements are match arms
    size_t const arm_count = (count > 1) ? (size_t)(count - 1) : 0;
    ASTMatchArm* arms = nullptr;

    if (arm_count > 0) {
        arms = static_cast<decltype(arms)>(arena_alloc(parser->arena, arm_count * sizeof(ASTMatchArm)));
        if (!arms) {
            return nullptr;
        }

        for (size_t i = 0; i < arm_count; i++) {
            ASTMatchArm const* arm = (ASTMatchArm*)elements[i + 1];
            if (arm) {
                arms[i] = *arm;
            } else {
                // Initialize with empty arm
                arms[i].pattern = nullptr;
                arms[i].value = nullptr;
                arms[i].body = nullptr;
                arms[i].is_block = false;
            }
        }
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));

    // Create match expression
    ASTExpr* match_expr = ast_match_expr_impl(parser->arena, subject, arms, arm_count, loc);
    if (!match_expr) {
        return nullptr;
    }
    // Retain the closing `}` exclusive end (most recent RBRACE in history).
    int const history_size = llstar_get_token_history_size_impl(parser);
    for (int i = history_size - 1; i >= 0; --i) {
        ParserTokenView const token = llstar_history_token_view(parser, history_size - 1 - i);
        if (!token.is(TOKEN_RBRACE)) continue;
        ParserTokenLocation end = token.location;
        end.column += token.lexeme.size();
        end.offset += token.lexeme.size();
        match_expr->as.match.end_location = end.to_legacy();
        break;
    }

    // Wrap in expression statement for use as statement
    ASTStmt* stmt = ast_expr_stmt_impl(parser->arena, match_expr, loc);
    return (ASTNode*)stmt;
}

/**
 * return_stmt : 'return' expr? ';'
 */
ASTNode* action_build_return_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    ASTExpr* value = (count > 0) ? (ASTExpr*)elements[0] : nullptr;

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* stmt = ast_return_stmt_impl(parser->arena, value, loc);
    return (ASTNode*)stmt;
}

ASTNode* action_build_break_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    (void)elements;
    (void)count;
    if (!parser) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    return (ASTNode*)ast_break_stmt_impl(parser->arena, loc);
}

ASTNode* action_build_continue_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    (void)elements;
    (void)count;
    if (!parser) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    return (ASTNode*)ast_continue_stmt_impl(parser->arena, loc);
}

ASTNode* action_build_expr_stmt_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    ASTExpr* expr = (ASTExpr*)elements[0];
    if (!expr) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    return (ASTNode*)ast_expr_stmt_impl(parser->arena, expr, loc);
}

/**
 * block : '{' statement* '}'
 */
ASTNode* action_build_block_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    // Convert elements to statement array
    ASTStmt** stmts = nullptr;
    int stmt_count = 0;

    if (count > 0) {
        stmts = static_cast<decltype(stmts)>(arena_alloc(parser->arena, sizeof(ASTStmt*) * count));
        for (int i = 0; i < count; i++) {
            if (!elements[i] || is_sentinel_node(elements[i])) {
                continue;
            }
            ASTStmt* stmt = (ASTStmt*)elements[i];
            if (stmt) {
                stmts[stmt_count++] = stmt;
            }
        }
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTStmt* block = ast_block_stmt_impl(parser->arena, stmts, stmt_count, loc);
    return (ASTNode*)block;
}

// Expression actions

/**
 * binary_chain : left_expr (operator right_expr)*
 *
 * Extract operators from token history
 */
ASTNode* action_build_binary_chain_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    ASTExpr* exprs[64];
    int expr_count = 0;
    for (int i = 0; i < count && expr_count < (int)(sizeof(exprs) / sizeof(exprs[0])); i++) {
        if (!elements[i] || is_sentinel_node(elements[i])) {
            continue;
        }
        exprs[expr_count++] = (ASTExpr*)elements[i];
    }

    if (expr_count < 1) {
        return nullptr;
    }

    ASTExpr* result = exprs[0];
    const int operator_count_needed = expr_count - 1;
    if (operator_count_needed <= 0) {
        return (ASTNode*)result;
    }

    ParserTokenView operators[64];
    int operator_count = 0;
    int const rule_id = current_rule_id(parser);
    int const history_size = llstar_get_token_history_size_impl(parser);
    for (int i = 0; i < history_size &&
                    operator_count < (int)(sizeof(operators) / sizeof(operators[0])); i++) {
        ParserTokenView const token = llstar_history_token_view(parser, history_size - 1 - i);
        if (token.is_valid() && token_matches_binary_chain_rule(rule_id, token.type)) {
            operators[operator_count++] = token;
        }
    }

    int const start_index =
        operator_count > operator_count_needed ? operator_count - operator_count_needed : 0;
    if (binary_chain_debug_enabled()) {
        fprintf(stderr, "[llstar-binary] rule=%d expr_count=%d needed=%d found=%d start=%d\n",
                rule_id, expr_count, operator_count_needed, operator_count, start_index);
        for (int i = 0; i < history_size; i++) {
            ParserTokenView const token = ParserTokenView::from(
                llstar_get_token_from_history_impl(parser, history_size - 1 - i));
            if (!token.is_valid()) {
                continue;
            }
            fprintf(stderr, "  hist[%d]=%s '%.*s'\n", i,
                    vj::lexer::token_type_name_impl(token.type).data(),
                    (int)token.lexeme.size(),
                    token.lexeme.empty() ? "" : token.lexeme.data());
        }
    }
    for (int i = 1; i < expr_count; i++) {
        ASTExpr* right = exprs[i];
        ParserTokenView op_token{};
        int const operator_index = start_index + (i - 1);
        if (operator_index >= 0 && operator_index < operator_count) {
            op_token = operators[operator_index];
        }

        ParserTokenKind const op = op_token.is_valid() ? op_token.type
                                                        : parser_token_kind(TOKEN_PLUS);
        ParserTokenLocation const loc = op_token.is_valid()
                                            ? op_token.location
                                            : ParserTokenLocation::from_legacy(get_location(parser));
        if (token_is_assignment_operator(op)) {
            result = ast_assign_expr_impl(parser->arena, result, op, right, loc);
        } else {
            result = ast_binary_expr_impl(parser->arena, result, op, right, loc);
        }
    }

    return (ASTNode*)result;
}

/**
 * unary : operator expr
 */
ASTNode* action_build_unary_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    ASTExpr* operand = (ASTExpr*)elements[0];
    if (!operand) {
        return nullptr;
    }

    // Find unary operator in history
    ParserTokenView op_token = find_recent_token(parser, parser_token_kind(TOKEN_MINUS), 3);
    if (!op_token.is_valid()) {
        op_token = find_recent_token(parser, parser_token_kind(TOKEN_PLUS), 3);
    }
    if (!op_token.is_valid()) {
        op_token = find_recent_token(parser, parser_token_kind(TOKEN_NOT), 3);
    }

    ParserTokenKind const op = op_token.is_valid() ? op_token.type
                                         : parser_token_kind(TOKEN_MINUS);
    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    if (op == parser_token_kind(TOKEN_MINUS) && operand->type == EXPR_INTEGER &&
        operand->as.integer_lit.requires_unary_minus &&
        operand->as.integer_lit.value == LLONG_MIN) {
        operand->as.integer_lit.requires_unary_minus = false;
        operand->location = loc.to_legacy();
        return (ASTNode*)operand;
    }
    ASTExpr* expr = ast_unary_expr_impl(parser->arena, op, operand, true,
                                        loc);
    return (ASTNode*)expr;
}

/**
 * call : callee '(' arg_list? ')'
 */
ASTNode* action_build_call_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    ASTExpr* callee = (ASTExpr*)elements[0];
    if (!callee) {
        return nullptr;
    }

    // Collect arguments (all elements except first)
    ASTExpr** args = nullptr;
    int const arg_count = count - 1;

    if (arg_count > 0) {
        args = static_cast<decltype(args)>(arena_alloc(parser->arena, sizeof(ASTExpr*) * arg_count));
        for (int i = 0; i < arg_count; i++) {
            args[i] = (ASTExpr*)elements[i + 1];
        }
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTExpr* expr = ast_call_expr_impl(parser->arena, callee, args, arg_count, loc);
    return (ASTNode*)expr;
}

/**
 * index : array '[' index_expr ']'
 */
ASTNode* action_build_index_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 2) {
        return nullptr;
    }

    ASTExpr* array = (ASTExpr*)elements[0];
    ASTExpr* index = (ASTExpr*)elements[1];

    if (!array || !index) {
        return nullptr;
    }

    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
    ASTExpr* expr = ast_index_expr_impl(parser->arena, array, index, loc);
    return (ASTNode*)expr;
}

/**
 * field : object '.' field_name
 */
ASTNode* action_build_field_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser || count < 1) {
        return nullptr;
    }

    ASTExpr* object = (ASTExpr*)elements[0];
    if (!object) {
        return nullptr;
    }

    // Find field name (identifier after dot)
    ParserTokenView const field_token = find_identifier_token(parser);
    const char* field_name = field_token.is_valid() ? field_token.lexeme.data() : "field";
    size_t const name_len = field_token.is_valid() ? field_token.lexeme.size() : 5;

    ParserTokenLocation const loc = field_token.is_valid()
                                        ? field_token.location
                                        : ParserTokenLocation::from_legacy(get_location(parser));
    ASTExpr* expr = ast_member_expr_impl(parser->arena, object, field_name, name_len, loc);
    return (ASTNode*)expr;
}

/**
 * literal : number | string | bool | null | undefined
 *
 * Extract literal value from token history
 */
static ASTExpr* action_build_literal_from_token(LLStarParser* parser,
                                                 ParserTokenView token,
                                                 ParserTokenLocation loc) {
    ASTExpr* expr = nullptr;
    switch (token.type) {
        case parser_token_kind(TOKEN_INTEGER): {
            long long const value = 0;
            if (!token.lexeme.empty()) {
                char normalized[256];
                size_t const len = token.lexeme.size() < sizeof(normalized) - 1
                                       ? token.lexeme.size() : sizeof(normalized) - 1;
                size_t out_len = 0;
                for (size_t i = 0; i < len; i++) {
                    if (token.lexeme[i] != '_') normalized[out_len++] = token.lexeme[i];
                }
                normalized[out_len] = '\0';
                ASTExpr* parsed = make_integer_literal(
                    parser, normalized, 10, loc);
                if (parsed) expr = parsed;
            }
            if (!expr) expr = ast_integer_lit_impl(parser->arena, value, loc);
            break;
        }
        case parser_token_kind(TOKEN_HEX):
        case parser_token_kind(TOKEN_BINARY):
        case parser_token_kind(TOKEN_OCTAL): {
            char normalized[256];
            size_t const len = token.lexeme.size() < sizeof(normalized) - 1
                                   ? token.lexeme.size() : sizeof(normalized) - 1;
            size_t out_len = 0;
            for (size_t i = 0; i < len; i++) {
                if (token.lexeme[i] != '_') normalized[out_len++] = token.lexeme[i];
            }
            normalized[out_len] = '\0';
            int base = 8;
            if (token.is(TOKEN_HEX)) {
                base = 16;
            } else if (token.is(TOKEN_BINARY)) {
                base = 2;
            }
            const char* digits = normalized;
            if (out_len >= 2 && normalized[0] == '0' &&
                (normalized[1] == 'x' || normalized[1] == 'X' || normalized[1] == 'b' ||
                 normalized[1] == 'B' || normalized[1] == 'o' || normalized[1] == 'O')) {
                digits += 2;
            }
            expr = make_integer_literal(
                parser, digits, base, loc);
            break;
        }
        case parser_token_kind(TOKEN_FLOAT): {
            double value = 0.0;
            if (!token.lexeme.empty()) {
                char normalized[256];
                size_t const len = token.lexeme.size() < sizeof(normalized) - 1
                                       ? token.lexeme.size() : sizeof(normalized) - 1;
                size_t out_len = 0;
                for (size_t i = 0; i < len; i++) {
                    if (token.lexeme[i] != '_') normalized[out_len++] = token.lexeme[i];
                }
                normalized[out_len] = '\0';
                value = strtod(normalized, nullptr);
            }
            expr = ast_float_lit_impl(parser->arena, value, loc);
            break;
        }
        case parser_token_kind(TOKEN_STRING):
        case parser_token_kind(TOKEN_CHAR): {
            const char* raw_value = token.lexeme.data();
            size_t raw_length = token.lexeme.size();
            const bool is_template = raw_length >= 2 && raw_value[0] == '`' && raw_value[raw_length - 1] == '`';
            if (raw_length >= 2 &&
                ((raw_value[0] == '"' && raw_value[raw_length - 1] == '"') ||
                 (raw_value[0] == '\'' && raw_value[raw_length - 1] == '\'') ||
                 (raw_value[0] == '`' && raw_value[raw_length - 1] == '`'))) {
                raw_value++;
                raw_length -= 2;
            }
            if (is_template) {
                std::size_t error_offset = 0;
                const auto decoded = vj_decode_template_text({raw_value, raw_length}, true, &error_offset);
                if (!decoded) {
                    llstar_error_in_source_impl(parser, token.location,
                        {token.lexeme.data(), static_cast<std::size_t>(raw_value - token.lexeme.data()) + error_offset},
                        "Invalid template escape");
                    return nullptr;
                }
                char* value = static_cast<char*>(arena_alloc(parser->arena, decoded->size() + 1));
                if (!value) return nullptr;
                std::memcpy(value, decoded->data(), decoded->size());
                value[decoded->size()] = '\0';
                expr = ast_string_lit_impl(parser->arena, value, decoded->size(), loc);
                break;
            }
            size_t unescaped_len;
            const char* value = unescape_string_lit(parser->arena, raw_value, raw_length,
                                                     &unescaped_len);
            expr = value ? ast_string_lit_impl(parser->arena, value, unescaped_len, loc)
                         : ast_string_lit_impl(parser->arena, raw_value, raw_length, loc);
            break;
        }
        case parser_token_kind(TOKEN_KW_TRUE):
            expr = ast_bool_lit_impl(parser->arena, true, loc);
            break;
        case parser_token_kind(TOKEN_KW_FALSE):
            expr = ast_bool_lit_impl(parser->arena, false, loc);
            break;
        case parser_token_kind(TOKEN_KW_NULL):
        case parser_token_kind(TOKEN_KW_UNDEFINED):
            expr = ast_null_lit_impl(parser->arena, loc);
            if (expr) expr->as.null_literal_is_undefined =
                token.is(TOKEN_KW_UNDEFINED);
            break;
        default:
            expr = ast_integer_lit_impl(parser->arena, 0, loc);
            break;
    }
    return expr;
}

ASTNode* action_build_literal_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    (void)elements;
    (void)count;

    // Find literal token in recent history
    ParserTokenView token{};
    int const history_size = llstar_get_token_history_size(parser);

    for (int i = 0; i < 5 && i < history_size; i++) {
        ParserTokenView const view = llstar_history_token_view(parser, i);
        if (view.is(TOKEN_INTEGER) || view.is(TOKEN_HEX) ||
            view.is(TOKEN_BINARY) || view.is(TOKEN_OCTAL) ||
            view.is(TOKEN_FLOAT) || view.is(TOKEN_STRING) ||
            view.is(TOKEN_CHAR) || view.is(TOKEN_KW_TRUE) ||
            view.is(TOKEN_KW_FALSE) || view.is(TOKEN_KW_NULL) ||
            view.is(TOKEN_KW_UNDEFINED)) {
            token = view;
            break;
        }
    }

    if (!token.is_valid()) {
        // Default to integer 0
        ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
        return (ASTNode*)ast_integer_lit_impl(parser->arena, 0, loc);
    }

    ParserTokenLocation const loc = token.location;
    return (ASTNode*)action_build_literal_from_token(parser, token, loc);
}

/**
 * identifier : IDENTIFIER
 *
 * Extract identifier from token history
 */
ASTNode* action_build_identifier_cpp_impl(LLStarParser* parser, ASTNode** elements, int count) {
    if (!parser) {
        return nullptr;
    }

    (void)elements;
    (void)count;

    // Find identifier token in history
    ParserTokenView const token = find_identifier_token(parser);

    if (!token.is_valid()) {
        // Default identifier
        ParserTokenLocation const loc = ParserTokenLocation::from_legacy(get_location(parser));
        return (ASTNode*)ast_identifier_impl(parser->arena, "id", 2, loc);
    }

    ParserTokenLocation const loc = token.location;
    ASTExpr* expr = ast_identifier_impl(parser->arena, token.lexeme.data(), token.lexeme.size(), loc);
    return (ASTNode*)expr;
}

}  // namespace vj::parser
