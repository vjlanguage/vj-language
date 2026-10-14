/**
 * @file llstar_parser.hpp
 * @brief LL(*) Parser for VJ Language
 * @author VJ Language Team
 * @version 0.1.0
 * @date 2026
 *
 * Main LL(*) parser implementation that uses the grammar representation
 * to parse VJ language source code into an AST.
 *
 * Key features:
 * - Adaptive lookahead prediction
 * - Backtracking with memoization
 * - Grammar-driven parsing
 * - Error recovery
 */

#ifndef VJ_LLSTAR_PARSER_HPP
#define VJ_LLSTAR_PARSER_HPP

#include "vj/parse_state.hpp"
#include "vj/grammar.hpp"
#include "vj/vj_grammar.hpp"
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/lexer.hpp"
#include "vj/preprocessor.hpp"
#include <stdbool.h>

/** Precedence levels used by LL(*) expression actions. */
enum class Precedence : unsigned char {
    PREC_NONE,
    PREC_ASSIGNMENT,
    PREC_TERNARY,
    PREC_COALESCE,
    PREC_OR,
    PREC_AND,
    PREC_BIT_OR,
    PREC_BIT_XOR,
    PREC_BIT_AND,
    PREC_EQUALITY,
    PREC_COMPARISON,
    PREC_RANGE,
    PREC_SHIFT,
    PREC_TERM,
    PREC_FACTOR,
    PREC_POWER,
    PREC_UNARY,
    PREC_CALL,
    PREC_PRIMARY
};

// ============================================================================
// Configuration
// ============================================================================

/**
 * @brief Enable parser statistics tracking
 *
 * When enabled, parser tracks detailed statistics:
 * - Memoization hits/misses
 * - Backtrack count
 * - Rule invocations
 * - Alternatives tried
 * - DFA prediction success rate
 *
 * Disabling saves 5-10% overhead from statistics updates.
 * Useful for profiling and debugging, but should be disabled in production.
 *
 * To enable: compile with -DVJ_ENABLE_PARSER_STATS
 * Default: Disabled (production mode)
 */
#ifdef VJ_ENABLE_PARSER_STATS
#define PARSER_STAT_INC(field) (field)++
#define PARSER_STAT_ADD(field, value) (field) += (value)
#define PARSER_STAT_SET(field, value) (field) = (value)
#else
#define PARSER_STAT_INC(field) ((void)0)
#define PARSER_STAT_ADD(field, value) ((void)0)
#define PARSER_STAT_SET(field, value) ((void)0)
#endif

// ============================================================================
// LL(*) Parser
// ============================================================================

/**
 * @brief LL(*) Parser instance
 *
 * The main parser structure that coordinates grammar-based parsing
 * using adaptive lookahead and memoization.
 */

// DFA cache entry for lazy DFA construction
struct DFACacheEntry {
    int rule_id;              /**< Rule this DFA is for */
    int* ll1_table;           /**< LL(1) prediction table (token type -> alt) */
    bool is_ll1;              /**< True if LL(1) decision */
    int entry_count;          /**< Number of entries in LL(1) table */
};

struct DFACacheContext;

// DFA cache for decision point optimization
struct DFACache {
    DFACacheContext* context; /**< Parser-private cache storage */
};

struct LLStarParser {
    ParseState* state;        /**< Parsing state */
    Grammar* grammar;         /**< VJ language grammar */
    Arena* arena;             /**< Memory arena for allocations */

    // Token history for action functions (Phase 5.4, optimized Phase 6.4.3)

    // DFA cache for decision optimization (Phase 6.4)

    // Memoization optimization (Phase 6.4.3)

    // Rule stack for context-aware AST actions (top-level decl vs block-local decl stmt)

    // Captured declaration modifier for grammar actions. Token history is not
    // reliable after parsing a full initializer, so actions read this flag.

    // Condition parsing can end before a block opener; suppress identifier+{ struct-literal
    // coercion in those contexts so `while flag {}` is not misread as `while Flag {}`.
    // Workflow `publish <expression> as <name>` uses `as` as its statement
    // delimiter, not as the expression cast postfix.

};

// ============================================================================
// Parser Creation & Destruction
// ============================================================================

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Create a new LL(*) parser
 *
 * @param source Source code to parse
 * @param arena Memory arena for allocations
 * @return Newly created parser, or NULL on failure
 */
LLStarParser* llstar_parser_create(const char* source, Arena* arena);
LLStarParser* llstar_parser_create_with_preprocessor(const char* source, Arena* arena,
                                                     Preprocessor* pp);

/**
 * @brief Create parser from lexer
 *
 * @param lexer Lexer providing tokens
 * @param arena Memory arena
 * @return Newly created parser
 */
LLStarParser* llstar_parser_create_from_lexer(Lexer* lexer, Arena* arena);
LLStarParser* llstar_parser_create_from_lexer_with_preprocessor(Lexer* lexer, Arena* arena,
                                                                Preprocessor* pp);

/**
 * @brief Destroy an LL(*) parser
 *
 * @param parser Parser to destroy
 */
void llstar_parser_destroy(LLStarParser* parser);

/** Suppress stderr diagnostics; structured parser state remains available. */
void llstar_parser_set_suppress_diagnostics(LLStarParser* parser, bool suppress);

// ============================================================================
// Main Parsing Functions
// ============================================================================

/**
 * @brief Parse a complete program
 *
 * Parses the entire source code and returns the root AST node.
 *
 * @param parser Parser instance
 * @return Root AST node (ASTProgram), or NULL on fatal error
 */
ASTNode* llstar_parse_program(LLStarParser* parser);

/**
 * @brief Parse using a specific grammar rule
 *
 * Generic parsing function that can parse any grammar rule by ID.
 *
 * @param parser Parser instance
 * @param rule_id Grammar rule identifier
 * @return AST node for the parsed construct, or NULL on failure
 */
ASTNode* llstar_parse_rule(LLStarParser* parser, int rule_id);

/**
 * @brief Parse a statement
 *
 * @param parser Parser instance
 * @return Statement AST node
 */
ASTNode* llstar_parse_statement(LLStarParser* parser);

/**
 * @brief Parse an expression
 *
 * @param parser Parser instance
 * @return Expression AST node
 */
ASTNode* llstar_parse_expression(LLStarParser* parser);

/**
 * @brief Parse a declaration
 *
 * @param parser Parser instance
 * @return Declaration AST node
 */
ASTNode* llstar_parse_declaration(LLStarParser* parser);

// ============================================================================
// Core Parsing Engine
// ============================================================================

/**
 * @brief Parse using a grammar rule
 *
 * Internal function that implements the core LL(*) parsing algorithm.
 *
 * @param parser Parser instance
 * @param rule Grammar rule to parse
 * @return Parsed AST node
 */
ASTNode* llstar_parse_with_rule(LLStarParser* parser, GrammarRule* rule);

/**
 * @brief Parse an alternative
 *
 * @param parser Parser instance
 * @param alt Alternative to parse
 * @return Parsed AST node, or NULL on failure
 */
ASTNode* llstar_parse_alternative(LLStarParser* parser, Alternative* alt);

/**
 * @brief Parse a rule element
 *
 * @param parser Parser instance
 * @param element Element to parse
 * @param children Array to collect child nodes
 * @param child_count Pointer to child count
 * @return True if successfully parsed
 */
bool llstar_parse_element(LLStarParser* parser, RuleElement* element,
                          ASTNode*** children, int* child_count);

// ============================================================================
// Prediction & Decision Making
// ============================================================================

/**
 * @brief Predict which alternative to take
 *
 * Uses adaptive lookahead to determine which alternative matches
 * the current input. This is the core of the LL(*) algorithm.
 *
 * @param parser Parser instance
 * @param rule Grammar rule with alternatives
 * @return Index of predicted alternative, or -1 if no match
 */
int llstar_predict_alternative(LLStarParser* parser, GrammarRule* rule);

/**
 * @brief Try to match an alternative with backtracking
 *
 * Attempts to parse using the given alternative. If it fails,
 * backtracks to the starting position.
 *
 * @param parser Parser instance
 * @param alt Alternative to try
 * @param result Output parameter for parsed node
 * @return True if alternative matched
 */
bool llstar_try_alternative(LLStarParser* parser, Alternative* alt,
                            ASTNode** result);

/**
 * @brief Adaptive prediction using DFA
 *
 * Builds or uses a DFA to make prediction decisions efficiently.
 *
 * @param parser Parser instance
 * @param decision Decision state
 * @return Index of predicted alternative
 */
int llstar_adaptive_predict(LLStarParser* parser, DecisionState* decision);

// Executable grammar-rule owners used by GrammarRule::direct_action.
ASTNode* llstar_rule_parse_array_literal(LLStarParser* parser);
ASTNode* llstar_rule_parse_tuple_literal(LLStarParser* parser);
ASTNode* llstar_rule_parse_struct_literal(LLStarParser* parser);
ASTNode* llstar_rule_parse_object_literal(LLStarParser* parser);
ASTNode* llstar_rule_parse_for_stmt(LLStarParser* parser);
ASTNode* llstar_rule_parse_grouping_expr(LLStarParser* parser);
ASTNode* llstar_rule_parse_lambda_expr(LLStarParser* parser);
ASTNode* llstar_rule_parse_interpolated_string(LLStarParser* parser);
ASTNode* llstar_rule_parse_match_expr(LLStarParser* parser);
ASTNode* llstar_rule_parse_comptime_expr(LLStarParser* parser);
ASTNode* llstar_rule_parse_macro_call(LLStarParser* parser);
ASTNode* llstar_rule_parse_type_expr(LLStarParser* parser);
ASTNode* llstar_rule_parse_pattern(LLStarParser* parser);
ASTNode* llstar_rule_parse_postfix(LLStarParser* parser);
ASTNode* llstar_rule_parse_enum_decl(LLStarParser* parser);
ASTNode* llstar_rule_parse_struct_decl(LLStarParser* parser);
ASTNode* llstar_rule_parse_import_decl(LLStarParser* parser);
ASTNode* llstar_rule_parse_export_decl(LLStarParser* parser);
ASTNode* llstar_rule_parse_macro_decl(LLStarParser* parser);
ASTNode* llstar_rule_parse_try_stmt(LLStarParser* parser);
ASTNode* llstar_rule_parse_defer_stmt(LLStarParser* parser);
ASTNode* llstar_rule_parse_generic_params(LLStarParser* parser);
ASTNode* llstar_rule_parse_generic_args(LLStarParser* parser);
ASTNode* llstar_rule_parse_impl_item(LLStarParser* parser);
ASTNode* llstar_rule_parse_qualified_name(LLStarParser* parser);
ASTNode* llstar_rule_parse_enum_variant(LLStarParser* parser);
ASTNode* llstar_rule_parse_param(LLStarParser* parser);
ASTNode* llstar_rule_parse_param_list(LLStarParser* parser);

// ============================================================================
// DFA Cache (Phase 6.4)
// ============================================================================

/**
 * @brief Create a DFA cache
 *
 * @param arena Memory arena for allocations
 * @param capacity Maximum number of cached DFAs
 * @return Newly created cache, or NULL on failure
 */
DFACache* dfa_cache_create(Arena* arena, int capacity);

/**
 * @brief Look up a cached LL(1) table for a rule
 *
 * @param cache DFA cache
 * @param rule_id Rule identifier
 * @return Cached entry, or NULL if not found
 */
DFACacheEntry* dfa_cache_lookup(DFACache* cache, int rule_id);

/**
 * @brief Add an LL(1) table to the cache
 *
 * @param cache DFA cache
 * @param rule_id Rule identifier
 * @param ll1_table LL(1) prediction table
 * @param entry_count Number of entries in table
 * @return true if added successfully
 */
bool dfa_cache_add(DFACache* cache, int rule_id, int* ll1_table, int entry_count);

/**
 * @brief Get DFA cache statistics
 *
 * @param parser Parser instance
 * @param hits Output: number of cache hits
 * @param misses Output: number of cache misses
 */
void llstar_get_dfa_cache_stats(LLStarParser* parser, size_t* hits, size_t* misses);

// ============================================================================
// Token Matching
// ============================================================================

/**
 * @brief Match a specific token type
 *
 * Checks if current token matches the expected type and consumes it.
 *
 * @param parser Parser instance
 * @param expected Expected token type
 * @return True if matched and consumed
 */
bool llstar_match(LLStarParser* parser, VJTokenType expected);

/**
 * @brief Match a token with specific text
 *
 * @param parser Parser instance
 * @param type Expected token type
 * @param text Expected token text
 * @return True if matched
 */
bool llstar_match_text(LLStarParser* parser, VJTokenType type, const char* text);

/**
 * @brief Consume current token
 *
 * @param parser Parser instance
 */
void llstar_consume(LLStarParser* parser);

/**
 * @brief Get current token
 *
 * @param parser Parser instance
 * @return Current token
 */
Token* llstar_current_token(LLStarParser* parser);

/**
 * @brief Look ahead k tokens
 *
 * @param parser Parser instance
 * @param k Number of tokens to look ahead
 * @return Token at LA(k)
 */
Token* llstar_lookahead(LLStarParser* parser, int k);

/**
 * @brief Get a previously consumed token from history (Phase 5.4)
 *
 * @param parser Parser instance
 * @param index History index (0 = most recent, 1 = second most recent, etc.)
 * @return Token from history, or NULL if index out of bounds
 */
Token* llstar_get_token_from_history(LLStarParser* parser, int index);

/**
 * @brief Clear token history (Phase 5.4)
 *
 * @param parser Parser instance
 */
void llstar_clear_token_history(LLStarParser* parser);

/**
 * @brief Get the number of tokens in history (Phase 5.4)
 *
 * @param parser Parser instance
 * @return Number of tokens currently in history
 */
int llstar_get_token_history_size(LLStarParser* parser);

// ============================================================================
// Error Handling
// ============================================================================

/**
 * @brief Report a parse error
 *
 * @param parser Parser instance
 * @param message Error message
 */
void llstar_error(LLStarParser* parser, const char* message);

/**
 * @brief Report error with expected token
 *
 * @param parser Parser instance
 * @param expected Expected token type
 */
void llstar_error_expected(LLStarParser* parser, VJTokenType expected);

/**
 * @brief Recover from parse error
 *
 * Implements error recovery by syncing to a recovery point.
 *
 * @param parser Parser instance
 * @return True if recovery successful
 */
bool llstar_recover(LLStarParser* parser);

/**
 * @brief Check if parser has errors
 *
 * @param parser Parser instance
 * @return True if any errors occurred
 */
bool llstar_has_errors(LLStarParser* parser);

/**
 * @brief Suppress parser diagnostic logging for protocol clients
 *
 * Parser diagnostics remain available through the structured accessors below;
 * this switch only controls human-readable stderr output.
 */
void llstar_parser_set_suppress_diagnostics(LLStarParser* parser, bool suppress);

/**
 * @brief Get error count
 *
 * @param parser Parser instance
 * @return Number of errors
 */
int llstar_error_count(LLStarParser* parser);

/**
 * @brief Get the first retained parser diagnostic message
 *
 * The returned pointer is owned by the parser arena and remains valid until
 * the parser is reset or destroyed. It is NULL when no error is retained.
 * The diagnostic retrieval API intentionally exposes the first error only;
 * use llstar_error_count() for the total number of emitted diagnostics.
 */
const char* llstar_error_message(LLStarParser* parser);

/**
 * @brief Get the lexeme associated with the first retained diagnostic
 */
const char* llstar_error_lexeme(LLStarParser* parser);

/**
 * @brief Get the length of the first retained diagnostic lexeme
 */
size_t llstar_error_lexeme_length(LLStarParser* parser);

/**
 * @brief Get the source location of the first retained diagnostic
 */
Location llstar_error_location(LLStarParser* parser);

// ============================================================================
// Memoization
// ============================================================================

/**
 * @brief Look up memoized parse result
 *
 * @param parser Parser instance
 * @param rule_id Rule identifier
 * @param position Start position
 * @param result Output for cached result
 * @return True if cached result found
 */
bool llstar_memo_lookup(LLStarParser* parser, int rule_id, size_t position,
                        ASTNode** result);

/**
 * @brief Store parse result in memo table
 *
 * @param parser Parser instance
 * @param rule_id Rule identifier
 * @param start_pos Start position
 * @param end_pos End position
 * @param result Parsed node
 */
void llstar_memo_store(LLStarParser* parser, int rule_id,
                       size_t start_pos, size_t end_pos, ASTNode* result);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Enable/disable parsing trace
 *
 * @param parser Parser instance
 * @param enable True to enable trace
 */
void llstar_set_trace(LLStarParser* parser, bool enable);

/**
 * @brief Enable/disable error recovery
 *
 * @param parser Parser instance
 * @param enable True to enable recovery
 */
void llstar_set_recovery(LLStarParser* parser, bool enable);

/**
 * @brief Get current parsing statistics
 *
 * Only available when VJ_ENABLE_PARSER_STATS is defined.
 *
 * @param parser Parser instance
 * @param memoization_hits Output for memo hits
 * @param backtrack_count Output for backtrack count
 * @param max_lookahead Output for maximum lookahead used
 */
#ifdef VJ_ENABLE_PARSER_STATS
void llstar_get_statistics(LLStarParser* parser,
                           size_t* memoization_hits,
                           size_t* backtrack_count,
                           int* max_lookahead);
#endif

/**
 * @brief Reset parser to initial state
 *
 * @param parser Parser instance
 */
void llstar_reset(LLStarParser* parser);

// ============================================================================
// Error Recovery API
// ============================================================================

/**
 * @brief Initialize synchronization sets for error recovery
 *
 * Must be called once before using recovery functions.
 *
 * @param arena Memory arena for allocation
 */
void llstar_init_sync_sets(Arena* arena);

/**
 * @brief Panic mode recovery - skip tokens until sync point
 *
 * @param parser Parser instance
 * @param sync_set Synchronization tokens
 * @param max_skip Maximum tokens to skip (-1 for unlimited)
 * @return true if synchronized, false if EOF reached
 */
bool llstar_panic_mode_recovery(LLStarParser* parser, void* sync_set, int max_skip);

/**
 * @brief Statement-level recovery (skip to semicolon, brace, or keyword)
 */
bool llstar_recover_statement(LLStarParser* parser);

/**
 * @brief Declaration-level recovery (skip to fn, struct, etc.)
 */
bool llstar_recover_declaration(LLStarParser* parser);

/**
 * @brief Expression-level recovery (skip to delimiter)
 */
bool llstar_recover_expression(LLStarParser* parser);

/**
 * @brief Block-level recovery (skip to matching brace)
 */
bool llstar_recover_block(LLStarParser* parser);

/**
 * @brief Get suggestion for an error message
 *
 * @param error_msg Error message to analyze
 * @return Suggestion string or NULL if no suggestion available
 */
const char* llstar_get_error_suggestion(const char* error_msg);

/**
 * @brief Format error with suggestion
 *
 * @param buf Output buffer
 * @param buf_size Buffer size
 * @param error_msg Error message
 * @param line Line number
 * @param column Column number
 */
void llstar_format_error_with_suggestion(char* buf, size_t buf_size,
                                         const char* error_msg,
                                         int line, int column);

/**
 * @brief Reset recovery statistics
 */
void llstar_reset_recovery_stats(void);

/**
 * @brief Record a recovery attempt
 */
void llstar_record_recovery(bool success, int tokens_skipped);

/**
 * @brief Get recovery statistics
 */
void llstar_get_recovery_stats(int* total, int* recovered,
                               int* unrecovered, int* skipped);

/**
 * @brief Print recovery statistics
 */
void llstar_print_recovery_stats(void);

#ifdef __cplusplus
}  // extern "C"
#endif

#endif // VJ_LLSTAR_PARSER_H
