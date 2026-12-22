/**
 * @file llstar_parser.cpp
 * @brief LL(*) Parser implementation for VJ Language
 */

#include "vj/llstar_parser.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/parser_comments.hpp"
#include "vj/token.hpp"
#include "vj/template_string.hpp"

using enum Visibility;
using enum ASTPatternKind;
using enum ASTGrammarPayloadKind;
using enum ASTTypeExprKind;
using enum ASTWorkflowControlKind;
#include "vj/lexer.hpp"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/preprocessor.hpp"
#include "vj/token_stream.hpp"
#include "vj/parser/token_stream_impl.hpp"
#include "vj/parse_state.hpp"
#include "vj/memo_table.hpp"
#include "vj/grammar.hpp"
#include "vj/parser/grammar_impl.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/module.hpp"

#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cassert>
#include <cstdlib>
#include <climits>
#include <cstdint>
#include <utility>
#include <vector>
#include "vj/parser/llstar_rule_impl.hpp"
#include "vj/parser/llstar_parser_impl.hpp"
#include "vj/parser/llstar_parse_impl.hpp"
#include "vj/parser/llstar_engine_impl.hpp"
#include "vj/parser/parse_state.hpp"
#include "vj/parser/llstar_util_impl.hpp"
#include "vj/llstar_view.hpp"
#include "vj/parser/grammar_impl.hpp"
#include "vj/parser/token_view.hpp"
#include "vj/lexer/token.hpp"
#include "vj/parser/parse_state_impl.hpp"
#include "vj/parser/ast_patterns_impl.hpp"
#include "vj/parser/ast_type_impl.hpp"
#include "vj/parser/ast_expr_impl.hpp"
#include "vj/parser/ast_stmt_impl.hpp"
#include "vj/parser/ast_program_impl.hpp"
#include "vj/parser/ast_decl_core_impl.hpp"
#include "vj/parser/ast_decl_types_impl.hpp"
#include "vj/parser/ast_decl_generic_impl.hpp"
#include "vj/parser/ast_workflow_impl.hpp"

using vj::parser::llstar_parse_declaration_impl;
using vj::parser::llstar_parse_expression_impl;
using vj::parser::llstar_parse_rule_impl;
using vj::parser::llstar_parse_statement_impl;
using vj::parser::llstar_adaptive_predict_impl;
using vj::parser::llstar_parse_alternative_impl;
using vj::parser::llstar_parse_element_impl;
using vj::parser::llstar_parse_with_rule_impl;
using vj::parser::llstar_predict_alternative_impl;
using vj::parser::llstar_try_alternative_impl;
using vj::parser::llstar_consume_impl;
using vj::parser::llstar_clear_token_history_impl;
using vj::parser::llstar_current_token_impl;
using vj::parser::llstar_error_count_impl;
using vj::parser::llstar_error_expected_impl;
using vj::parser::llstar_error_impl;
using vj::parser::llstar_error_location_impl;
using vj::parser::llstar_error_message_impl;
using vj::parser::llstar_error_lexeme_impl;
using vj::parser::llstar_error_lexeme_length_impl;
using vj::parser::llstar_get_token_from_history_impl;
using vj::parser::llstar_get_token_history_size_impl;
using vj::parser::llstar_get_statistics_impl;
using vj::parser::llstar_has_errors_impl;
using vj::parser::llstar_lookahead_impl;
using vj::parser::llstar_match_impl;
using vj::parser::llstar_match_text_impl;
using vj::parser::llstar_memo_lookup_impl;
using vj::parser::llstar_memo_store_impl;
using vj::parser::llstar_recover_impl;
using vj::parser::llstar_reset_impl;
using vj::parser::llstar_set_recovery_impl;
using vj::parser::llstar_set_trace_impl;
using vj::parser::ParserTokenLocation;
using vj::parser::ParserTokenView;
using vj::parser::ParseStateView;
using vj::parser::ast_match_arm_impl;
using vj::lexer::TokenType;
using enum Precedence;

// Temporary error context until we have proper ErrorContext
struct ErrorContext {
    int error_count;
    bool editor_member_recovery;
    bool has_errors;
    bool first_error_valid;
    ParserTokenLocation first_error_location;
    const char* first_error_lexeme;
    size_t first_error_lexeme_length;
    char first_error_message[256];
    bool suppress_output;
    const char* pending_speculative_error_message;
    const char* pending_speculative_error_lexeme;
    size_t pending_speculative_error_lexeme_length;
    ParserTokenLocation pending_speculative_error_location;
    bool pending_speculative_error_valid;
    bool var_decl_saw_mut;
    ASTTypeExpr* var_decl_type_expr;
    bool var_decl_has_type_annotation;
    bool var_decl_has_initializer;
    bool decorator_error_reported;
    int function_depth;
    int loop_depth;
    bool suppress_struct_literal_in_condition;
    bool suppress_as_cast_in_workflow_publish;
    int pending_generic_closers;
    bool trace_enabled;
    bool recovery_enabled;
    bool speculating;
    int* rule_stack;
    int rule_stack_size;
    int rule_stack_capacity;
    Token** token_history;
    int token_history_size;
    int token_history_capacity;
    bool token_history_lazy;
    size_t memo_max_entries;
    size_t memo_decl_count;
#ifdef VJ_ENABLE_PARSER_STATS
    size_t memoization_hits;
    size_t memoization_misses;
    size_t backtrack_count;
    int max_lookahead_used;
    size_t alternatives_tried;
    size_t rule_invocations;
    size_t dfa_predictions;
    size_t dfa_hits;
    size_t memo_clears;
    size_t token_history_allocs;
#endif
};

static ErrorContext* error_context_create(Arena* arena) {
    ErrorContext* ctx = static_cast<ErrorContext*>(arena_alloc(arena, sizeof(ErrorContext)));
    ctx->error_count = 0;
    ctx->has_errors = false;
    ctx->first_error_valid = false;
    ctx->first_error_location = ParserTokenLocation{};
    ctx->first_error_lexeme = nullptr;
    ctx->first_error_lexeme_length = 0;
    ctx->first_error_message[0] = '\0';
    ctx->suppress_output = false;
    ctx->pending_speculative_error_message = nullptr;
    ctx->pending_speculative_error_lexeme = nullptr;
    ctx->pending_speculative_error_lexeme_length = 0;
    ctx->pending_speculative_error_location = ParserTokenLocation{};
    ctx->pending_speculative_error_valid = false;
    ctx->var_decl_saw_mut = false;
    ctx->var_decl_type_expr = nullptr;
    ctx->var_decl_has_type_annotation = false;
    ctx->var_decl_has_initializer = false;
    ctx->decorator_error_reported = false;
    ctx->function_depth = 0;
    ctx->loop_depth = 0;
    ctx->suppress_struct_literal_in_condition = false;
    ctx->suppress_as_cast_in_workflow_publish = false;
    ctx->pending_generic_closers = 0;
    ctx->trace_enabled = false;
    ctx->editor_member_recovery = false;
    ctx->recovery_enabled = true;
    ctx->speculating = false;
    ctx->rule_stack = nullptr;
    ctx->rule_stack_size = 0;
    ctx->rule_stack_capacity = 0;
    ctx->token_history = nullptr;
    ctx->token_history_size = 0;
    ctx->token_history_capacity = 16;
    ctx->token_history_lazy = true;
    ctx->memo_max_entries = 10000;
    ctx->memo_decl_count = 0;
    return ctx;
}

static void error_context_reset(ErrorContext* ctx) {
    if (!ctx) return;
    ctx->error_count = 0;
    ctx->has_errors = false;
    ctx->first_error_valid = false;
    ctx->first_error_location = ParserTokenLocation{};
    ctx->first_error_lexeme = nullptr;
    ctx->first_error_lexeme_length = 0;
    ctx->first_error_message[0] = '\0';
    ctx->pending_speculative_error_message = nullptr;
    ctx->pending_speculative_error_lexeme = nullptr;
    ctx->pending_speculative_error_lexeme_length = 0;
    ctx->pending_speculative_error_location = ParserTokenLocation{};
    ctx->pending_speculative_error_valid = false;
    ctx->var_decl_saw_mut = false;
    ctx->var_decl_type_expr = nullptr;
    ctx->var_decl_has_type_annotation = false;
    ctx->var_decl_has_initializer = false;
    ctx->decorator_error_reported = false;
    ctx->function_depth = 0;
    ctx->loop_depth = 0;
    ctx->suppress_struct_literal_in_condition = false;
    ctx->suppress_as_cast_in_workflow_publish = false;
    ctx->pending_generic_closers = 0;
    ctx->speculating = false;
    ctx->rule_stack = nullptr;
    ctx->rule_stack_size = 0;
    ctx->rule_stack_capacity = 0;
    ctx->token_history = nullptr;
    ctx->token_history_size = 0;
    ctx->token_history_capacity = 16;
    ctx->token_history_lazy = true;
    ctx->memo_max_entries = 10000;
    ctx->memo_decl_count = 0;
}

static ErrorContext* llstar_context(LLStarParser* parser) {
    if (!parser || !parser->state) return nullptr;
    return static_cast<ErrorContext*>(ParseStateView(parser->state).errors());
}

static const ErrorContext* llstar_context(const LLStarParser* parser) {
    if (!parser || !parser->state) return nullptr;
    return static_cast<const ErrorContext*>(ParseStateView(parser->state).errors());
}

static bool llstar_trace_enabled(const LLStarParser* parser) {
    if (!parser || !parser->state) return false;
    ErrorContext const* context =
        static_cast<const ErrorContext*>(ParseStateView(parser->state).errors());
    return context && context->trace_enabled;
}

static bool llstar_recovery_enabled(const LLStarParser* parser) {
    if (!parser || !parser->state) return false;
    ErrorContext const* context =
        static_cast<const ErrorContext*>(ParseStateView(parser->state).errors());
    return context && context->recovery_enabled;
}

static bool llstar_is_speculating(const LLStarParser* parser) {
    if (!parser || !parser->state) return false;
    ErrorContext const* context =
        static_cast<const ErrorContext*>(ParseStateView(parser->state).errors());
    return context && context->speculating;
}

static void llstar_set_speculating(LLStarParser* parser, bool enable) {
    if (ErrorContext* context = llstar_context(parser)) context->speculating = enable;
}

static void error_context_record_first(ErrorContext* ctx, ParserTokenLocation location,
                                       const char* lexeme, size_t lexeme_length,
                                       const char* message) {
    if (!ctx || ctx->first_error_valid) return;
    ctx->first_error_valid = true;
    ctx->first_error_location = location;
    ctx->first_error_lexeme = lexeme;
    ctx->first_error_lexeme_length = lexeme_length;
    if (message) {
        snprintf(ctx->first_error_message, sizeof(ctx->first_error_message), "%s", message);
    }
}

static void error_report(ErrorContext* ctx, int type, ParserTokenLocation loc, const char* fmt,  // NOLINT(cert-dcl50-cpp): format forwarding is required for parser diagnostics.
                         ...) {
    (void)type;
    (void)loc;
    ctx->has_errors = true;
    ctx->error_count++;

    // Simple error printing
    va_list args;
    va_start(args, fmt);
    if (!ctx->suppress_output) vfprintf(stderr, fmt, args);
    va_end(args);
    if (!ctx->suppress_output) fprintf(stderr, "\n");
}

static bool error_context_has_errors(ErrorContext* ctx) {
    return (ctx != nullptr) && ctx->has_errors;
}

static int error_context_count(ErrorContext* ctx) {
    return ctx ? ctx->error_count : 0;
}

static bool llstar_first_match_arm_is_array(const LLStarParser* parser) {
    ErrorContext const* context = parser && parser->state
        ? static_cast<const ErrorContext*>(ParseStateView(parser->state).errors()) : nullptr;
    if (!context || !context->token_history) return false;
    bool after_match = false;
    for (int i = 0; i + 1 < context->token_history_size; ++i) {
        Token const* token = context->token_history[i];
        Token const* next = context->token_history[i + 1];
        ParserTokenView const token_view = ParserTokenView::from(token);
        ParserTokenView const next_view = ParserTokenView::from(next);
        if (!token_view.is_valid()) continue;
        if (token_view.is(TOKEN_KW_MATCH)) {
            after_match = true;
            continue;
        }
        if (after_match && token_view.is(TOKEN_LBRACE)) {
            return next_view.is(TOKEN_LBRACKET);
        }
    }
    return false;
}

static ParserTokenLocation llstar_token_end(ParserTokenView token) {
    ParserTokenLocation end{};
    if (!token.is_valid()) return end;
    end = token.location;
    end.column += token.lexeme.size();
    end.offset += token.lexeme.size();
    return end;
}

static bool llstar_is_actionable_speculative_error(const char* message) {
    if (!message) return false;
    return strncmp(message, "Rest pattern must", 17) == 0 ||
           strncmp(message, "Range pattern must", 18) == 0 ||
           strncmp(message, "Expected identifier after '...' in array pattern", 48) == 0 ||
           strcmp(message, "Expected ']' after array type") == 0;
}

static void llstar_clear_pending_speculative_error(LLStarParser* parser) {
    if (!parser || !parser->state) return;
    ErrorContext* errors = static_cast<ErrorContext*>(ParseStateView(parser->state).errors());
    if (!errors) return;
    errors->pending_speculative_error_message = nullptr;
    errors->pending_speculative_error_lexeme = nullptr;
    errors->pending_speculative_error_lexeme_length = 0;
    errors->pending_speculative_error_location = ParserTokenLocation{};
    errors->pending_speculative_error_valid = false;
}

static void llstar_record_pending_speculative_error(LLStarParser* parser, const char* message) {
    if (!parser || !parser->state || !llstar_is_actionable_speculative_error(message)) {
        return;
    }
    ErrorContext* errors = static_cast<ErrorContext*>(ParseStateView(parser->state).errors());
    if (!errors) return;
    if (errors->pending_speculative_error_valid) return;
    ParserTokenView const current_view = llstar_current_token_view(parser);
    errors->pending_speculative_error_message = message;
    errors->pending_speculative_error_lexeme = current_view.is_valid()
        ? current_view.lexeme.data() : nullptr;
    errors->pending_speculative_error_lexeme_length = current_view.lexeme.size();
    ParserTokenLocation const location = current_view.is_valid()
        ? current_view.location : ParserTokenLocation{};
    errors->pending_speculative_error_location = location;
    errors->pending_speculative_error_valid = true;
}

static bool llstar_flush_pending_speculative_error(LLStarParser* parser) {
    if (!parser || !parser->state) {
        return false;
    }
    ErrorContext* errors = static_cast<ErrorContext*>(ParseStateView(parser->state).errors());
    if (!errors) return false;
    if (!errors->pending_speculative_error_valid) return false;
    ParserTokenLocation const location = errors->pending_speculative_error_location;
    error_context_record_first(
        errors, location,
        errors->pending_speculative_error_lexeme,
        errors->pending_speculative_error_lexeme_length,
        errors->pending_speculative_error_message ? errors->pending_speculative_error_message :
                                                     "Invalid syntax");
    error_report(
        errors, 0,
        location,
        "Parse error at line %d near '%.*s': %s",
        location.line,
        (int)errors->pending_speculative_error_lexeme_length,
        errors->pending_speculative_error_lexeme ? errors->pending_speculative_error_lexeme : "",
        errors->pending_speculative_error_message ? errors->pending_speculative_error_message :
                                                     "Invalid syntax");
    llstar_clear_pending_speculative_error(parser);
    return true;
}

static ASTNode* llstar_parse_postfix_direct(LLStarParser* parser);
static bool llstar_consume_token(LLStarParser* parser, vj::parser::ParserTokenKind type,
                                 const char* message);
static ASTTypeExpr* llstar_parse_type_expr_direct(LLStarParser* parser);
static ASTGenericArgList* llstar_parse_generic_arg_list_direct(LLStarParser* parser);
static void llstar_skip_newlines(LLStarParser* parser);
static bool llstar_consume_generic_closer(LLStarParser* parser, const char* message);
static bool llstar_identifier_like_token(vj::parser::ParserTokenKind type);

static ASTTypeExpr* llstar_parse_applied_type_direct(LLStarParser* parser, ASTTypeExpr* base,
                                                      ParserTokenLocation loc) {
    ErrorContext* context = llstar_context(parser);
    size_t arg_capacity = 4;
    size_t arg_count = 0;
    ASTTypeExpr** type_args = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, arg_capacity * sizeof(ASTTypeExpr*)));
    if (!type_args) {
        llstar_error_impl(parser, "Out of memory while parsing generic arguments");
        return nullptr;
    }
    do {
        if (arg_count >= arg_capacity) {
            size_t const new_capacity = arg_capacity * 2;
            ASTTypeExpr** grown_args = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, new_capacity * sizeof(ASTTypeExpr*)));
            if (!grown_args) {
                llstar_error_impl(parser, "Out of memory while growing generic arguments");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown_args), reinterpret_cast<const void*>(type_args),
                   arg_count * sizeof(ASTTypeExpr*));
            type_args = grown_args;
            arg_capacity = new_capacity;
        }
        llstar_skip_newlines(parser);
        type_args[arg_count] = llstar_parse_type_expr_direct(parser);
        if (!type_args[arg_count]) return nullptr;
        arg_count++;
        llstar_skip_newlines(parser);
    } while ((!context || context->pending_generic_closers == 0) &&
             llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA)));

    if (!llstar_consume_generic_closer(parser, "Expected '>' after type arguments")) {
        return nullptr;
    }
    return ast_type_applied_impl(parser->arena, base, type_args, arg_count, loc);
}

static ASTTypeExpr* llstar_parse_named_type_from_token(LLStarParser* parser,
                                                       ParserTokenView base) {
    char qualified_name[512];
    size_t qualified_len = base.lexeme.size() < sizeof(qualified_name) - 1
                               ? base.lexeme.size() : sizeof(qualified_name) - 1;
    memcpy(qualified_name, base.lexeme.data(), qualified_len);
    while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
        ParserTokenView const segment =
            ParserTokenView::from(llstar_current_token_impl(parser));
        if (!segment.is_valid() || !llstar_identifier_like_token(segment.type)) {
            llstar_error_impl(parser, "Expected type name after '.'");
            return nullptr;
        }
        if (qualified_len + 1 + segment.lexeme.size() >= sizeof(qualified_name)) {
            llstar_error_impl(parser, "Qualified type name is too long");
            return nullptr;
        }
        qualified_name[qualified_len++] = '.'; // NOLINT(clang-analyzer-security.ArrayBound): the length check above reserves the separator and segment.
        memcpy(qualified_name + qualified_len, segment.lexeme.data(), segment.lexeme.size());
        qualified_len += segment.lexeme.size();
        llstar_consume_impl(parser);
    }
    char* qualified_copy = static_cast<char*>(arena_alloc(parser->arena, qualified_len + 1));
    if (!qualified_copy) {
        llstar_error_impl(parser, "Out of memory while parsing type name");
        return nullptr;
    }
    memcpy(qualified_copy, qualified_name, qualified_len);
    qualified_copy[qualified_len] = '\0';
    ParserTokenLocation const loc = base.location;
    ASTTypeExpr* type = ast_type_named_impl(parser->arena, qualified_copy, qualified_len, loc);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        type = llstar_parse_applied_type_direct(parser, type, loc);
    }
    return type;
}

static ASTTypeExpr* llstar_parse_union_type_direct(LLStarParser* parser, ASTTypeExpr* first,
                                                    ParserTokenLocation loc) {
    size_t member_capacity = 4;
    size_t member_count = 1;
    ASTTypeExpr** members = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, member_capacity * sizeof(ASTTypeExpr*)));
    if (!members) {
        llstar_error_impl(parser, "Out of memory while parsing union type");
        return nullptr;
    }
    members[0] = first;
    do {
        if (member_count >= member_capacity) {
            member_capacity *= 2;
            ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, member_capacity * sizeof(ASTTypeExpr*)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing union type");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(members),
                   member_count * sizeof(ASTTypeExpr*));
            members = grown;
        }
        ASTTypeExpr* member = llstar_parse_type_expr_direct(parser);
        if (!member) {
            llstar_error_impl(parser, "Expected type after '|'");
            return nullptr;
        }
        members[member_count++] = member;
    } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR)));
    return ast_type_union_impl(parser->arena, members, member_count, loc);
}

static bool llstar_consume_generic_closer(LLStarParser* parser, const char* message) {
    ErrorContext* context = llstar_context(parser);
    if (context && context->pending_generic_closers > 0) {
        context->pending_generic_closers--;
        return true;
    }
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_GREATER))) return true;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_RIGHT_SHIFT))) {
        if (context) context->pending_generic_closers = 1;
        return true;
    }
    llstar_error_impl(parser, message);
    return false;
}
static ASTExpr* llstar_parse_interpolated_string_direct(LLStarParser* parser);
static ASTExpr* llstar_parse_match_expr_direct(LLStarParser* parser);
static ASTPattern* llstar_parse_pattern_direct(LLStarParser* parser);
static ASTPattern* llstar_parse_pattern_primary_direct(LLStarParser* parser);
static ASTNode* llstar_parse_enum_decl_direct(LLStarParser* parser);
static ASTNode* llstar_parse_struct_decl_direct(LLStarParser* parser);
static bool llstar_parse_visibility_prefix(LLStarParser* parser, VisibilityInfo* visibility);
static bool llstar_parse_enum_variant_value(LLStarParser* parser, ASTEnumVariant* variant,
                                            ParserTokenLocation* location);
static bool llstar_parse_ast_param_list(LLStarParser* parser, bool enclosed, bool require_type,
                                        bool allow_defaults, ASTParam** out_params,
                                        size_t* out_count, bool* out_variadic);

static bool llstar_append_child(LLStarParser* parser, ASTNode*** children,
                                int* child_count, ASTNode* child) {
    if (!parser || !children || !child_count) {
        return false;
    }

    if (*children == nullptr) {
        *children = static_cast<ASTNode**>(arena_alloc(parser->arena, sizeof(ASTNode*) * 16));
        if (!*children) {
            return false;
        }
    } else if ((*child_count % 16) == 0) {
        ASTNode** grown = static_cast<ASTNode**>(
            arena_alloc(parser->arena, sizeof(ASTNode*) * (*child_count + 16)));
        if (!grown) {
            return false;
        }
        memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(*children),
               sizeof(ASTNode*) * (*child_count));
        *children = grown;
    }

    (*children)[(*child_count)++] = child;
    return true;
}

static bool llstar_push_rule(LLStarParser* parser, int rule_id) {
    ErrorContext* context = llstar_context(parser);
    if (!parser || !context) {
        return false;
    }

    if (!context->rule_stack || context->rule_stack_size >= context->rule_stack_capacity) {
        int const new_capacity =
            context->rule_stack_capacity == 0 ? 32 : context->rule_stack_capacity * 2;
        int* grown = static_cast<int*>(arena_alloc(parser->arena, sizeof(int) * new_capacity));
        if (!grown) {
            return false;
        }
        if (context->rule_stack && context->rule_stack_size > 0) {
            memcpy(grown, context->rule_stack, sizeof(int) * context->rule_stack_size);
        }
        context->rule_stack = grown;
        context->rule_stack_capacity = new_capacity;
    }

    context->rule_stack[context->rule_stack_size++] = rule_id;
    return true;
}

static void llstar_pop_rule(LLStarParser* parser) {
    ErrorContext* context = llstar_context(parser);
    if (context && context->rule_stack_size > 0) {
        context->rule_stack_size--;
    }
}

static bool llstar_check_token(LLStarParser* parser, vj::parser::ParserTokenKind type) {
    return llstar_current_token_view(parser).is(type);
}

static bool llstar_import_specifier_name_token(vj::parser::ParserTokenKind type) {
    return type == TokenType::IDENTIFIER ||
           (type >= TokenType::KW_IF && type <= TokenType::KW_EFFECT);
}

static bool llstar_identifier_like_token(vj::parser::ParserTokenKind type) {
    return type == TokenType::IDENTIFIER || type == TokenType::KW_NEW ||
           type == TokenType::KW_GET || type == TokenType::KW_SET ||
           type == TokenType::KW_DELETE || type == TokenType::KW_TYPE;
}

static bool llstar_member_name_token(vj::parser::ParserTokenKind type) {
    return llstar_identifier_like_token(type) || type == TokenType::KW_TRY ||
           type == TokenType::KW_USE;
}

static bool llstar_function_name_token(vj::parser::ParserTokenKind type) {
    return llstar_identifier_like_token(type) || type == TokenType::KW_USE;
}

static void llstar_skip_newlines(LLStarParser* parser) {
    while (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_NEWLINE))) {
        llstar_consume_impl(parser);
    }
}

static bool llstar_is_nested_inside_block(LLStarParser* parser) {
    ErrorContext* context = llstar_context(parser);
    if (!context || !context->rule_stack || context->rule_stack_size <= 0) {
        return false;
    }

    return context->rule_stack[context->rule_stack_size - 1] == RULE_BLOCK;
}

static bool llstar_token_allows_leading_newline(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::COMMA:
        case TokenType::RPAREN:
        case TokenType::RBRACKET:
        case TokenType::RBRACE:
        case TokenType::OR:
        case TokenType::AND:
        case TokenType::EQUAL:
        case TokenType::NOT_EQUAL:
        case TokenType::LESS:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER:
        case TokenType::GREATER_EQUAL:
        case TokenType::PLUS:
        case TokenType::MINUS:
        case TokenType::STAR:
        case TokenType::SLASH:
        case TokenType::MODULO:
        case TokenType::BIT_AND:
        case TokenType::BIT_OR:
        case TokenType::BIT_XOR:
        case TokenType::LEFT_SHIFT:
        case TokenType::RIGHT_SHIFT:
        case TokenType::QUESTION_QUESTION:
        case TokenType::DOT_DOT:
        case TokenType::DOT_DOT_EQ:
            return true;
        default:
            return false;
    }
}

static Precedence llstar_expr_precedence(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::ASSIGN:
        case TokenType::PLUS_ASSIGN:
        case TokenType::MINUS_ASSIGN:
        case TokenType::STAR_ASSIGN:
        case TokenType::SLASH_ASSIGN:
        case TokenType::MODULO_ASSIGN:
            return PREC_ASSIGNMENT;
        case TokenType::QUESTION:
        case TokenType::QUESTION_COLON:
            return PREC_TERNARY;
        case TokenType::QUESTION_QUESTION:
            return PREC_COALESCE;
        case TokenType::OR:
            return PREC_OR;
        case TokenType::AND:
            return PREC_AND;
        case TokenType::BIT_OR:
            return PREC_BIT_OR;
        case TokenType::BIT_XOR:
            return PREC_BIT_XOR;
        case TokenType::BIT_AND:
            return PREC_BIT_AND;
        case TokenType::EQUAL:
        case TokenType::NOT_EQUAL:
            return PREC_EQUALITY;
        case TokenType::LESS:
        case TokenType::LESS_EQUAL:
        case TokenType::GREATER:
        case TokenType::GREATER_EQUAL:
            return PREC_COMPARISON;
        case TokenType::DOT_DOT:
        case TokenType::DOT_DOT_EQ:
            return PREC_RANGE;
        case TokenType::LEFT_SHIFT:
        case TokenType::RIGHT_SHIFT:
            return PREC_SHIFT;
        case TokenType::PLUS:
        case TokenType::MINUS:
            return PREC_TERM;
        case TokenType::STAR:
        case TokenType::SLASH:
        case TokenType::MODULO:
            return PREC_FACTOR;
        case TokenType::POWER:
            return PREC_POWER;
        case TokenType::QUESTION_DOT:
            return PREC_CALL;
        default:
            return PREC_NONE;
    }
}

static bool llstar_is_unary_operator(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::MINUS:
        case TokenType::NOT:
        case TokenType::BIT_NOT:
        case TokenType::BIT_AND:
        case TokenType::STAR:
        case TokenType::INCREMENT:
        case TokenType::DECREMENT:
        case TokenType::KW_AWAIT:
            return true;
        default:
            return false;
    }
}

static bool llstar_is_right_associative(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::ASSIGN:
        case TokenType::PLUS_ASSIGN:
        case TokenType::MINUS_ASSIGN:
        case TokenType::STAR_ASSIGN:
        case TokenType::SLASH_ASSIGN:
        case TokenType::MODULO_ASSIGN:
        case TokenType::POWER:
        case TokenType::QUESTION:
        case TokenType::QUESTION_QUESTION:
        case TokenType::QUESTION_COLON:
            return true;
        default:
            return false;
    }
}

static bool llstar_is_assignment_operator(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::ASSIGN:
        case TokenType::PLUS_ASSIGN:
        case TokenType::MINUS_ASSIGN:
        case TokenType::STAR_ASSIGN:
        case TokenType::SLASH_ASSIGN:
        case TokenType::MODULO_ASSIGN:
            return true;
        default:
            return false;
    }
}

static ASTExpr* llstar_parse_expression_precedence(LLStarParser* parser, Precedence precedence);

static bool llstar_group_starts_destructuring_assignment(LLStarParser* parser,
                                                         vj::parser::ParserTokenKind open,
                                                         vj::parser::ParserTokenKind close);
static ASTExpr* llstar_parse_destructuring_assignment_direct(LLStarParser* parser);

static ASTTypeExpr* llstar_parse_array_type_direct(LLStarParser* parser,
                                                   ParserTokenLocation loc) {
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET))) {
        llstar_error_impl(parser, "Prefix []T array syntax is not supported; use [T]");
        return nullptr;
    }
    ASTTypeExpr* element_type = llstar_parse_type_expr_direct(parser);
    if (!element_type) {
        llstar_error_impl(parser, "Expected element type in array type");
        return nullptr;
    }
    llstar_skip_newlines(parser);
    int64_t fixed_size = -1;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON))) {
        ParserTokenView const size_token =
            ParserTokenView::from(llstar_current_token_impl(parser));
        if (!size_token.is_valid() || !size_token.is(vj::parser::parser_token_kind(TOKEN_INTEGER))) {
            llstar_error_impl(parser, "Expected integer size in fixed array type");
            return nullptr;
        }
        char size_text[64];
        size_t const size_length = size_token.lexeme.size() < sizeof(size_text) - 1
                                       ? size_token.lexeme.size() : sizeof(size_text) - 1;
        memcpy(size_text, size_token.lexeme.data(), size_length);
        size_text[size_length] = '\0';
        fixed_size = strtoll(size_text, nullptr, 10);
        if (fixed_size < 0) {
            llstar_error_impl(parser, "Fixed array size must be non-negative");
            return nullptr;
        }
        llstar_consume_impl(parser);
    }
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET), "Expected ']' after array type")) {
        return nullptr;
    }
    ASTTypeExpr* type = ast_type_fixed_array_impl(parser->arena, element_type, fixed_size, loc);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION))) {
        type = ast_type_nullable_impl(parser->arena, type, loc);
    }
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR))) return type;

    size_t member_capacity = 4;
    size_t member_count = 1;
    ASTTypeExpr** members = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, member_capacity * sizeof(ASTTypeExpr*)));
    if (!members) {
        llstar_error_impl(parser, "Out of memory while parsing union type");
        return nullptr;
    }
    members[0] = type;
    do {
        if (member_count >= member_capacity) {
            member_capacity *= 2;
            ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, member_capacity * sizeof(ASTTypeExpr*)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing union type");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(members),
                   member_count * sizeof(ASTTypeExpr*));
            members = grown;
        }
        ASTTypeExpr* member = llstar_parse_type_expr_direct(parser);
        if (!member) {
            llstar_error_impl(parser, "Expected type after '|'");
            return nullptr;
        }
        members[member_count++] = member;
    } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR)));
    return ast_type_union_impl(parser->arena, members, member_count, loc);
}

static ASTTypeExpr* llstar_parse_function_type_direct(LLStarParser* parser,
                                                      ParserTokenLocation loc) {
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN), "Expected '(' after function type")) {
        return nullptr;
    }
    size_t param_capacity = 4;
    size_t param_count = 0;
    ASTTypeExpr** param_types = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, param_capacity * sizeof(ASTTypeExpr*)));
    const char** param_names = static_cast<const char**>(
        arena_alloc(parser->arena, param_capacity * sizeof(const char*)));
    size_t* param_name_lengths = static_cast<size_t*>(
        arena_alloc(parser->arena, param_capacity * sizeof(size_t)));
    bool is_variadic = false;

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (param_count >= param_capacity) {
            size_t const new_capacity = param_capacity * 2;
            ASTTypeExpr** grown_types = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, new_capacity * sizeof(ASTTypeExpr*)));
            const char** grown_names = static_cast<const char**>(
                arena_alloc(parser->arena, new_capacity * sizeof(const char*)));
            size_t* grown_name_lengths = static_cast<size_t*>(
                arena_alloc(parser->arena, new_capacity * sizeof(size_t)));
            if (!grown_types || !grown_names || !grown_name_lengths) {
                llstar_error_impl(parser, "Out of memory while parsing function type parameters");
                return nullptr;
            }
            if (param_count > 0) {
                memcpy(reinterpret_cast<void*>(grown_types), reinterpret_cast<const void*>(param_types),
                       param_count * sizeof(ASTTypeExpr*));
                memcpy(reinterpret_cast<void*>(grown_names), reinterpret_cast<const void*>(param_names),
                       param_count * sizeof(const char*));
                memcpy(grown_name_lengths, param_name_lengths, param_count * sizeof(size_t));
            }
            param_types = grown_types;
            param_names = grown_names;
            param_name_lengths = grown_name_lengths;
            param_capacity = new_capacity;
        }
        param_names[param_count] = nullptr;
        param_name_lengths[param_count] = 0;
        ASTTypeExpr* param_type = nullptr;
        ParserTokenView const param_token =
            ParserTokenView::from(llstar_current_token_impl(parser));
        const ParserTokenView named_parameter_separator =
            ParserTokenView::from(llstar_lookahead_impl(parser, 2));
        if (param_token.is_valid() && llstar_identifier_like_token(param_token.type) &&
            named_parameter_separator.is(vj::parser::parser_token_kind(TOKEN_COLON))) {
            llstar_consume_impl(parser);
            (void)llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON));
            param_names[param_count] = param_token.lexeme.data();
            param_name_lengths[param_count] = param_token.lexeme.size();
            llstar_skip_newlines(parser);
            param_type = llstar_parse_type_expr_direct(parser);
        } else {
            param_type = llstar_parse_type_expr_direct(parser);
        }
        if (!param_type) {
            llstar_error_impl(parser, "Expected function type parameter");
            return nullptr;
        }
        bool const param_is_variadic = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS));
        if (param_is_variadic) {
            if (!param_names[param_count]) {
                llstar_error_impl(parser, "Variadic function type parameter must use 'name: Type...'");
                return nullptr;
            }
            is_variadic = true;
        }
        param_types[param_count++] = param_type;
        llstar_skip_newlines(parser);
        if (param_is_variadic && llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            llstar_error_impl(parser, "Variadic parameter must be the last parameter");
            return nullptr;
        }
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
        llstar_skip_newlines(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after function type")) {
        return nullptr;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_ARROW),
                              "Expected '->' after function parameter types")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);
    ASTTypeExpr* return_type = llstar_parse_type_expr_direct(parser);
    if (!return_type) {
        llstar_error_impl(parser, "Expected function return type");
        return nullptr;
    }
    ASTTypeExpr* type = ast_type_function_impl(parser->arena, param_types, param_count,
                                               return_type, is_variadic, loc, param_names,
                                               param_name_lengths);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION))) {
        type = ast_type_nullable_impl(parser->arena, type, loc);
    }
    return type;
}

static ASTTypeExpr* llstar_parse_type_expr_direct(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }

    ParserTokenView const current =
        ParserTokenView::from(llstar_current_token_impl(parser));
    if (!current.is_valid()) {
        return nullptr;
    }

    ParserTokenLocation const loc = current.location;
    ASTTypeExpr* type = nullptr;

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET))) {
        return llstar_parse_array_type_direct(parser, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_STAR))) {
        ASTTypeExpr* pointee = llstar_parse_type_expr_direct(parser);
        if (!pointee) {
            llstar_error_impl(parser, "Expected pointee type after '*'");
            return nullptr;
        }
        ASTTypeExpr* type = ast_type_pointer_expr_impl(parser->arena, pointee, loc);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION))) {
            type = ast_type_nullable_impl(parser->arena, type, loc);
        }
        return type;
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_AND))) {
        ASTTypeExpr* referenced = llstar_parse_type_expr_direct(parser);
        if (!referenced) {
            llstar_error_impl(parser, "Expected referenced type after '&'");
            return nullptr;
        }
        ASTTypeExpr* type = ast_type_reference_expr_impl(parser->arena, referenced, loc);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION))) {
            type = ast_type_nullable_impl(parser->arena, type, loc);
        }
        return type;
    }

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FUNC)) || llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FN))) {
        // Do not consume a declaration keyword while parsing a type after a
        // malformed alias.  A following newline may place the next valid
        // declaration at the current lookahead; leave it for top-level
        // recovery instead of reporting a misleading function-type error.
        ParserTokenView const next = ParserTokenView::from(llstar_lookahead_impl(parser, 2));
        if (!next.is_valid() || !next.is(vj::parser::parser_token_kind(TOKEN_LPAREN))) {
            return nullptr;
        }
        return llstar_parse_function_type_direct(parser, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        ASTTypeExpr* inner = llstar_parse_type_expr_direct(parser);
        if (!inner) {
            llstar_error_impl(parser, "Expected type inside parentheses");
            return nullptr;
        }
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN),
                                  "Expected ')' after parenthesized type")) {
            return nullptr;
        }
        type = inner;
    } else if (current.is(vj::parser::parser_token_kind(TOKEN_KW_NULL))) {
        // `null` is a first-class type as well as a literal.  Keep it as a
        // primitive type node so typed workflow Activities can explicitly
        // produce and reduce null values through the native ABI.
        llstar_consume_impl(parser);
        type = ast_type_primitive_impl(parser->arena, current.lexeme.data(), current.lexeme.size(), loc);
        if (!type) {
            llstar_error_impl(parser, "Out of memory while parsing null type");
            return nullptr;
        }
    } else if (!llstar_identifier_like_token(current.type)) {
        llstar_error_impl(parser, "Expected type name");
        return nullptr;
    } else {
        llstar_consume_impl(parser);
        type = llstar_parse_named_type_from_token(parser, current);
        if (!type) return nullptr;
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET))) {
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET),
                                  "Expected ']' after '[' in legacy array type")) {
            return nullptr;
        }
        llstar_error_impl(parser, "Postfix T[] array syntax is not supported; use [T]");
        return nullptr;
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION))) {
        type = ast_type_nullable_impl(parser->arena, type, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR))) {
        type = llstar_parse_union_type_direct(parser, type, loc);
        if (!type) return nullptr;
    }

    return type;
}

static ASTExpr* llstar_parse_prefix_expr(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }

    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid()) {
        return nullptr;
    }

    if (current_view.is(TOKEN_KW_TYPEOF) || current_view.is(TOKEN_KW_NEW) ||
        current_view.is(TOKEN_KW_DELETE)) {
        llstar_error_impl(parser,
                     "typeof, new, and delete expressions are reserved but not implemented");
        return nullptr;
    }

    if (llstar_is_unary_operator(current_view.type)) {
        llstar_consume_impl(parser);
        ASTExpr* operand = llstar_parse_expression_precedence(parser, PREC_UNARY);
        if (!operand) {
            llstar_error_impl(parser, "Expected unary operand");
            return nullptr;
        }
        if (current_view.is(TOKEN_MINUS) && operand->type == EXPR_INTEGER &&
            operand->as.integer_lit.requires_unary_minus &&
            operand->as.integer_lit.value == LLONG_MIN) {
            operand->as.integer_lit.requires_unary_minus = false;
            operand->location = current_view.location.to_legacy();
            return operand;
        }
        return ast_unary_expr_impl(parser->arena, current_view.type, operand, true,
                                   current_view.location);
    }

    if (current_view.is(TOKEN_KW_MATCH)) {
        return llstar_parse_match_expr_direct(parser);
    }

    if ((current_view.is(TOKEN_LPAREN) &&
         llstar_group_starts_destructuring_assignment(parser, vj::parser::parser_token_kind(TOKEN_LPAREN), vj::parser::parser_token_kind(TOKEN_RPAREN))) ||
        (current_view.is(TOKEN_LBRACE) &&
         llstar_group_starts_destructuring_assignment(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), vj::parser::parser_token_kind(TOKEN_RBRACE)))) {
        return llstar_parse_destructuring_assignment_direct(parser);
    }

    return (ASTExpr*)llstar_parse_postfix_direct(parser);
}

static ASTPatternField* llstar_parse_pattern_fields_direct(LLStarParser* parser,
                                                            size_t* out_count,
                                                            ASTPattern** out_rest) {
    size_t capacity = 4;
    size_t count = 0;
    ASTPatternField* fields = static_cast<ASTPatternField*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTPatternField)));
    if (!fields) {
        llstar_error_impl(parser, "Out of memory while parsing pattern fields");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ParserTokenView const rest_view = llstar_current_token_view(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT_DOT))) {
            if (out_rest) {
                *out_rest = ast_pattern_wildcard_impl(parser->arena, rest_view.location);
            }
            llstar_skip_newlines(parser);
            break;
        }

        ParserTokenView const name_view = llstar_current_token_view(parser);
        if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected field name in struct pattern");
            return nullptr;
        }
        llstar_consume_impl(parser);

        if (count >= capacity) {
            capacity *= 2;
            ASTPatternField* grown = static_cast<ASTPatternField*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTPatternField)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing pattern fields");
                return nullptr;
            }
            memcpy(grown, fields, count * sizeof(ASTPatternField));
            fields = grown;
        }

        fields[count].name = name_view.lexeme.data();
        fields[count].name_length = name_view.lexeme.size();
        fields[count].pattern = nullptr;
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
            llstar_skip_newlines(parser);
            fields[count].pattern = llstar_parse_pattern_direct(parser);
            if (!fields[count].pattern) {
                llstar_error_impl(parser, "Expected pattern after field ':'");
                return nullptr;
            }
        }
        count++;

        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }
        llstar_skip_newlines(parser);
    }

    *out_count = count;
    return fields;
}

static ASTPattern* llstar_parse_pattern_sequence_direct(LLStarParser* parser,
                                                         ParserTokenLocation loc,
                                                         vj::parser::ParserTokenKind close_token,
                                                         bool tuple) {
    size_t capacity = 4;
    size_t count = 0;
    ASTPattern** elements = static_cast<ASTPattern**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
    if (!elements) {
        llstar_error_impl(parser, "Out of memory while parsing sequence pattern");
        return nullptr;
    }

    ASTPattern* rest = nullptr;
    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, close_token) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (!tuple && llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS))) {
            ParserTokenView const rest_name_view = llstar_current_token_view(parser);
            if (!rest_name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected identifier after '...' in array pattern");
                return nullptr;
            }
            llstar_consume_impl(parser);
            rest = ast_pattern_identifier_impl(
                parser->arena, rest_name_view.lexeme.data(), rest_name_view.lexeme.size(), false,
                rest_name_view.location);
            llstar_skip_newlines(parser);
            if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
                llstar_skip_newlines(parser);
            }
            if (!llstar_check_token(parser, close_token)) {
                llstar_error_impl(parser, "Rest pattern must be the final array element");
                return nullptr;
            }
            break;
        }

        if (count >= capacity) {
            capacity *= 2;
            ASTPattern** grown = static_cast<ASTPattern**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing sequence pattern");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(elements),
                   count * sizeof(ASTPattern*));
            elements = grown;
        }

        elements[count] = llstar_parse_pattern_direct(parser);
        if (!elements[count]) {
            return nullptr;
        }
        count++;

        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }
        llstar_skip_newlines(parser);
    }

    if (!llstar_consume_token(parser, close_token,
                              tuple ? "Expected ')' after tuple pattern"
                                    : "Expected ']' after array pattern")) {
        return nullptr;
    }
    return tuple ? ast_pattern_tuple_impl(parser->arena, elements, count, loc)
                 : ast_pattern_array_impl(parser->arena, elements, count, rest, loc);
}

static ASTPattern* llstar_parse_grouped_pattern(LLStarParser* parser, ParserTokenLocation loc) {
    llstar_skip_newlines(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        llstar_consume_impl(parser);
        return ast_pattern_tuple_impl(parser->arena, nullptr, 0, loc);
    }

    ASTPattern* first = llstar_parse_pattern_direct(parser);
    if (!first) return nullptr;
    llstar_skip_newlines(parser);
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN),
                                  "Expected ')' after grouped pattern")) return nullptr;
        return first;
    }

    size_t capacity = 4;
    size_t count = 1;
    ASTPattern** elements = static_cast<ASTPattern**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
    if (!elements) {
        llstar_error_impl(parser, "Out of memory while parsing tuple pattern");
        return nullptr;
    }
    elements[0] = first;
    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (count >= capacity) {
            capacity *= 2;
            ASTPattern** grown = static_cast<ASTPattern**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing tuple pattern");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(elements),
                   count * sizeof(ASTPattern*));
            elements = grown;
        }
        elements[count] = llstar_parse_pattern_direct(parser);
        if (!elements[count]) return nullptr;
        count++;
        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
        llstar_skip_newlines(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after tuple pattern")) {
        return nullptr;
    }
    return ast_pattern_tuple_impl(parser->arena, elements, count, loc);
}

static ASTPattern* llstar_parse_named_pattern_payload(LLStarParser* parser, char* name,
                                                       size_t name_length, bool is_qualified,
                                                       ParserTokenLocation loc) {
    llstar_skip_newlines(parser);
    ASTPattern* inner = nullptr;
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        size_t capacity = 4;
        size_t count = 0;
        ASTPattern** payloads = static_cast<ASTPattern**>(
            arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
        if (!payloads) {
            llstar_error_impl(parser, "Out of memory while parsing variant payload");
            return nullptr;
        }
        while (true) {
            if (count >= capacity) {
                capacity *= 2;
                ASTPattern** grown = static_cast<ASTPattern**>(
                    arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
                if (!grown) {
                    llstar_error_impl(parser, "Out of memory while growing variant payload");
                    return nullptr;
                }
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(payloads),
                       count * sizeof(ASTPattern*));
                payloads = grown;
            }
            payloads[count] = llstar_parse_pattern_direct(parser);
            if (!payloads[count]) return nullptr;
            count++;
            llstar_skip_newlines(parser);
            if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
            llstar_skip_newlines(parser);
            if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) break;
        }
        inner = count == 1 ? payloads[0] : ast_pattern_tuple_impl(parser->arena, payloads, count, loc);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after variant pattern")) {
        return nullptr;
    }
    return is_qualified ? ast_pattern_variant_impl(parser->arena, name, name_length, inner, loc)
                        : ast_pattern_type_impl(parser->arena, name, name_length, inner, loc);
}

static ASTPattern* llstar_parse_pattern_primary_direct(LLStarParser* parser) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid()) {
        return nullptr;
    }
    ParserTokenLocation const loc = current_view.location;

    if (current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
        current_view.lexeme.size() == 1 && current_view.lexeme[0] == '_') {
        llstar_consume_impl(parser);
        return ast_pattern_wildcard_impl(parser->arena, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_MUT))) {
        ParserTokenView const name_view = llstar_current_token_view(parser);
        if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected identifier after 'mut' in pattern");
            return nullptr;
        }
        llstar_consume_impl(parser);
        return ast_pattern_identifier_impl(parser->arena, name_view.lexeme.data(),
                                           name_view.lexeme.size(), true, loc);
    }

    switch (current_view.type) {
        case vj::parser::parser_token_kind(TOKEN_INTEGER):
        case vj::parser::parser_token_kind(TOKEN_FLOAT):
        case vj::parser::parser_token_kind(TOKEN_STRING):
        case vj::parser::parser_token_kind(TOKEN_CHAR):
        case vj::parser::parser_token_kind(TOKEN_HEX):
        case vj::parser::parser_token_kind(TOKEN_BINARY):
        case vj::parser::parser_token_kind(TOKEN_OCTAL):
        case vj::parser::parser_token_kind(TOKEN_KW_TRUE):
        case vj::parser::parser_token_kind(TOKEN_KW_FALSE):
        case vj::parser::parser_token_kind(TOKEN_KW_NULL):
        case vj::parser::parser_token_kind(TOKEN_KW_UNDEFINED): {
            ASTExpr* literal = (ASTExpr*)llstar_parse_rule_impl(parser, RULE_LITERAL);
            return literal ? ast_pattern_literal_impl(parser->arena, literal, loc) : nullptr;
        }
        default:
            break;
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        return llstar_parse_grouped_pattern(parser, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET))) {
        return llstar_parse_pattern_sequence_direct(parser, loc, vj::parser::parser_token_kind(TOKEN_RBRACKET), false);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        size_t field_count = 0;
        ASTPattern* rest = nullptr;
        ASTPatternField* fields =
            llstar_parse_pattern_fields_direct(parser, &field_count, &rest);
        if (!fields || !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE),
                                             "Expected '}' after struct pattern")) {
            return nullptr;
        }
        return ast_pattern_struct_impl(parser->arena, nullptr, 0, fields, field_count, rest, loc);
    }

    if (!current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected pattern");
        return nullptr;
    }

    char qualified[512];
    size_t qualified_len = current_view.lexeme.size();
    if (qualified_len >= sizeof(qualified)) {
        llstar_error_impl(parser, "Pattern name is too long");
        return nullptr;
    }
    memcpy(qualified, current_view.lexeme.data(), qualified_len);
    llstar_consume_impl(parser);

    bool is_qualified = false;
    while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SCOPE))) {
        ParserTokenView const segment_view = llstar_current_token_view(parser);
        if (!segment_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected variant name after '::'");
            return nullptr;
        }
        if (qualified_len + 2 + segment_view.lexeme.size() >= sizeof(qualified)) {
            llstar_error_impl(parser, "Qualified pattern name is too long");
            return nullptr;
        }
        qualified[qualified_len++] = ':';
        qualified[qualified_len++] = ':';
        memcpy(qualified + qualified_len, segment_view.lexeme.data(), segment_view.lexeme.size());
        qualified_len += segment_view.lexeme.size();
        llstar_consume_impl(parser);
        is_qualified = true;
    }

    char* name = static_cast<char*>(arena_alloc(parser->arena, qualified_len + 1));
    if (!name) {
        llstar_error_impl(parser, "Out of memory while storing pattern name");
        return nullptr;
    }
    memcpy(name, qualified, qualified_len);
    name[qualified_len] = '\0';

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        return llstar_parse_named_pattern_payload(parser, name, qualified_len, is_qualified, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        size_t field_count = 0;
        ASTPattern* rest = nullptr;
        ASTPatternField* fields =
            llstar_parse_pattern_fields_direct(parser, &field_count, &rest);
        if (!fields || !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE),
                                             "Expected '}' after struct pattern")) {
            return nullptr;
        }
        ASTPattern* payload =
            ast_pattern_struct_impl(parser->arena, nullptr, 0, fields, field_count, rest, loc);
        return is_qualified
                   ? ast_pattern_variant_impl(parser->arena, name, qualified_len, payload, loc)
                   : ast_pattern_struct_impl(parser->arena, name, qualified_len, fields,
                                             field_count, rest, loc);
    }

    if (is_qualified) {
        return ast_pattern_variant_impl(parser->arena, name, qualified_len, nullptr, loc);
    }
    return ast_pattern_identifier_impl(parser->arena, name, qualified_len, false, loc);
}

static ASTPattern* llstar_parse_pattern_direct(LLStarParser* parser) {
    ASTPattern* pattern = llstar_parse_pattern_primary_direct(parser);
    if (!pattern) {
        return nullptr;
    }
    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(pattern->location);

    bool inclusive_range = false;
    bool has_range = false;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT_DOT))) {
        has_range = true;
    } else if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT_DOT_EQ))) {
        has_range = true;
        inclusive_range = true;
    }
    if (has_range) {
        if (pattern->kind != PATTERN_LITERAL) {
            llstar_error_impl(parser, "Range pattern must start with a literal");
            return nullptr;
        }
        ASTPattern const* end = llstar_parse_pattern_primary_direct(parser);
        if (!end || end->kind != PATTERN_LITERAL) {
            llstar_error_impl(parser, "Range pattern must end with a literal");
            return nullptr;
        }
        pattern = ast_pattern_range_impl(parser->arena, pattern->as.literal.value,
                                         end->as.literal.value, inclusive_range, loc);
    }

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR))) {
        size_t capacity = 4;
        size_t count = 1;
        ASTPattern** alternatives = static_cast<ASTPattern**>(
            arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
        if (!alternatives) {
            llstar_error_impl(parser, "Out of memory while parsing OR pattern");
            return nullptr;
        }
        alternatives[0] = pattern;
        do {
            if (count >= capacity) {
                capacity *= 2;
                ASTPattern** grown = static_cast<ASTPattern**>(
                    arena_alloc(parser->arena, capacity * sizeof(ASTPattern*)));
                if (!grown) {
                    llstar_error_impl(parser, "Out of memory while growing OR pattern");
                    return nullptr;
                }
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(alternatives),
                       count * sizeof(ASTPattern*));
                alternatives = grown;
            }
            alternatives[count] = llstar_parse_pattern_primary_direct(parser);
            if (!alternatives[count]) {
                return nullptr;
            }
            count++;
        } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_BIT_OR)));
        pattern = ast_pattern_or_impl(parser->arena, alternatives, count, loc);
    }

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_NEWLINE))) {
        int lookahead_index = 1;
        ParserTokenView significant_view{};
        while (true) {
            significant_view = llstar_lookahead_view(parser, lookahead_index);
            if (!significant_view.is_valid()) break;
            if (!significant_view.is(vj::parser::parser_token_kind(TOKEN_NEWLINE))) break;
            lookahead_index++;
        }
        if (significant_view.is(vj::parser::parser_token_kind(TOKEN_KW_IF))) {
            llstar_skip_newlines(parser);
        }
    }
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_IF))) {
        ASTExpr* condition = llstar_parse_expression_precedence(parser, PREC_OR);
        if (!condition) {
            llstar_error_impl(parser, "Expected guard expression after 'if'");
            return nullptr;
        }
        pattern = ast_pattern_guard_impl(parser->arena, pattern, condition, loc);
    }
    return pattern;
}

static ASTExpr* llstar_parse_match_expr_direct(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }

    ParserTokenView const match_view = llstar_current_token_view(parser);
    if (!match_view.is(vj::parser::parser_token_kind(TOKEN_KW_MATCH))) {
        llstar_error_impl(parser, "Expected 'match'");
        return nullptr;
    }
    ParserTokenLocation const loc = match_view.location;
    llstar_consume_impl(parser);

    // The subject ends at the arm-opening brace, so an identifier followed by
    // `{` must not be reinterpreted as a struct literal.
    ErrorContext* context = llstar_context(parser);
    bool const old_suppress = context && context->suppress_struct_literal_in_condition;
    if (context) context->suppress_struct_literal_in_condition = true;
    ASTExpr* subject = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    if (context) context->suppress_struct_literal_in_condition = old_suppress;
    if (!subject) {
        llstar_error_impl(parser, "Expected match subject expression");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' after match subject")) {
        return nullptr;
    }

    size_t capacity = 8;
    size_t arm_count = 0;
    ASTMatchArm* arms = static_cast<ASTMatchArm*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTMatchArm)));
    if (!arms) {
        llstar_error_impl(parser, "Out of memory while parsing match arms");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ASTPattern* pattern = llstar_parse_pattern_direct(parser);
        if (!pattern) {
            return nullptr;
        }

        llstar_skip_newlines(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_FAT_ARROW), "Expected '=>' after pattern")) {
            return nullptr;
        }
        llstar_skip_newlines(parser);

        ASTExpr* value = nullptr;
        ASTStmt* body = nullptr;
        bool is_block = false;
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
            is_block = true;
            body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
            if (!body) {
                return nullptr;
            }
        } else {
            value = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
            if (!value) {
                llstar_error_impl(parser, "Expected expression or block after '=>'");
                return nullptr;
            }
        }

        if (arm_count >= capacity) {
            capacity *= 2;
            ASTMatchArm* grown = static_cast<ASTMatchArm*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTMatchArm)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing match arms");
                return nullptr;
            }
            memcpy(grown, arms, arm_count * sizeof(ASTMatchArm));
            arms = grown;
        }
        ASTMatchArm* arm = ast_match_arm_impl(parser->arena, pattern, value, body, is_block);
        if (!arm) {
            return nullptr;
        }
        arm->location = pattern->location;
        comment_trivia_init(&arm->comments);
        arms[arm_count++] = *arm;

        llstar_skip_newlines(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            llstar_skip_newlines(parser);
        }
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after match arms")) {
        return nullptr;
    }
    ASTExpr* match_expr = ast_match_expr_impl(parser->arena, subject, arms, arm_count, loc);
    if (match_expr) {
        match_expr->as.match.end_location =
            llstar_token_end(ParserTokenView::from(
                                 llstar_get_token_from_history_impl(parser, 0)))
                .to_legacy();
    }
    return match_expr;
}

static ASTNode* llstar_parse_enum_decl_direct(LLStarParser* parser) {
    if (!parser) return nullptr;

    VisibilityInfo visibility;
    if (!llstar_parse_visibility_prefix(parser, &visibility)) return nullptr;
    llstar_skip_newlines(parser);
    ParserTokenView const enum_view = llstar_current_token_view(parser);
    if (!enum_view.is(vj::parser::parser_token_kind(TOKEN_KW_ENUM))) {
        llstar_error_impl(parser, "Expected 'enum'");
        return nullptr;
    }
    ParserTokenLocation const loc = enum_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected enum name");
        return nullptr;
    }
    llstar_consume_impl(parser);

    ASTTypeParam* type_params = nullptr;
    size_t type_param_count = 0;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        size_t capacity = 4;
        type_params = static_cast<ASTTypeParam*>(
            arena_alloc(parser->arena, capacity * sizeof(ASTTypeParam)));
        if (!type_params) return nullptr;
        do {
            llstar_skip_newlines(parser);
            ParserTokenView const param_view = llstar_current_token_view(parser);
            if (!param_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected enum type parameter name");
                return nullptr;
            }
            if (type_param_count >= capacity) {
                capacity *= 2;
                ASTTypeParam* grown = static_cast<ASTTypeParam*>(
                    arena_alloc(parser->arena, capacity * sizeof(ASTTypeParam)));
                if (!grown) return nullptr;
                memcpy(grown, type_params, type_param_count * sizeof(ASTTypeParam));
                type_params = grown;
            }
            type_params[type_param_count++] = ASTTypeParam{
                .name = param_view.lexeme.data(),
                .name_length = param_view.lexeme.size(),
                .constraint = nullptr,
                .default_type = nullptr,
            };
            llstar_consume_impl(parser);
            llstar_skip_newlines(parser);
        } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA)));
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_GREATER),
                                  "Expected '>' after enum type parameters")) {
            return nullptr;
        }
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' before enum body")) {
        return nullptr;
    }

    size_t capacity = 8;
    size_t variant_count = 0;
    ASTEnumVariant* variants = static_cast<ASTEnumVariant*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTEnumVariant)));
    if (!variants) return nullptr;

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (variant_count >= capacity) {
            capacity *= 2;
            ASTEnumVariant* grown = static_cast<ASTEnumVariant*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTEnumVariant)));
            if (!grown) return nullptr;
            memcpy(grown, variants, variant_count * sizeof(ASTEnumVariant));
            variants = grown;
        }

        ASTEnumVariant* variant = &variants[variant_count];
        if (!llstar_parse_enum_variant_value(parser, variant, nullptr)) return nullptr;
        variant_count++;
    }

    ParserTokenView const rbrace_view = llstar_current_token_view(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after enum variants")) {
        return nullptr;
    }
    ASTDecl* decl = ast_enum_decl_impl(parser->arena, name_view.lexeme.data(), name_view.lexeme.size(),
                                       type_params, type_param_count, variants, variant_count,
                                       loc);
    if (decl) {
        decl->visibility = visibility;
        decl->end_location = llstar_token_end(rbrace_view).to_legacy();
    }
    return (ASTNode*)decl;
}

static bool llstar_parse_enum_tuple_variant(LLStarParser* parser, ASTEnumVariant* variant) {
    variant->has_data = true;
    size_t capacity = 4;
    variant->tuple_types = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTTypeExpr*)));
    if (!variant->tuple_types) return false;
    llstar_skip_newlines(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        llstar_error_impl(parser, "Enum tuple variant requires at least one payload type");
        return false;
    }
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (variant->tuple_type_count >= capacity) {
            capacity *= 2;
            ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTTypeExpr*)));
            if (!grown) return false;
            memcpy(reinterpret_cast<void*>(grown),
                   reinterpret_cast<const void*>(variant->tuple_types),
                   variant->tuple_type_count * sizeof(ASTTypeExpr*));
            variant->tuple_types = grown;
        }
        ASTTypeExpr* payload_type = llstar_parse_type_expr_direct(parser);
        if (!payload_type) {
            llstar_error_impl(parser, "Expected type in tuple enum variant");
            return false;
        }
        variant->tuple_types[variant->tuple_type_count++] = payload_type;
        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
        llstar_skip_newlines(parser);
    }
    return llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after tuple enum variant");
}

static bool llstar_parse_enum_struct_variant(LLStarParser* parser, ASTEnumVariant* variant) {
    variant->has_data = true;
    variant->is_struct_variant = true;
    size_t capacity = 4;
    variant->fields = static_cast<ASTStructFieldDecl*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTStructFieldDecl)));
    if (!variant->fields) return false;
    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        bool const is_public = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_PUB));
        ParserTokenView const field_name_view = llstar_current_token_view(parser);
        if (!field_name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected enum struct-variant field name");
            return false;
        }
        llstar_consume_impl(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON),
                                  "Expected ':' after enum variant field")) return false;
        ASTTypeExpr* field_type = llstar_parse_type_expr_direct(parser);
        if (!field_type) return false;
        if (variant->field_count >= capacity) {
            capacity *= 2;
            ASTStructFieldDecl* grown = static_cast<ASTStructFieldDecl*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTStructFieldDecl)));
            if (!grown) return false;
            memcpy(grown, variant->fields, variant->field_count * sizeof(ASTStructFieldDecl));
            variant->fields = grown;
        }
        ASTStructFieldDecl* field = &variant->fields[variant->field_count++];
        memset(field, 0, sizeof(*field));
        field->name = field_name_view.lexeme.data();
        field->name_length = field_name_view.lexeme.size();
        field->type_expr = field_type;
        field->is_public = is_public;
        llstar_skip_newlines(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) llstar_skip_newlines(parser);
    }
    return llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE),
                                "Expected '}' after enum struct variant");
}

static bool llstar_parse_enum_variant_value(LLStarParser* parser, ASTEnumVariant* variant,
                                            ParserTokenLocation* location) {
    if (!parser || !variant) return false;
    ParserTokenView const variant_name_view = llstar_current_token_view(parser);
    if (!variant_name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected enum variant name");
        return false;
    }
    if (location) *location = variant_name_view.location;
    memset(variant, 0, sizeof(*variant));
    variant->name = variant_name_view.lexeme.data();
    variant->name_length = variant_name_view.lexeme.size();
    variant->location = variant_name_view.location.to_legacy();
    comment_trivia_init(&variant->comments);
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        if (!llstar_parse_enum_tuple_variant(parser, variant)) return false;
    } else if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        if (!llstar_parse_enum_struct_variant(parser, variant)) return false;
    }

    llstar_skip_newlines(parser);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) llstar_skip_newlines(parser);
    return true;
}

static ASTExpr* llstar_parse_expression_precedence(LLStarParser* parser, Precedence precedence) {
    ASTExpr* left = llstar_parse_prefix_expr(parser);
    if (!left) {
        return nullptr;
    }

    while (true) {
        llstar_skip_newlines(parser);
        ParserTokenView const current_view = llstar_current_token_view(parser);
        if (!current_view.is_valid()) {
            break;
        }
        if (current_view.is(TOKEN_KW_INSTANCEOF)) {
            llstar_error_impl(parser, "instanceof expressions are reserved but not implemented");
            return nullptr;
        }

        Precedence const current_precedence = llstar_expr_precedence(current_view.type);
        if (current_precedence == PREC_NONE || current_precedence < precedence) {
            break;
        }

        llstar_consume_impl(parser);

        if (current_view.is(TOKEN_QUESTION)) {
            ASTExpr* then_expr = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
            if (!then_expr) {
                llstar_error_impl(parser, "Expected expression after '?'");
                return nullptr;
            }
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' in ternary expression")) {
                return nullptr;
            }
            ASTExpr* else_expr = llstar_parse_expression_precedence(parser, PREC_TERNARY);
            if (!else_expr) {
                llstar_error_impl(parser, "Expected else branch in ternary expression");
                return nullptr;
            }
            left = ast_ternary_expr_impl(parser->arena, left, then_expr, else_expr,
                                         current_view.location);
            continue;
        }

        Precedence const next_precedence = llstar_is_right_associative(current_view.type)
                                               ? current_precedence
                                               : static_cast<Precedence>(
                                                     static_cast<unsigned char>(current_precedence) + 1);
        ASTExpr* right = llstar_parse_expression_precedence(parser, next_precedence);
        if (!right) {
            llstar_error_impl(parser, "Expected right-hand side expression");
            return nullptr;
        }

        if (llstar_is_assignment_operator(current_view.type)) {
            left = ast_assign_expr_impl(parser->arena, left, current_view.type, right,
                                        current_view.location);
        } else {
            left = ast_binary_expr_impl(parser->arena, left, current_view.type, right,
                                        current_view.location);
        }
    }

    return left;
}

static bool llstar_consume_token(LLStarParser* parser, vj::parser::ParserTokenKind type,
                                 const char* message) {
    if (llstar_match_impl(parser, type)) {
        return true;
    }

    if (message) {
        llstar_error_impl(parser, message);
    } else {
        llstar_error_expected_impl(parser, type);
    }
    return false;
}

static bool llstar_group_starts_destructuring_assignment(LLStarParser* parser,
                                                         vj::parser::ParserTokenKind open,
                                                         vj::parser::ParserTokenKind close) {
    if (!parser || !llstar_check_token(parser, open)) {
        return false;
    }
    int depth = 0;
    for (int index = 1; index <= 512; index++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, index);
        if (!token_view.is_valid() || token_view.is(TOKEN_EOF)) {
            return false;
        }
        if (token_view.type == open) {
            depth++;
        } else if (token_view.type == close && --depth == 0) {
            return llstar_lookahead_view(parser, index + 1).is(TOKEN_ASSIGN);
        }
    }
    return false;
}

static ASTExpr* llstar_parse_destructuring_assignment_direct(LLStarParser* parser) {
    ParserTokenView const start_view = llstar_current_token_view(parser);
    ASTPattern* pattern = llstar_parse_pattern_direct(parser);
    if (!start_view.is_valid() || !pattern ||
        !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN), "Expected '=' after destructuring pattern")) {
        return nullptr;
    }
    ASTExpr* value = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    if (!value) {
        llstar_error_impl(parser, "Expected value after destructuring assignment");
        return nullptr;
    }
    return ast_destruct_assign_expr_impl(
        parser->arena, pattern, value, start_view.location);
}

static VJImportSpecifier* llstar_parse_import_specifiers(LLStarParser* parser, size_t* count) {
    size_t capacity = 4;
    size_t parsed = 0;
    VJImportSpecifier* specs = static_cast<VJImportSpecifier*>(
        arena_alloc(parser->arena, capacity * sizeof(VJImportSpecifier)));
    if (!specs) {
        llstar_error_impl(parser, "Out of memory while parsing import specifiers");
        return nullptr;
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' for named imports")) {
        return nullptr;
    }

    llstar_skip_newlines(parser);

    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        llstar_skip_newlines(parser);
        ParserTokenView const current_view = llstar_current_token_view(parser);
        if (!current_view.is_valid() || !llstar_import_specifier_name_token(current_view.type)) {
            llstar_error_impl(parser, "Expected import name");
            return nullptr;
        }

        llstar_consume_impl(parser);

        VJImportSpecifier spec = {};
        spec.name = current_view.lexeme.data();
        spec.name_length = current_view.lexeme.size();

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
            llstar_skip_newlines(parser);
            ParserTokenView const alias_view = llstar_current_token_view(parser);
            if (!alias_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected alias name after 'as'");
                return nullptr;
            }
            llstar_consume_impl(parser);
            spec.alias = alias_view.lexeme.data();
            spec.alias_length = alias_view.lexeme.size();
        }

        if (parsed >= capacity) {
            capacity *= 2;
            VJImportSpecifier* grown = static_cast<VJImportSpecifier*>(
                arena_alloc(parser->arena, capacity * sizeof(VJImportSpecifier)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing import specifiers");
                return nullptr;
            }
            memcpy(grown, specs, parsed * sizeof(VJImportSpecifier));
            specs = grown;
        }

        specs[parsed++] = spec;

        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }

        llstar_skip_newlines(parser);
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after import specifiers")) {
        return nullptr;
    }

    if (parsed == 0) {
        llstar_error_impl(parser, "Named import list cannot be empty");
    }

    *count = parsed;
    return specs;
}

static VJExportSpecifier* llstar_parse_export_specifiers(LLStarParser* parser, size_t* count) {
    size_t capacity = 4;
    size_t parsed = 0;
    VJExportSpecifier* specs = static_cast<VJExportSpecifier*>(
        arena_alloc(parser->arena, capacity * sizeof(VJExportSpecifier)));
    if (!specs) {
        llstar_error_impl(parser, "Out of memory while parsing export specifiers");
        return nullptr;
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' for named exports")) {
        return nullptr;
    }

    llstar_skip_newlines(parser);

    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ParserTokenView const current_view = llstar_current_token_view(parser);
        if (!current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected export name");
            return nullptr;
        }

        llstar_consume_impl(parser);

        VJExportSpecifier spec = {};
        spec.name = current_view.lexeme.data();
        spec.name_length = current_view.lexeme.size();

        llstar_skip_newlines(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
            llstar_skip_newlines(parser);
            ParserTokenView const alias_view = llstar_current_token_view(parser);
            if (!alias_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected alias name after 'as'");
                return nullptr;
            }
            llstar_consume_impl(parser);
            spec.alias = alias_view.lexeme.data();
            spec.alias_length = alias_view.lexeme.size();
        }

        if (parsed >= capacity) {
            capacity *= 2;
            VJExportSpecifier* grown = static_cast<VJExportSpecifier*>(
                arena_alloc(parser->arena, capacity * sizeof(VJExportSpecifier)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing export specifiers");
                return nullptr;
            }
            memcpy(grown, specs, parsed * sizeof(VJExportSpecifier));
            specs = grown;
        }

        specs[parsed++] = spec;

        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }

        llstar_skip_newlines(parser);
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after export specifiers")) {
        return nullptr;
    }

    *count = parsed;
    return specs;
}

static bool llstar_parse_import_module_path(LLStarParser* parser, VJImportDecl* import) {
    llstar_skip_newlines(parser);
    ParserTokenView current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid()) {
        llstar_error_impl(parser, "Expected module path");
        return false;
    }

    if (current_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
        llstar_consume_impl(parser);
        import->module_path = current_view.lexeme.data() + 1;
        import->module_path_length = current_view.lexeme.size() - 2;
        return true;
    }

    if (!current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected module path string or identifier after 'from'");
        return false;
    }

    char* path_buffer = static_cast<char*>(arena_alloc(parser->arena, 512));
    if (!path_buffer) {
        llstar_error_impl(parser, "Out of memory while parsing import path");
        return false;
    }

    size_t path_len = 0;
    while (true) {
        current_view = llstar_current_token_view(parser);
        if (!current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected identifier in import path");
            return false;
        }

        if (path_len + current_view.lexeme.size() >= 511) {
            llstar_error_impl(parser, "Import path is too long");
            return false;
        }

        memcpy(path_buffer + path_len, current_view.lexeme.data(), current_view.lexeme.size());
        path_len += current_view.lexeme.size();
        llstar_consume_impl(parser);

        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
            break;
        }

        if (path_len + 1 >= 511) {
            llstar_error_impl(parser, "Import path is too long");
            return false;
        }
        path_buffer[path_len++] = '.';
    }

    path_buffer[path_len] = '\0';
    import->module_path = path_buffer;
    import->module_path_length = path_len;
    return true;
}

static bool llstar_parse_identifier_import(LLStarParser* parser, VJImportDecl* import_decl,
                                           const char* first_ident, size_t first_len) {
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
        import_decl->kind = IMPORT_NAMESPACE;
        char* path_buffer = static_cast<char*>(arena_alloc(parser->arena, 256));
        if (!path_buffer) {
            llstar_error_impl(parser, "Out of memory while building import path");
            return false;
        }

        size_t path_len = 0;
        memcpy(path_buffer + path_len, first_ident, first_len);
        path_len += first_len;
        while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
            llstar_skip_newlines(parser);
            if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
                import_decl->kind = IMPORT_NAMED;
                import_decl->specifiers =
                    llstar_parse_import_specifiers(parser, &import_decl->specifier_count);
                if (!import_decl->specifiers) return false;
                break;
            }

            ParserTokenView const segment_view = llstar_current_token_view(parser);
            if (!segment_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected identifier after '.' in import path");
                return false;
            }
            path_buffer[path_len++] = '.';
            memcpy(path_buffer + path_len, segment_view.lexeme.data(), segment_view.lexeme.size());
            path_len += segment_view.lexeme.size();
            llstar_consume_impl(parser);
        }

        path_buffer[path_len] = '\0';
        import_decl->module_path = path_buffer;
        import_decl->module_path_length = path_len;
        llstar_skip_newlines(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
            import_decl->kind = IMPORT_NAMESPACE;
            llstar_skip_newlines(parser);
            ParserTokenView const alias_view = llstar_current_token_view(parser);
            if (!alias_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected alias after 'as'");
                return false;
            }
            llstar_consume_impl(parser);
            import_decl->namespace_alias = alias_view.lexeme.data();
            import_decl->namespace_alias_length = alias_view.lexeme.size();
        } else if (import_decl->kind == IMPORT_NAMESPACE) {
            import_decl->kind = IMPORT_SIDE_EFFECT;
        }
    } else {
        llstar_skip_newlines(parser);
    }

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM))) {
        import_decl->kind = IMPORT_MODULE_ALIAS;
        import_decl->specifier_count = 1;
        import_decl->specifiers = static_cast<VJImportSpecifier*>(
            arena_alloc(parser->arena, sizeof(VJImportSpecifier)));
        if (!import_decl->specifiers) {
            llstar_error_impl(parser, "Out of memory while creating module-alias specifier");
            return false;
        }
        import_decl->specifiers[0].name = "*";
        import_decl->specifiers[0].name_length = 1;
        import_decl->specifiers[0].alias = first_ident;
        import_decl->specifiers[0].alias_length = first_len;
        llstar_consume_impl(parser);
        llstar_skip_newlines(parser);
        return llstar_parse_import_module_path(parser, import_decl);
    }
    if (!import_decl->module_path) {
        import_decl->kind = IMPORT_SIDE_EFFECT;
        import_decl->module_path = first_ident;
        import_decl->module_path_length = first_len;
    }
    return true;
}

static ASTNode* llstar_parse_import_decl_direct(LLStarParser* parser) {
    ParserTokenView const import_view = llstar_current_token_view(parser);
    if (!import_view.is(vj::parser::parser_token_kind(TOKEN_KW_IMPORT))) {
        llstar_error_impl(parser, "Expected 'import'");
        return nullptr;
    }

    ParserTokenLocation const loc = import_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    VJImportDecl* import_decl = static_cast<VJImportDecl*>(
        arena_alloc(parser->arena, sizeof(VJImportDecl)));
    if (!import_decl) {
        llstar_error_impl(parser, "Out of memory while creating import declaration");
        return nullptr;
    }
    memset(import_decl, 0, sizeof(VJImportDecl));
    import_decl->location = loc.to_legacy();

    ParserTokenView current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid()) {
        llstar_error_impl(parser, "Incomplete import statement");
        return nullptr;
    }

    if (current_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
        import_decl->kind = IMPORT_SIDE_EFFECT;
        llstar_consume_impl(parser);
        import_decl->module_path = current_view.lexeme.data() + 1;
        import_decl->module_path_length = current_view.lexeme.size() - 2;
    } else if (current_view.is(vj::parser::parser_token_kind(TOKEN_STAR))) {
        import_decl->kind = IMPORT_NAMESPACE;
        llstar_consume_impl(parser);
        llstar_skip_newlines(parser);

        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_AS), "Expected 'as' after '*' in namespace import")) {
            return nullptr;
        }

        llstar_skip_newlines(parser);
        ParserTokenView const alias_view = llstar_current_token_view(parser);
        if (!alias_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected namespace alias");
            return nullptr;
        }
        llstar_consume_impl(parser);
        import_decl->namespace_alias = alias_view.lexeme.data();
        import_decl->namespace_alias_length = alias_view.lexeme.size();

        llstar_skip_newlines(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM), "Expected 'from' in namespace import")) {
            return nullptr;
        }
        llstar_skip_newlines(parser);
        if (!llstar_parse_import_module_path(parser, import_decl)) {
            return nullptr;
        }
    } else if (current_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        import_decl->kind = IMPORT_NAMED;
        import_decl->specifiers = llstar_parse_import_specifiers(parser, &import_decl->specifier_count);
        if (!import_decl->specifiers) {
            return nullptr;
        }

        llstar_skip_newlines(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM), "Expected 'from' after import specifiers")) {
            return nullptr;
        }
        llstar_skip_newlines(parser);
        if (!llstar_parse_import_module_path(parser, import_decl)) {
            return nullptr;
        }
    } else if (current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_consume_impl(parser);
        const char* first_ident = current_view.lexeme.data();
        size_t const first_len = current_view.lexeme.size();
        if (!llstar_parse_identifier_import(parser, import_decl, first_ident, first_len)) {
            return nullptr;
        }
    } else {
        llstar_error_impl(parser, "Invalid import statement");
        return nullptr;
    }

    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_import_decl_impl(parser->arena, import_decl, loc);
}

static ASTNode* llstar_parse_comptime_stmt_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is(vj::parser::parser_token_kind(TOKEN_KW_COMPTIME))) {
        llstar_error_impl(parser, "Expected 'comptime'");
        return nullptr;
    }
    ParserTokenLocation const loc = keyword_view.location;
    llstar_consume_impl(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        return body ? (ASTNode*)ast_comptime_stmt_impl(parser->arena, body, loc) : nullptr;
    }
    ASTExpr* inner = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!inner) {
        llstar_error_impl(parser, "Expected expression or block after 'comptime'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ASTExpr* comptime = ast_comptime_expr_impl(parser->arena, inner, nullptr, false, loc);
    return (ASTNode*)ast_expr_stmt_impl(parser->arena, comptime, loc);
}

static ASTExpr* llstar_parse_comptime_expr_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is(vj::parser::parser_token_kind(TOKEN_KW_COMPTIME))) {
        llstar_error_impl(parser, "Expected 'comptime'");
        return nullptr;
    }
    ParserTokenLocation const loc = keyword_view.location;
    llstar_consume_impl(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        return body ? ast_comptime_expr_impl(parser->arena, nullptr, body, true, loc) : nullptr;
    }
    ASTExpr* inner = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!inner) {
        llstar_error_impl(parser, "Expected expression or block after 'comptime'");
        return nullptr;
    }
    return ast_comptime_expr_impl(parser->arena, inner, nullptr, false, loc);
}

static ASTNode* llstar_parse_module_decl_direct(LLStarParser* parser) {
    VisibilityInfo visibility;
    if (!llstar_parse_visibility_prefix(parser, &visibility)) return nullptr;
    ParserTokenView const mod_view = llstar_current_token_view(parser);
    if (!mod_view.is(vj::parser::parser_token_kind(TOKEN_KW_MOD))) return nullptr;
    ParserTokenLocation const loc = mod_view.location;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected module name after 'mod'");
        return nullptr;
    }
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' after module name")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);

    size_t capacity = 8;
    size_t count = 0;
    ASTDecl** declarations = static_cast<ASTDecl**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTDecl*)));
    if (!declarations) return nullptr;
    ParseStateView state(parser->state);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        size_t const before_position = token_stream_position(state.stream());
        int const errors_before = llstar_error_count_impl(parser);
        ASTNode* node = llstar_parse_declaration_impl(parser);
        if (!node || node == (ASTNode*)1) {
            if (llstar_error_count_impl(parser) == errors_before) {
                llstar_error_impl(parser, "Expected declaration in module body");
            }
            llstar_recover_impl(parser);
            ParserTokenView current_view = llstar_current_token_view(parser);
            if (current_view.is(vj::parser::parser_token_kind(TOKEN_RBRACE))) {
                break;
            }
            if (token_stream_position(state.stream()) == before_position &&
                current_view.is_valid() &&
                !current_view.is(vj::parser::parser_token_kind(TOKEN_EOF))) {
                token_stream_consume(state.stream());
            }
            while (true) {
                current_view = llstar_current_token_view(parser);
                if (!current_view.is(vj::parser::parser_token_kind(TOKEN_SEMICOLON)) &&
                    !current_view.is(vj::parser::parser_token_kind(TOKEN_NEWLINE))) {
                    break;
                }
                token_stream_consume(state.stream());
            }
            llstar_skip_newlines(parser);
            continue;
        }
        ASTDecl* declaration = (ASTDecl*)node;
        ASTStmt const* possible_stmt = (ASTStmt*)node;
        if (possible_stmt->type == STMT_DECL && possible_stmt->as.decl_stmt.decl) {
            declaration = possible_stmt->as.decl_stmt.decl;
        }
        if (declaration->type < DECL_VARIABLE || declaration->type > DECL_TYPE_ALIAS) {
            llstar_error_impl(parser, "Module body only accepts declarations");
            return nullptr;
        }
        if (count == capacity) {
            capacity *= 2;
            ASTDecl** grown = static_cast<ASTDecl**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTDecl*)));
            if (!grown) return nullptr;
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(declarations),
                   count * sizeof(ASTDecl*));
            declarations = grown;
        }
        declarations[count++] = declaration;
        llstar_skip_newlines(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after module body")) {
        ParserTokenView const current_view = llstar_current_token_view(parser);
        if (!current_view.is(vj::parser::parser_token_kind(TOKEN_EOF))) {
            return nullptr;
        }
    }
    ASTDecl* declaration = ast_module_decl_impl(parser->arena, name_view.lexeme.data(),
                                                name_view.lexeme.size(),
                                                declarations, count, loc);
    if (declaration) declaration->visibility = visibility;
    return (ASTNode*)declaration;
}

static ASTNode* llstar_parse_macro_decl_direct(LLStarParser* parser) {
    ParserTokenView const macro_view = llstar_current_token_view(parser);
    if (!macro_view.is(vj::parser::parser_token_kind(TOKEN_KW_MACRO))) {
        llstar_error_impl(parser, "Expected 'macro'");
        return nullptr;
    }
    ParserTokenLocation const loc = macro_view.location;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected macro name");
        return nullptr;
    }
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN), "Expected '(' after macro name")) {
        return nullptr;
    }

    size_t capacity = 8;
    size_t count = 0;
    ASTParam* params = static_cast<ASTParam*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTParam)));
    if (!params) return nullptr;
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        if (count == capacity) {
            capacity *= 2;
            ASTParam* grown = static_cast<ASTParam*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTParam)));
            if (!grown) return nullptr;
            memcpy(grown, params, count * sizeof(ASTParam));
            params = grown;
        }
        ParserTokenView const param_view = llstar_current_token_view(parser);
        if (!param_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected macro parameter name");
            return nullptr;
        }
        for (size_t i = 0; i < count; i++) {
            if (params[i].name_length == param_view.lexeme.size() &&
                memcmp(params[i].name, param_view.lexeme.data(), param_view.lexeme.size()) == 0) {
                llstar_error_impl(parser, "Duplicate language macro parameter");
                return nullptr;
            }
        }
        llstar_consume_impl(parser);
        ASTParam& param = params[count++];
        memset(&param, 0, sizeof(ASTParam));
        param.name = param_view.lexeme.data();
        param.name_length = param_view.lexeme.size();
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after macro parameters")) {
        return nullptr;
    }
    ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (!body) {
        llstar_error_impl(parser, "Expected macro body");
        return nullptr;
    }
    if (body->type != STMT_BLOCK || body->as.block.count != 1 ||
        !body->as.block.statements[0] ||
        body->as.block.statements[0]->type != STMT_EXPRESSION) {
        llstar_error_impl(parser, "Language macro body must contain exactly one expression");
        return nullptr;
    }
    return (ASTNode*)ast_macro_decl_impl(parser->arena, name_view.lexeme.data(),
                                         name_view.lexeme.size(),
                                         params, count, body, loc);
}

static ASTExpr* llstar_parse_macro_call_direct(LLStarParser* parser) {
    ParserTokenView const at_view = llstar_current_token_view(parser);
    if (!at_view.is(vj::parser::parser_token_kind(TOKEN_AT))) return nullptr;
    ErrorContext* context = llstar_context(parser);
    ParserTokenLocation const loc = at_view.location;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected macro name after '@'");
        return nullptr;
    }
    llstar_consume_impl(parser);

    size_t capacity = 8;
    size_t count = 0;
    ASTExpr** args = static_cast<ASTExpr**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTExpr*)));
    if (!args) return nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
            if (count == capacity) {
                capacity *= 2;
                ASTExpr** grown = static_cast<ASTExpr**>(
                    arena_alloc(parser->arena, capacity * sizeof(ASTExpr*)));
                if (!grown) return nullptr;
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(args),
                       count * sizeof(ASTExpr*));
                args = grown;
            }
            args[count] = (ASTExpr*)llstar_parse_expression_impl(parser);
            if (!args[count++]) return nullptr;
            if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
        }
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after macro arguments")) {
            return nullptr;
        }
    }

    ParserTokenView following_view = llstar_current_token_view(parser);
    int following_offset = 1;
    while (following_view.is(vj::parser::parser_token_kind(TOKEN_NEWLINE))) {
        following_view = llstar_lookahead_view(parser, ++following_offset);
    }
    if (following_view.is_valid() &&
        (following_view.location.line == loc.line || !context || context->function_depth == 0)) {
        switch (following_view.type) {
            case vj::parser::parser_token_kind(TOKEN_KW_PUB):
            case vj::parser::parser_token_kind(TOKEN_KW_EXPORT):
            case vj::parser::parser_token_kind(TOKEN_KW_LET):
            case vj::parser::parser_token_kind(TOKEN_KW_MUT):
            case vj::parser::parser_token_kind(TOKEN_KW_CONST):
            case vj::parser::parser_token_kind(TOKEN_KW_FUNC):
            case vj::parser::parser_token_kind(TOKEN_KW_FN):
            case vj::parser::parser_token_kind(TOKEN_KW_STRUCT):
            case vj::parser::parser_token_kind(TOKEN_KW_ENUM):
            case vj::parser::parser_token_kind(TOKEN_KW_INTERFACE):
            case vj::parser::parser_token_kind(TOKEN_KW_TYPE):
            case vj::parser::parser_token_kind(TOKEN_KW_IMPL):
            case vj::parser::parser_token_kind(TOKEN_KW_MACRO):
            case vj::parser::parser_token_kind(TOKEN_KW_MOD):
            case vj::parser::parser_token_kind(TOKEN_KW_USE):
                if (!context || !context->decorator_error_reported) {
                    error_report(
                        context, 0,
                        following_view.location,
                        "Parse error at line %d near '%.*s': Declaration decorators are not "
                        "supported; '@name(...)' is a macro call",
                        static_cast<int>(following_view.location.line),
                        static_cast<int>(following_view.lexeme.size()),
                        following_view.lexeme.data());
                    if (context) context->decorator_error_reported = true;
                }
                break;
            default:
                break;
        }
    }
    return ast_macro_call_expr_impl(parser->arena, name_view.lexeme.data(),
                                    name_view.lexeme.size(),
                                    args, count, loc);
}

static bool llstar_parse_visibility_prefix(LLStarParser* parser, VisibilityInfo* visibility) {
    if (!parser || !visibility) return false;
    visibility->level = VISIBILITY_PRIVATE;
    visibility->module_path = nullptr;
    visibility->module_path_length = 0;
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_PUB))) return true;
    visibility->level = VISIBILITY_PUBLIC;
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) return true;

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_SUPER))) {
        visibility->level = VISIBILITY_SUPER;
    } else if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_IN))) {
        ParserTokenView const first_view = llstar_current_token_view(parser);
        if (!first_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected module path after 'in'");
            return false;
        }
        visibility->level = VISIBILITY_MODULE;
        visibility->module_path = first_view.lexeme.data();
        const char* end = first_view.lexeme.data() + first_view.lexeme.size();
        llstar_consume_impl(parser);
        while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SCOPE))) {
            ParserTokenView const segment_view = llstar_current_token_view(parser);
            if (!segment_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
                llstar_error_impl(parser, "Expected identifier after '::' in visibility path");
                return false;
            }
            end = segment_view.lexeme.data() + segment_view.lexeme.size();
            llstar_consume_impl(parser);
        }
        visibility->module_path_length = (size_t)(end - visibility->module_path);
    } else {
        ParserTokenView const modifier_view = llstar_current_token_view(parser);
        if (!modifier_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) ||
            modifier_view.lexeme.size() != 5 ||
            memcmp(modifier_view.lexeme.data(), "crate", 5) != 0) {
            llstar_error_impl(parser, "Invalid visibility modifier");
            return false;
        }
        visibility->level = VISIBILITY_CRATE;
        llstar_consume_impl(parser);
    }
    return llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN),
                                "Expected ')' after visibility modifier");
}

static ASTNode* llstar_parse_use_decl_direct(LLStarParser* parser) {
    if (!parser) return nullptr;
    llstar_error_impl(parser,
                 "'use' declarations are reserved but not supported; use 'import' for "
                 "bindings and 'export ... from' for re-exports");
    return nullptr;
}

static ASTNode* llstar_parse_export_all(LLStarParser* parser, VJExportDecl* export_decl,
                                        ParserTokenLocation loc) {
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
        llstar_skip_newlines(parser);
        ParserTokenView const alias_view = llstar_current_token_view(parser);
        if (!alias_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected namespace name after 'as'");
            return nullptr;
        }
        llstar_consume_impl(parser);
        export_decl->kind = EXPORT_ALL_AS;
        export_decl->as.reexport.alias = alias_view.lexeme.data();
        export_decl->as.reexport.alias_length = alias_view.lexeme.size();
    } else {
        export_decl->kind = EXPORT_ALL;
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM), "Expected 'from' in re-export")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);
    ParserTokenView const module_path_view = llstar_current_token_view(parser);
    if (!module_path_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
        llstar_error_impl(parser, "Expected module path string");
        return nullptr;
    }
    llstar_consume_impl(parser);
    export_decl->as.reexport.from_module = module_path_view.lexeme.data() + 1;
    export_decl->as.reexport.from_module_length = module_path_view.lexeme.size() - 2;
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_export_decl_impl(parser->arena, export_decl, loc);
}

static ASTNode* llstar_parse_export_named(LLStarParser* parser, VJExportDecl* export_decl,
                                          ParserTokenLocation loc) {
    export_decl->kind = EXPORT_NAMED;
    export_decl->as.named.specifiers =
        llstar_parse_export_specifiers(parser, &export_decl->as.named.specifier_count);
    if (!export_decl->as.named.specifiers) return nullptr;
    if (export_decl->as.named.specifier_count == 0) {
        llstar_error_impl(parser, "Named export list cannot be empty");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM))) {
        llstar_skip_newlines(parser);
        ParserTokenView const module_path_view = llstar_current_token_view(parser);
        if (!module_path_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
            llstar_error_impl(parser, "Expected module path string");
            return nullptr;
        }
        llstar_consume_impl(parser);
        export_decl->as.named.from_module = module_path_view.lexeme.data() + 1;
        export_decl->as.named.from_module_length = module_path_view.lexeme.size() - 2;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_export_decl_impl(parser->arena, export_decl, loc);
}

static ASTNode* llstar_parse_export_decl_direct(LLStarParser* parser) {
    ParserTokenView const export_view = llstar_current_token_view(parser);
    if (!export_view.is(vj::parser::parser_token_kind(TOKEN_KW_EXPORT))) {
        llstar_error_impl(parser, "Expected 'export'");
        return nullptr;
    }

    ParserTokenLocation const loc = export_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    VJExportDecl* export_decl = static_cast<VJExportDecl*>(
        arena_alloc(parser->arena, sizeof(VJExportDecl)));
    if (!export_decl) {
        llstar_error_impl(parser, "Out of memory while creating export declaration");
        return nullptr;
    }
    memset(export_decl, 0, sizeof(VJExportDecl));
    export_decl->location = loc.to_legacy();

    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_STAR))) {
        return llstar_parse_export_all(parser, export_decl, loc);
    }

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        return llstar_parse_export_named(parser, export_decl, loc);
    }

    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid()) {
        llstar_error_impl(parser, "Incomplete export statement");
        return nullptr;
    }

    if (current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
        current_view.lexeme.size() == 7 &&
        memcmp(current_view.lexeme.data(), "default", 7) == 0) {
        llstar_error_impl(parser, "VJ does not support default exports; use a named export");
        return nullptr;
    }

    if (current_view.is(vj::parser::parser_token_kind(TOKEN_KW_FUNC)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_FN)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_ASYNC)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_LET)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_MUT)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_CONST)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_STRUCT)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_ENUM)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_TYPE)) ||
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_INTERFACE))) {
        export_decl->kind = EXPORT_DECLARATION;
        VJRuleID declaration_rule = RULE_VAR_DECL;
        switch (current_view.type) {
            case vj::parser::parser_token_kind(TOKEN_KW_FUNC):
            case vj::parser::parser_token_kind(TOKEN_KW_FN):
            case vj::parser::parser_token_kind(TOKEN_KW_ASYNC):
                declaration_rule = RULE_FUNC_DECL;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_CONST):
                declaration_rule = RULE_CONST_DECL;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_STRUCT):
                declaration_rule = RULE_STRUCT_DECL;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_ENUM):
                declaration_rule = RULE_ENUM_DECL;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_INTERFACE):
                declaration_rule = RULE_TRAIT_DECL;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_TYPE):
                declaration_rule = RULE_TYPE_ALIAS;
                break;
            case vj::parser::parser_token_kind(TOKEN_KW_LET):
            case vj::parser::parser_token_kind(TOKEN_KW_MUT):
                declaration_rule = RULE_VAR_DECL;
                break;
            default:
                break;
        }
        ASTNode* parsed_decl = llstar_parse_rule_impl(parser, declaration_rule);
        if (!parsed_decl || parsed_decl == (ASTNode*)1) {
            llstar_error_impl(parser, "Expected declaration after 'export'");
            return nullptr;
        }

        ASTStmt const* stmt = (ASTStmt*)parsed_decl;
        if (((uintptr_t)parsed_decl % alignof(ASTStmt)) == 0 &&
            stmt->type == STMT_DECL && stmt->as.decl_stmt.decl) {
            export_decl->as.decl.declaration = stmt->as.decl_stmt.decl;
        } else {
            export_decl->as.decl.declaration = (ASTDecl*)parsed_decl;
        }
        return (ASTNode*)ast_export_decl_impl(parser->arena, export_decl, loc);
    }

    llstar_error_impl(parser, "Invalid export statement");
    return nullptr;
}

static ASTExpr* llstar_parse_call_postfix(LLStarParser* parser, ASTExpr* expr,
                                          ASTTypeExpr** explicit_type_args,
                                          size_t explicit_type_arg_count) {
    ASTExpr** args = nullptr;
    size_t arg_count = 0;
    size_t arg_capacity = 0;
    llstar_skip_newlines(parser);
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        while (true) {
            ASTExpr* arg = (ASTExpr*)llstar_parse_expression_impl(parser);
            if (!arg) {
                llstar_error_impl(parser, "Expected call argument expression");
                return nullptr;
            }
            if (arg_count >= arg_capacity) {
                size_t const new_capacity = arg_capacity == 0 ? 4 : arg_capacity * 2;
                ASTExpr** grown = static_cast<ASTExpr**>(
                    arena_alloc(parser->arena, sizeof(ASTExpr*) * new_capacity));
                if (!grown) {
                    llstar_error_impl(parser, "Out of memory while parsing call arguments");
                    return nullptr;
                }
                if (args && arg_count > 0) {
                    memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(args),
                           sizeof(ASTExpr*) * arg_count);
                }
                args = grown;
                arg_capacity = new_capacity;
            }
            args[arg_count++] = arg;
            llstar_skip_newlines(parser);
            if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
            llstar_skip_newlines(parser);
            if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) break;
        }
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after call arguments")) {
        return nullptr;
    }
    ParserTokenLocation loc = ParserTokenLocation::from_legacy(expr->location);
    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (current_view.is_valid()) loc = current_view.location;
    return ast_call_expr_with_type_args_impl(parser->arena, expr, explicit_type_args,
                                             explicit_type_arg_count, args, arg_count, loc);
}

static bool llstar_looks_like_generic_call(LLStarParser* parser, int first_argument_offset) {
    int depth = 1;
    int bracket_depth = 0;
    for (int offset = first_argument_offset; offset < 128; offset++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, offset);
        if (!token_view.is_valid() || token_view.is(TOKEN_EOF)) break;
        if (token_view.is(TOKEN_NEWLINE)) continue;
        if (token_view.is(TOKEN_LESS)) {
            depth++;
        } else if (token_view.is(TOKEN_GREATER)) {
            depth--;
            if (depth == 0) {
                int next_offset = offset + 1;
                ParserTokenView next_view = llstar_lookahead_view(parser, next_offset);
                while (next_view.is(TOKEN_NEWLINE)) {
                    next_view = llstar_lookahead_view(parser, ++next_offset);
                }
                return next_view.is(TOKEN_LPAREN);
            }
        } else if (token_view.is(TOKEN_LBRACKET)) {
            bracket_depth++;
        } else if (token_view.is(TOKEN_RBRACKET)) {
            if (bracket_depth > 0) bracket_depth--;
        } else if (token_view.is(TOKEN_RIGHT_SHIFT)) {
            depth -= 2;
            if (depth <= 0) {
                int next_offset = offset + 1;
                ParserTokenView next_view = llstar_lookahead_view(parser, next_offset);
                while (next_view.is(TOKEN_NEWLINE)) {
                    next_view = llstar_lookahead_view(parser, ++next_offset);
                }
                return depth == 0 && next_view.is(TOKEN_LPAREN);
            }
        } else if ((token_view.is(TOKEN_SEMICOLON) && bracket_depth == 0) ||
                   token_view.is(TOKEN_LBRACE) || token_view.is(TOKEN_RBRACE)) {
            break;
        }
    }
    return false;
}

static void llstar_skip_postfix_continuation_newlines(LLStarParser* parser) {
    ParserTokenView const lookahead_view = llstar_current_token_view(parser);
    if (!lookahead_view.is(TOKEN_NEWLINE)) return;

    int lookahead_index = 1;
    ParserTokenView significant_view{};
    while (true) {
        significant_view = llstar_lookahead_view(parser, lookahead_index);
        if (!significant_view.is_valid()) break;
        if (!significant_view.is(TOKEN_NEWLINE)) break;
        lookahead_index++;
    }
    bool const generic_call_continuation =
        significant_view.is(TOKEN_LESS) &&
        llstar_looks_like_generic_call(parser, lookahead_index + 1);
    if (significant_view.is(TOKEN_DOT) ||
        significant_view.is(TOKEN_LBRACKET) ||
        significant_view.is(TOKEN_KW_AS) ||
        generic_call_continuation) {
        llstar_skip_newlines(parser);
    }
}

static ASTExpr* llstar_parse_index_postfix(LLStarParser* parser, ASTExpr* expr,
                                            bool* matched) {
    *matched = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET));
    if (!*matched) return expr;

    ASTExpr* index = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!index) {
        llstar_error_impl(parser, "Expected index expression");
        return nullptr;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET),
                              "Expected ']' after index expression")) {
        return nullptr;
    }
    ParserTokenLocation const loc = ParserTokenLocation::from_legacy(index->location);
    return ast_index_expr_impl(parser->arena, expr, index, loc);
}

static ASTNode* llstar_parse_postfix_direct(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }
    ErrorContext* context = llstar_context(parser);

    ASTExpr* expr = (ASTExpr*)llstar_parse_rule_impl(parser, RULE_PRIMARY);
    if (!expr) {
        return nullptr;
    }

    while (true) {
        llstar_skip_postfix_continuation_newlines(parser);

        ASTTypeExpr** explicit_type_args = nullptr;
        size_t explicit_type_arg_count = 0;
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
            if (llstar_looks_like_generic_call(parser, 2)) {
                ASTGenericArgList const* generic_args =
                    llstar_parse_generic_arg_list_direct(parser);
                if (!generic_args) return nullptr;
                explicit_type_args = generic_args->args;
                explicit_type_arg_count = generic_args->count;
            }
        }

        bool has_call = false;
        if (explicit_type_args) {
            has_call = llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN),
                                            "Expected '(' after explicit type arguments");
        } else {
            has_call = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LPAREN));
        }
        if (has_call) {
            expr = llstar_parse_call_postfix(parser, expr, explicit_type_args,
                                              explicit_type_arg_count);
            if (!expr) return nullptr;
            continue;
        }

        bool index_matched = false;
        ASTExpr* indexed_expr = llstar_parse_index_postfix(parser, expr, &index_matched);
        if (index_matched) {
            if (!indexed_expr) return nullptr;
            expr = indexed_expr;
            continue;
        }

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SCOPE))) {
            ParserTokenView const member_view = llstar_current_token_view(parser);
            if (!member_view.is_valid() || !llstar_member_name_token(member_view.type)) {
                llstar_error_impl(parser, "Expected name after '::'");
                return nullptr;
            }
            llstar_consume_impl(parser);
            expr = ast_scope_expr_impl(parser->arena, expr, member_view.lexeme.data(),
                                       member_view.lexeme.size(), member_view.location);
            continue;
        }

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
            ParserTokenView const member_view = llstar_current_token_view(parser);
            if (!member_view.is_valid() || !llstar_member_name_token(member_view.type)) {
                // Incomplete `receiver.` (common while typing member completion).
                // Keep the receiver expression so the enclosing function/bindings
                // remain in the recovered AST for LSP indexing.
                const ErrorContext* errors = llstar_context(parser);
                if (!errors || !errors->editor_member_recovery) {
                    llstar_error_impl(parser, "Expected member name after '.'");
                }
                ParserTokenLocation const loc =
                    member_view.is_valid() ? member_view.location
                           : (expr ? ParserTokenLocation::from_legacy(expr->location)
                                   : ParserTokenLocation{});
                ASTExpr* incomplete = ast_member_expr_impl(parser->arena, expr, "", 0, loc);
                if (incomplete) {
                    expr = incomplete;
                }
                break;
            }
            llstar_consume_impl(parser);
            expr = ast_member_expr_impl(parser->arena, expr, member_view.lexeme.data(),
                                        member_view.lexeme.size(), member_view.location);
            continue;
        }

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_QUESTION_DOT))) {
            ParserTokenView const member_view = llstar_current_token_view(parser);
            if (!member_view.is_valid() || !llstar_member_name_token(member_view.type)) {
                const ErrorContext* errors = llstar_context(parser);
                if (!errors || !errors->editor_member_recovery) {
                    llstar_error_impl(parser, "Expected member name after '?.'");
                }
                ParserTokenLocation const loc =
                    member_view.is_valid() ? member_view.location
                           : (expr ? ParserTokenLocation::from_legacy(expr->location)
                                   : ParserTokenLocation{});
                ASTExpr* member_expr = ast_identifier_impl(parser->arena, "", 0, loc);
                ASTExpr* incomplete = ast_binary_expr_impl(
                    parser->arena, expr, vj::parser::parser_token_kind(TOKEN_QUESTION_DOT), member_expr, loc);
                if (incomplete) {
                    expr = incomplete;
                }
                break;
            }
            llstar_consume_impl(parser);
            ASTExpr* member_expr = ast_identifier_impl(
                parser->arena, member_view.lexeme.data(), member_view.lexeme.size(),
                member_view.location);
            expr = ast_binary_expr_impl(
                parser->arena, expr, vj::parser::parser_token_kind(TOKEN_QUESTION_DOT), member_expr,
                member_view.location);
            continue;
        }

        ParserTokenView const postfix_view = llstar_current_token_view(parser);
        if (postfix_view.is(vj::parser::parser_token_kind(TOKEN_INCREMENT)) ||
            postfix_view.is(vj::parser::parser_token_kind(TOKEN_DECREMENT))) {
            llstar_consume_impl(parser);
            expr = ast_unary_expr_impl(parser->arena, postfix_view.type, expr, false,
                                       postfix_view.location);
            continue;
        }

        if ((!context || !context->suppress_as_cast_in_workflow_publish) &&
            llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
            ASTTypeExpr* target_type = llstar_parse_type_expr_direct(parser);
            if (!target_type) {
                llstar_error_impl(parser, "Expected type after 'as'");
                return nullptr;
            }
            ParserTokenLocation loc = ParserTokenLocation::from_legacy(expr->location);
            ParserTokenView const current_view = llstar_current_token_view(parser);
            if (current_view.is_valid()) {
                loc = current_view.location;
            }
            expr = ast_cast_expr_impl(parser->arena, expr, target_type, loc);
            continue;
        }

        break;
    }

    return (ASTNode*)expr;
}

static ASTExpr* llstar_parse_interpolated_string_direct(LLStarParser* parser) {
    ParserTokenView const first_view = llstar_current_token_view(parser);
    if (!first_view.is(vj::parser::parser_token_kind(TOKEN_STRING_PART)) &&
        !first_view.is(vj::parser::parser_token_kind(TOKEN_INTERP_START))) {
        llstar_error_impl(parser, "Expected interpolated string segment");
        return nullptr;
    }

    ParserTokenLocation const loc = first_view.location;
    const bool is_template = !first_view.lexeme.empty() && first_view.lexeme.front() == '`';
    size_t capacity = 8;
    size_t count = 0;
    ASTInterpPart* parts = static_cast<ASTInterpPart*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTInterpPart)));
    if (!parts) {
        llstar_error_impl(parser, "Out of memory while parsing interpolated string");
        return nullptr;
    }

    auto append_part = [&](const ASTInterpPart& part) -> bool {
        if (count >= capacity) {
            size_t const new_capacity = capacity * 2;
            ASTInterpPart* grown = static_cast<ASTInterpPart*>(
                arena_alloc(parser->arena, new_capacity * sizeof(ASTInterpPart)));
            if (!grown) {
                return false;
            }
            memcpy(grown, parts, count * sizeof(ASTInterpPart));
            parts = grown;
            capacity = new_capacity;
        }
        parts[count++] = part;
        return true;
    };

    if (first_view.is(vj::parser::parser_token_kind(TOKEN_STRING_PART))) {
        ASTInterpPart literal = {};
        literal.is_literal = true;
        literal.as.string.value = first_view.lexeme.data() + 1;
        literal.as.string.length = first_view.lexeme.size() > 0
                                       ? first_view.lexeme.size() - 1
                                       : 0;
        if (!append_part(literal)) {
            llstar_error_impl(parser, "Out of memory while growing interpolated string");
            return nullptr;
        }
        llstar_consume_impl(parser);
    }

    while (true) {
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_INTERP_START),
                                  "Expected '${' in interpolated string")) {
            return nullptr;
        }

        ASTExpr* embedded = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!embedded) {
            llstar_error_impl(parser, "Expected expression in string interpolation");
            return nullptr;
        }
        ASTInterpPart expression = {};
        expression.is_literal = false;
        expression.as.expr = embedded;
        if (!append_part(expression)) {
            llstar_error_impl(parser, "Out of memory while growing interpolated string");
            return nullptr;
        }

        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_INTERP_END),
                                  "Expected '}' after string interpolation")) {
            return nullptr;
        }

        ParserTokenView const continuation_view = llstar_current_token_view(parser);
        if (!continuation_view.is_valid()) {
            return nullptr;
        }
        if (continuation_view.is(vj::parser::parser_token_kind(TOKEN_STRING_PART))) {
            ASTInterpPart literal = {};
            literal.is_literal = true;
            literal.as.string.value = continuation_view.lexeme.data();
            literal.as.string.length = continuation_view.lexeme.size();
            if (!append_part(literal)) {
                llstar_error_impl(parser, "Out of memory while growing interpolated string");
                return nullptr;
            }
            llstar_consume_impl(parser);
            continue;
        }
        if (continuation_view.is(vj::parser::parser_token_kind(TOKEN_INTERP_START))) {
            continue;
        }
        if (continuation_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
            if (continuation_view.lexeme.size() > 1) {
                ASTInterpPart literal = {};
                literal.is_literal = true;
                literal.as.string.value = continuation_view.lexeme.data();
                literal.as.string.length = continuation_view.lexeme.size() - 1;
                if (!append_part(literal)) {
                    llstar_error_impl(parser, "Out of memory while growing interpolated string");
                    return nullptr;
                }
            }
            llstar_consume_impl(parser);
            break;
        }

        llstar_error_impl(parser, "Unexpected token after string interpolation");
        return nullptr;
    }

    for (size_t i = 0; i < count; ++i) {
        if (parts[i].is_literal) {
            std::size_t error_offset = 0;
            if (!vj_decode_template_text({parts[i].as.string.value, parts[i].as.string.length}, is_template,
                                         &error_offset)) {
                const auto* failure = parts[i].as.string.value + error_offset;
                vj::parser::llstar_error_in_source_impl(parser, loc,
                    {first_view.lexeme.data(), static_cast<std::size_t>(failure - first_view.lexeme.data())},
                    "Invalid template escape");
                return nullptr;
            }
        }
    }
    ASTExpr* result = ast_interpolated_str_impl(parser->arena, parts, count, loc);
    if (result) result->as.interpolated.is_template = is_template;
    return result;
}

static bool llstar_primary_starts_lambda(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        return false;
    }

    int depth_paren = 0;
    int depth_bracket = 0;
    int depth_brace = 0;

    for (int k = 1; k <= 256; k++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, k);
        if (!token_view.is_valid()) {
            return false;
        }

        switch (token_view.type) {
            case vj::parser::parser_token_kind(TOKEN_LPAREN):
                depth_paren++;
                break;
            case vj::parser::parser_token_kind(TOKEN_RPAREN):
                depth_paren--;
                if (depth_paren == 0 && depth_bracket == 0 && depth_brace == 0) {
                    return llstar_lookahead_view(parser, k + 1).is(TOKEN_FAT_ARROW);
                }
                break;
            case vj::parser::parser_token_kind(TOKEN_LBRACKET):
                depth_bracket++;
                break;
            case vj::parser::parser_token_kind(TOKEN_RBRACKET):
                if (depth_bracket > 0) {
                    depth_bracket--;
                }
                break;
            case vj::parser::parser_token_kind(TOKEN_LBRACE):
                depth_brace++;
                break;
            case vj::parser::parser_token_kind(TOKEN_RBRACE):
                if (depth_brace > 0) {
                    depth_brace--;
                }
                break;
            case vj::parser::parser_token_kind(TOKEN_EOF):
                return false;
            default:
                break;
        }
    }

    return false;
}

static bool llstar_primary_starts_struct_literal(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        return false;
    }
    if (!llstar_lookahead_view(parser, 2).is(TOKEN_LBRACE)) {
        return false;
    }
    ParserTokenView const first_view = llstar_lookahead_view(parser, 3);
    if (!first_view.is_valid()) {
        return false;
    }
    if (first_view.is(TOKEN_RBRACE)) {
        return true;
    }
    return first_view.is(TOKEN_IDENTIFIER) && llstar_lookahead_view(parser, 4).is(TOKEN_COLON);
}

static bool llstar_parenthesized_has_top_level_comma(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        return false;
    }

    int paren_depth = 0;
    int bracket_depth = 0;
    int brace_depth = 0;
    for (int index = 2; ; index++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, index);
        if (!token_view.is_valid() || token_view.is(TOKEN_EOF)) {
            return false;
        }
        if (token_view.is(TOKEN_LPAREN)) {
            paren_depth++;
        } else if (token_view.is(TOKEN_RPAREN)) {
            if (paren_depth == 0 && bracket_depth == 0 && brace_depth == 0) {
                return false;
            }
            if (paren_depth > 0) paren_depth--;
        } else if (token_view.is(TOKEN_LBRACKET)) {
            bracket_depth++;
        } else if (token_view.is(TOKEN_RBRACKET)) {
            if (bracket_depth > 0) bracket_depth--;
        } else if (token_view.is(TOKEN_LBRACE)) {
            brace_depth++;
        } else if (token_view.is(TOKEN_RBRACE)) {
            if (brace_depth > 0) brace_depth--;
        } else if (token_view.is(TOKEN_COMMA) && paren_depth == 0 &&
                   bracket_depth == 0 && brace_depth == 0) {
            return true;
        }
    }
}

static ASTExpr* llstar_parse_tuple_direct(LLStarParser* parser) {
    ParserTokenView const open_view = llstar_current_token_view(parser);
    if (!open_view.is(TOKEN_LPAREN)) {
        return nullptr;
    }

    ParserTokenLocation const loc = open_view.location;
    size_t capacity = 4;
    size_t count = 0;
    ASTExpr** elements = static_cast<ASTExpr**>(
        arena_alloc(parser->arena, sizeof(ASTExpr*) * capacity));
    if (!elements) {
        llstar_error_impl(parser, "Out of memory while parsing tuple literal");
        return nullptr;
    }

    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        llstar_consume_impl(parser);
        return ast_tuple_lit_impl(parser->arena, nullptr, 0, loc);
    }
    ASTExpr* first = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!first) {
        llstar_error_impl(parser, "Expected expression inside tuple literal");
        return nullptr;
    }
    elements[count++] = first;
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COMMA), "Expected ',' in tuple literal")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        llstar_consume_impl(parser);
        return ast_tuple_lit_impl(parser->arena, elements, count, loc);
    }

    while (true) {
        ASTExpr* element = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!element) {
            llstar_error_impl(parser, "Expected tuple literal element");
            return nullptr;
        }
        if (count >= capacity) {
            size_t const new_capacity = capacity * 2;
            ASTExpr** grown = static_cast<ASTExpr**>(
                arena_alloc(parser->arena, sizeof(ASTExpr*) * new_capacity));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing tuple literal");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(elements),
                   sizeof(ASTExpr*) * count);
            elements = grown;
            capacity = new_capacity;
        }
        elements[count++] = element;
        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }
        llstar_skip_newlines(parser);
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
            break;
        }
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after tuple elements")) {
        return nullptr;
    }
    return ast_tuple_lit_impl(parser->arena, elements, count, loc);
}

static ASTExpr* llstar_parse_grouping_direct(LLStarParser* parser) {
    ParserTokenView const open_view = llstar_current_token_view(parser);
    if (!open_view.is(TOKEN_LPAREN)) {
        return nullptr;
    }
    ParserTokenLocation const loc = open_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);
    ASTExpr* expr = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!expr) {
        llstar_error_impl(parser, "Expected expression inside parentheses");
        return nullptr;
    }
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after expression")) {
        return nullptr;
    }
    return ast_grouping_expr_impl(parser->arena, expr, loc);
}

static ASTNode* llstar_parse_lambda_expr_direct(LLStarParser* parser, bool is_async = false) {
    ParserTokenView const lparen_view = llstar_current_token_view(parser);
    if (!lparen_view.is(TOKEN_LPAREN)) {
        llstar_error_impl(parser, "Expected '(' to start lambda");
        return nullptr;
    }

    ParserTokenLocation const loc = lparen_view.location;
    ASTParam* params = nullptr;
    size_t param_count = 0;
    bool is_variadic = false;
    if (!llstar_parse_ast_param_list(parser, true, false, true, &params, &param_count,
                                     &is_variadic)) return nullptr;
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_FAT_ARROW), "Expected '=>' after lambda parameters")) {
        return nullptr;
    }

    ASTStmt* body_block = nullptr;
    ASTExpr* body_expr = nullptr;
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        ErrorContext* context = llstar_context(parser);
        const int saved_loop_depth = context ? context->loop_depth : 0;
        ErrorContext* errors = context;
        const int errors_before_body = errors ? errors->error_count : 0;
        if (context) {
            context->function_depth++;
            context->loop_depth = 0;
        }
        body_block = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        if (context) {
            context->function_depth--;
            context->loop_depth = saved_loop_depth;
        }
        if (!body_block || (errors && errors->error_count > errors_before_body)) {
            llstar_error_impl(parser, "Expected lambda block body");
            return nullptr;
        }
    } else {
        body_expr = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!body_expr) {
            llstar_error_impl(parser, "Expected lambda expression body");
            return nullptr;
        }
    }

    ASTExpr* lambda = ast_lambda_expr_impl(
        parser->arena, params, param_count, body_expr, body_block, loc);
    if (lambda) lambda->as.lambda.is_async = is_async;
    return (ASTNode*)lambda;
}

static ASTTypeParam* llstar_parse_type_params_direct(LLStarParser* parser, size_t* out_count) {
    *out_count = 0;
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        return nullptr;
    }

    size_t capacity = 4;
    ASTTypeParam* params = static_cast<ASTTypeParam*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTTypeParam)));
    if (!params) {
        llstar_error_impl(parser, "Out of memory while parsing type parameters");
        return nullptr;
    }

    bool saw_default = false;
    do {
        llstar_skip_newlines(parser);
        ParserTokenView const name_view = llstar_current_token_view(parser);
        if (!name_view.is(TOKEN_IDENTIFIER)) {
            llstar_error_impl(parser, "Expected type parameter name");
            return nullptr;
        }
        if (*out_count >= capacity) {
            capacity *= 2;
            ASTTypeParam* grown = static_cast<ASTTypeParam*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTTypeParam)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing type parameters");
                return nullptr;
            }
            memcpy(grown, params, *out_count * sizeof(ASTTypeParam));
            params = grown;
        }

        ASTTypeParam* param = &params[(*out_count)++];
        memset(param, 0, sizeof(ASTTypeParam));
        param->name = name_view.lexeme.data();
        param->name_length = name_view.lexeme.size();
        llstar_consume_impl(parser);
        llstar_skip_newlines(parser);

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
            llstar_skip_newlines(parser);
            size_t constraint_capacity = 2;
            size_t constraint_count = 0;
            ASTTypeExpr** constraints = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, constraint_capacity * sizeof(ASTTypeExpr*)));
            if (!constraints) {
                llstar_error_impl(parser, "Out of memory while parsing type constraints");
                return nullptr;
            }
            do {
                llstar_skip_newlines(parser);
                ASTTypeExpr* constraint = llstar_parse_type_expr_direct(parser);
                if (!constraint) {
                    llstar_error_impl(parser, "Expected constraint type");
                    return nullptr;
                }
                if (constraint_count >= constraint_capacity) {
                    constraint_capacity *= 2;
                    ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                        arena_alloc(parser->arena,
                                    constraint_capacity * sizeof(ASTTypeExpr*)));
                    if (!grown) {
                        llstar_error_impl(parser, "Out of memory while growing type constraints");
                        return nullptr;
                    }
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(constraints),
                       constraint_count * sizeof(ASTTypeExpr*));
                    constraints = grown;
                }
                constraints[constraint_count++] = constraint;
                llstar_skip_newlines(parser);
            } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_PLUS)));

            param->constraint = constraint_count == 1
                                    ? constraints[0]
                                    : ast_type_union_impl(
                                          parser->arena, constraints, constraint_count,
                                          ParserTokenLocation::from_legacy(
                                              constraints[0]->location));
        }

        llstar_skip_newlines(parser);
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN))) {
            llstar_skip_newlines(parser);
            param->default_type = llstar_parse_type_expr_direct(parser);
            if (!param->default_type) {
                llstar_error_impl(parser, "Expected default type after '='");
                return nullptr;
            }
            saw_default = true;
        } else if (saw_default) {
            llstar_error_impl(parser, "Required type parameter cannot follow a defaulted parameter");
            return nullptr;
        }

        llstar_skip_newlines(parser);
    } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA)));

    if (!llstar_consume_generic_closer(parser, "Expected '>' after type parameters")) {
        return nullptr;
    }
    return params;
}

static ASTGenericParamList* llstar_parse_generic_param_list_direct(LLStarParser* parser) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    ParserTokenLocation const loc = current_view.is_valid()
        ? current_view.location
        : ParserTokenLocation{};
    size_t count = 0;
    ASTTypeParam* params = llstar_parse_type_params_direct(parser, &count);
    if (!params) return nullptr;
    ASTGenericParamList* list = static_cast<ASTGenericParamList*>(
        arena_alloc(parser->arena, sizeof(ASTGenericParamList)));
    if (!list) return nullptr;
    list->kind = AST_GRAMMAR_GENERIC_PARAMS;
    list->params = params;
    list->count = count;
    list->location = loc.to_legacy();
    return list;
}

static ASTGenericArgList* llstar_parse_generic_arg_list_direct(LLStarParser* parser) {
    ParserTokenView const start_view = llstar_current_token_view(parser);
    ParserTokenLocation const loc = start_view.is_valid() ? start_view.location
                                                          : ParserTokenLocation{};
    if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_LESS))) return nullptr;

    size_t capacity = 4;
    size_t count = 0;
    ASTTypeExpr** args = static_cast<ASTTypeExpr**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTTypeExpr*)));
    if (!args) return nullptr;
    do {
        llstar_skip_newlines(parser);
        ASTTypeExpr* arg = llstar_parse_type_expr_direct(parser);
        if (!arg) {
            llstar_error_impl(parser, "Expected generic type argument");
            return nullptr;
        }
        if (count == capacity) {
            capacity *= 2;
            ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTTypeExpr*)));
            if (!grown) return nullptr;
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(args),
                   count * sizeof(ASTTypeExpr*));
            args = grown;
        }
        args[count++] = arg;
        llstar_skip_newlines(parser);
    } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA)));
    if (!llstar_consume_generic_closer(parser, "Expected '>' after generic arguments")) {
        return nullptr;
    }

    ASTGenericArgList* list = static_cast<ASTGenericArgList*>(
        arena_alloc(parser->arena, sizeof(ASTGenericArgList)));
    if (!list) return nullptr;
    list->kind = AST_GRAMMAR_GENERIC_ARGS;
    list->args = args;
    list->count = count;
    list->location = loc.to_legacy();
    return list;
}

namespace {
struct ParsedASTParam {
    ParserTokenView name;
    ASTTypeExpr* type;
    bool is_variadic;
    ASTExpr* default_expr;
};
}  // namespace

static bool llstar_parse_ast_param(LLStarParser* parser, bool require_type, bool allow_defaults,
                                   bool* saw_default, ParsedASTParam* result) {
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS))) {
        llstar_error_impl(parser, "Variadic parameter must use 'name: Type...'");
        return false;
    }
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is_valid() || !llstar_identifier_like_token(name_view.type)) {
        llstar_error_impl(parser, "Expected parameter name");
        return false;
    }
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ASTTypeExpr* type = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
        llstar_skip_newlines(parser);
        type = llstar_parse_type_expr_direct(parser);
        if (!type) {
            llstar_error_impl(parser, "Expected parameter type");
            return false;
        }
    } else if (require_type) {
        llstar_error_impl(parser, "Expected ':' after parameter name");
        return false;
    }

    bool const is_variadic = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS));
    llstar_skip_newlines(parser);
    ASTExpr* default_expr = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN))) {
        if (!allow_defaults) {
            llstar_error_impl(parser, "Default values are not allowed in this parameter list");
            return false;
        }
        if (is_variadic) {
            llstar_error_impl(parser, "Variadic parameter cannot have a default value");
            return false;
        }
        llstar_skip_newlines(parser);
        default_expr = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!default_expr) {
            llstar_error_impl(parser, "Expected expression after parameter default '='");
            return false;
        }
        *saw_default = true;
    } else if (*saw_default && !is_variadic) {
        llstar_error_impl(parser, "Required parameter cannot follow a defaulted parameter");
        return false;
    }

    *result = ParsedASTParam{.name = name_view,
                             .type = type,
                             .is_variadic = is_variadic,
                             .default_expr = default_expr};
    return true;
}

static bool llstar_parse_ast_param_list(LLStarParser* parser, bool enclosed, bool require_type,
                                        bool allow_defaults, ASTParam** out_params,
                                        size_t* out_count, bool* out_variadic) {
    if (!parser || !out_params || !out_count || !out_variadic) return false;
    *out_params = nullptr;
    *out_count = 0;
    *out_variadic = false;
    if (enclosed && !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN),
                                          "Expected '(' before parameters")) {
        return false;
    }

    size_t capacity = 0;
    bool saw_default = false;
    llstar_skip_newlines(parser);
    while ((!enclosed || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ParsedASTParam parsed;
        if (!llstar_parse_ast_param(parser, require_type, allow_defaults, &saw_default, &parsed)) {
            return false;
        }

        if (*out_count >= capacity) {
            size_t const next_capacity = capacity == 0 ? 4 : capacity * 2;
            ASTParam* grown = static_cast<ASTParam*>(
                arena_alloc(parser->arena, next_capacity * sizeof(ASTParam)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while parsing parameters");
                return false;
            }
            if (*out_params && *out_count > 0) {
                memcpy(grown, *out_params, *out_count * sizeof(ASTParam));
            }
            *out_params = grown;
            capacity = next_capacity;
        }

        ASTParam* param = &(*out_params)[(*out_count)++];
        memset(param, 0, sizeof(*param));
        ParserTokenView const parsed_name_view = parsed.name;
        param->name = parsed_name_view.lexeme.data();
        param->name_length = parsed_name_view.lexeme.size();
        param->type_expr = parsed.type;
        param->is_variadic = parsed.is_variadic;
        param->default_expr = parsed.default_expr;
        if (parsed.type && (parsed.type->kind == AST_TYPE_PRIMITIVE ||
                            parsed.type->kind == AST_TYPE_NAMED ||
                            parsed.type->kind == AST_TYPE_GENERIC_PARAM)) {
            param->type_name = parsed.type->as.named.name;
            param->type_name_length = parsed.type->as.named.length;
        }

        if (parsed.is_variadic) *out_variadic = true;
        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) break;
        if (!enclosed) {
            llstar_error_impl(parser, "A parameter rule accepts exactly one parameter");
            return false;
        }
        llstar_skip_newlines(parser);
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) break;
        if (parsed.is_variadic) {
            llstar_error_impl(parser, "Variadic parameter must be the last parameter");
            return false;
        }
    }

    llstar_skip_newlines(parser);
    if (!enclosed) return true;
    return llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after parameters");
}

namespace {
struct ParsedFunctionName {
    bool is_operator;
    vj::parser::ParserTokenKind operator_token;
    const char* name;
    size_t name_length;
    ParserTokenLocation location;
};
}  // namespace

static bool llstar_parse_function_name(LLStarParser* parser, ParserTokenView func_view,
                                       ParsedFunctionName* result) {
    ParserTokenView const name_view = llstar_current_token_view(parser);
    result->is_operator = false;
    result->operator_token = vj::parser::ParserTokenKind::EOF_;
    result->location = name_view.is_valid() ? name_view.location
                                  : func_view.location;
    if (name_view.is(TOKEN_KW_OPERATOR)) {
        result->is_operator = true;
        llstar_consume_impl(parser);
        ParserTokenView const op_view = llstar_current_token_view(parser);
        if (!op_view.is_valid() ||
            !vj::lexer::token_is_overloadable_operator_impl(op_view.type)) {
            llstar_error_impl(parser, "Expected overloadable operator after 'operator'");
            return false;
        }
        result->operator_token = op_view.type;
        result->location = op_view.location;
        if (op_view.is(TOKEN_LBRACKET)) {
            llstar_consume_impl(parser);
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET),
                                      "Expected ']' after '[' in index operator")) {
                return false;
            }
            result->name = "[]";
            result->name_length = 2;
        } else {
            result->name = op_view.lexeme.data();
            result->name_length = op_view.lexeme.size();
            llstar_consume_impl(parser);
        }
        return true;
    }

    if (!name_view.is_valid() || !llstar_function_name_token(name_view.type)) {
        llstar_error_impl(parser, "Expected function name");
        return false;
    }
    result->name = name_view.lexeme.data();
    result->name_length = name_view.lexeme.size();
    llstar_consume_impl(parser);
    return true;
}

static ASTStmt* llstar_parse_function_body(LLStarParser* parser, int errors_before_function,
                                            ParserTokenView func_view) {
    llstar_skip_newlines(parser);
    ErrorContext* context = llstar_context(parser);
    const int saved_loop_depth = context ? context->loop_depth : 0;
    if (context) {
        context->function_depth++;
        context->loop_depth = 0;
    }
    ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (context) {
        context->function_depth--;
        context->loop_depth = saved_loop_depth;
    }
    if (body) return body;

    ErrorContext* errors = llstar_context(parser);
    if (errors && errors->pending_speculative_error_valid) {
        // Preserve a concrete pattern diagnostic discovered while the block parser was speculating.
    } else if (errors && errors->error_count > errors_before_function &&
               llstar_first_match_arm_is_array(parser)) {
        ParserTokenView anchor{};
        for (int i = 0; context && i < context->token_history_size; ++i) {
            ParserTokenView const candidate_view =
                ParserTokenView::from(context->token_history[i]);
            if (candidate_view.is(TOKEN_KW_LET) || candidate_view.is(TOKEN_KW_MUT) ||
                candidate_view.is(TOKEN_KW_CONST)) {
                anchor = candidate_view;
                break;
            }
        }
        ParserTokenView const current = llstar_current_token_view(parser);
        ParserTokenView const diagnostic_view = anchor.is_valid() ? anchor : current;
        ParserTokenLocation const location = diagnostic_view.is_valid()
            ? diagnostic_view.location
            : func_view.location;
        errors->first_error_valid = true;
        errors->first_error_location = location;
        errors->first_error_lexeme = diagnostic_view.is_valid() ? diagnostic_view.lexeme.data()
                                                                : func_view.lexeme.data();
        errors->first_error_lexeme_length = diagnostic_view.is_valid()
            ? diagnostic_view.lexeme.size()
            : func_view.lexeme.size();
        snprintf(errors->first_error_message, sizeof(errors->first_error_message),
                 "%s", "Expected function body");
    }
    llstar_error_impl(parser, "Expected function body");
    if (errors && errors->error_count > errors_before_function + 1) {
        errors->error_count = errors_before_function + 1;
    }
    return nullptr;
}

static ASTNode* llstar_parse_activity_decl_direct(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_ACTIVITY))) return nullptr;

    ParserTokenView const activity_view = llstar_current_token_view(parser);
    ParserTokenLocation const location = activity_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(TOKEN_IDENTIFIER)) {
        llstar_error_impl(parser, "Expected activity name");
        return nullptr;
    }
    const char* name = name_view.lexeme.data();
    size_t name_length = name_view.lexeme.size();
    llstar_consume_impl(parser);

    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
        std::vector<std::pair<const char*, size_t>> name_segments;
        name_segments.emplace_back(name, name_length);
        size_t qualified_length = name_length;
        while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
            ParserTokenView const segment_view = llstar_current_token_view(parser);
            if (!segment_view.is(TOKEN_IDENTIFIER)) {
                llstar_error_impl(parser, "Expected activity name segment after '.'");
                return nullptr;
            }
            qualified_length += 1 + segment_view.lexeme.size();
            name_segments.emplace_back(segment_view.lexeme.data(), segment_view.lexeme.size());
            llstar_consume_impl(parser);
        }
        char* qualified_name = static_cast<char*>(arena_alloc(parser->arena, qualified_length + 1));
        if (!qualified_name) {
            llstar_error_impl(parser, "Out of memory while building activity name");
            return nullptr;
        }
        size_t written = 0;
        for (size_t segment_index = 0; segment_index < name_segments.size(); ++segment_index) {
            if (segment_index > 0) qualified_name[written++] = '.';
            std::memcpy(qualified_name + written, name_segments[segment_index].first,
                        name_segments[segment_index].second);
            written += name_segments[segment_index].second;
        }
        qualified_name[written] = '\0';
        name = qualified_name;
        name_length = written;
    }

    ASTParam* params = nullptr;
    size_t param_count = 0;
    bool is_variadic = false;
    llstar_skip_newlines(parser);
    if (!llstar_parse_ast_param_list(parser, true, true, true, &params, &param_count,
                                     &is_variadic)) {
        return nullptr;
    }

    ASTTypeExpr* return_type_expr = nullptr;
    const char* return_type = nullptr;
    size_t return_type_length = 0;
    llstar_skip_newlines(parser);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ARROW))) {
        llstar_skip_newlines(parser);
        ASTNode* parsed_type = llstar_parse_rule_impl(parser, RULE_TYPE);
        if (!parsed_type) {
            llstar_error_impl(parser, "Expected activity return type after '->'");
            return nullptr;
        }
        return_type_expr = reinterpret_cast<ASTTypeExpr*>(parsed_type);
        if (return_type_expr &&
            (return_type_expr->kind == AST_TYPE_PRIMITIVE ||
             return_type_expr->kind == AST_TYPE_NAMED ||
             return_type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
            return_type = return_type_expr->as.named.name;
            return_type_length = return_type_expr->as.named.length;
        }
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_EFFECT), "Expected 'effect' in activity declaration")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);
    ParserTokenView const effect_view = llstar_current_token_view(parser);
    if (!effect_view.is(TOKEN_IDENTIFIER)) {
        llstar_error_impl(parser, "Expected activity effect name");
        return nullptr;
    }
    const char* effect = effect_view.lexeme.data();
    const size_t effect_length = effect_view.lexeme.size();
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);
    ASTStmt* body = nullptr;
    const bool is_local = effect_length == std::strlen("local") &&
                          std::memcmp(effect, "local", effect_length) == 0;
    if (is_local) {
        body = llstar_parse_function_body(parser, 0, activity_view);
        if (!body) return nullptr;
    } else if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON),
                                     "Expected ';' after activity declaration")) {
        return nullptr;
    }

    ASTDecl* decl = ast_func_decl_generic_impl(
        parser->arena, name, name_length, nullptr, 0, params, param_count, body,
        return_type_expr, is_variadic, location);
    if (!decl) {
        llstar_error_impl(parser, "Failed to build activity declaration");
        return nullptr;
    }
    decl->as.func.return_type = return_type;
    decl->as.func.return_type_length = return_type_length;
    decl->as.func.original_keyword = activity_view.lexeme.data();
    decl->as.func.original_keyword_length = activity_view.lexeme.size();
    decl->as.func.is_activity = true;
    decl->as.func.activity_effect = effect;
    decl->as.func.activity_effect_length = effect_length;
    decl->end_location =
        llstar_token_end(ParserTokenView::from(
                             llstar_get_token_from_history_impl(parser, 0)))
            .to_legacy();
    return reinterpret_cast<ASTNode*>(decl);
}

static ASTNode* llstar_parse_func_decl_direct(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }

    int const errors_before_function = llstar_error_count_impl(parser);

    VisibilityInfo visibility;
    if (!llstar_parse_visibility_prefix(parser, &visibility)) return nullptr;
    llstar_skip_newlines(parser);

    bool is_async = false;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_ASYNC))) {
        is_async = true;
        llstar_skip_newlines(parser);
    }

    ParserTokenView const func_view = llstar_current_token_view(parser);
    if (!func_view.is(TOKEN_KW_FUNC) && !func_view.is(TOKEN_KW_FN)) {
        llstar_error_impl(parser, is_async ? "Expected 'func' or 'fn' after 'async'"
                                      : "Expected 'func' or 'fn'");
        return nullptr;
    }
    llstar_consume_impl(parser);

    llstar_skip_newlines(parser);
    ParsedFunctionName function_name;
    if (!llstar_parse_function_name(parser, func_view, &function_name)) {
        return nullptr;
    }

    llstar_skip_newlines(parser);
    size_t type_param_count = 0;
    ASTTypeParam* type_params = function_name.is_operator
        ? nullptr
        : llstar_parse_type_params_direct(parser, &type_param_count);
    if (llstar_error_count_impl(parser) > errors_before_function) {
        return nullptr;
    }
    ast_bind_generic_type_param_metadata(type_params, type_param_count);

    ASTParam* params = nullptr;
    size_t param_count = 0;
    bool is_variadic = false;
    llstar_skip_newlines(parser);
    if (!llstar_parse_ast_param_list(parser, true, true, true, &params, &param_count,
                                     &is_variadic)) return nullptr;

    ASTTypeExpr* return_type_expr = nullptr;
    const char* return_type = nullptr;
    size_t return_type_len = 0;

    llstar_skip_newlines(parser);
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ARROW))) {
        llstar_skip_newlines(parser);
        ASTNode* parsed_return_type = llstar_parse_rule_impl(parser, RULE_TYPE);
        if (!parsed_return_type) {
            llstar_error_impl(parser, "Expected return type after '->'");
            return nullptr;
        }
        return_type_expr = (ASTTypeExpr*)parsed_return_type;
        if (return_type_expr &&
            (return_type_expr->kind == AST_TYPE_PRIMITIVE || // NOLINT(clang-analyzer-core.FixedAddressDereference): return_type_expr is checked non-null and comes from the validated type rule.
             return_type_expr->kind == AST_TYPE_NAMED ||
             return_type_expr->kind == AST_TYPE_GENERIC_PARAM)) {
            return_type = return_type_expr->as.named.name;
            return_type_len = return_type_expr->as.named.length;
        }
    }

    ASTStmt* body = llstar_parse_function_body(parser, errors_before_function, func_view);
    if (!body) return nullptr;

    ASTDecl* decl = ast_func_decl_generic_impl(
        parser->arena, function_name.name, function_name.name_length, type_params,
        type_param_count, params, param_count, body, return_type_expr, is_variadic,
        function_name.location);
    if (!decl) {
        llstar_error_impl(parser, "Failed to build function declaration");
        return nullptr;
    }
    for (size_t i = 0; i < param_count; i++) {
        ast_bind_generic_type_params(params[i].type_expr, type_params, type_param_count);
    }
    ast_bind_generic_type_params(return_type_expr, type_params, type_param_count);

    decl->as.func.return_type = return_type;
    decl->as.func.return_type_length = return_type_len;
    decl->as.func.original_keyword = func_view.lexeme.data();
    decl->as.func.original_keyword_length = func_view.lexeme.size();
    decl->end_location =
        llstar_token_end(ParserTokenView::from(
                             llstar_get_token_from_history_impl(parser, 0)))
            .to_legacy();
    decl->as.func.is_operator = function_name.is_operator;
    decl->as.func.operator_token = function_name.operator_token;
    decl->as.func.is_async = is_async;
    decl->visibility = visibility;

    if (llstar_is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt_impl(
            parser->arena, decl, function_name.location);
    }
    return (ASTNode*)decl;
}

namespace {
struct ParsedStructMembers {
    ASTStructFieldDecl* fields;
    size_t field_count;
    size_t field_capacity;
    ASTDecl** methods;
    size_t method_count;
    size_t method_capacity;
    ASTPropertyAccessor* accessors;
    size_t accessor_count;
    size_t body_end_line;
    ParserTokenLocation body_end_location;
};
}  // namespace

// Skip the remainder of a failed method so an enclosing struct/impl body can
// still produce a recovered declaration for editor indexing.
static void llstar_skip_broken_braced_member(LLStarParser* parser) {
    int depth = 0;
    bool entered_body = false;
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
            entered_body = true;
            ++depth;
            llstar_consume_impl(parser);
            continue;
        }
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE))) {
            if (!entered_body || depth == 0) {
                return;
            }
            --depth;
            llstar_consume_impl(parser);
            if (depth == 0) {
                return;
            }
            continue;
        }
        if (!entered_body && depth == 0 &&
            (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FUNC)) ||
             llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FN)) ||
             llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_PUB)) ||
             llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_READONLY)))) {
            return;
        }
        llstar_consume_impl(parser);
    }
}

static bool llstar_parse_struct_members(LLStarParser* parser, ParsedStructMembers* members) {
    members->field_count = 0;
    members->field_capacity = 8;
    members->fields = static_cast<ASTStructFieldDecl*>(
        arena_alloc(parser->arena, members->field_capacity * sizeof(ASTStructFieldDecl)));
    members->method_count = 0;
    members->method_capacity = 4;
    members->methods = static_cast<ASTDecl**>(
        arena_alloc(parser->arena, members->method_capacity * sizeof(ASTDecl*)));
    members->accessor_count = 0;
    members->accessors = nullptr;
    if (!members->fields || !members->methods) return false;

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        bool const member_is_public = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_PUB));
        bool const member_is_readonly = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_READONLY));
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_STATIC))) {
            llstar_error_impl(parser, "Static struct members are not supported");
            return false;
        }

        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FUNC)) ||
            llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FN))) {
            if (member_is_readonly) {
                llstar_error_impl(parser, "Struct methods cannot be readonly");
                return false;
            }
            ASTNode* parsed_method = llstar_parse_func_decl_direct(parser);
            if (!parsed_method) {
                llstar_skip_broken_braced_member(parser);
                llstar_skip_newlines(parser);
                continue;
            }
            ASTStmt const* possible_stmt = (ASTStmt*)parsed_method;
            ASTDecl* method = possible_stmt->type == STMT_DECL && possible_stmt->as.decl_stmt.decl
                                  ? possible_stmt->as.decl_stmt.decl
                                  : (ASTDecl*)parsed_method;
            method->visibility.level =
                member_is_public ? VISIBILITY_PUBLIC : VISIBILITY_PRIVATE;
            if (members->method_count == members->method_capacity) {
                members->method_capacity *= 2;
                ASTDecl** grown = static_cast<ASTDecl**>(arena_alloc(
                    parser->arena, members->method_capacity * sizeof(ASTDecl*)));
                if (!grown) return false;
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(members->methods),
                       members->method_count * sizeof(ASTDecl*));
                members->methods = grown;
            }
            members->methods[members->method_count++] = method;
        } else if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_GET)) || llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_SET))) {
            llstar_error_impl(parser,
                         "Struct accessors are reserved but not supported by semantic analysis");
            return false;
        } else {
            ParserTokenView const field_name_view = llstar_current_token_view(parser);
            if (!field_name_view.is(TOKEN_IDENTIFIER)) {
                llstar_error_impl(parser, "Expected struct field, method, or accessor");
                return false;
            }
            llstar_consume_impl(parser);
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON),
                                      "Expected ':' after struct field name")) return false;
            ASTTypeExpr* field_type = llstar_parse_type_expr_direct(parser);
            if (!field_type) return false;
            ASTExpr* default_value = nullptr;
            if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN))) {
                default_value = (ASTExpr*)llstar_parse_expression_impl(parser);
                if (!default_value) return false;
            }
            if (members->field_count == members->field_capacity) {
                members->field_capacity *= 2;
                ASTStructFieldDecl* grown = static_cast<ASTStructFieldDecl*>(arena_alloc(
                    parser->arena, members->field_capacity * sizeof(ASTStructFieldDecl)));
                if (!grown) return false;
                memcpy(grown, members->fields,
                       members->field_count * sizeof(ASTStructFieldDecl));
                members->fields = grown;
            }
            ASTStructFieldDecl* field = &members->fields[members->field_count++];
            memset(field, 0, sizeof(*field));
            field->name = field_name_view.lexeme.data();
            field->name_length = field_name_view.lexeme.size();
            field->location = field_name_view.location.to_legacy();
            field->type_expr = field_type;
            field->default_value = default_value;
            field->is_public = member_is_public;
            field->is_readonly = member_is_readonly;
            llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA));
            llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
        }
        llstar_skip_newlines(parser);
    }

    ParserTokenView const rbrace_view = llstar_current_token_view(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after struct body")) {
        return false;
    }
    members->body_end_line = rbrace_view.is_valid() ? rbrace_view.location.line : 0;
        members->body_end_location = llstar_token_end(rbrace_view);
    return true;
}

static ASTNode* llstar_parse_struct_decl_direct(LLStarParser* parser) {
    VisibilityInfo visibility;
    if (!llstar_parse_visibility_prefix(parser, &visibility)) return nullptr;
    llstar_skip_newlines(parser);
    ParserTokenView const struct_view = llstar_current_token_view(parser);
    if (!struct_view.is(TOKEN_KW_STRUCT)) {
        llstar_error_impl(parser, "Expected 'struct'");
        return nullptr;
    }
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(TOKEN_IDENTIFIER)) {
        llstar_error_impl(parser, "Expected struct name");
        return nullptr;
    }
    llstar_consume_impl(parser);

    size_t type_param_count = 0;
    ASTTypeParam* type_params = nullptr;
    llstar_skip_newlines(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        type_params = llstar_parse_type_params_direct(parser, &type_param_count);
        if (!type_params) return nullptr;
    }
    ast_bind_generic_type_param_metadata(type_params, type_param_count);
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' before struct body")) {
        return nullptr;
    }

    ParsedStructMembers members;
    if (!llstar_parse_struct_members(parser, &members)) return nullptr;
    for (size_t i = 0; i < members.field_count; i++) {
        ast_bind_generic_type_params(members.fields[i].type_expr, type_params, type_param_count);
    }
    for (size_t i = 0; i < members.method_count; i++) {
        ast_bind_generic_type_params_to_decl(members.methods[i], type_params, type_param_count);
    }
    ASTDecl* decl = ast_struct_decl_impl(
        parser->arena, name_view.lexeme.data(), name_view.lexeme.size(), type_params, type_param_count,
        members.fields, members.field_count, members.methods, members.method_count,
        members.accessors, members.accessor_count,
        struct_view.location);
    if (decl) {
        decl->visibility = visibility;
        decl->as.struct_decl.body_end_line = members.body_end_line;
        decl->end_location = members.body_end_location.to_legacy();
    }
    return (ASTNode*)decl;
}

static bool llstar_type_base_name(ASTTypeExpr* type, const char** name, size_t* length) {
    if (!type || !name || !length) return false;
    while (type->kind == AST_TYPE_APPLIED) type = type->as.applied.base;
    if (type->kind != AST_TYPE_NAMED && type->kind != AST_TYPE_PRIMITIVE &&
        type->kind != AST_TYPE_GENERIC_PARAM) return false;
    *name = type->as.named.name;
    *length = type->as.named.length;
    return true;
}

namespace {
struct ParsedInterfaceMembers {
    ASTInterfaceMethod* methods;
    size_t method_count;
    size_t method_capacity;
    ASTInterfaceField* fields;
    size_t field_count;
    size_t field_capacity;
};
}  // namespace

static bool llstar_append_interface_method(LLStarParser* parser,
                                           ParsedInterfaceMembers* members,
                                           ParserTokenView method_name,
                                           ASTParam* params, size_t param_count,
                                           ASTTypeExpr* return_type) {
    if (members->method_count == members->method_capacity) {
        members->method_capacity *= 2;
        ASTInterfaceMethod* grown = static_cast<ASTInterfaceMethod*>(
            arena_alloc(parser->arena, members->method_capacity * sizeof(ASTInterfaceMethod)));
        if (!grown) return false;
        memcpy(grown, members->methods, members->method_count * sizeof(ASTInterfaceMethod));
        members->methods = grown;
    }
    ASTInterfaceMethod method{};
    method.name = method_name.lexeme.data();
    method.name_length = method_name.lexeme.size();
    method.params = params;
    method.param_count = param_count;
    method.return_type = return_type;
    method.is_static = false;
    method.location = method_name.location.to_legacy();
    comment_trivia_init(&method.comments);
    members->methods[members->method_count++] = method;
    return true;
}

static bool llstar_append_interface_field(LLStarParser* parser, ParsedInterfaceMembers* members,
                                          ParserTokenView field_name, ASTTypeExpr* field_type,
                                          bool is_readonly) {
    if (members->field_count == members->field_capacity) {
        members->field_capacity *= 2;
        ASTInterfaceField* grown = static_cast<ASTInterfaceField*>(
            arena_alloc(parser->arena, members->field_capacity * sizeof(ASTInterfaceField)));
        if (!grown) return false;
        memcpy(grown, members->fields, members->field_count * sizeof(ASTInterfaceField));
        members->fields = grown;
    }
    ASTInterfaceField field{};
    field.name = field_name.lexeme.data();
    field.name_length = field_name.lexeme.size();
    field.type = field_type;
    field.is_readonly = is_readonly;
    field.location = field_name.location.to_legacy();
    comment_trivia_init(&field.comments);
    members->fields[members->field_count++] = field;
    return true;
}

static bool llstar_parse_interface_members(LLStarParser* parser,
                                           ParsedInterfaceMembers* members) {
    members->method_capacity = 4;
    members->method_count = 0;
    members->methods = static_cast<ASTInterfaceMethod*>(
        arena_alloc(parser->arena, members->method_capacity * sizeof(ASTInterfaceMethod)));
    members->field_capacity = 4;
    members->field_count = 0;
    members->fields = static_cast<ASTInterfaceField*>(
        arena_alloc(parser->arena, members->field_capacity * sizeof(ASTInterfaceField)));
    if (!members->methods || !members->fields) return false;

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_OPERATOR)) ||
            llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_GET)) || llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_SET))) {
            llstar_error_impl(parser,
                         "Interface operators and accessors are not supported until they have semantic and execution ownership");
            return false;
        }
        bool const is_static = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_STATIC));
        bool const is_readonly = llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_READONLY));
        if (is_static) {
            llstar_error_impl(parser,
                         "Static interface methods are not supported until impl methods own static semantics");
            return false;
        }
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_FUNC)) || llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_FN))) {
            if (is_readonly) {
                llstar_error_impl(parser, "Interface methods cannot be readonly");
                return false;
            }
            ParserTokenView const method_name_view = llstar_current_token_view(parser);
            if (!method_name_view.is_valid() || !llstar_function_name_token(method_name_view.type)) {
                llstar_error_impl(parser, "Expected interface method name");
                return false;
            }
            llstar_consume_impl(parser);
            if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
                llstar_error_impl(parser, "Generic interface methods are not supported");
                return false;
            }
            size_t param_count = 0;
            ASTParam* params = nullptr;
            bool is_variadic = false;
            if (!llstar_parse_ast_param_list(parser, true, true, true, &params, &param_count,
                                             &is_variadic)) return false;
            ASTTypeExpr* return_type = nullptr;
            if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ARROW))) {
                return_type = llstar_parse_type_expr_direct(parser);
                if (!return_type) {
                    llstar_error_impl(parser, "Expected interface method return type");
                    return false;
                }
            }
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON),
                                      "Expected ';' after interface method")) return false;
            if (!llstar_append_interface_method(parser, members, method_name_view,
                                                params, param_count,
                                                return_type)) return false;
        } else {
            if (is_static) {
                llstar_error_impl(parser, "Interface fields cannot be static");
                return false;
            }
            ParserTokenView const field_name_view = llstar_current_token_view(parser);
            if (!field_name_view.is(TOKEN_IDENTIFIER)) {
                llstar_error_impl(parser, "Expected interface field name");
                return false;
            }
            llstar_consume_impl(parser);
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON),
                                      "Expected ':' after interface field name")) return false;
            ASTTypeExpr* field_type = llstar_parse_type_expr_direct(parser);
            if (!field_type) {
                llstar_error_impl(parser, "Expected interface field type");
                return false;
            }
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON),
                                      "Expected ';' after interface field")) return false;
            if (!llstar_append_interface_field(parser, members, field_name_view, field_type,
                                               is_readonly)) return false;
        }
        llstar_skip_newlines(parser);
    }
    return llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after interface body");
}

static ASTNode* llstar_parse_interface_decl_direct(LLStarParser* parser) {
    ParserTokenView const interface_view = llstar_current_token_view(parser);
    if (!interface_view.is(TOKEN_KW_INTERFACE)) return nullptr;
    llstar_consume_impl(parser);

    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(TOKEN_IDENTIFIER)) {
        llstar_error_impl(parser, "Expected interface name");
        return nullptr;
    }
    llstar_consume_impl(parser);

    size_t type_param_count = 0;
    ASTTypeParam* type_params = nullptr;
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        type_params = llstar_parse_type_params_direct(parser, &type_param_count);
        if (!type_params) return nullptr;
    }
    ast_bind_generic_type_param_metadata(type_params, type_param_count);

    size_t base_capacity = 4;
    size_t base_count = 0;
    ASTTypeExpr** bases = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
        bases = static_cast<ASTTypeExpr**>(
            arena_alloc(parser->arena, base_capacity * sizeof(ASTTypeExpr*)));
        if (!bases) return nullptr;
        do {
            if (base_count == base_capacity) {
                base_capacity *= 2;
                ASTTypeExpr** grown = static_cast<ASTTypeExpr**>(
                    arena_alloc(parser->arena, base_capacity * sizeof(ASTTypeExpr*)));
                if (!grown) return nullptr;
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(bases),
                       base_count * sizeof(ASTTypeExpr*));
                bases = grown;
            }
            ASTTypeExpr* base = llstar_parse_type_expr_direct(parser);
            if (!base) {
                llstar_error_impl(parser, "Expected base interface type");
                return nullptr;
            }
            bases[base_count++] = base;
        } while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA)));
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' before interface body")) {
        return nullptr;
    }

    ParsedInterfaceMembers members;
    if (!llstar_parse_interface_members(parser, &members)) return nullptr;
    for (size_t i = 0; i < base_count; i++) {
        ast_bind_generic_type_params(bases[i], type_params, type_param_count);
    }
    for (size_t i = 0; i < members.method_count; i++) {
        for (size_t j = 0; j < members.methods[i].param_count; j++) {
            ast_bind_generic_type_params(members.methods[i].params[j].type_expr, type_params,
                                         type_param_count);
        }
        ast_bind_generic_type_params(members.methods[i].return_type, type_params, type_param_count);
    }
    for (size_t i = 0; i < members.field_count; i++) {
        ast_bind_generic_type_params(members.fields[i].type, type_params, type_param_count);
    }
    ASTDecl* decl = ast_interface_decl_impl(
        parser->arena, name_view.lexeme.data(), name_view.lexeme.size(), type_params, type_param_count, bases,
        base_count, members.methods, members.method_count, members.fields,
        members.field_count, interface_view.location);
    if (decl) {
        decl->end_location =
            llstar_token_end(ParserTokenView::from(
                                 llstar_get_token_from_history_impl(parser, 0)))
                .to_legacy();
    }
    return (ASTNode*)decl;
}

static ASTNode* llstar_parse_impl_decl_direct(LLStarParser* parser) {
    ParserTokenView const impl_view = llstar_current_token_view(parser);
    if (!impl_view.is(TOKEN_KW_IMPL)) return nullptr;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    size_t type_param_count = 0;
    ASTTypeParam* type_params = nullptr;
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LESS))) {
        type_params = llstar_parse_type_params_direct(parser, &type_param_count);
        if (!type_params) return nullptr;
    }
    ast_bind_generic_type_param_metadata(type_params, type_param_count);
    llstar_skip_newlines(parser);
    ASTTypeExpr* first_type = llstar_parse_type_expr_direct(parser);
    if (!first_type) {
        llstar_error_impl(parser, "Expected impl target type");
        return nullptr;
    }
    llstar_skip_newlines(parser);
    ASTTypeExpr* second_type = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_FOR))) {
        llstar_skip_newlines(parser);
        second_type = llstar_parse_type_expr_direct(parser);
        if (!second_type) {
            llstar_error_impl(parser, "Expected target type after 'for'");
            return nullptr;
        }
    }
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' after impl target")) {
        return nullptr;
    }

    size_t capacity = 4;
    size_t method_count = 0;
    ASTDecl** methods = static_cast<ASTDecl**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTDecl*)));
    if (!methods) return nullptr;
    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ASTNode* method_node = llstar_parse_func_decl_direct(parser);
        if (!method_node) {
            llstar_skip_broken_braced_member(parser);
            llstar_skip_newlines(parser);
            continue;
        }
        ASTDecl* method = (ASTDecl*)method_node;
        if (method_count == capacity) {
            capacity *= 2;
            ASTDecl** grown = static_cast<ASTDecl**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTDecl*)));
            if (!grown) return nullptr;
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(methods),
                   method_count * sizeof(ASTDecl*));
            methods = grown;
        }
        methods[method_count++] = method;
        llstar_skip_newlines(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after impl body")) return nullptr;
    const ParserTokenLocation impl_end = llstar_token_end(ParserTokenView::from(
        llstar_get_token_from_history_impl(parser, 0)));

    ASTTypeExpr* interface_type = second_type ? first_type : nullptr;
    ASTTypeExpr* target_type = second_type ? second_type : first_type;
    ast_bind_generic_type_params(target_type, type_params, type_param_count);
    ast_bind_generic_type_params(interface_type, type_params, type_param_count);
    for (size_t i = 0; i < method_count; i++) {
        ast_bind_generic_type_params_to_decl(methods[i], type_params, type_param_count);
    }
    const char* type_name = nullptr;
    size_t type_name_length = 0;
    const char* interface_name = nullptr;
    size_t interface_name_length = 0;
    if (!llstar_type_base_name(target_type, &type_name, &type_name_length) ||
        (interface_type && !llstar_type_base_name(interface_type, &interface_name,
                                                  &interface_name_length))) {
        llstar_error_impl(parser, "Impl types must have named bases");
        return nullptr;
    }
    ASTDecl* declaration = ast_impl_decl_impl(
        parser->arena, type_name, type_name_length, type_params, type_param_count, target_type,
        interface_name, interface_name_length, interface_type, methods, method_count,
        impl_view.location);
    if (declaration) declaration->end_location = impl_end.to_legacy();
    return (ASTNode*)declaration;
}

static ASTNode* llstar_parse_if_stmt_direct(LLStarParser* parser) {
    ParserTokenView const if_view = llstar_current_token_view(parser);
    if (!if_view.is(TOKEN_KW_IF) && !if_view.is(TOKEN_KW_ELIF)) {
        llstar_error_impl(parser, "Expected 'if' or 'elif'");
        return nullptr;
    }

    llstar_consume_impl(parser);

    const char* binding_name = nullptr;
    size_t binding_name_length = 0;
    ASTExpr* binding_value = nullptr;
    ASTExpr* condition = nullptr;

    // `if (let name = value)` is a binding condition.  Detect it before
    // expression parsing so the grouped-expression parser does not consume
    // `let` as an invalid expression prefix.
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        llstar_lookahead_view(parser, 2).is(TOKEN_KW_LET)) {
        llstar_consume_impl(parser);  // '('
        llstar_consume_impl(parser);  // 'let'

        ParserTokenView const binding_view = llstar_current_token_view(parser);
        if (!binding_view.is(TOKEN_IDENTIFIER)) {
            llstar_error_impl(parser, "Expected binding name after 'let'");
            return nullptr;
        }
        binding_name = binding_view.lexeme.data();
        binding_name_length = binding_view.lexeme.size();
        llstar_consume_impl(parser);

        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN),
                                  "Expected '=' in if-let binding")) {
            return nullptr;
        }
        binding_value = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!binding_value) {
            llstar_error_impl(parser, "Expected expression in if-let binding");
            return nullptr;
        }
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN),
                                  "Expected ')' after if-let condition")) {
            return nullptr;
        }
        condition = binding_value;
    } else {
        condition = (ASTExpr*)llstar_parse_expression_impl(parser);
    }
    if (!condition) {
        llstar_error_impl(parser, "Expected if condition");
        return nullptr;
    }

    ASTStmt* then_block = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (!then_block) {
        llstar_error_impl(parser, "Expected block after if condition");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    ASTStmt* else_branch = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_ELSE))) {
        llstar_skip_newlines(parser);
        if (llstar_current_token_view(parser).is(TOKEN_KW_IF)) {
            else_branch = (ASTStmt*)llstar_parse_if_stmt_direct(parser);
        } else {
            else_branch = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        }
        if (!else_branch) {
            llstar_error_impl(parser, "Expected if/else block after 'else'");
            return nullptr;
        }
    } else if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_ELIF))) {
        else_branch = (ASTStmt*)llstar_parse_if_stmt_direct(parser);
        if (!else_branch) {
            llstar_error_impl(parser, "Expected if/else block after 'elif'");
            return nullptr;
        }
    }

    ASTStmt* result = ast_if_stmt_impl(
        parser->arena, condition, then_block, else_branch,
        if_view.location);
    if (result && binding_name) {
        result->as.if_stmt.binding_name = binding_name;
        result->as.if_stmt.binding_name_length = binding_name_length;
        result->as.if_stmt.binding_value = binding_value;
    }
    return (ASTNode*)result;
}

static ASTNode* llstar_parse_try_stmt_direct(LLStarParser* parser) {
    ParserTokenView const try_view = llstar_current_token_view(parser);
    if (!try_view.is(TOKEN_KW_TRY)) {
        llstar_error_impl(parser, "Expected 'try'");
        return nullptr;
    }
    llstar_consume_impl(parser);

    ASTStmt* try_body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (!try_body) {
        llstar_error_impl(parser, "Expected block after 'try'");
        return nullptr;
    }

    size_t catch_capacity = 2;
    size_t catch_count = 0;
    ASTCatchClause* catch_clauses = static_cast<ASTCatchClause*>(
        arena_alloc(parser->arena, catch_capacity * sizeof(ASTCatchClause)));
    if (!catch_clauses) {
        llstar_error_impl(parser, "Out of memory while parsing catch clauses");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_CATCH))) {
        if (catch_count >= catch_capacity) {
            size_t const new_capacity = catch_capacity * 2;
            ASTCatchClause* grown = static_cast<ASTCatchClause*>(
                arena_alloc(parser->arena, new_capacity * sizeof(ASTCatchClause)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing catch clauses");
                return nullptr;
            }
            memcpy(grown, catch_clauses, catch_count * sizeof(ASTCatchClause));
            catch_clauses = grown;
            catch_capacity = new_capacity;
        }

        ASTCatchClause& clause = catch_clauses[catch_count];
        memset(&clause, 0, sizeof(clause));
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN), "Expected '(' after 'catch'")) {
            return nullptr;
        }

        ParserTokenView const name_view = llstar_current_token_view(parser);
        if (!name_view.is(TOKEN_IDENTIFIER)) {
            llstar_error_impl(parser, "Expected exception variable name");
            return nullptr;
        }
        clause.var_name = name_view.lexeme.data();
        clause.var_name_length = name_view.lexeme.size();
        llstar_consume_impl(parser);

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
            clause.type_expr = llstar_parse_type_expr_direct(parser);
            if (!clause.type_expr) {
                llstar_error_impl(parser, "Expected exception type name");
                return nullptr;
            }
            if (clause.type_expr->kind == AST_TYPE_NAMED ||
                clause.type_expr->kind == AST_TYPE_PRIMITIVE ||
                clause.type_expr->kind == AST_TYPE_GENERIC_PARAM) {
                clause.type_name = clause.type_expr->as.named.name;
                clause.type_name_length = clause.type_expr->as.named.length;
            }
        }

        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN),
                                  "Expected ')' after catch parameter")) {
            return nullptr;
        }
        clause.body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        if (!clause.body) {
            llstar_error_impl(parser, "Expected catch block");
            return nullptr;
        }
        catch_count++;
        llstar_skip_newlines(parser);
    }

    ASTStmt* finally_body = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_FINALLY))) {
        finally_body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
        if (!finally_body) {
            llstar_error_impl(parser, "Expected finally block");
            return nullptr;
        }
    }

    if (catch_count == 0 && !finally_body) {
        llstar_error_impl(parser, "try statement must have at least one catch clause or a finally block");
    }

    return (ASTNode*)ast_try_catch_stmt_impl(
        parser->arena, try_body, catch_clauses, catch_count, finally_body,
        try_view.location);
}

static ASTNode* llstar_parse_throw_stmt_direct(LLStarParser* parser) {
    ParserTokenView const throw_view = llstar_current_token_view(parser);
    if (!throw_view.is(TOKEN_KW_THROW)) {
        llstar_error_impl(parser, "Expected 'throw'");
        return nullptr;
    }
    llstar_consume_impl(parser);

    ParserTokenView const next_view = llstar_current_token_view(parser);
    bool const line_break = next_view.is_valid() && next_view.location.line > throw_view.location.line;
    if (!next_view.is_valid() || line_break || next_view.is(TOKEN_NEWLINE) ||
        next_view.is(TOKEN_SEMICOLON) || next_view.is(TOKEN_RBRACE) ||
        next_view.is(TOKEN_EOF)) {
        llstar_error_impl(parser, "throw statement requires an expression");
        return nullptr;
    }
    ASTExpr* value = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!value) {
        llstar_error_impl(parser, "Expected expression after 'throw'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    llstar_skip_newlines(parser);
    return (ASTNode*)ast_throw_stmt_impl(
        parser->arena, value, throw_view.location);
}

static ASTNode* llstar_parse_defer_stmt_direct(LLStarParser* parser) {
    ParserTokenView const defer_view = llstar_current_token_view(parser);
    if (!defer_view.is(TOKEN_KW_DEFER)) {
        llstar_error_impl(parser, "Expected 'defer'");
        return nullptr;
    }
    llstar_consume_impl(parser);

    ASTStmt* body = nullptr;
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    } else {
        body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_EXPR_STMT);
    }
    if (!body) {
        llstar_error_impl(parser, "Expected expression or block after 'defer'");
        return nullptr;
    }
    return (ASTNode*)ast_defer_stmt_impl(
        parser->arena, body, defer_view.location);
}

static ASTNode* llstar_parse_empty_stmt_direct(LLStarParser* parser) {
    ParserTokenView const semicolon_view = llstar_current_token_view(parser);
    if (!semicolon_view.is(TOKEN_SEMICOLON)) {
        llstar_error_impl(parser, "Expected ';' for empty statement");
        return nullptr;
    }
    llstar_consume_impl(parser);
    return (ASTNode*)ast_empty_stmt_impl(
        parser->arena, semicolon_view.location);
}

static ASTNode* llstar_parse_return_stmt_direct(LLStarParser* parser) {
    ParserTokenView const return_view = llstar_current_token_view(parser);
    if (!return_view.is(TOKEN_KW_RETURN)) {
        llstar_error_impl(parser, "Expected 'return'");
        return nullptr;
    }
    ErrorContext* context = llstar_context(parser);
    if (context && context->function_depth == 0) {
        llstar_error_impl(parser, "'return' is only valid inside a function");
        return nullptr;
    }
    llstar_consume_impl(parser);

    ASTExpr* value = nullptr;
    ParserTokenView const next_view = llstar_current_token_view(parser);
    if (next_view.is_valid() && !next_view.is(TOKEN_NEWLINE) &&
        !next_view.is(TOKEN_SEMICOLON) && !next_view.is(TOKEN_RBRACE) &&
        !next_view.is(TOKEN_EOF)) {
        value = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!value) {
            llstar_error_impl(parser, "Expected return expression");
            return nullptr;
        }
    }

    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    llstar_skip_newlines(parser);
    return (ASTNode*)ast_return_stmt_impl(
        parser->arena, value, return_view.location);
}

static ASTNode* llstar_parse_simple_control_stmt_direct(LLStarParser* parser,
                                                          vj::parser::ParserTokenKind token_type,
                                                          const char* keyword) {
    ParserTokenView const token_view = llstar_current_token_view(parser);
    if (!token_view.is_valid() || token_view.type != token_type) {
        llstar_error_impl(parser, keyword);
        return nullptr;
    }
    ErrorContext* context = llstar_context(parser);
    if (context && context->loop_depth == 0) {
        llstar_error_impl(parser, token_type == vj::parser::parser_token_kind(TOKEN_KW_BREAK)
            ? "'break' is only valid inside a loop"
            : "'continue' is only valid inside a loop");
        return nullptr;
    }
    llstar_consume_impl(parser);
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    llstar_skip_newlines(parser);
    if (token_type == vj::parser::parser_token_kind(TOKEN_KW_BREAK)) {
        return (ASTNode*)ast_break_stmt_impl(
            parser->arena, token_view.location);
    }
    return (ASTNode*)ast_continue_stmt_impl(
        parser->arena, token_view.location);
}

static ASTNode* llstar_parse_while_stmt_direct(LLStarParser* parser) {
    ParserTokenView const while_view = llstar_current_token_view(parser);
    if (!while_view.is(TOKEN_KW_WHILE)) {
        llstar_error_impl(parser, "Expected 'while'");
        return nullptr;
    }

    llstar_consume_impl(parser);

    ASTExpr* condition = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!condition) {
        llstar_error_impl(parser, "Expected while condition");
        return nullptr;
    }

    ErrorContext* context = llstar_context(parser);
    if (context) context->loop_depth++;
    ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (context) context->loop_depth--;
    if (!body) {
        llstar_error_impl(parser, "Expected block after while condition");
        return nullptr;
    }

    return (ASTNode*)ast_while_stmt_impl(
        parser->arena, condition, body, while_view.location);
}

static ASTNode* llstar_parse_block_direct(LLStarParser* parser) {
    ParserTokenView const left_brace_view = llstar_current_token_view(parser);
    if (!left_brace_view.is(TOKEN_LBRACE)) {
        llstar_error_impl(parser, "Expected '{' before block");
        return nullptr;
    }
    llstar_consume_impl(parser);

    if (!llstar_push_rule(parser, RULE_BLOCK)) {
        llstar_error_impl(parser, "Out of memory while tracking block rule");
        return nullptr;
    }

    size_t capacity = 8;
    size_t count = 0;
    ErrorContext* errors = llstar_context(parser);
    const int errors_before_block = errors ? errors->error_count : 0;
    ASTStmt** statements = static_cast<ASTStmt**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTStmt*)));
    if (!statements) {
        llstar_pop_rule(parser);
        llstar_error_impl(parser, "Out of memory while parsing block");
        return nullptr;
    }

    llstar_skip_newlines(parser);
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ASTNode* statement = llstar_parse_statement_impl(parser);
        if (!statement || statement == (ASTNode*)1) {
            llstar_pop_rule(parser);
            return nullptr;
        }
        if (errors && errors->error_count > errors_before_block &&
            errors->first_error_valid &&
            errors->loop_depth == 0 && errors->function_depth > 0) {
            llstar_pop_rule(parser);
            return nullptr;
        }
        if (count == capacity) {
            capacity *= 2;
            ASTStmt** grown = static_cast<ASTStmt**>(
                arena_alloc(parser->arena, capacity * sizeof(ASTStmt*)));
            if (!grown) {
                llstar_pop_rule(parser);
                llstar_error_impl(parser, "Out of memory while growing block");
                return nullptr;
            }
            memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(statements),
                   count * sizeof(ASTStmt*));
            statements = grown;
        }
        statements[count++] = reinterpret_cast<ASTStmt*>(statement);
        llstar_skip_newlines(parser);
    }

    ParserTokenView const right_brace_view = llstar_current_token_view(parser);
    bool const closed = llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE),
                                             "Expected '}' after block");
    llstar_pop_rule(parser);
    if (!closed) return nullptr;
    ASTStmt* block = ast_block_stmt_impl(
        parser->arena, statements, count, left_brace_view.location);
    if (block && right_brace_view.is_valid()) {
        block->end_location = right_brace_view.location.to_legacy();
        block->end_location.column += right_brace_view.lexeme.size();
        block->end_location.offset += right_brace_view.lexeme.size();
        block->as.block.end_line = right_brace_view.location.line;
    }
    return (ASTNode*)block;
}

static ASTNode* llstar_parse_array_literal_direct(LLStarParser* parser) {
    ParserTokenView const lbracket_view = llstar_current_token_view(parser);
    if (!lbracket_view.is(TOKEN_LBRACKET)) {
        llstar_error_impl(parser, "Expected '['");
        return nullptr;
    }

    ParserTokenLocation const loc = lbracket_view.location;

    // Destructuring needs a pattern parser rather than expression parsing.
    // Detect the assignment only at the matching closing bracket so nested
    // array literals and index expressions are not misclassified.
    int bracket_depth = 0;
    bool is_destructuring = false;
    for (int lookahead = 1; lookahead <= 512; lookahead++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, lookahead);
        if (!token_view.is_valid() || token_view.is(TOKEN_EOF)) {
            break;
        }
        if (token_view.is(TOKEN_LBRACKET)) {
            bracket_depth++;
        } else if (token_view.is(TOKEN_RBRACKET)) {
            bracket_depth--;
            if (bracket_depth == 0) {
                is_destructuring = llstar_lookahead_view(parser, lookahead + 1).is(TOKEN_ASSIGN);
                break;
            }
        }
    }

    if (is_destructuring) {
        ASTPattern* pattern = llstar_parse_pattern_direct(parser);
        if (!pattern) {
            return nullptr;
        }
        llstar_skip_newlines(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN),
                                  "Expected '=' after array destructuring pattern")) {
            return nullptr;
        }
        ASTExpr* value = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
        if (!value) {
            llstar_error_impl(parser, "Expected value after array destructuring assignment");
            return nullptr;
        }
        return (ASTNode*)ast_destruct_assign_expr_impl(parser->arena, pattern, value, loc);
    }

    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ASTExpr** elements = nullptr;
    bool* spreads = nullptr;
    size_t element_count = 0;
    size_t element_capacity = 0;

    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        bool is_spread = false;
        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS))) {
            is_spread = true;
            llstar_skip_newlines(parser);
        }
        ASTExpr* element = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!element) {
            llstar_error_impl(parser, "Expected array literal element");
            return nullptr;
        }

        if (element_count >= element_capacity) {
            size_t const new_capacity = element_capacity == 0 ? 4 : element_capacity * 2;
            ASTExpr** grown = static_cast<ASTExpr**>(
                arena_alloc(parser->arena, sizeof(ASTExpr*) * new_capacity));
            bool* grown_spreads =
                static_cast<bool*>(arena_alloc(parser->arena, sizeof(bool) * new_capacity));
            if (!grown || !grown_spreads) {
                llstar_error_impl(parser, "Out of memory while parsing array literal");
                return nullptr;
            }
            if (elements && element_count > 0) {
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(elements),
                       sizeof(ASTExpr*) * element_count);
                memcpy(grown_spreads, spreads, sizeof(bool) * element_count);
            }
            elements = grown;
            spreads = grown_spreads;
            element_capacity = new_capacity;
        }

        elements[element_count] = element;
        spreads[element_count] = is_spread;
        element_count++;
        llstar_skip_newlines(parser);

        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }

        llstar_skip_newlines(parser);
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACKET), "Expected ']' after array literal")) {
        return nullptr;
    }

    ASTExpr* lit = ast_array_lit_impl(parser->arena, elements, element_count, loc);
    if (lit && element_count > 0 && lit->as.array.is_spread && spreads) {
        memcpy(lit->as.array.is_spread, spreads, element_count * sizeof(bool));
    }
    return (ASTNode*)lit;
}

static ASTNode* llstar_parse_var_decl_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is(TOKEN_KW_LET) && !keyword_view.is(TOKEN_KW_MUT) &&
        !keyword_view.is(TOKEN_KW_CONST)) {
        return nullptr;
    }

    bool is_mutable = keyword_view.is(TOKEN_KW_MUT);
    llstar_consume_impl(parser);
    if (keyword_view.is(TOKEN_KW_LET) && llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_MUT))) {
        is_mutable = true;
    }
    llstar_skip_newlines(parser);

    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(TOKEN_IDENTIFIER)) {
        llstar_error_impl(parser, "Expected identifier after variable declaration keyword");
        return nullptr;
    }
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    ASTTypeExpr* type_expr = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
        llstar_skip_newlines(parser);
        type_expr = llstar_parse_type_expr_direct(parser);
        if (!type_expr) {
            llstar_error_impl(parser, "Expected type after ':' in variable declaration");
            return nullptr;
        }
        llstar_skip_newlines(parser);
    }

    ASTExpr* initializer = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN))) {
        // A newline immediately after '=' terminates the malformed
        // declaration for recovery purposes.  Consuming it here would make
        // the next declaration become the apparent initializer and move the
        // first diagnostic to the wrong source line.
        ParserTokenView const after_assign_view = llstar_current_token_view(parser);
        bool const starts_next_declaration =
            after_assign_view.is(TOKEN_KW_LET) || after_assign_view.is(TOKEN_KW_MUT) ||
            after_assign_view.is(TOKEN_KW_CONST) || after_assign_view.is(TOKEN_KW_IMPORT) ||
            after_assign_view.is(TOKEN_KW_EXPORT) || after_assign_view.is(TOKEN_KW_MOD) ||
            after_assign_view.is(TOKEN_KW_FUNC) || after_assign_view.is(TOKEN_KW_FN) ||
            after_assign_view.is(TOKEN_KW_PUB) || after_assign_view.is(TOKEN_KW_TYPE) ||
            after_assign_view.is(TOKEN_KW_STRUCT) || after_assign_view.is(TOKEN_KW_ENUM) ||
            after_assign_view.is(TOKEN_KW_INTERFACE) || after_assign_view.is(TOKEN_KW_IMPL) ||
            after_assign_view.is(TOKEN_KW_MACRO) || after_assign_view.is(TOKEN_KW_USE);
        if (starts_next_declaration && after_assign_view.location.line > keyword_view.location.line) {
            const char* const message = "Expected initializer after '=' in variable declaration";
            ErrorContext* errors = llstar_context(parser);
            error_context_record_first(errors, keyword_view.location,
                                       keyword_view.lexeme.data(), keyword_view.lexeme.size(), message);
            error_report(errors, 0,
                         keyword_view.location,
                         "Parse error at line %d near '%.*s': %s", keyword_view.location.line,
                         static_cast<int>(keyword_view.lexeme.size()), keyword_view.lexeme.data(), message);
            return nullptr;
        }
        initializer = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!initializer) {
            llstar_error_impl(parser, "Expected initializer after '=' in variable declaration");
            return nullptr;
        }
        llstar_skip_newlines(parser);
    }
    if (keyword_view.is(TOKEN_KW_CONST) && !initializer) {
        llstar_error_impl(parser, "const declaration requires an initializer");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));

    ParserTokenLocation const decl_loc = keyword_view.location;
    ASTDecl* decl = ast_var_decl_impl(parser->arena, name_view.lexeme.data(), name_view.lexeme.size(),
                                      initializer, is_mutable, decl_loc);
    if (!decl) {
        llstar_error_impl(parser, "Failed to build variable declaration");
        return nullptr;
    }
    if (type_expr) {
        decl->as.var.type_expr = type_expr;
        if (type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
            type_expr->kind == AST_TYPE_GENERIC_PARAM) {
            decl->as.var.type_name = type_expr->as.named.name;
            decl->as.var.type_name_length = type_expr->as.named.length;
        }
    }
    if (keyword_view.is(TOKEN_KW_CONST)) {
        ast_decl_set_binding_kind(decl, ASTBindingKind::AST_BINDING_CONST);
    } else if (is_mutable) {
        ast_decl_set_binding_kind(decl, ASTBindingKind::AST_BINDING_MUT);
    }

    if (llstar_is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt_impl(parser->arena, decl, decl_loc);
    }
    return (ASTNode*)decl;
}

static ASTNode* llstar_parse_destruct_decl_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is(TOKEN_KW_LET) && !keyword_view.is(TOKEN_KW_MUT) &&
        !keyword_view.is(TOKEN_KW_CONST)) {
        return nullptr;
    }

    bool is_mutable = keyword_view.is(TOKEN_KW_MUT);
    llstar_consume_impl(parser);
    if (keyword_view.is(TOKEN_KW_LET) && llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_KW_MUT))) {
        is_mutable = true;
    }
    llstar_skip_newlines(parser);
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET)) &&
        !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE)) &&
        !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        return nullptr;
    }

    ASTPattern* pattern = llstar_parse_pattern_direct(parser);
    if (!pattern) {
        return nullptr;
    }
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_ASSIGN),
                              "Expected '=' after destructuring declaration pattern")) {
        return nullptr;
    }
    ASTExpr* initializer = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!initializer) {
        llstar_error_impl(parser, "Expected initializer after destructuring declaration");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    llstar_skip_newlines(parser);

    ParserTokenLocation const decl_loc = keyword_view.location;
    ASTDecl* decl = ast_destruct_decl_impl(parser->arena, pattern, initializer, is_mutable,
                                           decl_loc);
    if (!decl) {
        llstar_error_impl(parser, "Failed to build destructuring declaration");
        return nullptr;
    }
    ASTBindingKind binding_kind = ASTBindingKind::AST_BINDING_LET;
    if (keyword_view.is(TOKEN_KW_CONST)) {
        binding_kind = ASTBindingKind::AST_BINDING_CONST;
    } else if (is_mutable) {
        binding_kind = ASTBindingKind::AST_BINDING_MUT;
    }
    ast_decl_set_binding_kind(decl, binding_kind);
    return (ASTNode*)ast_decl_stmt_impl(parser->arena, decl, decl_loc);
}

static ASTNode* llstar_parse_struct_literal_direct(LLStarParser* parser) {
    if (!parser) {
        return nullptr;
    }

    ParserTokenView const type_view = llstar_current_token_view(parser);
    if (!type_view.is(TOKEN_IDENTIFIER)) {
        return nullptr;
    }

    const char* type_name = type_view.lexeme.data();
    size_t const type_name_len = type_view.lexeme.size();
    ParserTokenLocation const loc = type_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), "Expected '{' after struct literal type")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);

    size_t capacity = 4;
    size_t field_count = 0;
    ASTStructField* fields = static_cast<ASTStructField*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTStructField)));
    if (!fields) {
        llstar_error_impl(parser, "Out of memory while parsing struct literal");
        return nullptr;
    }

    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        ParserTokenView const field_name_view = llstar_current_token_view(parser);
        if (!field_name_view.is(TOKEN_IDENTIFIER)) {
            llstar_error_impl(parser, "Expected struct literal field name");
            return nullptr;
        }
        llstar_consume_impl(parser);
        llstar_skip_newlines(parser);

        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after struct literal field name")) {
            return nullptr;
        }
        llstar_skip_newlines(parser);

        ASTExpr* value = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!value) {
            llstar_error_impl(parser, "Expected struct literal field value");
            return nullptr;
        }

        if (field_count >= capacity) {
            capacity *= 2;
            ASTStructField* grown = static_cast<ASTStructField*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTStructField)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing struct literal fields");
                return nullptr;
            }
            memcpy(grown, fields, field_count * sizeof(ASTStructField));
            fields = grown;
        }

        fields[field_count].name = field_name_view.lexeme.data();
        fields[field_count].name_length = field_name_view.lexeme.size();
        fields[field_count].value = value;
        fields[field_count].is_spread = false;
        fields[field_count].key_is_string = false;
        field_count++;

        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }
        llstar_skip_newlines(parser);
    }

    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after struct literal")) {
        return nullptr;
    }

    return (ASTNode*)ast_struct_lit_impl(parser->arena, type_name, type_name_len, fields,
                                         field_count, loc);
}

static ASTNode* llstar_parse_object_literal_direct(LLStarParser* parser) {
    ParserTokenView const open_view = llstar_current_token_view(parser);
    if (!open_view.is(TOKEN_LBRACE)) {
        llstar_error_impl(parser, "Expected '{' for object literal");
        return nullptr;
    }
    ParserTokenLocation const loc = open_view.location;
    llstar_consume_impl(parser);
    llstar_skip_newlines(parser);

    size_t capacity = 4;
    size_t field_count = 0;
    ASTStructField* fields = static_cast<ASTStructField*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTStructField)));
    if (!fields) {
        llstar_error_impl(parser, "Out of memory while parsing object literal");
        return nullptr;
    }

    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE)) &&
           !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        if (field_count >= capacity) {
            capacity *= 2;
            ASTStructField* grown = static_cast<ASTStructField*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTStructField)));
            if (!grown) {
                llstar_error_impl(parser, "Out of memory while growing object literal");
                return nullptr;
            }
            memcpy(grown, fields, field_count * sizeof(ASTStructField));
            fields = grown;
        }

        if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_ELLIPSIS))) {
            llstar_skip_newlines(parser);
            ASTExpr* spread_value = (ASTExpr*)llstar_parse_expression_impl(parser);
            if (!spread_value) {
                llstar_error_impl(parser, "Expected expression after '...' in object literal");
                return nullptr;
            }
            fields[field_count].name = nullptr;
            fields[field_count].name_length = 0;
            fields[field_count].value = spread_value;
            fields[field_count].is_spread = true;
            field_count++;
        } else {
            ParserTokenView const key_view = llstar_current_token_view(parser);
            if (!key_view.is(TOKEN_IDENTIFIER) && !key_view.is(TOKEN_STRING)) {
                llstar_error_impl(parser, "Expected object key");
                return nullptr;
            }
            const char* key_text = key_view.lexeme.data();
            size_t key_length = key_view.lexeme.size();
            ParserTokenLocation const key_location = key_view.location;
            if (key_view.is(TOKEN_STRING)) {
                key_text += 1;
                key_length = key_length >= 2 ? key_length - 2 : 0;
            }
            llstar_consume_impl(parser);
            llstar_skip_newlines(parser);
            ASTExpr* value = nullptr;
            if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COLON))) {
                llstar_skip_newlines(parser);
                value = (ASTExpr*)llstar_parse_expression_impl(parser);
                if (!value) {
                    llstar_error_impl(parser, "Expected object value");
                    return nullptr;
                }
            } else if (key_view.is(TOKEN_IDENTIFIER)) {
                value = ast_identifier_impl(parser->arena, key_text, key_length, key_location);
            } else {
                llstar_error_impl(parser, "Expected ':' after object key");
                return nullptr;
            }

            fields[field_count].name = key_text;
            fields[field_count].name_length = key_length;
            fields[field_count].value = value;
            fields[field_count].is_spread = false;
            fields[field_count].key_is_string = key_view.is(TOKEN_STRING);
            field_count++;
        }

        llstar_skip_newlines(parser);
        if (!llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_COMMA))) {
            break;
        }
        llstar_skip_newlines(parser);
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RBRACE), "Expected '}' after object literal")) {
        return nullptr;
    }
    return (ASTNode*)ast_object_lit_impl(parser->arena, fields, field_count, loc);
}

static bool llstar_for_parenthesized_pattern(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        return false;
    }
    int depth = 0;
    for (int index = 1; index <= 256; index++) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, index);
        if (!token_view.is_valid()) return false;
        if (token_view.is(TOKEN_LPAREN)) {
            depth++;
        } else if (token_view.is(TOKEN_RPAREN)) {
            depth--;
            if (depth == 0) {
                return llstar_lookahead_view(parser, index + 1).is(TOKEN_KW_IN);
            }
        }
    }
    return false;
}

static ASTNode* llstar_parse_for_in_direct(LLStarParser* parser, ParserTokenLocation loc) {
    ASTPattern* pattern = llstar_parse_pattern_direct(parser);
    if (!pattern || !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_IN), "Expected 'in' after for pattern")) {
        return nullptr;
    }

    ASTExpr* iterable = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!iterable) {
        llstar_error_impl(parser, "Expected iterable expression after 'in'");
        return nullptr;
    }
    ASTExpr* range_end = nullptr;
    bool range_inclusive = false;
    if (iterable->type == EXPR_BINARY && iterable->as.binary.op == vj::parser::parser_token_kind(TOKEN_DOT_DOT)) {
        range_end = iterable->as.binary.right;
        iterable = iterable->as.binary.left;
    } else if (iterable->type == EXPR_BINARY && iterable->as.binary.op == vj::parser::parser_token_kind(TOKEN_DOT_DOT_EQ)) {
        range_end = iterable->as.binary.right;
        iterable = iterable->as.binary.left;
        range_inclusive = true;
    }

    ErrorContext* context = llstar_context(parser);
    if (context) context->loop_depth++;
    ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (context) context->loop_depth--;
    if (!body) {
        llstar_error_impl(parser, "Expected '{' after for-in");
        return nullptr;
    }
    return (ASTNode*)ast_for_in_stmt_pattern_impl(parser->arena, pattern, iterable, range_end,
                                                  range_inclusive, body, loc);
}

namespace vj::parser {

ASTNode* llstar_rule_parse_for_stmt_impl(LLStarParser* parser) {
    if (!parser || !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FOR))) {
        return nullptr;
    }
    ParserTokenView const for_view = llstar_current_token_view(parser);
    ParserTokenLocation const loc = for_view.location;
    llstar_consume_impl(parser);

    bool const is_for_in =
        llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACKET)) || llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE)) ||
        llstar_for_parenthesized_pattern(parser) ||
        (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
         (llstar_lookahead_view(parser, 2).is(TOKEN_KW_IN) ||
          llstar_lookahead_view(parser, 2).is(TOKEN_LBRACE)));
    if (is_for_in) {
        return llstar_parse_for_in_direct(parser, loc);
    }

    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_LPAREN), "Expected '(' after 'for'")) {
        llstar_error_impl(parser, "Expected '(' after 'for' or an 'in' pattern");
        return nullptr;
    }

    ASTStmt* init = nullptr;
    if (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON))) {
        init = nullptr;
    } else if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_LET)) ||
               llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_MUT))) {
        ASTDecl* init_decl =
            (ASTDecl*)llstar_parse_rule_impl(parser, RULE_VAR_DECL_NO_SEMI);
        if (!init_decl) {
            return nullptr;
        }
        init = ast_decl_stmt_impl(parser->arena, init_decl,
                                  ParserTokenLocation::from_legacy(init_decl->location));
        if (!init || !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON),
                                           "Expected ';' after for initializer")) {
            return nullptr;
        }
    } else {
        ASTExpr* init_expr = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!init_expr || !llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON),
                                                "Expected ';' after for initializer")) {
            return nullptr;
        }
        init = ast_expr_stmt_impl(parser->arena, init_expr,
                                  ParserTokenLocation::from_legacy(init_expr->location));
    }

    ASTExpr* condition = nullptr;
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON))) {
        condition = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!condition) {
            return nullptr;
        }
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON), "Expected ';' after for condition")) {
        return nullptr;
    }

    ASTExpr* increment = nullptr;
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN))) {
        increment = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!increment) {
            return nullptr;
        }
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_RPAREN), "Expected ')' after for clauses")) {
        return nullptr;
    }

    ErrorContext* context = llstar_context(parser);
    if (context) context->loop_depth++;
    ASTStmt* body = (ASTStmt*)llstar_parse_rule_impl(parser, RULE_BLOCK);
    if (context) context->loop_depth--;
    if (!body) {
        llstar_error_impl(parser, "Expected '{' after for clauses");
        return nullptr;
    }
    return (ASTNode*)ast_for_stmt_impl(parser->arena, init, condition, increment, body, loc);
}

}  // namespace vj::parser

namespace vj::parser {

ASTNode* llstar_rule_parse_array_literal_impl(LLStarParser* parser) {
    return llstar_parse_array_literal_direct(parser);
}

ASTNode* llstar_rule_parse_tuple_literal_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_tuple_direct(parser);
}

ASTNode* llstar_rule_parse_struct_literal_impl(LLStarParser* parser) {
    return llstar_parse_struct_literal_direct(parser);
}

ASTNode* llstar_rule_parse_object_literal_impl(LLStarParser* parser) {
    return llstar_parse_object_literal_direct(parser);
}

ASTNode* llstar_rule_parse_grouping_expr_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_grouping_direct(parser);
}

ASTNode* llstar_rule_parse_lambda_expr_impl(LLStarParser* parser) {
    return llstar_parse_lambda_expr_direct(parser);
}

ASTNode* llstar_rule_parse_interpolated_string_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_interpolated_string_direct(parser);
}

ASTNode* llstar_rule_parse_match_expr_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_match_expr_direct(parser);
}

ASTNode* llstar_rule_parse_comptime_expr_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_comptime_expr_direct(parser);
}

ASTNode* llstar_rule_parse_macro_call_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_macro_call_direct(parser);
}

ASTNode* llstar_rule_parse_type_expr_impl(LLStarParser* parser) {
    ASTTypeExpr* parsed_type = llstar_parse_type_expr_direct(parser);
    ErrorContext* context = llstar_context(parser);
    int const parent_rule = parser && llstar_rule_stack_size_impl(parser) > 0
                                ? llstar_rule_stack_at_impl(parser, llstar_rule_stack_size_impl(parser) - 1)
                                : -1;
    if (parsed_type && parser && context && context->var_decl_has_type_annotation &&
        (parent_rule == RULE_VAR_DECL || parent_rule == RULE_VAR_DECL_NO_SEMI ||
         parent_rule == RULE_CONST_DECL)) {
        context->var_decl_type_expr = parsed_type;
    }
    return (ASTNode*)parsed_type;
}

ASTNode* llstar_rule_parse_pattern_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_pattern_direct(parser);
}

ASTNode* llstar_rule_parse_postfix_impl(LLStarParser* parser) {
    return llstar_parse_postfix_direct(parser);
}

ASTNode* llstar_rule_parse_enum_decl_impl(LLStarParser* parser) {
    return llstar_parse_enum_decl_direct(parser);
}

ASTNode* llstar_rule_parse_struct_decl_impl(LLStarParser* parser) {
    return llstar_parse_struct_decl_direct(parser);
}

ASTNode* llstar_rule_parse_import_decl_impl(LLStarParser* parser) {
    return llstar_parse_import_decl_direct(parser);
}

ASTNode* llstar_rule_parse_export_decl_impl(LLStarParser* parser) {
    return llstar_parse_export_decl_direct(parser);
}

ASTNode* llstar_rule_parse_macro_decl_impl(LLStarParser* parser) {
    return llstar_parse_macro_decl_direct(parser);
}

ASTNode* llstar_rule_parse_try_stmt_impl(LLStarParser* parser) {
    return llstar_parse_try_stmt_direct(parser);
}

ASTNode* llstar_rule_parse_defer_stmt_impl(LLStarParser* parser) {
    return llstar_parse_defer_stmt_direct(parser);
}

ASTNode* llstar_rule_parse_generic_params_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_generic_param_list_direct(parser);
}

ASTNode* llstar_rule_parse_generic_args_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_generic_arg_list_direct(parser);
}

ASTNode* llstar_rule_parse_impl_item_impl(LLStarParser* parser) {
    return llstar_parse_func_decl_direct(parser);
}

ASTNode* llstar_rule_parse_qualified_name_impl(LLStarParser* parser) {
    if (!parser) return nullptr;
    ParserTokenView const first_view = llstar_current_token_view(parser);
    if (!first_view.is_valid() || !llstar_identifier_like_token(first_view.type)) {
        llstar_error_impl(parser, "Expected qualified name");
        return nullptr;
    }
    ASTExpr* name = ast_identifier_impl(
        parser->arena, first_view.lexeme.data(), first_view.lexeme.size(), first_view.location);
    llstar_consume_impl(parser);
    while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SCOPE))) {
        ParserTokenView const segment_view = llstar_current_token_view(parser);
        if (!segment_view.is_valid() || !llstar_identifier_like_token(segment_view.type)) {
            llstar_error_impl(parser, "Expected name after '::'");
            return nullptr;
        }
        name = ast_scope_expr_impl(
            parser->arena, name, segment_view.lexeme.data(), segment_view.lexeme.size(),
            segment_view.location);
        llstar_consume_impl(parser);
    }
    return (ASTNode*)name;
}

ASTNode* llstar_rule_parse_enum_variant_impl(LLStarParser* parser) {
    if (!parser) return nullptr;
    ASTEnumVariantPayload* payload = static_cast<ASTEnumVariantPayload*>(
        arena_alloc(parser->arena, sizeof(ASTEnumVariantPayload)));
    if (!payload) return nullptr;
    memset(payload, 0, sizeof(*payload));
    payload->kind = AST_GRAMMAR_ENUM_VARIANT;
    ParserTokenLocation location{};
    if (!llstar_parse_enum_variant_value(parser, &payload->variant,
                                         &location)) return nullptr;
    payload->location = location.to_legacy();
    return (ASTNode*)payload;
}

ASTNode* llstar_rule_parse_param_impl(LLStarParser* parser) {
    if (!parser) return nullptr;
    ParserTokenView const first_view = llstar_current_token_view(parser);
    ASTParam* params = nullptr;
    size_t count = 0;
    bool is_variadic = false;
    if (!llstar_parse_ast_param_list(parser, false, true, true, &params, &count,
                                     &is_variadic) || count != 1) return nullptr;
    ASTParamPayload* payload = static_cast<ASTParamPayload*>(
        arena_alloc(parser->arena, sizeof(ASTParamPayload)));
    if (!payload) return nullptr;
    payload->kind = AST_GRAMMAR_PARAM;
    payload->param = params[0];
    payload->location = first_view.is_valid() ? first_view.location.to_legacy()
                                              : ParserTokenLocation{}.to_legacy();
    return (ASTNode*)payload;
}

ASTNode* llstar_rule_parse_param_list_impl(LLStarParser* parser) {
    if (!parser) return nullptr;
    ParserTokenView const first_view = llstar_current_token_view(parser);
    ASTParamListPayload* payload = static_cast<ASTParamListPayload*>(
        arena_alloc(parser->arena, sizeof(ASTParamListPayload)));
    if (!payload) return nullptr;
    memset(payload, 0, sizeof(*payload));
    payload->kind = AST_GRAMMAR_PARAM_LIST;
    payload->location = first_view.is_valid() ? first_view.location.to_legacy()
                                              : ParserTokenLocation{}.to_legacy();
    if (!llstar_parse_ast_param_list(parser, true, true, true, &payload->params,
                                     &payload->count, &payload->is_variadic)) return nullptr;
    return (ASTNode*)payload;
}


}  // namespace vj::parser

namespace vj::parser {

// ============================================================================
// Parser Creation & Destruction
// ============================================================================

LLStarParser* llstar_parser_create_impl(const char* source, Arena* arena) {
    return llstar_parser_create_with_preprocessor_impl(source, arena, nullptr);
}

LLStarParser* llstar_parser_create_with_preprocessor_impl(const char* source, Arena* arena,
                                                      Preprocessor* pp) {
    if (!source || !arena) {
        return nullptr;
    }

    // Create and initialize lexer
    Lexer* lexer = static_cast<Lexer*>(arena_alloc(arena, sizeof(Lexer)));
    if (!lexer) {
        return nullptr;
    }
    lexer_init(lexer, source);

    return llstar_parser_create_from_lexer_with_preprocessor_impl(lexer, arena, pp);
}

LLStarParser* llstar_parser_create_from_lexer_impl(Lexer* lexer, Arena* arena) {
    return llstar_parser_create_from_lexer_with_preprocessor_impl(lexer, arena, nullptr);
}

LLStarParser* llstar_parser_create_from_lexer_with_preprocessor_impl(Lexer* lexer, Arena* arena,
                                                                Preprocessor* pp) {
    if (!lexer || !arena) {
        return nullptr;
    }

    LLStarParser* parser = static_cast<LLStarParser*>(arena_alloc(arena, sizeof(LLStarParser)));
    if (!parser) {
        return nullptr;
    }

    // Create token stream
    TokenStream* stream = token_stream_create_with_preprocessor(lexer, arena, pp);
    if (!stream) {
        return nullptr;
    }

    // Create parse state
    parser->state = parse_state_create(stream, arena);
    if (!parser->state) {
        return nullptr;
    }

    ParseStateView state(parser->state);

    // Configure memoization threshold (Phase 6.2.12)
    // Disable memoization for small inputs where overhead exceeds benefits
    if (state.memo()) {
        // Use stream buffer size as proxy for total tokens
        // For fully lexed streams, this is the actual token count
        size_t const token_count = token_stream_size(stream);
        memo_set_token_count(state.memo(), token_count);
    }

    // Create error context
    state.set_errors(error_context_create(arena));

    // The grammar is immutable after construction; parser state, token
    // storage, error context, and memoization state remain parser-local.
    // Building the full grammar for every imported source module made graph
    // startup pay the same rule/first-set construction cost once per file.
    parser->grammar = vj_grammar_shared();
    if (!parser->grammar) {
        return nullptr;
    }

    parser->arena = arena;

    // Initialize token history with lazy allocation (Phase 6.4.3)
    // Reduced from 32 to 16 - profiling shows most access is within 8 tokens

    // Memoization optimization (Phase 6.4.3)
    // Clear memo table every 100 declarations to limit memory growth
    llstar_clear_pending_speculative_error(parser);

    // Initialize statistics (Phase 6.2) - no-op if VJ_ENABLE_PARSER_STATS not defined
    PARSER_STAT_SET(state.errors()->memoization_hits, 0);
    PARSER_STAT_SET(state.errors()->memoization_misses, 0);
    PARSER_STAT_SET(state.errors()->backtrack_count, 0);
    PARSER_STAT_SET(state.errors()->max_lookahead_used, 0);
    PARSER_STAT_SET(state.errors()->alternatives_tried, 0);
    PARSER_STAT_SET(state.errors()->rule_invocations, 0);

    // Phase 6.3: DFA statistics
    PARSER_STAT_SET(state.errors()->dfa_predictions, 0);
    PARSER_STAT_SET(state.errors()->dfa_hits, 0);

    // Phase 6.4.3: Memory optimization statistics
    PARSER_STAT_SET(state.errors()->memo_clears, 0);
    PARSER_STAT_SET(state.errors()->token_history_allocs, 0);

    return parser;
}

void llstar_set_editor_member_recovery_impl(LLStarParser* parser, bool enabled) {
    if (ErrorContext* context = llstar_context(parser)) context->editor_member_recovery = enabled;
}

void llstar_parser_set_suppress_diagnostics_impl(LLStarParser* parser, bool suppress) {
    if (ErrorContext* errors = llstar_context(parser)) errors->suppress_output = suppress;
}

void llstar_parser_destroy_impl(LLStarParser* parser) {
    if (!parser) return;

    // The parser object and its state live in the caller's arena, while the
    // memo table implementation is heap-backed. Release it before the arena is
    // reclaimed; semantic ownership begins after parsing.
    if (parser->state) {
        parse_state_destroy(parser->state);
        parser->state = nullptr;
    }
}

// ============================================================================
// Main Parsing Functions
// ============================================================================

}  // namespace vj::parser

static bool llstar_top_level_statement_start(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::KW_IF:
        case TokenType::KW_WHILE:
        case TokenType::KW_FOR:
        case TokenType::KW_TRY:
        case TokenType::KW_THROW:
        case TokenType::KW_DEFER:
        case TokenType::KW_RETURN:
        case TokenType::KW_BREAK:
        case TokenType::KW_CONTINUE:
        case TokenType::KW_COMPTIME:
        case TokenType::KW_MATCH:
        case TokenType::SEMICOLON:
        case TokenType::IDENTIFIER:
        case TokenType::KW_THIS:
        case TokenType::INTEGER:
        case TokenType::FLOAT:
        case TokenType::HEX:
        case TokenType::BINARY:
        case TokenType::OCTAL:
        case TokenType::STRING:
        case TokenType::STRING_PART:
        case TokenType::INTERP_START:
        case TokenType::CHAR:
        case TokenType::LPAREN:
        case TokenType::LBRACKET:
        case TokenType::LBRACE:
        case TokenType::MINUS:
        case TokenType::NOT:
        case TokenType::BIT_NOT:
        case TokenType::KW_AWAIT:
        case TokenType::AT:
            return true;
        default:
            return false;
    }
}

static bool llstar_fast_program_has_invalid_empty_declaration(const ASTProgram* program) {
    if (!program) return true;
    for (size_t index = 0; index < program->decl_count; ++index) {
        ASTDecl const* decl = program->declarations[index];
        if (!decl) return true;
        if (decl->type == DECL_INTERFACE &&
            (!decl->as.interface_decl.name || decl->as.interface_decl.name_length == 0)) {
            return true;
        }
    }
    return false;
}

namespace vj::parser {

ASTNode* llstar_parse_program_impl(LLStarParser* parser) {
    if (!parser || !parser->grammar) {
        return nullptr;
    }

    // Keep the first token so the grammar fast path can validate that its
    // declaration/statement classification did not lose a statement.  The
    // grammar action does not receive the statement-alternative label, so a
    // statement whose leading bytes overlap an ASTDecl layout can otherwise
    // be placed only in the declaration collection.
    llstar_skip_newlines(parser);
    ParserTokenView const first_view = llstar_current_token_view(parser);
    bool const starts_with_statement =
        first_view.is_valid() && llstar_top_level_statement_start(first_view.type);

    // Keep the grammar-owned path on the hot path for valid programs. The
    // explicit recovery loop below is needed for malformed top-level input,
    // but routing every successful parse through it adds one rule dispatch and
    // recovery-state bookkeeping per statement.
    GrammarRule* program_rule = grammar_get_rule(parser->grammar, RULE_PROGRAM);
    if (program_rule) {
        ASTNode* fast_program = llstar_parse_with_rule_impl(parser, program_rule);
        llstar_skip_newlines(parser);
        ParserTokenView current_view = llstar_current_token_view(parser);
        if (fast_program && current_view.is(TOKEN_EOF)) {
            ASTProgram* program = reinterpret_cast<ASTProgram*>(fast_program);
            bool const lost_leading_statement =
                starts_with_statement && program && program->stmt_count == 0;
            bool const invalid_fast_program =
                lost_leading_statement ||
                llstar_fast_program_has_invalid_empty_declaration(program);
            if (!invalid_fast_program) {
                const Lexer* stream_lexer =
                    vj::parser::token_stream_lexer_impl(ParseStateView(parser->state).stream());
                if (stream_lexer && stream_lexer->source) {
                    ast_collect_module_comments(&program->module_comments,
                                                stream_lexer->source, parser->arena);
                    ast_attach_program_comments(program, stream_lexer->source, parser->arena);
                }
                return fast_program;
            }
        }
        // The grammar parser may have consumed input and recorded speculative
        // diagnostics before rejecting malformed input. Start the recovery
        // owned path from a clean parser state so it can retain the first
        // actionable diagnostic and preserve its recovery contract.
        llstar_reset_impl(parser);
    }

    // The grammar-level `statement*` repetition rewinds on a failed
    // statement and then stops, which is correct for prediction but loses the
    // top-level recovery boundary.  Own the program loop here so malformed
    // declarations can synchronize to the next declaration and still produce
    // a partial AST for diagnostics and tooling.
    size_t capacity = 16;
    size_t count = 0;
    ASTNode** elements = static_cast<ASTNode**>(
        arena_alloc(parser->arena, capacity * sizeof(ASTNode*)));
    bool* statement_flags = static_cast<bool*>(
        arena_alloc(parser->arena, capacity * sizeof(bool)));
    if (!elements || !statement_flags) return nullptr;

    ParseStateView state(parser->state);

    llstar_skip_newlines(parser);
    while (true) {
        ParserTokenView current_view = llstar_current_token_view(parser);
        if (!current_view.is_valid() || current_view.is(TOKEN_EOF)) break;

        vj::parser::ParserTokenKind const start_type = current_view.type;
        size_t const before_position = token_stream_position(state.stream());
        int const errors_before = llstar_error_count_impl(parser);
        ASTNode* node = llstar_parse_statement_impl(parser);
        if (node && node != (ASTNode*)1) {
            if (count == capacity) {
                capacity *= 2;
                ASTNode** grown = static_cast<ASTNode**>(
                    arena_alloc(parser->arena, capacity * sizeof(ASTNode*)));
                bool* grown_flags = static_cast<bool*>(
                    arena_alloc(parser->arena, capacity * sizeof(bool)));
                if (!grown || !grown_flags) return nullptr;
                memcpy(reinterpret_cast<void*>(grown), reinterpret_cast<const void*>(elements),
                       count * sizeof(ASTNode*));
                memcpy(reinterpret_cast<void*>(grown_flags),
                       reinterpret_cast<const void*>(statement_flags), count * sizeof(bool));
                elements = grown;
                statement_flags = grown_flags;
            }
            elements[count++] = node;
            statement_flags[count - 1] = llstar_top_level_statement_start(start_type);
        } else {
            if (llstar_error_count_impl(parser) == errors_before) {
                llstar_error_impl(parser, "Unable to parse top-level statement");
            }

            // If recovery stops on the same synchronization token where the
            // failed statement started, consume that token before a second
            // recovery pass so malformed declarations cannot loop forever.
            llstar_recover_impl(parser);
            if (token_stream_position(state.stream()) == before_position) {
                current_view = llstar_current_token_view(parser);
                if (current_view.is_valid() && !current_view.is(TOKEN_EOF)) {
                    token_stream_consume(state.stream());
                }
            }
            bool const failed_compound_decl =
                start_type == vj::parser::parser_token_kind(TOKEN_KW_FUNC) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_FN) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_STRUCT) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_ENUM) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_INTERFACE) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_IMPL) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_MOD) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_MACRO);
            current_view = llstar_current_token_view(parser);
            if (failed_compound_decl &&
                (current_view.is(TOKEN_KW_LET) || current_view.is(TOKEN_KW_MUT) ||
                 current_view.is(TOKEN_KW_CONST) || current_view.is(TOKEN_KW_RETURN) ||
                 current_view.is(TOKEN_KW_IF) || current_view.is(TOKEN_KW_WHILE) ||
                 current_view.is(TOKEN_KW_FOR))) {
                token_stream_consume(state.stream());
            }
            llstar_recover_impl(parser);
            current_view = llstar_current_token_view(parser);
            if (current_view.is(TOKEN_RBRACE)) {
                // A closing brace can belong to the malformed construct that
                // caused recovery. Consume it at the top-level boundary so
                // it does not become a second synthetic diagnostic.
                token_stream_consume(state.stream());
            }
            while (true) {
                current_view = llstar_current_token_view(parser);
                if (!current_view.is(TOKEN_SEMICOLON) &&
                    !current_view.is(TOKEN_RBRACE)) {
                    break;
                }
                token_stream_consume(state.stream());
            }
            // A failed function body has one actionable syntax error.  The
            // subsequent pattern/expression diagnostics are recovery noise
            // from the abandoned body and must not replace it in the public
            // error count or snapshot.
            if (start_type == vj::parser::parser_token_kind(TOKEN_KW_FUNC) ||
                start_type == vj::parser::parser_token_kind(TOKEN_KW_FN)) {
                ErrorContext* errors = llstar_context(parser);
                if (errors && errors->error_count > errors_before + 1) {
                    errors->error_count = errors_before + 1;
                }
            }
        }
        llstar_skip_newlines(parser);
    }

    ASTProgram* program = (ASTProgram*)action_build_program_with_statement_flags(
        parser, elements, statement_flags, (int)count);
    const Lexer* stream_lexer = vj::parser::token_stream_lexer_impl(state.stream());
    if (program && stream_lexer && stream_lexer->source) {
        ast_collect_module_comments(&program->module_comments,
                                    stream_lexer->source, parser->arena);
        ast_attach_program_comments(program, stream_lexer->source,
                                    parser->arena);
    }
    return (ASTNode*)program;
}

ASTNode* llstar_parse_rule_impl(LLStarParser* parser, int rule_id) {
    if (!parser || !parser->grammar) {
        return nullptr;
    }

    if (rule_id == RULE_IMPL_DECL) {
        return llstar_parse_impl_decl_direct(parser);
    }

    GrammarRule* rule = grammar_get_rule(parser->grammar, rule_id);
    if (!rule) {
        llstar_error_impl(parser, "Invalid rule ID");
        return nullptr;
    }

    return llstar_parse_with_rule_impl(parser, rule);
}

ASTNode* llstar_parse_statement_impl(LLStarParser* parser) {
    return llstar_parse_rule_impl(parser, RULE_STATEMENT);
}

ASTNode* llstar_parse_expression_impl(LLStarParser* parser) {
    return (ASTNode*)llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
}

ASTNode* llstar_parse_declaration_impl(LLStarParser* parser) {
    // Phase 6.4.3: Periodic memo table clearing to limit memory growth
    // Clear memo table every 100 declarations for large files
    ErrorContext* context = llstar_context(parser);
    ParseStateView state(parser->state);
    if (context && context->memo_decl_count >= 100 && state.memo()) {
        memo_clear(state.memo());
        context->memo_decl_count = 0;
        PARSER_STAT_INC(context->memo_clears);
        if (llstar_trace_enabled(parser)) {
            printf("[MEMO] Cleared memo table after 100 declarations\n");
        }
    }
    if (context) context->memo_decl_count++;

    // Try each declaration type
    GrammarRule* statement_rule = grammar_get_rule(parser->grammar, RULE_STATEMENT);
    return llstar_parse_with_rule_impl(parser, statement_rule);
}

}  // namespace vj::parser

// ============================================================================
// Core Parsing Engine
// ============================================================================

static ASTNode* llstar_parse_primary_rule_direct(LLStarParser* parser) {
    ParserTokenView const la1_view = llstar_current_token_view(parser);
    ParserTokenView const la2_view = llstar_lookahead_view(parser, 2);
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_THIS))) {
        llstar_consume_impl(parser);
        return (ASTNode*)ast_identifier_impl(
            parser->arena, "this", 4, la1_view.location);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_MATCH))) {
        return (ASTNode*)llstar_parse_match_expr_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_COMPTIME))) {
        return (ASTNode*)llstar_parse_comptime_expr_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_ASYNC)) &&
        la2_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN))) {
        llstar_consume_impl(parser);
        if (!llstar_primary_starts_lambda(parser)) {
            llstar_error_impl(parser, "Expected async lambda after 'async'");
            return nullptr;
        }
        return llstar_parse_lambda_expr_direct(parser, true);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_AT))) {
        return (ASTNode*)llstar_parse_macro_call_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_STRING_PART)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_INTERP_START))) {
        return (ASTNode*)llstar_parse_interpolated_string_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LBRACKET))) {
        return llstar_parse_array_literal_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        return llstar_parse_object_literal_direct(parser);
    }
    ParserTokenView const la3_view = llstar_lookahead_view(parser, 3);
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        la2_view.is(vj::parser::parser_token_kind(TOKEN_RPAREN)) &&
        !la3_view.is(vj::parser::parser_token_kind(TOKEN_FAT_ARROW))) {
        return (ASTNode*)llstar_parse_tuple_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        llstar_primary_starts_lambda(parser)) {
        return llstar_parse_lambda_expr_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        llstar_parenthesized_has_top_level_comma(parser)) {
        return (ASTNode*)llstar_parse_tuple_direct(parser);
    }
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN)) &&
        !llstar_parenthesized_has_top_level_comma(parser)) {
        return (ASTNode*)llstar_parse_grouping_direct(parser);
    }
    ErrorContext* context = llstar_context(parser);
    if ((!context || !context->suppress_struct_literal_in_condition) &&
        la1_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
        la2_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE)) &&
        llstar_primary_starts_struct_literal(parser)) {
        return llstar_parse_struct_literal_direct(parser);
    }

    // The direct LL(*) expression path owns primary parsing.  Keep ordinary
    // identifiers and literals here instead of falling back to the grammar
    // action path: postfix parsing (calls, members, and indexing) starts from
    // this node and therefore cannot recover a primary after the token has
    // already been consumed by a failed rule prediction.
    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_consume_impl(parser);
        return (ASTNode*)ast_identifier_impl(
            parser->arena, la1_view.lexeme.data(), la1_view.lexeme.size(), la1_view.location);
    }

    if (la1_view.is(vj::parser::parser_token_kind(TOKEN_INTEGER)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_FLOAT)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_HEX)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_BINARY)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_OCTAL)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_STRING)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_CHAR)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_TRUE)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_FALSE)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_NULL)) ||
        la1_view.is(vj::parser::parser_token_kind(TOKEN_KW_UNDEFINED))) {
        llstar_consume_impl(parser);
        return action_build_literal(parser, nullptr, 0);
    }

    return nullptr;
}

static ASTNode* llstar_parse_local_binding_direct(LLStarParser* parser,
                                                   ParserTokenView current_view) {
    ParserTokenView pattern_view = llstar_lookahead_view(parser, 2);
    int pattern_offset = 2;
    if (current_view.is(vj::parser::parser_token_kind(TOKEN_KW_LET)) &&
        pattern_view.is(vj::parser::parser_token_kind(TOKEN_KW_MUT))) {
        pattern_view = llstar_lookahead_view(parser, 3);
        pattern_offset = 3;
    }
    ParserTokenView following_view{};
    if (pattern_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        following_view = llstar_lookahead_view(parser, pattern_offset + 1);
    }
    if (pattern_view.is(vj::parser::parser_token_kind(TOKEN_LBRACKET)) ||
        pattern_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE)) ||
        pattern_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN)) ||
        (pattern_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
         following_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE)))) {
        return llstar_parse_destruct_decl_direct(parser);
    }
    return llstar_parse_var_decl_direct(parser);
}

static bool llstar_starts_expression_statement(vj::parser::ParserTokenKind type) {
    switch (type) {
        case TokenType::IDENTIFIER:
        case TokenType::KW_THIS:
        case TokenType::INTEGER:
        case TokenType::FLOAT:
        case TokenType::HEX:
        case TokenType::BINARY:
        case TokenType::OCTAL:
        case TokenType::STRING:
        case TokenType::STRING_PART:
        case TokenType::INTERP_START:
        case TokenType::CHAR:
        case TokenType::KW_TRUE:
        case TokenType::KW_FALSE:
        case TokenType::KW_NULL:
        case TokenType::KW_UNDEFINED:
        case TokenType::LPAREN:
        case TokenType::LBRACKET:
        case TokenType::LBRACE:
        case TokenType::MINUS:
        case TokenType::NOT:
        case TokenType::BIT_NOT:
        case TokenType::KW_AWAIT:
        case TokenType::AT:
            return true;
        default:
            return false;
    }
}

static bool llstar_current_identifier_is(LLStarParser* parser, const char* name);

static ASTNode* llstar_parse_expression_statement_direct(LLStarParser* parser) {
    ASTExpr* expression = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (!expression) return nullptr;
    if (expression->type == EXPR_CALL && llstar_current_identifier_is(parser, "with")) {
        llstar_consume_impl(parser);
        ASTExpr* data_expr = (ASTExpr*)llstar_parse_expression_impl(parser);
        if (!data_expr) {
            llstar_error_impl(parser, "Expected an expression after workflow 'with'");
            return nullptr;
        }
        ASTCallExpr& call = expression->as.call;
        ASTExpr** arguments = static_cast<ASTExpr**>(arena_alloc(
            parser->arena, sizeof(ASTExpr*) * (call.arg_count + 1)));
        if (!arguments) {
            llstar_error_impl(parser, "Out of memory while recording workflow 'with' data");
            return nullptr;
        }
        if (call.arg_count > 0 && call.arguments != nullptr) {
            memcpy(arguments, call.arguments, sizeof(ASTExpr*) * call.arg_count);
        }
        arguments[call.arg_count] = data_expr;
        call.arguments = arguments;
        call.arg_count++;
        call.workflow_with_expr = data_expr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_expr_stmt_impl(
        parser->arena, expression, ParserTokenLocation::from_legacy(expression->location));
}

static bool llstar_current_identifier_is(LLStarParser* parser, const char* name) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    return current_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
           current_view.lexeme == name;
}

static bool llstar_starts_workflow_input(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "input")) return false;
    return llstar_lookahead_view(parser, 2).is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
           llstar_lookahead_view(parser, 3).is(vj::parser::parser_token_kind(TOKEN_COLON));
}

static ASTNode* llstar_parse_workflow_input_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_input(parser)) return nullptr;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected a name after workflow 'input'");
        return nullptr;
    }
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON),
                              "Expected ':' after workflow input name")) {
        return nullptr;
    }
    ASTTypeExpr* type_expr = llstar_parse_type_expr_direct(parser);
    if (type_expr == nullptr) {
        llstar_error_impl(parser, "Expected a type after workflow input ':'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ParserTokenLocation const decl_loc = keyword_view.location;
    ASTDecl* declaration = ast_var_decl_impl(parser->arena, name_view.lexeme.data(),
                                             name_view.lexeme.size(), nullptr, false, decl_loc);
    if (declaration == nullptr) {
        llstar_error_impl(parser, "Failed to build workflow input declaration");
        return nullptr;
    }
    declaration->as.var.is_workflow_input = true;
    declaration->as.var.type_expr = type_expr;
    if (type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
        type_expr->kind == AST_TYPE_GENERIC_PARAM) {
        declaration->as.var.type_name = type_expr->as.named.name;
        declaration->as.var.type_name_length = type_expr->as.named.length;
    }
    if (llstar_is_nested_inside_block(parser)) {
        return (ASTNode*)ast_decl_stmt_impl(parser->arena, declaration, decl_loc);
    }
    return (ASTNode*)declaration;
}

static bool llstar_starts_workflow_output(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "output")) return false;
    return llstar_lookahead_view(parser, 2).is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
           llstar_lookahead_view(parser, 3).is(vj::parser::parser_token_kind(TOKEN_KW_FROM));
}

static ASTNode* llstar_parse_workflow_output_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_output(parser)) return nullptr;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected a name after workflow 'output'");
        return nullptr;
    }
    llstar_consume_impl(parser);
    ParserTokenView const from_view = llstar_current_token_view(parser);
    if (!from_view.is(vj::parser::parser_token_kind(TOKEN_KW_FROM))) {
        llstar_error_impl(parser, "Expected 'from' after workflow output name");
        return nullptr;
    }
    llstar_consume_impl(parser);
    ASTExpr* value = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (value == nullptr) {
        llstar_error_impl(parser, "Expected an expression after workflow output 'from'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ASTStmt* statement = ast_return_stmt_impl(
        parser->arena, value, keyword_view.location);
    if (statement == nullptr) return nullptr;
    statement->as.return_stmt.is_workflow_output = true;
    statement->as.return_stmt.workflow_output_name = name_view.lexeme.data();
    statement->as.return_stmt.workflow_output_name_length = name_view.lexeme.size();
    return (ASTNode*)statement;
}

static bool llstar_starts_workflow_publish(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "publish")) return false;
    int depth = 0;
    bool saw_value = false;
    for (int offset = 2; offset <= 512; ++offset) {
        ParserTokenView const token_view = llstar_lookahead_view(parser, offset);
        if (!token_view.is_valid() || token_view.is(vj::parser::parser_token_kind(TOKEN_EOF)) ||
            token_view.is(vj::parser::parser_token_kind(TOKEN_SEMICOLON))) {
            return false;
        }
        if (token_view.is(vj::parser::parser_token_kind(TOKEN_LBRACE)) ||
            token_view.is(vj::parser::parser_token_kind(TOKEN_LBRACKET)) ||
            token_view.is(vj::parser::parser_token_kind(TOKEN_LPAREN))) {
            ++depth;
            saw_value = true;
            continue;
        }
        if (token_view.is(vj::parser::parser_token_kind(TOKEN_RBRACE)) ||
            token_view.is(vj::parser::parser_token_kind(TOKEN_RBRACKET)) ||
            token_view.is(vj::parser::parser_token_kind(TOKEN_RPAREN))) {
            if (depth == 0) return false;
            --depth;
            continue;
        }
        if (token_view.is(vj::parser::parser_token_kind(TOKEN_KW_AS)) && depth == 0) {
            return saw_value;
        }
        saw_value = true;
    }
    return false;
}

static ASTNode* llstar_parse_workflow_publish_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_publish(parser)) return nullptr;
    llstar_consume_impl(parser);
    ErrorContext* context = llstar_context(parser);
    bool const old_suppress_as_cast = context && context->suppress_as_cast_in_workflow_publish;
    if (context) context->suppress_as_cast_in_workflow_publish = true;
    ASTExpr* value = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (context) context->suppress_as_cast_in_workflow_publish = old_suppress_as_cast;
    if (value == nullptr) {
        llstar_error_impl(parser, "Expected an expression after workflow 'publish'");
        return nullptr;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_AS),
                              "Expected 'as' and a name after workflow publish value")) {
        return nullptr;
    }
    ParserTokenView const name_view = llstar_current_token_view(parser);
    if (!name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
        llstar_error_impl(parser, "Expected a name after workflow publish 'as'");
        return nullptr;
    }
    llstar_consume_impl(parser);
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ASTStmt* statement = ast_return_stmt_impl(
        parser->arena, value, keyword_view.location);
    if (statement == nullptr) return nullptr;
    statement->as.return_stmt.is_workflow_publish = true;
    statement->as.return_stmt.workflow_publish_name = name_view.lexeme.data();
    statement->as.return_stmt.workflow_publish_name_length = name_view.lexeme.size();
    return (ASTNode*)statement;
}

static bool llstar_starts_workflow_artifact(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "artifact")) return false;
    ParserTokenView const name_view = llstar_lookahead_view(parser, 2);
    ParserTokenView const from_view = llstar_lookahead_view(parser, 3);
    return name_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER)) &&
           from_view.is(vj::parser::parser_token_kind(TOKEN_KW_FROM));
}

static ASTNode* llstar_parse_workflow_artifact_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_artifact(parser)) return nullptr;
    llstar_consume_impl(parser);
    ParserTokenView const name_view = llstar_current_token_view(parser);
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_FROM),
                              "Expected 'from' after workflow artifact name")) {
        return nullptr;
    }
    ASTExpr* value = (ASTExpr*)llstar_parse_expression_impl(parser);
    if (value == nullptr) {
        llstar_error_impl(parser, "Expected an expression after workflow artifact 'from'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ASTStmt* statement = ast_return_stmt_impl(
        parser->arena, value, keyword_view.location);
    if (statement == nullptr) return nullptr;
    statement->as.return_stmt.is_workflow_artifact = true;
    statement->as.return_stmt.workflow_artifact_name = name_view.lexeme.data();
    statement->as.return_stmt.workflow_artifact_name_length = name_view.lexeme.size();
    return (ASTNode*)statement;
}

static bool llstar_starts_workflow_control(LLStarParser* parser) {
    if (parser == nullptr) return false;
    if (llstar_current_identifier_is(parser, "parallel")) {
        return llstar_lookahead_view(parser, 2).is(TOKEN_COLON);
    }
    if (llstar_current_identifier_is(parser, "race")) {
        ParserTokenView const policy_view = llstar_lookahead_view(parser, 2);
        return policy_view.is(TOKEN_IDENTIFIER) && policy_view.lexeme.size() == 12 &&
               memcmp(policy_view.lexeme.data(), "firstSuccess", policy_view.lexeme.size()) == 0 &&
               llstar_lookahead_view(parser, 3).is(TOKEN_COLON);
    }
    if (llstar_current_identifier_is(parser, "join")) {
        ParserTokenView const mode_view = llstar_lookahead_view(parser, 2);
        const bool is_all = mode_view.is(TOKEN_IDENTIFIER) && mode_view.lexeme.size() == 3 &&
               memcmp(mode_view.lexeme.data(), "all", mode_view.lexeme.size()) == 0;
        const bool is_any = mode_view.is(TOKEN_IDENTIFIER) && mode_view.lexeme.size() == 3 &&
               memcmp(mode_view.lexeme.data(), "any", mode_view.lexeme.size()) == 0;
        return (is_all || is_any) && llstar_lookahead_view(parser, 3).is(TOKEN_COLON);
    }
    if (llstar_current_identifier_is(parser, "once")) {
        ParserTokenView const with_view = llstar_lookahead_view(parser, 2);
        ParserTokenView const key_view = llstar_lookahead_view(parser, 3);
        return with_view.is(TOKEN_IDENTIFIER) && with_view.lexeme.size() == 4 &&
               memcmp(with_view.lexeme.data(), "with", with_view.lexeme.size()) == 0 &&
               key_view.is(TOKEN_IDENTIFIER) && key_view.lexeme.size() == 14 &&
               memcmp(key_view.lexeme.data(), "idempotencyKey", key_view.lexeme.size()) == 0;
    }
    if (llstar_current_identifier_is(parser, "retry")) {
        ParserTokenView const keyword_view = llstar_lookahead_view(parser, 2);
        return keyword_view.is(TOKEN_IDENTIFIER) && keyword_view.lexeme.size() == 3 &&
               memcmp(keyword_view.lexeme.data(), "max", keyword_view.lexeme.size()) == 0 &&
               llstar_lookahead_view(parser, 3).is(TOKEN_INTEGER);
    }
    if (llstar_current_identifier_is(parser, "timeout")) {
        ParserTokenView const body_view = llstar_lookahead_view(parser, 4);
        return llstar_lookahead_view(parser, 2).is(TOKEN_INTEGER) &&
               llstar_lookahead_view(parser, 3).is(TOKEN_IDENTIFIER) &&
               body_view.is(TOKEN_IDENTIFIER) && body_view.lexeme.size() == 4 &&
               memcmp(body_view.lexeme.data(), "body", body_view.lexeme.size()) == 0 &&
               llstar_lookahead_view(parser, 5).is(TOKEN_COLON);
    }
    if (llstar_current_identifier_is(parser, "compensate")) {
        return llstar_lookahead_view(parser, 2).is(TOKEN_COLON);
    }
    return false;
}

static bool llstar_starts_workflow_wait(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "wait")) return false;
    return llstar_lookahead_view(parser, 2).is(TOKEN_KW_FOR);
}

static bool llstar_parse_workflow_duration(LLStarParser* parser, const char* control_name,
                                           uint64_t* duration_ms) {
    if (parser == nullptr || duration_ms == nullptr) return false;
    ParserTokenView const duration_view = llstar_current_token_view(parser);
    if (!duration_view.is(TOKEN_INTEGER)) {
        llstar_error_impl(parser, "Expected a positive workflow duration");
        return false;
    }
    char duration_text[64];
    size_t const duration_length = duration_view.lexeme.size() < sizeof(duration_text) - 1
        ? duration_view.lexeme.size() : sizeof(duration_text) - 1;
    memcpy(duration_text, duration_view.lexeme.data(), duration_length);
    duration_text[duration_length] = '\0';
    char* end = nullptr;
    unsigned long long const parsed = strtoull(duration_text, &end, 10);
    if (end == duration_text || *end != '\0' || parsed == 0 || parsed > UINT64_MAX) {
        llstar_error_impl(parser, control_name);
        return false;
    }
    llstar_consume_impl(parser);
    uint64_t multiplier = 0;
    if (llstar_current_identifier_is(parser, "ms")) multiplier = 1;
    if (llstar_current_identifier_is(parser, "s")) multiplier = 1000;
    if (multiplier == 0 || static_cast<uint64_t>(parsed) > UINT64_MAX / multiplier) {
        llstar_error_impl(parser, "Workflow duration requires ms or s without overflow");
        return false;
    }
    *duration_ms = static_cast<uint64_t>(parsed) * multiplier;
    llstar_consume_impl(parser);
    return true;
}

static bool llstar_starts_workflow_delay_timer(LLStarParser* parser) {
    if (parser == nullptr) return false;
    return llstar_current_identifier_is(parser, "delay") ||
           llstar_current_identifier_is(parser, "timer");
}

static ASTNode* llstar_parse_workflow_delay_timer_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_delay_timer(parser)) return nullptr;
    const bool is_timer = llstar_current_identifier_is(parser, "timer");
    llstar_consume_impl(parser);
    uint64_t duration_ms = 0;
    if (!llstar_parse_workflow_duration(parser,
                                        "Workflow duration must be a positive integer literal",
                                        &duration_ms)) return nullptr;
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    ParserTokenLocation const loc = keyword_view.location;
    return is_timer
        ? (ASTNode*)ast_workflow_timer_stmt_impl(parser->arena, duration_ms, loc)
        : (ASTNode*)ast_workflow_delay_stmt_impl(parser->arena, duration_ms, loc);
}

static bool llstar_starts_workflow_await_event(LLStarParser* parser) {
    return parser != nullptr && llstar_current_identifier_is(parser, "awaitEvent");
}

static ASTNode* llstar_parse_workflow_await_event_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_await_event(parser)) return nullptr;
    llstar_consume_impl(parser);
    ASTExpr* selector = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    if (selector == nullptr) {
        llstar_error_impl(parser, "Expected a workflow event selector after 'awaitEvent'");
        return nullptr;
    }
    uint64_t timeout_ms = 0;
    if (llstar_current_identifier_is(parser, "timeout")) {
        llstar_consume_impl(parser);
        if (!llstar_parse_workflow_duration(parser,
                                            "Workflow event timeout must be a positive integer literal",
                                            &timeout_ms)) return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_workflow_await_event_stmt_impl(
        parser->arena, selector, timeout_ms,
        keyword_view.location);
}

static ASTNode* llstar_parse_workflow_wait_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_wait(parser)) return nullptr;
    llstar_consume_impl(parser);
    llstar_consume_impl(parser);
    ASTExpr* target = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    if (target == nullptr) {
        llstar_error_impl(parser, "Expected a workflow wait target after 'wait for'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_workflow_wait_stmt_impl(
        parser->arena, target, keyword_view.location);
}

static bool llstar_starts_workflow_cancel(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "cancel")) return false;
    return llstar_lookahead_view(parser, 2).is(TOKEN_IDENTIFIER);
}

static ASTNode* llstar_parse_workflow_cancel_direct(LLStarParser* parser) {
    ParserTokenView const keyword_view = llstar_current_token_view(parser);
    if (!keyword_view.is_valid() || !llstar_starts_workflow_cancel(parser)) return nullptr;
    llstar_consume_impl(parser);
    ASTExpr* target = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    if (target == nullptr) {
        llstar_error_impl(parser, "Expected a workflow cancellation target after 'cancel'");
        return nullptr;
    }
    llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
    return (ASTNode*)ast_workflow_cancel_stmt_impl(
        parser->arena, target, keyword_view.location);
}

static bool llstar_starts_workflow_choose(LLStarParser* parser) {
    if (parser == nullptr || !llstar_current_identifier_is(parser, "choose")) return false;
    ParserTokenView const second_view = llstar_lookahead_view(parser, 2);
    return (second_view.is(TOKEN_KW_AS) ? llstar_lookahead_view(parser, 4) : second_view)
        .is(TOKEN_COLON);
}

static bool llstar_starts_workflow_fanout(LLStarParser* parser) {
    return llstar_current_identifier_is(parser, "foreach") ||
           llstar_current_identifier_is(parser, "parallelFor") ||
           llstar_current_identifier_is(parser, "map");
}

static bool llstar_starts_workflow_reduce(LLStarParser* parser) {
    return llstar_current_identifier_is(parser, "reduce");
}

static ASTNode* llstar_parse_workflow_reduce_direct(LLStarParser* parser) {
    ParserTokenView const head_view = llstar_current_token_view(parser);
    if (!head_view.is_valid() || !llstar_starts_workflow_reduce(parser)) return nullptr;
    ParserTokenLocation const loc = head_view.location;
    llstar_consume_impl(parser);
    ParserTokenView const collection_view = llstar_current_token_view(parser);
    if (!collection_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
    ASTExpr* collection_expr = ast_identifier_impl(
        parser->arena, collection_view.lexeme.data(), collection_view.lexeme.size(),
        collection_view.location);
    llstar_consume_impl(parser);
    if (!llstar_current_identifier_is(parser, "with")) return nullptr;
    llstar_consume_impl(parser);
    ParserTokenView const reducer_start_view = llstar_current_token_view(parser);
    if (!reducer_start_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
    ParserTokenView reducer_end_view = reducer_start_view;
    llstar_consume_impl(parser);
    while (llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_DOT))) {
        reducer_end_view = llstar_current_token_view(parser);
        if (!reducer_end_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
        llstar_consume_impl(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_AS), "Expected 'as' after reducer binding")) return nullptr;
    ParserTokenView const result_view = llstar_current_token_view(parser);
    if (!result_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
    llstar_consume_impl(parser);
    const size_t reducer_length = static_cast<size_t>(
        (reducer_end_view.lexeme.data() + reducer_end_view.lexeme.size()) -
        reducer_start_view.lexeme.data());
    return (ASTNode*)ast_workflow_reduce_stmt_impl(
        parser->arena, collection_expr, reducer_start_view.lexeme.data(), reducer_length,
        result_view.lexeme.data(), result_view.lexeme.size(), loc);
}

static ASTStmt* llstar_parse_indented_workflow_block(LLStarParser* parser,
                                                      const char* end_message) {
    ParserTokenView const indent_view = llstar_current_token_view(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_INDENT), "Expected an indented workflow block")) {
        return nullptr;
    }
    size_t capacity = 8;
    size_t count = 0;
    ASTStmt** statements = static_cast<ASTStmt**>(arena_alloc(
        parser->arena, capacity * sizeof(ASTStmt*)));
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        llstar_skip_newlines(parser);
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) || llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) break;
        ASTNode* statement = llstar_parse_statement_impl(parser);
        if (!statement || statement == (ASTNode*)1) return nullptr;
        if (count == capacity) {
            capacity *= 2;
            ASTStmt** grown = static_cast<ASTStmt**>(arena_alloc(
                parser->arena, capacity * sizeof(ASTStmt*)));
            memcpy(grown, statements, count * sizeof(ASTStmt*));
            statements = grown;
        }
        statements[count++] = reinterpret_cast<ASTStmt*>(statement);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT), end_message)) return nullptr;
    ASTStmt* block = ast_block_stmt_impl(
        parser->arena, statements, count, indent_view.location);
    if (block != nullptr) {
        ErrorContext const* context = llstar_context(parser);
        ParserTokenView const end_view = llstar_history_token_view(
            parser, context && context->token_history_size > 0
                ? static_cast<int>(context->token_history_size - 1) : -1);
        if (end_view.is_valid()) {
            block->end_location = end_view.location.to_legacy();
            block->end_location.column += end_view.lexeme.size();
            block->end_location.offset += end_view.lexeme.size();
        }
    }
    return block;
}

static ASTNode* llstar_parse_workflow_fanout_direct(LLStarParser* parser) {
    ParserTokenView const head_view = llstar_current_token_view(parser);
    if (!head_view.is_valid() || !llstar_starts_workflow_fanout(parser)) return nullptr;
    const bool parallel_for = llstar_current_identifier_is(parser, "parallelFor");
    const bool is_map = llstar_current_identifier_is(parser, "map");
    ParserTokenLocation const loc = head_view.location;
    llstar_consume_impl(parser);
    ParserTokenView const item_view = llstar_current_token_view(parser);
    if (!item_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
    llstar_consume_impl(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_IN), "Expected 'in' after workflow fan-out item")) return nullptr;
    ASTExpr* collection = nullptr;
    ParserTokenView result_view{};
    if (is_map) {
        ParserTokenView const collection_view = llstar_current_token_view(parser);
        if (!collection_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
        collection = ast_identifier_impl(
            parser->arena, collection_view.lexeme.data(), collection_view.lexeme.size(),
            collection_view.location);
        llstar_consume_impl(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_KW_AS), "Expected 'as' after map collection binding")) return nullptr;
        result_view = llstar_current_token_view(parser);
        if (!result_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) return nullptr;
        llstar_consume_impl(parser);
    } else {
        collection = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
    }
    if (collection == nullptr) return nullptr;
    uint64_t limit_value = parallel_for ? 0 : (is_map ? 0 : 1);
    if (llstar_current_identifier_is(parser, "limit")) {
        llstar_consume_impl(parser);
        ParserTokenView const limit_view = llstar_current_token_view(parser);
        if (!limit_view.is(vj::parser::parser_token_kind(TOKEN_INTEGER))) return nullptr;
        char limit_text[64];
        size_t const limit_length = limit_view.lexeme.size() < sizeof(limit_text) - 1
                                        ? limit_view.lexeme.size() : sizeof(limit_text) - 1;
        memcpy(limit_text, limit_view.lexeme.data(), limit_length);
        limit_text[limit_length] = '\0';
        const long long value = strtoll(limit_text, nullptr, 10);
        if (value <= 0) return nullptr;
        limit_value = static_cast<uint64_t>(value);
        llstar_consume_impl(parser);
    } else if (parallel_for) {
        llstar_error_impl(parser, "parallelFor requires an explicit positive limit");
        return nullptr;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after workflow fan-out limit")) return nullptr;
    llstar_skip_newlines(parser);
    ASTStmt* body = llstar_parse_indented_workflow_block(parser, "Expected end of workflow fan-out body");
    return is_map
        ? (ASTNode*)ast_workflow_map_stmt_impl(
              parser->arena, item_view.lexeme.data(), item_view.lexeme.size(), collection,
              result_view.lexeme.data(), result_view.lexeme.size(), limit_value, body, loc)
        : (ASTNode*)ast_workflow_for_each_stmt_impl(
              parser->arena, item_view.lexeme.data(), item_view.lexeme.size(), collection, limit_value,
              parallel_for, body, loc);
}

static ASTNode* llstar_parse_workflow_choose_direct(LLStarParser* parser) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid() || !llstar_starts_workflow_choose(parser)) return nullptr;
    ParserTokenLocation const loc = current_view.location;
    llstar_consume_impl(parser);
    ParserTokenView result_view{};
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_KW_AS))) {
        llstar_consume_impl(parser);
        result_view = llstar_current_token_view(parser);
        if (!result_view.is(vj::parser::parser_token_kind(TOKEN_IDENTIFIER))) {
            llstar_error_impl(parser, "Expected identifier after 'as' in choose result binding");
            return nullptr;
        }
        llstar_consume_impl(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after choose")) return nullptr;
    llstar_skip_newlines(parser);
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_INDENT), "Expected indented choose arms")) return nullptr;

    size_t capacity = 4;
    size_t count = 0;
    bool saw_else = false;
    ASTWorkflowChoiceArm* arms = static_cast<ASTWorkflowChoiceArm*>(
        arena_alloc(parser->arena, capacity * sizeof(ASTWorkflowChoiceArm)));
    while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) && !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
        llstar_skip_newlines(parser);
        if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) || llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) break;
        bool const is_when = llstar_current_identifier_is(parser, "when");
        ParserTokenView const arm_head_view = llstar_current_token_view(parser);
        bool const is_else = arm_head_view.is(vj::parser::parser_token_kind(TOKEN_KW_ELSE));
        if (!is_when && !is_else) {
            llstar_error_impl(parser, "Expected 'when' or terminal 'else' in choose");
            return nullptr;
        }
        if (is_else && (count == 0 || saw_else)) {
            llstar_error_impl(parser, "choose else requires a preceding when arm");
            return nullptr;
        }
        if (saw_else) {
            llstar_error_impl(parser, "choose else must be the terminal arm");
            return nullptr;
        }
        llstar_consume_impl(parser);
        ASTExpr* condition = nullptr;
        if (is_when) {
            condition = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
            if (condition == nullptr) return nullptr;
        }
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after choose arm")) return nullptr;
        llstar_skip_newlines(parser);
        ASTStmt* body = llstar_parse_indented_workflow_block(parser,
                                                             "Expected end of choose arm");
        if (body == nullptr) return nullptr;
        if (count == capacity) {
            capacity *= 2;
            ASTWorkflowChoiceArm* grown = static_cast<ASTWorkflowChoiceArm*>(
                arena_alloc(parser->arena, capacity * sizeof(ASTWorkflowChoiceArm)));
            memcpy(grown, arms, count * sizeof(ASTWorkflowChoiceArm));
            arms = grown;
        }
        arms[count++] = ASTWorkflowChoiceArm{condition, body, is_else};
        saw_else = saw_else || is_else;
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT), "Expected end of choose arms")) return nullptr;
    ASTStmt* choose = ast_workflow_choose_stmt_impl(parser->arena, arms, count, loc);
    if (choose != nullptr && result_view.is_valid()) {
        choose->as.block.workflow_result_name = result_view.lexeme.data();
        choose->as.block.workflow_result_name_length = result_view.lexeme.size();
    }
    return (ASTNode*)choose;
}

static ASTNode* llstar_parse_workflow_control_direct(LLStarParser* parser) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!current_view.is_valid() || !llstar_starts_workflow_control(parser)) return nullptr;
    bool const is_join = llstar_current_identifier_is(parser, "join");
    bool const is_retry = llstar_current_identifier_is(parser, "retry");
    bool const is_once = llstar_current_identifier_is(parser, "once");
    bool const is_timeout = llstar_current_identifier_is(parser, "timeout");
    bool const is_compensate = llstar_current_identifier_is(parser, "compensate");
    bool const is_race = llstar_current_identifier_is(parser, "race");
    uint64_t max_attempts = 0;
    uint64_t retry_backoff_ms = 0;
    uint32_t retry_backoff_kind = 0;
    ASTExpr* retry_predicate = nullptr;
    ASTExpr* idempotency_key = nullptr;
    uint64_t timeout_ms = 0;
    bool join_any = false;
    ParserTokenLocation const loc = current_view.location;
    llstar_consume_impl(parser);
    if (is_once) {
        if (!llstar_current_identifier_is(parser, "with")) {
            llstar_error_impl(parser, "Expected 'with' after 'once'");
            return nullptr;
        }
        llstar_consume_impl(parser);
        if (!llstar_current_identifier_is(parser, "idempotencyKey")) {
            llstar_error_impl(parser, "Expected 'idempotencyKey' after 'once with'");
            return nullptr;
        }
        llstar_consume_impl(parser);
        ParserTokenView const key_view = llstar_current_token_view(parser);
        if (!key_view.is(vj::parser::parser_token_kind(TOKEN_STRING))) {
            llstar_error_impl(parser, "Idempotency key must be a string literal");
            return nullptr;
        }
        llstar_consume_impl(parser);
        idempotency_key = reinterpret_cast<ASTExpr*>(action_build_literal(parser, nullptr, 0));
        if (idempotency_key == nullptr || idempotency_key->type != EXPR_STRING) {
            llstar_error_impl(parser, "Unable to construct idempotency key literal");
            return nullptr;
        }
    } else if (is_race) {
        if (!llstar_current_identifier_is(parser, "firstSuccess")) {
            llstar_error_impl(parser, "Only 'race firstSuccess' is implemented in the current workflow grammar");
            return nullptr;
        }
        llstar_consume_impl(parser);
    } else if (is_join) {
        if (!llstar_current_identifier_is(parser, "all") &&
            !llstar_current_identifier_is(parser, "any")) {
            llstar_error_impl(parser, "Expected 'all' or 'any' after 'join'");
            return nullptr;
        }
        join_any = llstar_current_identifier_is(parser, "any");
        llstar_consume_impl(parser);
    } else if (is_retry) {
        if (!llstar_current_identifier_is(parser, "max")) {
            llstar_error_impl(parser, "Expected 'max' after 'retry'");
            return nullptr;
        }
        llstar_consume_impl(parser);
        ParserTokenView const attempts_view = llstar_current_token_view(parser);
        if (!attempts_view.is(vj::parser::parser_token_kind(TOKEN_INTEGER))) {
            llstar_error_impl(parser, "Expected a positive retry attempt count");
            return nullptr;
        }
        char attempts_text[64];
        size_t const attempts_length = attempts_view.lexeme.size() < sizeof(attempts_text) - 1
                                           ? attempts_view.lexeme.size() : sizeof(attempts_text) - 1;
        memcpy(attempts_text, attempts_view.lexeme.data(), attempts_length);
        attempts_text[attempts_length] = '\0';
        const long long parsed_attempts = strtoll(attempts_text, nullptr, 10);
        if (parsed_attempts <= 0) {
            llstar_error_impl(parser, "Retry attempt count must be positive");
            return nullptr;
        }
        max_attempts = static_cast<uint64_t>(parsed_attempts);
        llstar_consume_impl(parser);
        if (llstar_current_identifier_is(parser, "backoff")) {
            llstar_consume_impl(parser);
            const bool fixed_backoff = llstar_current_identifier_is(parser, "fixed");
            const bool exponential_backoff = llstar_current_identifier_is(parser, "exponential");
            if (!fixed_backoff && !exponential_backoff) {
                llstar_error_impl(parser, "Retry backoff must be fixed or exponential");
                return nullptr;
            }
            retry_backoff_kind = exponential_backoff ? 2u : 1u;
            llstar_consume_impl(parser);
            if (exponential_backoff && llstar_current_identifier_is(parser, "jitter")) {
                retry_backoff_kind = 3u;
                llstar_consume_impl(parser);
            }
            ParserTokenView const backoff_view = llstar_current_token_view(parser);
            if (!backoff_view.is(vj::parser::parser_token_kind(TOKEN_INTEGER))) {
                llstar_error_impl(parser, "Expected a positive fixed retry backoff duration");
                return nullptr;
            }
            char backoff_text[64];
            size_t const backoff_length = backoff_view.lexeme.size() < sizeof(backoff_text) - 1
                ? backoff_view.lexeme.size() : sizeof(backoff_text) - 1;
            memcpy(backoff_text, backoff_view.lexeme.data(), backoff_length);
            backoff_text[backoff_length] = '\0';
            const long long parsed_backoff = strtoll(backoff_text, nullptr, 10);
            if (parsed_backoff <= 0) {
                llstar_error_impl(parser, "Retry backoff duration must be positive");
                return nullptr;
            }
            llstar_consume_impl(parser);
            uint64_t multiplier = 0;
            if (llstar_current_identifier_is(parser, "ms")) multiplier = 1;
            if (llstar_current_identifier_is(parser, "s")) multiplier = 1000;
            if (multiplier == 0 || static_cast<uint64_t>(parsed_backoff) > UINT64_MAX / multiplier) {
                llstar_error_impl(parser, "Retry backoff duration requires ms or s without overflow");
                return nullptr;
            }
            retry_backoff_ms = static_cast<uint64_t>(parsed_backoff) * multiplier;
            llstar_consume_impl(parser);
        }
        if (llstar_current_identifier_is(parser, "when")) {
            llstar_consume_impl(parser);
            retry_predicate = llstar_parse_expression_precedence(parser, PREC_ASSIGNMENT);
            if (retry_predicate == nullptr) {
                llstar_error_impl(parser, "Expected retry predicate after 'when'");
                return nullptr;
            }
        }
    } else if (is_timeout) {
        ParserTokenView const duration_view = llstar_current_token_view(parser);
        if (!duration_view.is(vj::parser::parser_token_kind(TOKEN_INTEGER))) {
            llstar_error_impl(parser, "Expected a positive timeout duration");
            return nullptr;
        }
        char duration_text[64];
        size_t const duration_length = duration_view.lexeme.size() < sizeof(duration_text) - 1
            ? duration_view.lexeme.size() : sizeof(duration_text) - 1;
        memcpy(duration_text, duration_view.lexeme.data(), duration_length);
        duration_text[duration_length] = '\0';
        const long long parsed_duration = strtoll(duration_text, nullptr, 10);
        if (parsed_duration <= 0) {
            llstar_error_impl(parser, "Timeout duration must be positive");
            return nullptr;
        }
        llstar_consume_impl(parser);
        uint64_t multiplier = 0;
        if (llstar_current_identifier_is(parser, "ms")) multiplier = 1;
        if (llstar_current_identifier_is(parser, "s")) multiplier = 1000;
        if (multiplier == 0 || static_cast<uint64_t>(parsed_duration) > UINT64_MAX / multiplier) {
            llstar_error_impl(parser, "Timeout duration requires ms or s without overflow");
            return nullptr;
        }
        timeout_ms = static_cast<uint64_t>(parsed_duration) * multiplier;
        llstar_consume_impl(parser);
        if (!llstar_current_identifier_is(parser, "body")) {
            llstar_error_impl(parser, "Expected 'body' after timeout duration");
            return nullptr;
        }
        llstar_consume_impl(parser);
    }
    if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON),
                              "Expected ':' after workflow control")) {
        return nullptr;
    }
    llstar_skip_newlines(parser);
    if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_INDENT))) {
        ParserTokenView const indent_view = llstar_current_token_view(parser);
        llstar_consume_impl(parser);
        size_t capacity = 8;
        size_t count = 0;
        ASTStmt** statements = static_cast<ASTStmt**>(arena_alloc(
            parser->arena, capacity * sizeof(ASTStmt*)));
        while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) &&
               !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
            llstar_skip_newlines(parser);
            if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) ||
                llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) break;
            ASTNode* statement = llstar_parse_statement_impl(parser);
            if (!statement || statement == (ASTNode*)1) return nullptr;
            if (count == capacity) {
                capacity *= 2;
                ASTStmt** grown = static_cast<ASTStmt**>(arena_alloc(
                    parser->arena, capacity * sizeof(ASTStmt*)));
                memcpy(grown, statements, count * sizeof(ASTStmt*));
                statements = grown;
            }
            statements[count++] = reinterpret_cast<ASTStmt*>(statement);
        }
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT),
                                  "Expected end of indented workflow block")) {
            return nullptr;
        }
        ASTStmt* body = ast_block_stmt_impl(
            parser->arena, statements, count,
            indent_view.location);
        if (!body) return nullptr;
        if (is_join) {
            return (ASTNode*)ast_workflow_join_stmt_impl(
                parser->arena, join_any ? ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY : ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL,
                body, loc);
        }
        if (is_retry) {
            ASTStmt* retry = ast_workflow_retry_stmt_impl(parser->arena, max_attempts, body, loc);
            if (retry != nullptr) {
                retry->as.block.workflow_retry_backoff_ms = retry_backoff_ms;
                retry->as.block.workflow_retry_backoff_kind = retry_backoff_kind;
                retry->as.block.workflow_retry_predicate = retry_predicate;
            }
            return (ASTNode*)retry;
        }
        if (is_once) {
            ASTStmt* once = ast_workflow_control_stmt_impl(
                parser->arena, AST_WORKFLOW_CONTROL_ONCE, body, loc);
            if (once != nullptr) once->as.block.workflow_idempotency_key = idempotency_key;
            return (ASTNode*)once;
        }
        if (is_timeout) {
            if (!llstar_current_identifier_is(parser, "onTimeout")) {
                llstar_error_impl(parser, "Expected 'onTimeout' after timeout body");
                return nullptr;
            }
            llstar_consume_impl(parser);
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after onTimeout")) return nullptr;
            llstar_skip_newlines(parser);
            if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_INDENT))) {
                llstar_error_impl(parser, "Expected an indented timeout handler block");
                return nullptr;
            }
            ParserTokenView const handler_indent_view = llstar_current_token_view(parser);
            llstar_consume_impl(parser);
            size_t handler_capacity = 8;
            size_t handler_count = 0;
            ASTStmt** handler_statements = static_cast<ASTStmt**>(arena_alloc(
                parser->arena, handler_capacity * sizeof(ASTStmt*)));
            while (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) &&
                   !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) {
                llstar_skip_newlines(parser);
                if (llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT)) ||
                    llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_EOF))) break;
                ASTNode* handler_statement = llstar_parse_statement_impl(parser);
                if (!handler_statement || handler_statement == (ASTNode*)1) return nullptr;
                if (handler_count == handler_capacity) {
                    handler_capacity *= 2;
                    ASTStmt** grown = static_cast<ASTStmt**>(arena_alloc(
                        parser->arena, handler_capacity * sizeof(ASTStmt*)));
                    memcpy(grown, handler_statements, handler_count * sizeof(ASTStmt*));
                    handler_statements = grown;
                }
                handler_statements[handler_count++] = reinterpret_cast<ASTStmt*>(handler_statement);
            }
            if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_DEDENT),
                                      "Expected end of indented timeout handler block")) return nullptr;
            ASTStmt* handler = ast_block_stmt_impl(
                parser->arena, handler_statements, handler_count,
                handler_indent_view.location);
            return handler ? (ASTNode*)ast_workflow_timeout_stmt_impl(
                                 parser->arena, timeout_ms, body, handler, loc)
                           : nullptr;
        }
        if (is_compensate) {
            return (ASTNode*)ast_workflow_compensate_stmt_impl(parser->arena, body, loc);
        }
        if (is_race) {
            return (ASTNode*)ast_workflow_control_stmt_impl(
                parser->arena, AST_WORKFLOW_CONTROL_RACE, body, loc);
        }
        return (ASTNode*)ast_workflow_control_stmt_impl(
            parser->arena, AST_WORKFLOW_CONTROL_PARALLEL, body, loc);
    }
    if (!llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) {
        llstar_error_impl(parser, "Expected '{' after workflow control");
        return nullptr;
    }
    if (is_race) {
        llstar_error_impl(parser, "race firstSuccess requires an indented branch block");
        return nullptr;
    }
    ASTNode* body = llstar_parse_block_direct(parser);
    if (!body) return nullptr;
    if (is_join) {
        return (ASTNode*)ast_workflow_join_stmt_impl(
        parser->arena, join_any ? ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY : ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL,
            (ASTStmt*)body, loc);
    }
    if (is_retry) {
        ASTStmt* retry = ast_workflow_retry_stmt_impl(parser->arena, max_attempts,
                                                      (ASTStmt*)body, loc);
        if (retry != nullptr) {
            retry->as.block.workflow_retry_backoff_ms = retry_backoff_ms;
            retry->as.block.workflow_retry_backoff_kind = retry_backoff_kind;
            retry->as.block.workflow_retry_predicate = retry_predicate;
        }
        return (ASTNode*)retry;
    }
    if (is_once) {
        ASTStmt* once = ast_workflow_control_stmt_impl(
            parser->arena, AST_WORKFLOW_CONTROL_ONCE, (ASTStmt*)body, loc);
        if (once != nullptr) once->as.block.workflow_idempotency_key = idempotency_key;
        return (ASTNode*)once;
    }
    if (is_timeout) {
        if (!llstar_current_identifier_is(parser, "onTimeout")) {
            llstar_error_impl(parser, "Expected 'onTimeout' after timeout body");
            return nullptr;
        }
        llstar_consume_impl(parser);
        if (!llstar_consume_token(parser, vj::parser::parser_token_kind(TOKEN_COLON), "Expected ':' after onTimeout") ||
            !llstar_check_token(parser, vj::parser::parser_token_kind(TOKEN_LBRACE))) return nullptr;
        ASTNode* handler = llstar_parse_block_direct(parser);
        return handler ? (ASTNode*)ast_workflow_timeout_stmt_impl(
                             parser->arena, timeout_ms, (ASTStmt*)body, (ASTStmt*)handler, loc)
                       : nullptr;
    }
    if (is_compensate) {
        return (ASTNode*)ast_workflow_compensate_stmt_impl(parser->arena, (ASTStmt*)body, loc);
    }
    return (ASTNode*)ast_workflow_control_stmt_impl(
        parser->arena, AST_WORKFLOW_CONTROL_PARALLEL, (ASTStmt*)body, loc);
}

static ASTNode* llstar_parse_visible_statement_direct(LLStarParser* parser) {
    VisibilityInfo visibility;
    if (!llstar_parse_visibility_prefix(parser, &visibility)) return nullptr;
    ParserTokenView const declaration_view = llstar_current_token_view(parser);
    if (llstar_is_nested_inside_block(parser)) {
        llstar_error_impl(parser, "Visibility modifiers are not allowed on local declarations");
        return nullptr;
    }
    if (declaration_view.is(TOKEN_KW_USE)) {
        return llstar_parse_use_decl_direct(parser);
    }
    if (!declaration_view.is(TOKEN_KW_MOD) && !declaration_view.is(TOKEN_KW_LET) &&
        !declaration_view.is(TOKEN_KW_MUT) && !declaration_view.is(TOKEN_KW_CONST) &&
        !declaration_view.is(TOKEN_KW_FUNC) && !declaration_view.is(TOKEN_KW_FN) &&
        !declaration_view.is(TOKEN_KW_ASYNC) && !declaration_view.is(TOKEN_KW_STRUCT) &&
        !declaration_view.is(TOKEN_KW_ACTIVITY) && !declaration_view.is(TOKEN_KW_ENUM) &&
        !declaration_view.is(TOKEN_KW_INTERFACE) && !declaration_view.is(TOKEN_KW_TYPE)) {
        llstar_error_impl(parser,
                     "Visibility modifiers are only allowed on module bindings, functions, "
                     "types, interfaces, and modules");
        return nullptr;
    }
    ASTNode* parsed = llstar_parse_declaration_impl(parser);
    if (!parsed || parsed == (ASTNode*)1) {
        llstar_error_impl(parser, "Expected declaration after visibility modifier");
        return nullptr;
    }
    ((ASTDecl*)parsed)->visibility = visibility;
    return parsed;
}

static ASTNode* llstar_parse_statement_rule_direct(LLStarParser* parser) {
    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (current_view.is_valid() && llstar_starts_workflow_output(parser)) {
        return llstar_parse_workflow_output_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_publish(parser)) {
        return llstar_parse_workflow_publish_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_artifact(parser)) {
        return llstar_parse_workflow_artifact_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_input(parser)) {
        return llstar_parse_workflow_input_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_reduce(parser)) {
        return llstar_parse_workflow_reduce_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_wait(parser)) {
        return llstar_parse_workflow_wait_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_delay_timer(parser)) {
        return llstar_parse_workflow_delay_timer_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_await_event(parser)) {
        return llstar_parse_workflow_await_event_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_cancel(parser)) {
        return llstar_parse_workflow_cancel_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_fanout(parser)) {
        return llstar_parse_workflow_fanout_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_choose(parser)) {
        return llstar_parse_workflow_choose_direct(parser);
    }
    if (current_view.is_valid() && llstar_starts_workflow_control(parser)) {
        return llstar_parse_workflow_control_direct(parser);
    }
    if (current_view.is(TOKEN_SEMICOLON)) return llstar_parse_empty_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_COMPTIME)) return llstar_parse_comptime_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_MOD)) return llstar_parse_module_decl_direct(parser);
    if (current_view.is(TOKEN_KW_MACRO)) return llstar_parse_macro_decl_direct(parser);
    if (current_view.is(TOKEN_KW_USE)) return llstar_parse_use_decl_direct(parser);
    if (current_view.is(TOKEN_KW_ACTIVITY)) return llstar_parse_activity_decl_direct(parser);
    if (current_view.is(TOKEN_KW_IMPORT)) return llstar_parse_import_decl_direct(parser);
    if (current_view.is(TOKEN_KW_EXPORT)) return llstar_parse_export_decl_direct(parser);
    if (current_view.is(TOKEN_KW_IF)) return llstar_parse_if_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_WHILE)) return llstar_parse_while_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_TRY)) return llstar_parse_try_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_THROW)) return llstar_parse_throw_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_DEFER)) return llstar_parse_defer_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_FOR)) {
        return vj::parser::llstar_rule_parse_for_stmt_impl(parser);
    }
    if (current_view.is(TOKEN_LBRACE)) {
        if (llstar_group_starts_destructuring_assignment(parser, vj::parser::parser_token_kind(TOKEN_LBRACE), vj::parser::parser_token_kind(TOKEN_RBRACE))) {
            ASTExpr* expression = (ASTExpr*)llstar_parse_expression_impl(parser);
            if (!expression) return nullptr;
            llstar_match_impl(parser, vj::parser::parser_token_kind(TOKEN_SEMICOLON));
            return (ASTNode*)ast_expr_stmt_impl(
                parser->arena, expression,
                ParserTokenLocation::from_legacy(expression->location));
        }
        return llstar_parse_block_direct(parser);
    }
    if (current_view.is(TOKEN_KW_MATCH)) {
        ASTExpr* match = llstar_parse_match_expr_direct(parser);
        return match ? (ASTNode*)ast_expr_stmt_impl(
                           parser->arena, match,
                           ParserTokenLocation::from_legacy(match->location))
                     : nullptr;
    }
    if (current_view.is(TOKEN_KW_RETURN)) return llstar_parse_return_stmt_direct(parser);
    if (current_view.is(TOKEN_KW_BREAK)) {
        return llstar_parse_simple_control_stmt_direct(parser, vj::parser::parser_token_kind(TOKEN_KW_BREAK), "Expected 'break'");
    }
    if (current_view.is(TOKEN_KW_CONTINUE)) {
        return llstar_parse_simple_control_stmt_direct(parser, vj::parser::parser_token_kind(TOKEN_KW_CONTINUE), "Expected 'continue'");
    }
    if (current_view.is(TOKEN_KW_LET) || current_view.is(TOKEN_KW_MUT) ||
        current_view.is(TOKEN_KW_CONST)) {
        return llstar_parse_local_binding_direct(parser, current_view);
    }
    if (current_view.is(TOKEN_KW_FUNC) || current_view.is(TOKEN_KW_FN) ||
        current_view.is(TOKEN_KW_ASYNC)) return llstar_parse_func_decl_direct(parser);
    ASTNode* (*parse_type_declaration)(LLStarParser*) = nullptr;
    if (current_view.is(TOKEN_KW_ENUM)) parse_type_declaration = llstar_parse_enum_decl_direct;
    if (current_view.is(TOKEN_KW_STRUCT)) parse_type_declaration = llstar_parse_struct_decl_direct;
    if (current_view.is(TOKEN_KW_INTERFACE)) parse_type_declaration = llstar_parse_interface_decl_direct;
    if (current_view.is(TOKEN_KW_IMPL)) parse_type_declaration = llstar_parse_impl_decl_direct;
    if (current_view.is(TOKEN_KW_TYPE)) {
        parse_type_declaration = [](LLStarParser* owner) {
            return llstar_parse_rule_impl(owner, RULE_TYPE_ALIAS);
        };
    }
    if (parse_type_declaration) {
        ASTNode* declaration = parse_type_declaration(parser);
        if (!declaration || declaration == (ASTNode*)1 || !llstar_is_nested_inside_block(parser)) {
            return declaration;
        }
        return (ASTNode*)ast_decl_stmt_impl(
            parser->arena, (ASTDecl*)declaration, current_view.location);
    }

    if (current_view.is_valid() && llstar_starts_expression_statement(current_view.type)) {
        return llstar_parse_expression_statement_direct(parser);
    }

    if (!current_view.is(TOKEN_KW_PUB)) return nullptr;

    return llstar_parse_visible_statement_direct(parser);
}

static ASTNode* llstar_parse_direct_rule(LLStarParser* parser, GrammarRule* rule,
                                         bool* handled) {
    *handled = true;
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_MATCH_STMT) {
        ASTExpr* match = llstar_parse_match_expr_direct(parser);
        return match ? (ASTNode*)ast_expr_stmt_impl(
                           parser->arena, match,
                           ParserTokenLocation::from_legacy(match->location))
                     : nullptr;
    }
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_EXPR) return llstar_parse_expression_impl(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_BLOCK) return llstar_parse_block_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_PRIMARY) return llstar_parse_primary_rule_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_FUNC_DECL) return llstar_parse_func_decl_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_MODULE_DECL) return llstar_parse_module_decl_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_COMPTIME_STMT) return llstar_parse_comptime_stmt_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_THROW_STMT) return llstar_parse_throw_stmt_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_EMPTY_STMT) return llstar_parse_empty_stmt_direct(parser);
    if (vj::parser::grammar_rule_id_impl(rule) == RULE_STATEMENT) return llstar_parse_statement_rule_direct(parser);
    *handled = false;
    return nullptr;
}

namespace vj::parser {

ASTNode* llstar_parse_with_rule_impl(LLStarParser* parser, GrammarRule* rule) {
    if (!parser || !rule) {
        return nullptr;
    }

    if (vj::parser::grammar_rule_direct_action_impl(rule)) {
        return vj::parser::grammar_rule_direct_action_impl(rule)(parser);
    }

    bool handled = false;
    ASTNode* direct_result = llstar_parse_direct_rule(parser, rule, &handled);
    if (handled) return direct_result;

    ParseStateView state(parser->state);
    ErrorContext* errors = llstar_context(parser);

    // Track rule invocations (Phase 6.2)
    PARSER_STAT_INC(errors->rule_invocations);
    if (!llstar_push_rule(parser, vj::parser::grammar_rule_id_impl(rule))) {
        llstar_error_impl(parser, "Out of memory while tracking parser rule stack");
        return nullptr;
    }

    // Check memoization first
    size_t const start_pos = token_stream_position(state.stream());
    ASTNode* cached_result = nullptr;
    if (state.memoization_enabled()) {
        if (llstar_memo_lookup_impl(parser, vj::parser::grammar_rule_id_impl(rule), start_pos, &cached_result)) {
            // Track memoization hit (Phase 6.2)
            PARSER_STAT_INC(errors->memoization_hits);
            if (llstar_trace_enabled(parser)) {
                printf("[MEMO HIT] Rule %s at position %zu\n", vj::parser::grammar_rule_name_impl(rule), start_pos);
            }
            return cached_result;
        }  // Track memoization miss (Phase 6.2)
        PARSER_STAT_INC(errors->memoization_misses);
    }

    // Trace if enabled
    if (llstar_trace_enabled(parser)) {
        printf("[PARSE%s] Entering rule %s at position %zu\n",
               llstar_is_speculating(parser) ? " (SPEC)" : "", vj::parser::grammar_rule_name_impl(rule), start_pos);
    }

    // Mark position for prediction (prediction should not consume input)
    int const predict_marker = token_stream_mark(state.stream());
    if (predict_marker < 0) {
        llstar_error_impl(parser, "Failed to mark token stream for prediction");
        llstar_pop_rule(parser);
        return nullptr;
    }

    // Predict which alternative to use (in speculation mode)
    bool const was_speculating = llstar_is_speculating(parser);
    ErrorContext* context = errors;
    bool const saved_var_decl_saw_mut = context && context->var_decl_saw_mut;
    ASTTypeExpr* saved_var_decl_type_expr = context ? context->var_decl_type_expr : nullptr;
    bool const saved_var_decl_has_type_annotation = context && context->var_decl_has_type_annotation;
    bool const saved_var_decl_has_initializer = context && context->var_decl_has_initializer;
    llstar_set_speculating(parser, true);
    int const alt_index = llstar_predict_alternative_impl(parser, rule);
    llstar_set_speculating(parser, was_speculating);
    if (context) {
        context->var_decl_saw_mut = saved_var_decl_saw_mut;
        context->var_decl_type_expr = saved_var_decl_type_expr;
        context->var_decl_has_type_annotation = saved_var_decl_has_type_annotation;
        context->var_decl_has_initializer = saved_var_decl_has_initializer;
    }

    // Rewind to start position (prediction shouldn't consume)
    token_stream_rewind(state.stream(), predict_marker);
    token_stream_release(state.stream(), predict_marker);

    if (alt_index < 0) {
        // Failed to predict alternative
        // Note: Don't report error here - this might be expected (e.g., in star/optional)
        // The caller will handle the nullptr return appropriately
        llstar_pop_rule(parser);
        return nullptr;
    }

    if (alt_index >= grammar_rule_alternative_count_impl(rule)) {
        llstar_error_impl(parser, "Invalid alternative index");
        llstar_pop_rule(parser);
        return nullptr;
    }

    // Parse the selected alternative
    Alternative* alt = grammar_rule_alternatives_impl(rule)[alt_index];
    if (!llstar_is_speculating(parser) &&
        (vj::parser::grammar_rule_id_impl(rule) == RULE_VAR_DECL || vj::parser::grammar_rule_id_impl(rule) == RULE_VAR_DECL_NO_SEMI ||
         vj::parser::grammar_rule_id_impl(rule) == RULE_CONST_DECL)) {
        if (context) {
            context->var_decl_saw_mut = false;
            context->var_decl_type_expr = nullptr;
            context->var_decl_has_type_annotation = false;
            context->var_decl_has_initializer = false;
        }
    }
    ASTNode* result = llstar_parse_alternative_impl(parser, alt);

    // Memoize the result
    if (state.memoization_enabled() && result) {
        size_t const end_pos = token_stream_position(state.stream());
        llstar_memo_store_impl(parser, vj::parser::grammar_rule_id_impl(rule), start_pos, end_pos, result);
    }

    // Trace exit
    if (llstar_trace_enabled(parser)) {
        printf("[PARSE%s] Exiting rule %s, result=%p\n",
               llstar_is_speculating(parser) ? " (SPEC)" : "", vj::parser::grammar_rule_name_impl(rule), (void*)result);
    }

    llstar_pop_rule(parser);

    return result;
}

ASTNode* llstar_parse_alternative_impl(LLStarParser* parser, Alternative* alt) {
    if (!parser || !alt) {
        return nullptr;
    }

    // Collect children from parsing each element
    ASTNode** children = nullptr;
    int child_count = 0;

    for (int i = 0; i < alternative_element_count_impl(alt); i++) {
        if (llstar_trace_enabled(parser) && i == 0) {
            printf("[ALT] Parsing element 0, type=%d\n",
                   static_cast<int>(vj::parser::element_type_impl(alternative_elements_impl(alt)[i])));
        }
        if (!llstar_parse_element_impl(parser, alternative_elements_impl(alt)[i], &children, &child_count)) {
            // Parse failed
            if (llstar_trace_enabled(parser)) {
                printf("[ALT] Element %d of %d (type=%d) failed in speculation mode\n",
                       i, alternative_element_count_impl(alt), static_cast<int>(vj::parser::element_type_impl(alternative_elements_impl(alt)[i])));
            }
            return nullptr;
        }
    }

    // Execute the action function to build AST
    if (vj::parser::alternative_action_impl(alt)) {
        ASTNode* result = vj::parser::alternative_action_impl(alt)(parser, children, child_count);
        if (llstar_trace_enabled(parser) && result == nullptr) {
            printf("[ALT] Action returned nullptr (%d children)\n", child_count);
        }
        return result;
    }

    // No action - for empty alternatives or rules without actions
    // Return a non-nullptr sentinel to indicate success
    // (Empty alternatives should succeed, not fail)
    if (child_count > 0) {
        return children[0];
    }

    // Empty alternative with no action - return sentinel for success
    // Use (ASTNode*)1 as a non-nullptr marker that won't be dereferenced
    return (ASTNode*)1;
}

static bool llstar_element_starts_with_token(const RuleElement* element,
                                              vj::parser::ParserTokenKind token_type);

static bool llstar_parse_token_element(LLStarParser* parser, RuleElement* element) {
    vj::parser::ParserTokenKind const token_type = element_token_type_impl(element);
    if (llstar_token_allows_leading_newline(token_type)) {
        llstar_skip_newlines(parser);
    }
    bool const matched = element_token_text_impl(element)
                             ? llstar_match_text_impl(parser, token_type, element_token_text_impl(element))
                             : llstar_match_impl(parser, token_type);
    if (!matched) {
        if (!element_token_text_impl(element) && llstar_trace_enabled(parser) && !llstar_is_speculating(parser)) {
            printf("[ELEMENT] Token match failed for type %d\n", static_cast<int>(token_type));
        }
        return false;
    }

    if (llstar_rule_stack_size_impl(parser) > 0) {
        int const rule_id = llstar_rule_stack_at_impl(parser, llstar_rule_stack_size_impl(parser) - 1);
        if (rule_id == RULE_VAR_DECL || rule_id == RULE_VAR_DECL_NO_SEMI ||
            rule_id == RULE_CONST_DECL) {
            ErrorContext* context = llstar_context(parser);
            if (context && token_type == vj::parser::parser_token_kind(TOKEN_KW_MUT)) context->var_decl_saw_mut = true;
            if (context && token_type == vj::parser::parser_token_kind(TOKEN_COLON)) context->var_decl_has_type_annotation = true;
            if (context && token_type == vj::parser::parser_token_kind(TOKEN_ASSIGN)) context->var_decl_has_initializer = true;
        }
    }
    return true;
}

bool llstar_parse_element_impl(LLStarParser* parser, RuleElement* element,
                          ASTNode*** children, int* child_count) {
    if (!parser || !element) {
        return false;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return false;

    switch (vj::parser::element_type_impl(element)) {
        case ElementType::TOKEN: {
            return llstar_parse_token_element(parser, element);
        }

        case ElementType::RULE_REF: {
            // Parse a referenced rule
            GrammarRule* rule = grammar_get_rule(parser->grammar, element_rule_id_impl(element));
            if (!rule) {
                return false;
            }

            ASTNode* child = llstar_parse_with_rule_impl(parser, rule);

            if (!child) {
                if (llstar_trace_enabled(parser) && !llstar_is_speculating(parser)) {
                    printf("[ELEMENT] Rule '%s' returned nullptr\n", vj::parser::grammar_rule_name_impl(rule));
                }
                return false;
            }

            // Add to children array (including sentinel values)
            return llstar_append_child(parser, children, child_count, child);
        }

        case ElementType::OPTIONAL: {
            // Try to parse, but don't fail if it doesn't match
            int const marker = token_stream_mark(state.stream());
            if (marker < 0) {
                return false;
            }
            int const child_marker = *child_count;
            ParserTokenView const before_view =
                ParserTokenView::from(token_stream_current(state.stream()));
            if (!llstar_parse_element_impl(parser, element_sub_element_impl(element), children, child_count)) {
                bool const committed =
                    before_view.is_valid() &&
                    llstar_element_starts_with_token(element_sub_element_impl(element),
                                                     before_view.type);
                *child_count = child_marker;
                token_stream_rewind(state.stream(), marker);
                token_stream_release(state.stream(), marker);
                return !committed;
            }
            token_stream_release(state.stream(), marker);
            return true;  // Optional always succeeds
        }

        case ElementType::STAR: {
            // Parse zero or more times
            while (true) {
                int const marker = token_stream_mark(state.stream());
                if (marker < 0) {
                    return false;
                }
                if (!llstar_parse_element_impl(parser, element_sub_element_impl(element), children, child_count)) {
                    // No more matches
                    token_stream_rewind(state.stream(), marker);
                    token_stream_release(state.stream(), marker);
                    break;
                }
                token_stream_release(state.stream(), marker);
            }
            return true;  // Star always succeeds
        }

        case ElementType::PLUS: {
            // Parse one or more times
            if (!llstar_parse_element_impl(parser, element_sub_element_impl(element), children, child_count)) {
                return false;  // Must match at least once
            }

            // Now parse zero or more additional times
            while (true) {
                int const marker = token_stream_mark(state.stream());
                if (marker < 0) {
                    return false;
                }
                if (!llstar_parse_element_impl(parser, element_sub_element_impl(element), children, child_count)) {
                    token_stream_rewind(state.stream(), marker);
                    token_stream_release(state.stream(), marker);
                    break;
                }
                token_stream_release(state.stream(), marker);
            }
            return true;
        }

        case ElementType::SEQUENCE: {
            // Parse all sub-elements in order
            for (int i = 0; i < element_sub_count_impl(element); i++) {
                if (!llstar_parse_element_impl(parser, element_sub_elements_impl(element)[i], children, child_count)) {
                    return false;
                }
            }
            return true;
        }

        case ElementType::CHOICE: {
            // Try each alternative until one succeeds
            for (int i = 0; i < element_sub_count_impl(element); i++) {
                int const marker = token_stream_mark(state.stream());
                if (marker < 0) {
                    return false;
                }
                if (llstar_parse_element_impl(parser, element_sub_elements_impl(element)[i], children, child_count)) {
                    token_stream_release(state.stream(), marker);
                    return true;
                }
                token_stream_rewind(state.stream(), marker);
                token_stream_release(state.stream(), marker);
            }
            return false;  // None matched
        }

        default:
            return false;
    }
}

// ============================================================================
// Prediction & Decision Making
// ============================================================================

int llstar_predict_alternative_impl(LLStarParser* parser, GrammarRule* rule) {
    if (!parser || !rule || grammar_rule_alternative_count_impl(rule) == 0) {
        return -1;
    }

    // Single alternative - no choice needed
    if (grammar_rule_alternative_count_impl(rule) == 1) {
        return 0;
    }

    // Phase 6.3: Try DFA-based prediction first (hot-path optimization)
    // If successful, eliminates all backtracking for deterministic choices
    DecisionState decision = {};
    if (!vj::parser::decision_state_init_impl(
            &decision, vj::parser::grammar_rule_id_impl(rule),
            grammar_rule_alternative_count_impl(rule),
            vj::parser::grammar_rule_id_impl(rule))) {
        return -1;
    }

            PARSER_STAT_INC(llstar_context(parser)->dfa_predictions);  // Track DFA attempt (no-op if stats disabled)
    int const predicted_alt = llstar_adaptive_predict_impl(parser, &decision);
    vj::parser::decision_state_destroy_impl(&decision);
    if (predicted_alt >= 0 && predicted_alt < grammar_rule_alternative_count_impl(rule)) {
        // DFA prediction succeeded - validate it
        ASTNode* result = nullptr;
        if (llstar_try_alternative_impl(parser, grammar_rule_alternatives_impl(rule)[predicted_alt], &result)) {
            // Success! No backtracking needed
            PARSER_STAT_INC(llstar_context(parser)->dfa_hits);  // Track successful DFA prediction
            if (llstar_trace_enabled(parser)) {
                printf("[DFA PREDICT] Rule %s: chose alternative %d (no backtracking)\n",
                       vj::parser::grammar_rule_name_impl(rule), predicted_alt);
            }
            return predicted_alt;
        }
        // DFA prediction failed - fall back to exhaustive search
        if (llstar_trace_enabled(parser)) {
            printf("[DFA FALLBACK] Rule %s: prediction failed, trying all alternatives\n",
                   vj::parser::grammar_rule_name_impl(rule));
        }
    }

    // Fall back to backtracking-based prediction
    // Try each alternative with backtracking
    for (int i = 0; i < grammar_rule_alternative_count_impl(rule); i++) {
        // Track alternatives tried (Phase 6.2)
        PARSER_STAT_INC(llstar_context(parser)->alternatives_tried);

        ASTNode* result = nullptr;
        if (llstar_try_alternative_impl(parser, grammar_rule_alternatives_impl(rule)[i], &result)) {
            return i;
        }
    }

    // No alternative matched
    return -1;
}

bool llstar_try_alternative_impl(LLStarParser* parser, Alternative* alt, ASTNode** result) {
    if (!parser || !alt) {
        return false;
    }

    // Mark position for backtracking
    ParseStateView state(parser->state);
    int const marker = token_stream_mark(state.stream());
    if (marker < 0) {
        return false;
    }

    // Enter speculative mode
    bool const was_speculating = llstar_is_speculating(parser);
    llstar_set_speculating(parser, true);

    // Try to parse the alternative
    ASTNode* node = llstar_parse_alternative_impl(parser, alt);

    // Restore speculating flag
    llstar_set_speculating(parser, was_speculating);

    // ALWAYS rewind - prediction should not consume input
    // We're just checking if the alternative CAN match, not actually parsing
    token_stream_rewind(state.stream(), marker);
    token_stream_release(state.stream(), marker);

    if (node) {
        // Success - alternative matched
        if (result) {
            *result = node;
        }
        return true;
    }  // Failure - alternative did not match
    // Track backtracking (Phase 6.2)
    PARSER_STAT_INC(llstar_context(parser)->backtrack_count);
    return false;
}

int llstar_adaptive_predict_impl(LLStarParser* parser, DecisionState* decision) {
    if (!parser || !decision) {
        return -1;
    }

    // Phase 6.3: DFA-based prediction for hot paths
    // Phase 6.2.11: Enhanced with func_decl, var_decl, and improved expression handling
    // This eliminates backtracking for common deterministic choices

    ParserTokenView const la1_view = llstar_lookahead_view(parser, 1);
    if (!la1_view.is_valid()) return -1;

    if (vj::parser::decision_rule_id_impl(decision) == RULE_STATEMENT ||
        vj::parser::decision_rule_id_impl(decision) == RULE_PRIMARY) {
        return vj::parser::grammar_predict_unique_alternative_impl(
            parser->grammar, vj::parser::decision_rule_id_impl(decision),
            la1_view.type);
    }

    // ========================================================================
    // HOT PATH 1: FUNC_DECL (0% success rate - CRITICAL)
    // func_decl : visibility 'func' identifier generic_params? param_list ('->' type)? block
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_FUNC_DECL) {
        // Simple case: starts with 'func', 'fn', or 'async'
        if (la1_view.is(TOKEN_KW_FUNC) || la1_view.is(TOKEN_KW_FN) ||
            la1_view.is(TOKEN_KW_ASYNC)) {
            return 0;  // func_decl alternative
        }
        // Visibility + 'func'/'fn'/'async': check la2
        if (la1_view.is(TOKEN_KW_PUB)) {
            ParserTokenView const la2_view = llstar_lookahead_view(parser, 2);
            if (la2_view.is(TOKEN_KW_FUNC) || la2_view.is(TOKEN_KW_FN) ||
                la2_view.is(TOKEN_KW_ASYNC)) {
                return 0;  // func_decl alternative
            }
        }
        return -1;
    }

    // ========================================================================
    // HOT PATH 2: VAR_DECL (common, simple pattern)
    // var_decl : visibility ('let' | 'mut') identifier (':' type)? ('=' expr)? ';'
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_VAR_DECL ||
        vj::parser::decision_rule_id_impl(decision) == RULE_VAR_DECL_NO_SEMI) {
        // Simple case: starts with 'let' or 'mut'
        if (la1_view.is(TOKEN_KW_LET) || la1_view.is(TOKEN_KW_MUT)) {
            return 0;  // var_decl alternative
        }
        // Visibility + 'let'/'mut': check la2
        if (la1_view.is(TOKEN_KW_PUB)) {
            ParserTokenView const la2_view = llstar_lookahead_view(parser, 2);
            if (la2_view.is(TOKEN_KW_LET) || la2_view.is(TOKEN_KW_MUT)) {
                return 0;  // var_decl alternative
            }
        }
        return -1;
    }

    // ========================================================================
    // HOT PATH 4: EXPRESSION (highest frequency)
    // Most expressions are deterministic by first token
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_EXPR) {
        switch (la1_view.type) {
            // Literals
            case vj::parser::parser_token_kind(TOKEN_INTEGER):
            case vj::parser::parser_token_kind(TOKEN_FLOAT):
            case vj::parser::parser_token_kind(TOKEN_STRING):
            case vj::parser::parser_token_kind(TOKEN_HEX):
            case vj::parser::parser_token_kind(TOKEN_BINARY):
            case vj::parser::parser_token_kind(TOKEN_OCTAL):
            case vj::parser::parser_token_kind(TOKEN_KW_TRUE):
            case vj::parser::parser_token_kind(TOKEN_KW_FALSE):
            case vj::parser::parser_token_kind(TOKEN_KW_NULL):
            case vj::parser::parser_token_kind(TOKEN_KW_UNDEFINED):
                return 0;  // expression literal alternative

            // Identifier (could be call, field access, or simple var)
            case vj::parser::parser_token_kind(TOKEN_IDENTIFIER):
                return 1;  // identifier/call alternative

            // Parenthesized expression
            case vj::parser::parser_token_kind(TOKEN_LPAREN):
                return 2;  // grouped expression

            // Unary operators
            case vj::parser::parser_token_kind(TOKEN_MINUS):
            case vj::parser::parser_token_kind(TOKEN_NOT):
            case vj::parser::parser_token_kind(TOKEN_BIT_NOT):
                return 3;  // unary expression

            default:
                return -1;  // Fall back to backtracking
        }
    }

    // ========================================================================
    // HOT PATH 6: IF_STMT (common control flow)
    // if_stmt : 'if' expr block ('else' (if_stmt | block))?
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_IF_STMT) {
        if (la1_view.is(TOKEN_KW_IF)) {
            return 0;  // if_stmt alternative
        }
        return -1;
    }

    // ========================================================================
    // HOT PATH 7: WHILE_STMT (loop construct)
    // while_stmt : 'while' expr block
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_WHILE_STMT) {
        if (la1_view.is(TOKEN_KW_WHILE)) {
            return 0;  // while_stmt alternative
        }
        return -1;
    }

    // ========================================================================
    // HOT PATH 8: FOR_STMT (complex loop - LL(2) needed)
    // for_stmt : 'for' '(' for_init ';' expr ';' expr ')' block     # C-style
    //          | 'for' pattern 'in' expr block                       # for-in
    // ========================================================================
    if (vj::parser::decision_rule_id_impl(decision) == RULE_FOR_STMT) {
        if (la1_view.is(TOKEN_KW_FOR)) {
            // Need LL(2) to distinguish C-style from for-in
            ParserTokenView const la2_view = llstar_lookahead_view(parser, 2);
            if (!la2_view.is_valid()) return -1;

            // C-style: 'for' '('
            if (la2_view.is(TOKEN_LPAREN)) {
                return 0;  // C-style for alternative
            }
            // for-in: 'for' <pattern>
            // Pattern can start with identifier, tuple, array, or anonymous struct.
            if (la2_view.is(TOKEN_IDENTIFIER) || la2_view.is(TOKEN_LPAREN) ||
                la2_view.is(TOKEN_LBRACKET) || la2_view.is(TOKEN_LBRACE)) {
                return 1;  // for-in alternative
            }
        }
        return -1;
    }

    // Future enhancement: Add DFA states for other hot rules
    // - block (nested block optimization)
    // - type annotations (complex type patterns)

    // No DFA available, use standard backtracking
    return -1;
}

}  // namespace vj::parser

// ============================================================================
// Token History (Phase 5.4)
// ============================================================================

namespace vj::parser {

static bool llstar_element_starts_with_token(const RuleElement* element,
                                              vj::parser::ParserTokenKind token_type) {
    if (!element) {
        return false;
    }

    switch (vj::parser::element_type_impl(element)) {
        case ElementType::TOKEN:
            return element_token_type_impl(element) == token_type;
        case ElementType::SEQUENCE:
            for (int i = 0; i < element_sub_count_impl(element); i++) {
                const RuleElement* child = element_sub_elements_impl(element)[i];
                if (llstar_element_starts_with_token(child, token_type)) {
                    return true;
                }
                if (!child || vj::parser::element_type_impl(child) != ElementType::OPTIONAL) {
                    return false;
                }
            }
            return false;
        case ElementType::CHOICE:
            for (int i = 0; i < element_sub_count_impl(element); i++) {
                if (llstar_element_starts_with_token(element_sub_elements_impl(element)[i], token_type)) {
                    return true;
                }
            }
            return false;
        default:
            return false;
    }
}

// Keep the token-start helper in the same implementation namespace as the
// public utility slice below.

static void llstar_add_to_history(LLStarParser* parser, Token* token) {
    ErrorContext* context = llstar_context(parser);
    if (!parser || !context || !token) {
        return;
    }

    // Phase 6.4.3: Lazy allocation of token history
    // Only allocate when actually needed, saving memory for simple parses
    if (context->token_history_lazy && !context->token_history) {
        context->token_history = static_cast<Token**>(arena_alloc(parser->arena,
            sizeof(Token*) * context->token_history_capacity));
        if (!context->token_history) {
            return;  // Allocation failed
        }
        context->token_history_lazy = false;
        PARSER_STAT_INC(context->token_history_allocs);
    }

    if (!context->token_history) {
        return;
    }

    // Add token to history (ringbuffer style - overwrite oldest)
    if (context->token_history_size < context->token_history_capacity) {
        context->token_history[context->token_history_size++] = token;
    } else {
        // Shift all tokens left and add new one at end
        for (int i = 1; i < context->token_history_capacity; i++) {
            context->token_history[i - 1] = context->token_history[i];
        }
        context->token_history[context->token_history_capacity - 1] = token;
    }
}

Token* llstar_get_token_from_history_impl(LLStarParser* parser, int index) {
    ErrorContext* context = llstar_context(parser);
    if (!context || !context->token_history || index < 0) {
        return nullptr;
    }

    // Index 0 = most recent, so we need to reverse the index
    int const actual_index = context->token_history_size - 1 - index;

    if (actual_index < 0 || actual_index >= context->token_history_size) {
        return nullptr;
    }

    return context->token_history[actual_index];
}

void llstar_clear_token_history_impl(LLStarParser* parser) {
    if (ErrorContext* context = llstar_context(parser)) {
        context->token_history_size = 0;
    }
}

int llstar_get_token_history_size_impl(LLStarParser* parser) {
    ErrorContext* context = llstar_context(parser);
    return context ? context->token_history_size : 0;
}

// ============================================================================
// Token Matching
// ============================================================================

bool llstar_match_impl(LLStarParser* parser, vj::parser::ParserTokenKind expected) {
    if (!parser || !parser->state) {
        return false;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return false;

    Token* current = token_stream_current(state.stream());
    if (!current) {
        return false;
    }

    ParserTokenView const current_view = ParserTokenView::from(current);
    if (current_view.is(expected)) {
        // Add to history before consuming (Phase 5.4)
        llstar_add_to_history(parser, current);
        token_stream_consume(state.stream());
        return true;
    }

    // Bug #7 Fix: Don't report errors here - let the caller decide
    // Failed matches are normal in optional/star constructs
    // llstar_error_expected_impl(parser, expected);
    return false;
}

bool llstar_match_text_impl(LLStarParser* parser, vj::parser::ParserTokenKind type, const char* text) {
    if (!parser || !parser->state || !text) {
        return false;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return false;

    Token* current = token_stream_current(state.stream());
    if (!current) {
        return false;
    }

    ParserTokenView const current_view = ParserTokenView::from(current);
    if (current_view.is(type) && current_view.lexeme == text) {
        // Add to history before consuming (Phase 5.4)
        llstar_add_to_history(parser, current);
        token_stream_consume(state.stream());
        return true;
    }

    return false;
}

void llstar_consume_impl(LLStarParser* parser) {
    if (parser && parser->state) {
        ParseStateView state(parser->state);
        if (!state.stream()) return;
        Token* current = token_stream_current(state.stream());
        if (current) {
            // Add to history before consuming (Phase 5.4)
            llstar_add_to_history(parser, current);
        }
        token_stream_consume(state.stream());
    }
}

Token* llstar_current_token_impl(LLStarParser* parser) {
    if (!parser || !parser->state) {
        return nullptr;
    }
    return token_stream_current(ParseStateView(parser->state).stream());
}

Token* llstar_lookahead_impl(LLStarParser* parser, int k) {
    if (!parser || !parser->state) {
        return nullptr;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return nullptr;

#ifdef VJ_ENABLE_PARSER_STATS
    // Track maximum lookahead used (Phase 6.2)
    ErrorContext* context = llstar_context(parser);
    if (context && k > context->max_lookahead_used) {
        context->max_lookahead_used = k;
    }
#endif

    return token_stream_LA(state.stream(), k);
}

// ============================================================================
// Error Handling
// ============================================================================

void llstar_error_in_source_impl(LLStarParser* parser, ParserTokenLocation start,
                                 std::string_view prefix, const char* message) {
    if (!parser || !parser->state || !message) return;
    ErrorContext* errors = llstar_context(parser);
    if (!errors) return;
    ParserTokenLocation location = start;
    const Lexer* lexer = vj::parser::token_stream_lexer_impl(ParseStateView(parser->state).stream());
    if (lexer && lexer->source && start.offset <= std::strlen(lexer->source) &&
        prefix.data() == lexer->source + start.offset) {
        location = {1, 1, 0};
        for (std::size_t i = 0; i < start.offset; ++i) {
            ++location.offset;
            if (lexer->source[i] == '\n') { ++location.line; location.column = 1; }
            else ++location.column;
        }
    }
    for (char ch : prefix) {
        ++location.offset;
        if (ch == '\n') { ++location.line; location.column = 1; }
        else ++location.column;
    }
    const char* lexeme = prefix.data() + prefix.size();
    if (llstar_is_speculating(parser)) {
        if (!errors->pending_speculative_error_valid) {
            errors->pending_speculative_error_message = message;
            errors->pending_speculative_error_lexeme = lexeme;
            errors->pending_speculative_error_lexeme_length = 1;
            errors->pending_speculative_error_location = location;
            errors->pending_speculative_error_valid = true;
        }
        return;
    }
    llstar_clear_pending_speculative_error(parser);
    error_context_record_first(errors, location, lexeme, 1, message);
    error_report(errors, 0, location, "Parse error at line %d near '%c': %s",
                 static_cast<int>(location.line), *lexeme, message);
}

void llstar_error_impl(LLStarParser* parser, const char* message) {
    if (!parser || !parser->state || !message) {
        return;
    }
    if (llstar_is_speculating(parser)) {
        llstar_record_pending_speculative_error(parser, message);
        return;  // Suppress errors during speculation
    }

    if ((strcmp(message, "Expected function body") == 0 ||
         strcmp(message, "Unable to parse complete program") == 0) &&
        llstar_flush_pending_speculative_error(parser)) {
        return;
    }

    if (strcmp(message, "Unable to parse complete program") == 0 &&
        error_context_has_errors(llstar_context(parser))) {
        return;
    }

    llstar_clear_pending_speculative_error(parser);
    ErrorContext* errors = llstar_context(parser);

    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (current_view.is_valid()) {
        const char* const lexeme =
            current_view.lexeme.empty() ? nullptr : current_view.lexeme.data();
        error_context_record_first(
            errors,
            current_view.location,
            lexeme, current_view.lexeme.size(), message);
        error_report(errors, 0,
                    current_view.location,
                    "Parse error at line %d near '%.*s': %s",
                    static_cast<int>(current_view.location.line),
                    static_cast<int>(current_view.lexeme.size()), lexeme ? lexeme : "", message);
    } else {
        error_context_record_first(errors,
                                   ParserTokenLocation{}, nullptr, 0, message);
        error_report(errors, 0, ParserTokenLocation{},
                    "Parse error: %s", message);
    }
}

void llstar_error_expected_impl(LLStarParser* parser, vj::parser::ParserTokenKind expected) {
    if (!parser || llstar_is_speculating(parser)) {
        return;  // Suppress errors during speculation
    }

    ErrorContext* errors = llstar_context(parser);
    bool const had_pending_speculative_error = errors && errors->pending_speculative_error_valid;
    // A concrete non-speculative expectation failure supersedes any
    // speculative pattern diagnostic that was discovered earlier.  Leaving
    // the pending diagnostic alive would let a later enclosing recovery
    // error flush stale pattern context over the real failure.
    llstar_clear_pending_speculative_error(parser);

    ParserTokenView const current_view = llstar_current_token_view(parser);
    if (!had_pending_speculative_error && llstar_first_match_arm_is_array(parser) &&
        expected == vj::parser::parser_token_kind(TOKEN_RBRACE) &&
        current_view.is(vj::parser::parser_token_kind(TOKEN_KW_FUNC))) {
        errors = llstar_context(parser);
        ParserTokenView anchor_view{};
        for (int i = 0; errors && i < errors->token_history_size; ++i) {
            ParserTokenView const candidate_view = llstar_history_token_view(
                parser, errors->token_history_size - 1 - i);
            if (candidate_view.is(TOKEN_KW_LET) || candidate_view.is(TOKEN_KW_MUT) ||
                candidate_view.is(TOKEN_KW_CONST)) {
                anchor_view = candidate_view;
                break;
            }
        }
        if (errors) {
            errors->first_error_valid = true;
            errors->first_error_location = anchor_view.is_valid()
                                               ? anchor_view.location
                                               : current_view.location;
            errors->first_error_lexeme = anchor_view.is_valid()
                                             ? anchor_view.lexeme.data()
                                             : (current_view.lexeme.empty()
                                                    ? nullptr
                                                    : current_view.lexeme.data());
            errors->first_error_lexeme_length = anchor_view.is_valid()
                                                   ? anchor_view.lexeme.size()
                                                   : current_view.lexeme.size();
            snprintf(errors->first_error_message, sizeof(errors->first_error_message),
                     "%s", "Expected function body");
        }
    }
    const char* expected_str = vj::lexer::token_type_name_impl(expected).data();
    const char* got_str = current_view.is_valid()
                              ? vj::lexer::token_type_name_impl(
                                    current_view.type)
                                    .data()
                              : "EOF";
    char expected_message[256];
    snprintf(expected_message, sizeof(expected_message), "Expected %s but got %s",
             expected_str, got_str);

    ParserTokenLocation const sloc = current_view.is_valid() ? current_view.location
                                                              : ParserTokenLocation{};
    const char* const current_lexeme =
        current_view.lexeme.empty() ? nullptr : current_view.lexeme.data();
    error_context_record_first(errors,
                               sloc,
                               current_lexeme,
                               current_view.lexeme.size(), expected_message);
    error_report(errors, 0, sloc,
                "Expected %s but got %s", expected_str, got_str);
}

bool llstar_recover_impl(LLStarParser* parser) {
    if (!parser || !parser->state) {
        return false;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return false;

    // Phase 6.2: Sophisticated error recovery
    // Strategy: Panic mode recovery with synchronization tokens

    if (!llstar_recovery_enabled(parser)) {
        // Recovery disabled - just consume one token
        token_stream_consume(state.stream());
        return true;
    }

    // Define sync tokens - tokens that typically start new statements/declarations
    static const vj::parser::ParserTokenKind sync_tokens[] = {
        vj::parser::parser_token_kind(TOKEN_KW_FUNC),      // Function declaration
        vj::parser::parser_token_kind(TOKEN_KW_FN),        // Function declaration alias
        vj::parser::parser_token_kind(TOKEN_KW_ASYNC),     // Async function declaration
        vj::parser::parser_token_kind(TOKEN_KW_LET),       // Variable declaration
        vj::parser::parser_token_kind(TOKEN_KW_CONST),     // Constant declaration
        vj::parser::parser_token_kind(TOKEN_KW_STRUCT),    // Struct declaration
        vj::parser::parser_token_kind(TOKEN_KW_ENUM),      // Enum declaration
        vj::parser::parser_token_kind(TOKEN_KW_INTERFACE), // Interface declaration
        vj::parser::parser_token_kind(TOKEN_KW_IMPL),      // Implementation
        vj::parser::parser_token_kind(TOKEN_KW_TYPE),      // Type alias declaration
        vj::parser::parser_token_kind(TOKEN_KW_IMPORT),    // Import declaration
        vj::parser::parser_token_kind(TOKEN_KW_EXPORT),    // Export declaration
        vj::parser::parser_token_kind(TOKEN_KW_MOD),      // Module declaration
        vj::parser::parser_token_kind(TOKEN_KW_MACRO),    // Macro declaration
        vj::parser::parser_token_kind(TOKEN_KW_PUB),      // Visibility-prefixed declaration
        vj::parser::parser_token_kind(TOKEN_KW_IF),       // If statement
        vj::parser::parser_token_kind(TOKEN_KW_WHILE),    // While loop
        vj::parser::parser_token_kind(TOKEN_KW_FOR),      // For loop
        vj::parser::parser_token_kind(TOKEN_KW_RETURN),   // Return statement
        vj::parser::parser_token_kind(TOKEN_SEMICOLON),   // Statement terminator
        vj::parser::parser_token_kind(TOKEN_RBRACE),      // Block end
        vj::parser::parser_token_kind(TOKEN_EOF)          // End of file
    };
    const int sync_token_count = sizeof(sync_tokens) / sizeof(sync_tokens[0]);

    // Consume tokens until we find a sync token
    int tokens_skipped = 0;
    const int max_skip = 50;  // Prevent infinite loops

    while (tokens_skipped < max_skip) {
        ParserTokenView const current_view = llstar_current_token_view(parser);
        if (!current_view.is_valid() || current_view.is(vj::parser::parser_token_kind(TOKEN_EOF))) {
            break;
        }

        // Check if current token is a sync token
        for (int i = 0; i < sync_token_count; i++) {
            if (current_view.type == sync_tokens[i]) {
                // Found sync point - recovery successful
                return true;
            }
        }

        // Not a sync token - skip it
        token_stream_consume(state.stream());
        tokens_skipped++;
    }

    // If we consumed max tokens or reached EOF, recovery failed
    return tokens_skipped < max_skip;
}

bool llstar_has_errors_impl(LLStarParser* parser) {
    return error_context_has_errors(llstar_context(parser));
}

int llstar_error_count_impl(LLStarParser* parser) {
    return error_context_count(llstar_context(parser));
}

const char* llstar_error_message_impl(LLStarParser* parser) {
    ErrorContext* errors = llstar_context(parser);
    if (!errors) return nullptr;
    return errors->first_error_valid ? errors->first_error_message : nullptr;
}

const char* llstar_error_lexeme_impl(LLStarParser* parser) {
    ErrorContext const* errors = llstar_context(parser);
    if (!errors) return nullptr;
    return errors->first_error_valid ? errors->first_error_lexeme : nullptr;
}

size_t llstar_error_lexeme_length_impl(LLStarParser* parser) {
    ErrorContext const* errors = llstar_context(parser);
    if (!errors) return 0;
    return errors->first_error_valid ? errors->first_error_lexeme_length : 0;
}

ParserTokenLocation llstar_error_location_impl(LLStarParser* parser) {
    ErrorContext const* errors = llstar_context(parser);
    if (!errors) return ParserTokenLocation{};
    return errors->first_error_valid ? errors->first_error_location : ParserTokenLocation{};
}

// ============================================================================
// Memoization
// ============================================================================

bool llstar_memo_lookup_impl(LLStarParser* parser, int rule_id, size_t position,
                        ASTNode** result) {
    if (!parser || !parser->state) {
        return false;
    }
    ParseStateView state(parser->state);
    if (!state.memo()) return false;

    MemoEntry const* entry = memo_lookup(state.memo(), rule_id, position);
    if (entry) {
        if (entry->failed) {
            return false;
        }

        // Advance to cached end position
        token_stream_seek(state.stream(), entry->end_index);

        if (result) {
            *result = (ASTNode*)entry->result;
        }
        return true;
    }

    return false;
}

void llstar_memo_store_impl(LLStarParser* parser, int rule_id,
                       size_t start_pos, size_t end_pos, ASTNode* result) {
    if (!parser || !parser->state) {
        return;
    }
    ParseStateView state(parser->state);
    if (!state.memo()) return;

    // Store result with actual AST node
    memo_store_with_result(state.memo(), rule_id, start_pos, -1, end_pos,
                           result == nullptr, result);
}

// ============================================================================
// Utility Functions
// ============================================================================

void llstar_set_trace_impl(LLStarParser* parser, bool enable) {
    if (parser) {
        if (ErrorContext* context = llstar_context(parser)) context->trace_enabled = enable;
    }
}

bool llstar_trace_enabled_impl(const LLStarParser* parser) {
    return llstar_trace_enabled(parser);
}

void llstar_set_recovery_impl(LLStarParser* parser, bool enable) {
    if (parser) {
        if (ErrorContext* context = llstar_context(parser)) context->recovery_enabled = enable;
    }
}

bool llstar_recovery_enabled_impl(const LLStarParser* parser) {
    return llstar_recovery_enabled(parser);
}

void llstar_set_speculating_impl(LLStarParser* parser, bool enable) {
    llstar_set_speculating(parser, enable);
}

bool llstar_speculating_impl(const LLStarParser* parser) {
    return llstar_is_speculating(parser);
}

#ifdef VJ_ENABLE_PARSER_STATS
void llstar_get_statistics_impl(LLStarParser* parser,
                           size_t* memoization_hits,
                           size_t* backtrack_count,
                           int* max_lookahead) {
    if (!parser) {
        if (memoization_hits) *memoization_hits = 0;
        if (backtrack_count) *backtrack_count = 0;
        if (max_lookahead) *max_lookahead = 0;
        return;
    }

    if (memoization_hits) {
        *memoization_hits = llstar_context(parser)->memoization_hits;
    }
    if (backtrack_count) {
        *backtrack_count = llstar_context(parser)->backtrack_count;
    }
    if (max_lookahead) {
        *max_lookahead = llstar_context(parser)->max_lookahead_used;
    }
}
#endif // VJ_ENABLE_PARSER_STATS

void llstar_reset_impl(LLStarParser* parser) {
    if (!parser || !parser->state) {
        return;
    }

    ParseStateView state(parser->state);
    if (!state.stream()) {
        return;
    }

    llstar_set_speculating(parser, false);
    if (ErrorContext* context = llstar_context(parser)) context->rule_stack_size = 0;
    llstar_clear_pending_speculative_error(parser);
    if (state.errors()) {
        error_context_reset(state.errors());
    }
    token_stream_reset(state.stream());
    if (state.memo()) {
        memo_clear(state.memo());
    }

    // Reset token history for lazy allocation (Phase 6.4.3)

    // Reset memo optimization state (Phase 6.4.3)

    // Reset statistics (Phase 6.2)
    PARSER_STAT_SET(state.errors()->memoization_hits, 0);
    PARSER_STAT_SET(state.errors()->memoization_misses, 0);
    PARSER_STAT_SET(state.errors()->backtrack_count, 0);
    PARSER_STAT_SET(state.errors()->alternatives_tried, 0);
    PARSER_STAT_SET(state.errors()->rule_invocations, 0);

    // Reset DFA statistics (Phase 6.3/6.4)
    PARSER_STAT_SET(state.errors()->dfa_predictions, 0);
    PARSER_STAT_SET(state.errors()->dfa_hits, 0);

    // Reset memory optimization statistics (Phase 6.4.3)
    PARSER_STAT_SET(state.errors()->memo_clears, 0);
    PARSER_STAT_SET(state.errors()->token_history_allocs, 0);
}

bool llstar_var_decl_saw_mut_impl(const LLStarParser* parser) {
    ErrorContext const* context = llstar_context(parser);
    return context && context->var_decl_saw_mut;
}

bool llstar_var_decl_has_type_annotation_impl(const LLStarParser* parser) {
    ErrorContext const* context = llstar_context(parser);
    return context && context->var_decl_has_type_annotation;
}

bool llstar_var_decl_has_initializer_impl(const LLStarParser* parser) {
    ErrorContext const* context = llstar_context(parser);
    return context && context->var_decl_has_initializer;
}

ASTTypeExpr* llstar_var_decl_type_expr_impl(const LLStarParser* parser) {
    ErrorContext const* context = llstar_context(parser);
    return context ? context->var_decl_type_expr : nullptr;
}

int llstar_rule_stack_size_impl(const LLStarParser* parser) {
    ErrorContext const* context = llstar_context(parser);
    return context ? context->rule_stack_size : 0;
}

int llstar_rule_stack_at_impl(const LLStarParser* parser, int index) {
    if (index < 0) return -1;
    ErrorContext const* context = llstar_context(parser);
    if (!context) return -1;
    return context->rule_stack && index < context->rule_stack_size ? context->rule_stack[index] : -1;
}

}  // namespace vj::parser
