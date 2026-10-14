/**
 * @file error_suggest.cpp
 * @brief Syntax error suggestion implementation
 */

#include "vj/token.hpp"
#include "vj/parser/error_suggest_impl.hpp"

#include <cstring>
#include <cstdio>
#include <cctype>

namespace vj::parser {

using vj::lexer::TokenType;

// ============================================================================
// Token Friendly Names
// ============================================================================

static const struct {
    ParserTokenKind type;
    const char* friendly_name;
} TOKEN_NAMES[] = {
    // Keywords
    {TokenType::KW_IF, "'if'"},
    {TokenType::KW_ELSE, "'else'"},
    {TokenType::KW_ELIF, "'elif'"},
    {TokenType::KW_WHILE, "'while'"},
    {TokenType::KW_FOR, "'for'"},
    {TokenType::KW_BREAK, "'break'"},
    {TokenType::KW_CONTINUE, "'continue'"},
    {TokenType::KW_RETURN, "'return'"},
    {TokenType::KW_FUNC, "'func'"},
    {TokenType::KW_STRUCT, "'struct'"},
    {TokenType::KW_LET, "'let'"},
    {TokenType::KW_MUT, "'mut'"},
    {TokenType::KW_CONST, "'const'"},
    {TokenType::KW_TRUE, "'true'"},
    {TokenType::KW_FALSE, "'false'"},
    {TokenType::KW_NULL, "'null'"},
    
    // Operators
    {TokenType::PLUS, "'+'"},
    {TokenType::MINUS, "'-'"},
    {TokenType::STAR, "'*'"},
    {TokenType::SLASH, "'/'"},
    {TokenType::MODULO, "'%'"},
    {TokenType::EQUAL, "'=='"},
    {TokenType::NOT_EQUAL, "'!='"},
    {TokenType::LESS, "'<'"},
    {TokenType::GREATER, "'>'"},
    {TokenType::LESS_EQUAL, "'<='"},
    {TokenType::GREATER_EQUAL, "'>='"},
    {TokenType::AND, "'&&'"},
    {TokenType::OR, "'||'"},
    {TokenType::NOT, "'!'"},
    {TokenType::ASSIGN, "'='"},
    {TokenType::PLUS_ASSIGN, "'+='"},
    {TokenType::MINUS_ASSIGN, "'-='"},
    {TokenType::INCREMENT, "'++'"},
    {TokenType::DECREMENT, "'--'"},
    
    // Delimiters
    {TokenType::LPAREN, "'('"},
    {TokenType::RPAREN, "')'"},
    {TokenType::LBRACE, "'{'"},
    {TokenType::RBRACE, "'}'"},
    {TokenType::LBRACKET, "'['"},
    {TokenType::RBRACKET, "']'"},
    {TokenType::SEMICOLON, "';'"},
    {TokenType::COLON, "':'"},
    {TokenType::COMMA, "','"},
    {TokenType::DOT, "'.'"},
    
    // Literals
    {TokenType::INTEGER, "integer"},
    {TokenType::FLOAT, "float"},
    {TokenType::STRING, "string"},
    {TokenType::IDENTIFIER, "identifier"},
    
    // Special
    {TokenType::EOF_, "end of file"},
    {TokenType::ERROR, "error"},
    {TokenType::NEWLINE, "newline"},
};

static const size_t TOKEN_NAMES_COUNT = sizeof(TOKEN_NAMES) / sizeof(TOKEN_NAMES[0]);

const char* token_friendly_name_impl(ParserTokenKind type) {
    for (size_t i = 0; i < TOKEN_NAMES_COUNT; i++) {
        if (TOKEN_NAMES[i].type == type) {
            return TOKEN_NAMES[i].friendly_name;
        }
    }
    return "unknown token";
}

// ============================================================================
// Commonly Confused Tokens
// ============================================================================

static const struct {
    ParserTokenKind a;
    ParserTokenKind b;
    const char* explanation;
} CONFUSED_PAIRS[] = {
    // Assignment vs comparison
    {TokenType::ASSIGN, TokenType::EQUAL, "Use '==' for comparison, '=' for assignment"},
    {TokenType::EQUAL, TokenType::ASSIGN, "Use '=' for assignment, '==' for comparison"},
    
    // Logical vs bitwise
    {TokenType::AND, TokenType::BIT_AND, "Use '&&' for logical AND, '&' for bitwise AND"},
    {TokenType::OR, TokenType::BIT_OR, "Use '||' for logical OR, '|' for bitwise OR"},
    {TokenType::BIT_AND, TokenType::AND, "Use '&' for bitwise AND, '&&' for logical AND"},
    {TokenType::BIT_OR, TokenType::OR, "Use '|' for bitwise OR, '||' for logical OR"},
    
    // Braces vs parentheses
    {TokenType::LBRACE, TokenType::LPAREN, "Use '(' for function calls, '{' for blocks"},
    {TokenType::LPAREN, TokenType::LBRACE, "Use '{' for blocks, '(' for function calls"},
    {TokenType::RBRACE, TokenType::RPAREN, "Use ')' to close function calls, '}' to close blocks"},
    {TokenType::RPAREN, TokenType::RBRACE, "Use '}' to close blocks, ')' to close function calls"},
    
    // Brackets vs parentheses
    {TokenType::LBRACKET, TokenType::LPAREN, "Use '(' for function calls, '[' for array indexing"},
    {TokenType::LPAREN, TokenType::LBRACKET, "Use '[' for array indexing, '(' for function calls"},
    
    // Colon vs semicolon
    {TokenType::COLON, TokenType::SEMICOLON, "Use ';' to end statements, ':' for type annotations"},
    {TokenType::SEMICOLON, TokenType::COLON, "Use ':' for type annotations, ';' to end statements"},
    
    // Dot vs comma
    {TokenType::DOT, TokenType::COMMA, "Use ',' to separate items, '.' for member access"},
    {TokenType::COMMA, TokenType::DOT, "Use '.' for member access, ',' to separate items"},
};

static const size_t CONFUSED_PAIRS_COUNT = sizeof(CONFUSED_PAIRS) / sizeof(CONFUSED_PAIRS[0]);

bool are_commonly_confused_impl(ParserTokenKind a, ParserTokenKind b) {
    for (size_t i = 0; i < CONFUSED_PAIRS_COUNT; i++) {
        if ((CONFUSED_PAIRS[i].a == a && CONFUSED_PAIRS[i].b == b) ||
            (CONFUSED_PAIRS[i].a == b && CONFUSED_PAIRS[i].b == a)) {
            return true;
        }
    }
    return false;
}

static const char* get_confusion_explanation(ParserTokenKind found, ParserTokenKind expected) {
    for (size_t i = 0; i < CONFUSED_PAIRS_COUNT; i++) {
        if (CONFUSED_PAIRS[i].a == found && CONFUSED_PAIRS[i].b == expected) {
            return CONFUSED_PAIRS[i].explanation;
        }
    }
    return nullptr;
}

// ============================================================================
// Matching Delimiters
// ============================================================================

ParserTokenKind get_matching_delimiter_impl(ParserTokenKind opening) {
    switch (opening) {
        case TokenType::LPAREN:   return TokenType::RPAREN;
        case TokenType::LBRACE:   return TokenType::RBRACE;
        case TokenType::LBRACKET: return TokenType::RBRACKET;
        case TokenType::RPAREN:   return TokenType::LPAREN;
        case TokenType::RBRACE:   return TokenType::LBRACE;
        case TokenType::RBRACKET: return TokenType::LBRACKET;
        default:                  return TokenType::ERROR;
    }
}


static bool is_closing_delimiter(ParserTokenKind type) {
    return type == TokenType::RPAREN || type == TokenType::RBRACE || type == TokenType::RBRACKET;
}

// ============================================================================
// Typo Detection
// ============================================================================

/**
 * @brief Calculate simple edit distance (Levenshtein-like but simpler)
 */
static int simple_distance(const char* a, size_t len_a, const char* b, size_t len_b) {
    if (len_a == 0) return (int)len_b;
    if (len_b == 0) return (int)len_a;
    
    // Quick check for common typos
    if (len_a == len_b) {
        int diff = 0;
        for (size_t i = 0; i < len_a; i++) {
            if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) {
                diff++;
            }
        }
        return diff;
    }
    
    // Length difference indicates insertion/deletion
    int len_diff = (int)len_a - (int)len_b;
    if (len_diff < 0) len_diff = -len_diff;
    
    return len_diff + 1;  // Simplified estimate
}

/**
 * @brief Common keyword typos
 */
static const struct {
    const char* typo;
    const char* correct;
    ParserTokenKind correct_type;
} KEYWORD_TYPOS[] = {
    // Function
    {"function", "func", TokenType::KW_FUNC},
    {"fun", "func", TokenType::KW_FUNC},
    {"fn", "func", TokenType::KW_FUNC},
    {"def", "func", TokenType::KW_FUNC},
    
    // Variable declaration
    {"var", "let", TokenType::KW_LET},
    {"val", "let", TokenType::KW_LET},
    {"auto", "let", TokenType::KW_LET},
    {"mutable", "mut", TokenType::KW_MUT},
    {"constant", "const", TokenType::KW_CONST},
    
    // Control flow
    {"elif", "elif", TokenType::KW_ELIF},
    {"elseif", "elif", TokenType::KW_ELIF},
    {"else if", "elif", TokenType::KW_ELIF},
    {"elsif", "elif", TokenType::KW_ELIF},
    {"whlie", "while", TokenType::KW_WHILE},
    {"wihle", "while", TokenType::KW_WHILE},
    {"retrun", "return", TokenType::KW_RETURN},
    {"reutrn", "return", TokenType::KW_RETURN},
    {"retrn", "return", TokenType::KW_RETURN},
    
    // Boolean
    {"True", "true", TokenType::KW_TRUE},
    {"TRUE", "true", TokenType::KW_TRUE},
    {"False", "false", TokenType::KW_FALSE},
    {"FALSE", "false", TokenType::KW_FALSE},
    {"None", "null", TokenType::KW_NULL},
    {"nil", "null", TokenType::KW_NULL},
    {"nullptr", "null", TokenType::KW_NULL},
};

static const size_t KEYWORD_TYPOS_COUNT = sizeof(KEYWORD_TYPOS) / sizeof(KEYWORD_TYPOS[0]);

bool is_likely_typo_impl(ParserTokenKind found, const char* found_lexeme, size_t found_length,
                    ParserTokenKind expected) {
    if (found != TokenType::IDENTIFIER || !found_lexeme) {
        return false;
    }
    
    // Check against known typos
    for (size_t i = 0; i < KEYWORD_TYPOS_COUNT; i++) {
        if (KEYWORD_TYPOS[i].correct_type == expected) {
            size_t const typo_len = strlen(KEYWORD_TYPOS[i].typo);
            if (found_length == typo_len &&
                strncmp(found_lexeme, KEYWORD_TYPOS[i].typo, found_length) == 0) {
                return true;
            }
        }
    }
    
    // Check edit distance for short identifiers that might be keywords
    if (found_length <= 10) {
        const char* expected_name = token_friendly_name_impl(expected);
        // Skip the quotes in friendly name
        if (expected_name[0] == '\'') {
            expected_name++;
            size_t exp_len = strlen(expected_name);
            if (exp_len > 0 && expected_name[exp_len - 1] == '\'') {
                exp_len--;
            }
            int const dist = simple_distance(found_lexeme, found_length, expected_name, exp_len);
            return dist <= 2;  // Allow up to 2 edits
        }
    }
    
    return false;
}

// ============================================================================
// Suggestion Context
// ============================================================================

void suggestion_context_init_impl(SuggestionContext* ctx) {
    ctx->expected = TOKEN_ERROR;
    ctx->found = TOKEN_ERROR;
    ctx->previous = TOKEN_ERROR;
    ctx->found_lexeme = nullptr;
    ctx->found_length = 0;
    ctx->loop_depth = 0;
    ctx->func_depth = 0;
    ctx->in_expression = false;
    ctx->at_statement_start = false;
}

// ============================================================================
// Helper for adding suggestions
// ============================================================================

static void add_suggestion(SuggestionResult* result, const char* message,
                          SuggestionConfidence confidence, const char* fix_text) {
    if (result->count >= MAX_SUGGESTIONS) return;
    
    ErrorSuggestion* sug = &result->suggestions[result->count++];
    snprintf(sug->message, SUGGESTION_MAX_LENGTH, "%s", message);
    sug->confidence = confidence;
    sug->has_fix = (fix_text != nullptr);
    sug->fix_text = fix_text;
}

// ============================================================================
// Missing Token Suggestions
// ============================================================================

void suggest_for_missing_token_impl(const SuggestionContextView& ctx, SuggestionResult* result) {
    result->count = 0;
    result->category = ERROR_CAT_MISSING_TOKEN;
    
    char msg[SUGGESTION_MAX_LENGTH];
    ParserTokenKind const expected = ctx.expected;
    ParserTokenKind const found = ctx.found;
    ParserTokenKind const previous = ctx.previous;
    
    // Check for delimiter mismatch
    if (is_closing_delimiter(expected)) {
        ParserTokenKind const opener = get_matching_delimiter_impl(expected);
        snprintf(msg, sizeof(msg), "Missing %s - check that all %s have matching %s",
                 token_friendly_name_impl(ctx.expected),
                 token_friendly_name_impl(opener),
                 token_friendly_name_impl(expected));
        add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        
        // If we found a different closer, might be mismatched
        if (is_closing_delimiter(found) && found != expected) {
            snprintf(msg, sizeof(msg), "Found %s instead of %s - delimiters may be mismatched",
                     token_friendly_name_impl(found), token_friendly_name_impl(expected));
            add_suggestion(result, msg, CONFIDENCE_MEDIUM, nullptr);
        }
        return;
    }
    
    // Semicolon suggestions
    if (expected == TokenType::SEMICOLON) {
        add_suggestion(result, "Add ';' at the end of the statement", 
                      CONFIDENCE_HIGH, ";");
        
        // Check if newline could work
        add_suggestion(result, "Or put the next statement on a new line (newlines can act as statement terminators)",
                      CONFIDENCE_MEDIUM, nullptr);
        return;
    }
    
    // Identifier expected
    if (expected == TokenType::IDENTIFIER) {
        if (previous == TokenType::KW_FUNC) {
            add_suggestion(result, "Add a function name after 'func'",
                          CONFIDENCE_HIGH, nullptr);
        } else if (previous == TokenType::KW_LET || previous == TokenType::KW_MUT) {
            add_suggestion(result, "Add a variable name after the declaration keyword",
                          CONFIDENCE_HIGH, nullptr);
        } else {
            add_suggestion(result, "Expected an identifier (variable or function name)",
                          CONFIDENCE_MEDIUM, nullptr);
        }
        
        // Check if a keyword was used instead
        if (found >= TokenType::KW_IF && found <= TokenType::KW_SUPER) {
            snprintf(msg, sizeof(msg), "%s is a reserved keyword and cannot be used as a name",
                     token_friendly_name_impl(found));
            add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        }
        return;
    }
    
    // Check for typos
    if (is_likely_typo_impl(found, ctx.found_lexeme.data(), ctx.found_lexeme.size(), expected)) {
        // Find the correct spelling
        for (size_t i = 0; i < KEYWORD_TYPOS_COUNT; i++) {
            if (KEYWORD_TYPOS[i].correct_type == expected) {
                size_t const typo_len = strlen(KEYWORD_TYPOS[i].typo);
                if (ctx.found_lexeme.size() == typo_len &&
                    strncmp(ctx.found_lexeme.data(), KEYWORD_TYPOS[i].typo,
                            ctx.found_lexeme.size()) == 0) {
                    snprintf(msg, sizeof(msg), "Did you mean '%s'?", KEYWORD_TYPOS[i].correct);
                    add_suggestion(result, msg, CONFIDENCE_HIGH, KEYWORD_TYPOS[i].correct);
                    return;
                }
            }
        }
    }
    
    // Check for confused tokens
    const char* confusion = get_confusion_explanation(found, expected);
    if (confusion) {
        add_suggestion(result, confusion, CONFIDENCE_HIGH, nullptr);
        return;
    }
    
    // Generic suggestion
    snprintf(msg, sizeof(msg), "Expected %s here",
             token_friendly_name_impl(expected));
    add_suggestion(result, msg, CONFIDENCE_MEDIUM, nullptr);
}

// ============================================================================
// Unexpected Token Suggestions
// ============================================================================

void suggest_for_unexpected_token_impl(const SuggestionContextView& ctx,
                                       SuggestionResult* result) {
    result->count = 0;
    result->category = ERROR_CAT_UNEXPECTED_TOKEN;
    
    char msg[SUGGESTION_MAX_LENGTH];
    
    // Unexpected closing delimiter
    if (is_closing_delimiter(ctx.found)) {
        ParserTokenKind const opener = get_matching_delimiter_impl(ctx.found);
        snprintf(msg, sizeof(msg), "Unexpected %s - check for missing %s earlier",
                 token_friendly_name_impl(ctx.found),
                 token_friendly_name_impl(opener));
        add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        return;
    }
    
    // Unexpected keyword at expression position
    int const found_value = static_cast<int>(ctx.found);
    if (found_value >= static_cast<int>(TokenType::KW_IF) &&
        found_value <= static_cast<int>(TokenType::KW_SUPER) && ctx.in_expression) {
        snprintf(msg, sizeof(msg), "Keyword %s cannot be used in an expression",
                 token_friendly_name_impl(ctx.found));
        add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        
        // Specific hints
        if (ctx.found == TokenType::KW_IF) {
            add_suggestion(result, "Use the ternary operator 'condition ? then : else' for conditional expressions",
                          CONFIDENCE_MEDIUM, nullptr);
        }
        return;
    }
    
    // Unexpected operator
    if (ctx.at_statement_start) {
        switch (ctx.found) {
            case TokenType::PLUS:
            case TokenType::MINUS:
            case TokenType::STAR:
            case TokenType::SLASH:
                snprintf(msg, sizeof(msg), "Operator %s at start of statement - did you mean to continue the previous line?",
                         token_friendly_name_impl(ctx.found));
                add_suggestion(result, msg, CONFIDENCE_MEDIUM, nullptr);
                return;
            default:
                break;
        }
    }
    
    // Check for confused operators
    const char* confusion = get_confusion_explanation(ctx.found, ctx.expected);
    if (confusion) {
        add_suggestion(result, confusion, CONFIDENCE_HIGH, nullptr);
        return;
    }
    
    // Increment/decrement issues
    if (ctx.found == TokenType::INCREMENT || ctx.found == TokenType::DECREMENT) {
        const char* op_name = ctx.found == TokenType::INCREMENT ? "'++'": "'--'";
        snprintf(msg, sizeof(msg), "%s can only be used on variables", op_name);
        add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        
        if (ctx.previous == TokenType::INTEGER || ctx.previous == TokenType::FLOAT) {
            snprintf(msg, sizeof(msg), "Cannot increment/decrement a literal - use a variable instead");
            add_suggestion(result, msg, CONFIDENCE_HIGH, nullptr);
        }
        return;
    }
    
    // Generic unexpected token
    snprintf(msg, sizeof(msg), "Unexpected %s here",
             token_friendly_name_impl(ctx.found));
    add_suggestion(result, msg, CONFIDENCE_LOW, nullptr);
}

// ============================================================================
// Context Error Suggestions
// ============================================================================

#define CONTEXT_ERROR_BREAK_OUTSIDE_LOOP    1
#define CONTEXT_ERROR_CONTINUE_OUTSIDE_LOOP 2
#define CONTEXT_ERROR_RETURN_OUTSIDE_FUNC   3

void suggest_for_context_error_impl(const SuggestionContextView& ctx, int error_code,
                                    SuggestionResult* result) {
    result->count = 0;
    result->category = ERROR_CAT_CONTEXT_ERROR;
    
    (void)ctx;  // May be used for enhanced suggestions later
    
    switch (error_code) {
        case CONTEXT_ERROR_BREAK_OUTSIDE_LOOP:
            add_suggestion(result, "'break' can only be used inside a loop (while, for)",
                          CONFIDENCE_HIGH, nullptr);
            add_suggestion(result, "Use 'return' to exit a function instead",
                          CONFIDENCE_MEDIUM, nullptr);
            break;
            
        case CONTEXT_ERROR_CONTINUE_OUTSIDE_LOOP:
            add_suggestion(result, "'continue' can only be used inside a loop (while, for)",
                          CONFIDENCE_HIGH, nullptr);
            break;
            
        case CONTEXT_ERROR_RETURN_OUTSIDE_FUNC:
            add_suggestion(result, "'return' can only be used inside a function",
                          CONFIDENCE_HIGH, nullptr);
            add_suggestion(result, "At the top level, the last expression becomes the program result",
                          CONFIDENCE_LOW, nullptr);
            break;
            
        default:
            add_suggestion(result, "Invalid statement in this context",
                          CONFIDENCE_LOW, nullptr);
            break;
    }
}

// ============================================================================
// General Error Suggestion
// ============================================================================

/**
 * @brief Error message patterns and their suggestions
 */
static const struct {
    const char* pattern;
    const char* suggestion;
    SuggestionConfidence confidence;
} ERROR_PATTERNS[] = {
    // Missing delimiters
    {"Expected ')'", "Check that all '(' have matching ')'", CONFIDENCE_HIGH},
    {"Expected '}'", "Check that all '{' have matching '}'", CONFIDENCE_HIGH},
    {"Expected ']'", "Check that all '[' have matching ']'", CONFIDENCE_HIGH},
    
    // Common syntax errors
    {"Expected expression", "An expression (value, variable, or operation) is needed here", CONFIDENCE_MEDIUM},
    {"Expected ';'", "Add ';' at the end of the statement, or use a newline", CONFIDENCE_HIGH},
    {"Expected variable name", "Add an identifier (variable name) here", CONFIDENCE_HIGH},
    {"Expected function name", "Add a function name after 'func'", CONFIDENCE_HIGH},
    
    // Control flow
    {"outside of a loop", "Move this statement inside a 'while' or 'for' loop", CONFIDENCE_HIGH},
    {"outside of a function", "Move this statement inside a 'func' definition", CONFIDENCE_HIGH},
    
    // Type annotations
    {"Expected type", "Add a type name after ':'", CONFIDENCE_MEDIUM},
    {"Expected ':'", "Use ':' before type annotations, e.g., 'let x: int'", CONFIDENCE_MEDIUM},
};

static const size_t ERROR_PATTERNS_COUNT = sizeof(ERROR_PATTERNS) / sizeof(ERROR_PATTERNS[0]);

void suggest_for_error_impl(const SuggestionContextView& ctx, std::string_view error_message,
                            SuggestionResult* result) {
    result->count = 0;
    result->category = ERROR_CAT_INVALID_SYNTAX;
    
    // First, try to match error message patterns
    for (size_t i = 0; i < ERROR_PATTERNS_COUNT; i++) {
        if (error_message.find(ERROR_PATTERNS[i].pattern) != std::string_view::npos) {
            add_suggestion(result, ERROR_PATTERNS[i].suggestion,
                          ERROR_PATTERNS[i].confidence, nullptr);
            if (result->count >= MAX_SUGGESTIONS) return;
        }
    }
    
    // If we have context, try specific suggestions
    if (ctx.expected != TokenType::ERROR) {
        suggest_for_missing_token_impl(ctx, result);
    } else if (ctx.found != TokenType::ERROR) {
        suggest_for_unexpected_token_impl(ctx, result);
    }
    
    // Fallback generic suggestion
    if (result->count == 0) {
        add_suggestion(result, "Check the syntax around this location", 
                      CONFIDENCE_LOW, nullptr);
    }
}

// ============================================================================
// Suggestion Formatting
// ============================================================================

size_t format_suggestion_impl(const ErrorSuggestion* suggestion, char* buffer, size_t buffer_size) {
    if (!suggestion || !buffer || buffer_size == 0) return 0;
    
    const char* confidence_str;
    switch (suggestion->confidence) {
        case CONFIDENCE_HIGH:   confidence_str = ""; break;  // Don't show for high confidence
        case CONFIDENCE_MEDIUM: confidence_str = " (maybe) "; break;
        case CONFIDENCE_LOW:    confidence_str = " (possibly) "; break;
        default:                confidence_str = ""; break;
    }
    
    size_t written;
    if (suggestion->has_fix && suggestion->fix_text) {
        written = snprintf(buffer, buffer_size, "Hint:%s %s [Fix: insert '%s']",
                          confidence_str, suggestion->message, suggestion->fix_text);
    } else {
        written = snprintf(buffer, buffer_size, "Hint:%s %s",
                          confidence_str, suggestion->message);
    }
    
    return written < buffer_size ? written : buffer_size - 1;
}

size_t format_suggestions_impl(const SuggestionResult* result, char* buffer, size_t buffer_size) {
    if (!result || !buffer || buffer_size == 0) return 0;
    
    size_t total = 0;
    char* ptr = buffer;
    size_t remaining = buffer_size;
    
    for (size_t i = 0; i < result->count && remaining > 1; i++) {
        if (i > 0 && remaining > 1) {
            *ptr++ = '\n';
            remaining--;
            total++;
        }

        size_t const written = format_suggestion_impl(&result->suggestions[i], ptr, remaining);
        ptr += written;
        remaining -= written;
        total += written;
    }
    
    return total;
}

}  // namespace vj::parser
