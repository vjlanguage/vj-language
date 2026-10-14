/**
 * @file llstar_error_recovery.cpp
 * @brief Error recovery for LL(*) parser
 * 
 * Implements panic mode recovery with synchronization sets.
 * When a parse error occurs, the parser skips tokens until it
 * finds a synchronization token, then resumes parsing.
 */

#include "vj/token_stream.hpp"
#include "vj/lexer/lexer.hpp"
#include "vj/parser/token_view.hpp"
#include "vj/lexer/token.hpp"
#include "vj/parser/parse_state.hpp"
#include "vj/parse_state.hpp"
#include "vj/parser/llstar_error_recovery_impl.hpp"
#include "vj/arena.hpp"
#include "vj/token.hpp"
#include "vj/grammar.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>

namespace vj::parser {

using SyncTokenKind = ParserTokenKind;

// ============================================================================
// Synchronization Sets
// ============================================================================

/**
 * @brief Synchronization set for a grammar rule
 * 
 * Contains tokens that can follow a rule, used to recover from errors
 * by skipping to a known good point.
 */
struct SyncSet {
    SyncTokenKind* tokens;
    int count;
    int capacity;
};

// Global sync sets for common recovery points
static SyncSet* stmt_sync_set = nullptr;
static SyncSet* decl_sync_set = nullptr;
static SyncSet* expr_sync_set = nullptr;
static SyncSet* block_sync_set = nullptr;

/**
 * @brief Create a synchronization set
 */
static SyncSet* sync_set_create(Arena* arena, int capacity) {
    SyncSet* set = static_cast<SyncSet*>(arena_alloc(arena, sizeof(SyncSet)));
    set->tokens = static_cast<decltype(set->tokens)>(
        arena_alloc(arena, sizeof(SyncTokenKind) * capacity));
    set->count = 0;
    set->capacity = capacity;
    return set;
}

/**
 * @brief Add a token to sync set
 */
static void sync_set_add(SyncSet* set, SyncTokenKind token) {
    SyncTokenKind const canonical = token;
    if (set->count < set->capacity) {
        // Check for duplicates
        for (int i = 0; i < set->count; i++) {
            if (set->tokens[i] == canonical) return;
        }
        set->tokens[set->count++] = canonical;
    }
}

/**
 * @brief Check if token is in sync set
 */
static bool sync_set_contains(SyncSet* set, SyncTokenKind token) {
    if (!set) return false;
    SyncTokenKind const canonical = token;
    for (int i = 0; i < set->count; i++) {
        if (set->tokens[i] == canonical) return true;
    }
    return false;
}

/**
 * @brief Initialize default sync sets
 */
void llstar_init_sync_sets_impl(Arena* arena) {
    // Statement sync set: semicolons, braces, keywords that start statements
    stmt_sync_set = sync_set_create(arena, 32);
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_SEMICOLON));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_RBRACE));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_LET));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_CONST));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_IF));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_WHILE));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_FOR));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_RETURN));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_BREAK));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_KW_CONTINUE));
    sync_set_add(stmt_sync_set, parser_token_kind(TOKEN_EOF));
    
    // Declaration sync set: things that start new declarations
    decl_sync_set = sync_set_create(arena, 32);
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_FN));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_FUNC));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_STRUCT));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_ENUM));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_IMPL));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_MOD));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_PUB));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_CONST));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_KW_LET));
    sync_set_add(decl_sync_set, parser_token_kind(TOKEN_EOF));
    
    // Expression sync set: operators, delimiters
    expr_sync_set = sync_set_create(arena, 32);
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_SEMICOLON));
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_COMMA));
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_RPAREN));
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_RBRACKET));
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_RBRACE));
    sync_set_add(expr_sync_set, parser_token_kind(TOKEN_EOF));
    
    // Block sync set: braces
    block_sync_set = sync_set_create(arena, 16);
    sync_set_add(block_sync_set, parser_token_kind(TOKEN_LBRACE));
    sync_set_add(block_sync_set, parser_token_kind(TOKEN_RBRACE));
    sync_set_add(block_sync_set, parser_token_kind(TOKEN_EOF));
}

// ============================================================================
// Error Recovery Strategies
// ============================================================================

/**
 * @brief Recovery context
 */
struct RecoveryContext {
    LLStarParser* parser;
    int tokens_skipped;
    int max_skip;          // Maximum tokens to skip before giving up
    bool recovered;
    SyncTokenKind sync_token; // Token we synchronized on
};

// Helper: check if parser is at end
static bool recovery_is_at_end(LLStarParser* parser) {
    if (!parser || !parser->state) return true;
    ParseStateView state(parser->state);
    if (!state.stream()) return true;
    Token const* tok = token_stream_LA(state.stream(), 1);
    return ParserTokenView::from(tok).is(parser_token_kind(TOKEN_EOF));
}

// Helper: peek current token
static Token recovery_peek(LLStarParser* parser) {
    Token eof = {.type = TOKEN_EOF, .lexeme = nullptr, .length = 0, .location = {0, 0, 0}};
    if (!parser || !parser->state) {
        return eof;
    }
    ParseStateView state(parser->state);
    if (!state.stream()) return eof;
    Token const* tok = token_stream_LA(state.stream(), 1);
    return tok ? *tok : eof;
}

// Helper: advance to next token
static void recovery_advance(LLStarParser* parser) {
    if (!parser || !parser->state) return;
    ParseStateView state(parser->state);
    if (state.stream()) token_stream_consume(state.stream());
}

/**
 * @brief Panic mode recovery - skip tokens until sync point
 * 
 * @param parser The LL(*) parser
 * @param sync_set Set of tokens to synchronize on
 * @param max_skip Maximum tokens to skip (-1 for unlimited)
 * @return true if synchronized, false if EOF reached
 */
bool llstar_panic_mode_recovery_impl(LLStarParser* parser, SyncSet* sync_set, int max_skip) {
    if (!parser || !sync_set) return false;
    
    int skipped = 0;
    
    while (!recovery_is_at_end(parser)) {
        Token const current = recovery_peek(parser);

        ParserTokenView const current_view = ParserTokenView::from(&current);
        // Check if current token is in sync set
        if (sync_set_contains(sync_set, current_view.type)) {
            if (skipped > 0) {
                fprintf(stderr, "[Recovery] Synchronized at %s after skipping %d token(s)\n",
                       vj::lexer::token_type_name_impl(
                           current_view.type).data(), skipped);
            }
            return true;
        }
        
        // Skip this token
        recovery_advance(parser);
        skipped++;
        
        if (max_skip > 0 && skipped >= max_skip) {
            fprintf(stderr, "[Recovery] Gave up after skipping %d tokens\n", skipped);
            return false;
        }
    }
    
    return false;  // Hit EOF
}

/**
 * @brief Statement-level recovery
 */
bool llstar_recover_statement_impl(LLStarParser* parser) {
    return llstar_panic_mode_recovery_impl(parser, stmt_sync_set, 100);
}

/**
 * @brief Declaration-level recovery
 */
bool llstar_recover_declaration_impl(LLStarParser* parser) {
    return llstar_panic_mode_recovery_impl(parser, decl_sync_set, 200);
}

/**
 * @brief Expression-level recovery
 */
bool llstar_recover_expression_impl(LLStarParser* parser) {
    return llstar_panic_mode_recovery_impl(parser, expr_sync_set, 50);
}

/**
 * @brief Block-level recovery (skip to matching brace)
 */
bool llstar_recover_block_impl(LLStarParser* parser) {
    int brace_depth = 0;
    
    while (!recovery_is_at_end(parser)) {
        Token const current = recovery_peek(parser);

        ParserTokenView const current_view = ParserTokenView::from(&current);
        if (current_view.is(parser_token_kind(TOKEN_LBRACE))) {
            brace_depth++;
        } else if (current_view.is(parser_token_kind(TOKEN_RBRACE))) {
            if (brace_depth == 0) {
                // Found matching close brace
                return true;
            }
            brace_depth--;
        }
        
        recovery_advance(parser);
    }
    
    return false;
}

// ============================================================================
// Error Suggestions
// ============================================================================

/**
 * @brief Common error fix suggestions
 */
struct ErrorSuggestion {
    const char* pattern;    // Error pattern to match
    const char* suggestion; // Fix suggestion
};

static const ErrorSuggestion COMMON_FIXES[] = {
    {"expected ';'", "Add a semicolon at the end of the statement"},
    {"expected ')'", "Missing closing parenthesis - check for unmatched '('"},
    {"expected '}'", "Missing closing brace - check for unmatched '{'"},
    {"expected ']'", "Missing closing bracket - check for unmatched '['"},
    {"expected identifier", "Variable or function name expected here"},
    {"expected type", "Type annotation required (e.g., int, string, bool)"},
    {"expected expression", "Value or expression expected here"},
    {"unexpected 'else'", "Check that 'else' follows an 'if' statement"},
    {"unexpected '}'", "Extra closing brace - check for missing opening brace"},
    {nullptr, nullptr}
};

/**
 * @brief Get suggestion for an error message
 */
const char* llstar_get_error_suggestion_impl(const char* error_msg) {
    if (!error_msg) return nullptr;
    
    for (int i = 0; COMMON_FIXES[i].pattern != nullptr; i++) {
        if (strstr(error_msg, COMMON_FIXES[i].pattern)) {
            return COMMON_FIXES[i].suggestion;
        }
    }
    
    return nullptr;
}

/**
 * @brief Format error with suggestion
 */
void llstar_format_error_with_suggestion_impl(char* buf, size_t buf_size,
                                         const char* error_msg,
                                         int line, int column) {
    const char* suggestion = llstar_get_error_suggestion_impl(error_msg);
    
    if (suggestion) {
        snprintf(buf, buf_size, 
                "Error at line %d, column %d: %s\n  Suggestion: %s",
                line, column, error_msg, suggestion);
    } else {
        snprintf(buf, buf_size,
                "Error at line %d, column %d: %s",
                line, column, error_msg);
    }
}

// ============================================================================
// Recovery Statistics
// ============================================================================

struct RecoveryStats {
    int total_errors;
    int recovered_errors;
    int unrecovered_errors;
    int tokens_skipped;
};

static RecoveryStats recovery_stats = {};

void llstar_reset_recovery_stats_impl(void) {
    memset(&recovery_stats, 0, sizeof(recovery_stats));
}

void llstar_record_recovery_impl(bool success, int tokens_skipped) {
    recovery_stats.total_errors++;
    if (success) {
        recovery_stats.recovered_errors++;
    } else {
        recovery_stats.unrecovered_errors++;
    }
    recovery_stats.tokens_skipped += tokens_skipped;
}

void llstar_get_recovery_stats_impl(int* total, int* recovered,
                               int* unrecovered, int* skipped) {
    if (total) *total = recovery_stats.total_errors;
    if (recovered) *recovered = recovery_stats.recovered_errors;
    if (unrecovered) *unrecovered = recovery_stats.unrecovered_errors;
    if (skipped) *skipped = recovery_stats.tokens_skipped;
}

void llstar_print_recovery_stats_impl(void) {
    printf("\n=== Error Recovery Statistics ===\n");
    printf("Total errors:      %d\n", recovery_stats.total_errors);
    printf("Recovered:         %d\n", recovery_stats.recovered_errors);
    printf("Unrecovered:       %d\n", recovery_stats.unrecovered_errors);
    printf("Tokens skipped:    %d\n", recovery_stats.tokens_skipped);
    if (recovery_stats.total_errors > 0) {
        printf("Recovery rate:     %.1f%%\n",
               100.0 * recovery_stats.recovered_errors / recovery_stats.total_errors);
    }
    printf("=================================\n");
}

}  // namespace vj::parser
