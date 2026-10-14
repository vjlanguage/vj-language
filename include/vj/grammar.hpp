/**
 * @file grammar.hpp
 * @brief Grammar representation for LL(*) parser
 * 
 * Defines data structures for representing context-free grammar rules,
 * alternatives, and elements. Used by the LL(*) parser to build lookahead
 * DFAs and predict alternatives.
 */

#ifndef VJ_GRAMMAR_HPP
#define VJ_GRAMMAR_HPP

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "vj/arena.hpp"
#include "token.hpp"

#include "vj/lexer/token_type.hpp"
namespace vj::lexer {
// The complete definition is required by C++ consumers that name
// GrammarTokenKind enumerators directly.
}
using GrammarTokenKind = vj::lexer::TokenType;

// These anonymous C unions/structs are part of the public ABI layout. Clang
// diagnoses their intentional C-compatible spelling when parsed as C++.
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wgnu-anonymous-struct"
#pragma clang diagnostic ignored "-Wnested-anon-types"
#endif

// Grammar-local token type. Keep the VJ prefix: Windows exposes a global
// TokenType enum that otherwise collides with this public C header.
using VJGrammarTokenType = VJTokenType;

// Forward declarations
struct Grammar;
struct GrammarRule;
struct Alternative;
struct RuleElement;
struct ASTNode;
struct LLStarParser;
struct GrammarRuleContext;
struct AlternativeContext;
struct GrammarContext;
struct RuleElementContext;


/**
 * @brief Type of grammar rule element
 */
enum class ElementType : uint8_t {
    TOKEN,        // Terminal: expect specific token type
    RULE_REF,     // Non-terminal: reference to another rule
    OPTIONAL,     // Optional: element?
    STAR,         // Zero or more: element*
    PLUS,         // One or more: element+
    SEQUENCE,     // Sequence: element1 element2 ...
    CHOICE,       // Choice: element1 | element2 | ...
};

enum class GrammarAlternativeOwnership : uint8_t {
    INFERRED = 0,
    AST,
    LIST,
};

/**
 * @brief Action function type for building AST nodes
 * 
 * Called when an alternative is successfully matched. Receives the parser
 * and the elements that were matched, returns the constructed AST node.
 * 
 * @param parser The LL(*) parser
 * @param elements Matched elements
 * @param element_count Number of elements
 * @return Constructed AST node (or NULL on error)
 */
/** Zero-allocation C++ callable wrapper for alternative AST actions. */
class ActionCallback {
   public:
    using Function = ASTNode*(LLStarParser* parser, ASTNode** elements,
                              int element_count);

    constexpr ActionCallback() noexcept = default;
    constexpr ActionCallback(decltype(nullptr)) noexcept {}
    constexpr ActionCallback(Function* function) noexcept : function_(function) {}

    ASTNode* operator()(LLStarParser* parser, ASTNode** elements,
                        int element_count) const {
        return function_ ? function_(parser, elements, element_count) : nullptr;
    }
    explicit constexpr operator bool() const noexcept {
        return function_ != nullptr;
    }

    [[nodiscard]] constexpr bool matches(Function* function) const noexcept {
        return function_ == function;
    }

   private:
    Function* function_ = nullptr;
};

/** Zero-allocation C++ callable wrapper for direct grammar-rule actions. */
class DirectActionCallback {
   public:
    using Function = ASTNode*(LLStarParser* parser);

    constexpr DirectActionCallback() noexcept = default;
    constexpr DirectActionCallback(decltype(nullptr)) noexcept {}
    constexpr DirectActionCallback(Function* function) noexcept : function_(function) {}

    ASTNode* operator()(LLStarParser* parser) const {
        return function_ ? function_(parser) : nullptr;
    }
    explicit constexpr operator bool() const noexcept {
        return function_ != nullptr;
    }

    [[nodiscard]] constexpr bool matches(Function* function) const noexcept {
        return function_ == function;
    }

   private:
    Function* function_ = nullptr;
};

using ActionFn = ActionCallback;
using RuleDirectActionFn = DirectActionCallback;

/**
 * @brief A single element in a grammar alternative
 */
struct RuleElement {
    RuleElementContext* context;  // Parser-private C++ payload state
};

/**
 * @brief A single alternative (production) in a grammar rule
 * 
 * Example: "for '(' for_init ';' expr ';' expr ')' block"
 */
struct Alternative {
    AlternativeContext* context;  // Parser-private C++ growth/ownership state
};

/**
 * @brief A grammar rule with one or more alternatives
 * 
 * Example:
 * for_stmt
 *   : 'for' '(' for_init ';' expr ';' expr ')' block  // Alt 0
 *   | 'for' pattern 'in' expr block                    // Alt 1
 *   ;
 */
struct GrammarRule {
    GrammarRuleContext* context;  // Parser-private C++ analysis state
};

/**
 * @brief Complete grammar with all rules
 */
struct Grammar {
    GrammarContext* context;   // Parser-private C++ growth state
};

/**
 * @brief Structural reachability report for an executable grammar graph.
 *
 * Recursive cycles are reported for inspection but do not by themselves make
 * the graph incomplete: recursive expression and type productions are valid.
 */
struct GrammarGraphReport {
    int root_rule_id;
    int registered_rule_count;
    int reachable_rule_count;
    int unreachable_rule_count;
    int invalid_reference_count;
    int empty_rule_count;
    int empty_alternative_count;
    int epsilon_alternative_count;
    int recursive_cycle_count;
    int passthrough_alternative_count;
    int token_only_alternative_count;
    int ast_owner_alternative_count;
    int list_owner_alternative_count;
    int unowned_alternative_count;
    int first_unreachable_rule_id;
    int first_invalid_reference_rule_id;
    int first_empty_rule_id;
    int first_empty_alternative_rule_id;
    int first_unowned_rule_id;
    int first_unowned_alternative_index;
    int unowned_rule_ids[64];
    int unowned_alternative_indices[64];
    bool is_complete;
};

// ============================================================================
// Grammar Construction API
// ============================================================================

/**
 * @brief Create a new empty grammar
 */
Grammar* grammar_create(Arena* arena);

/**
 * @brief Add a rule to the grammar
 * @return Rule ID
 */
int grammar_add_rule(Grammar* grammar, GrammarRule* rule);

/**
 * @brief Find a rule by name
 * @return Rule or NULL if not found
 */
GrammarRule* grammar_find_rule(Grammar* grammar, const char* name);

/**
 * @brief Get a rule by ID
 */
GrammarRule* grammar_get_rule(Grammar* grammar, int rule_id);

/**
 * @brief Compute first and follow sets for all rules
 */
void grammar_compute_sets(Grammar* grammar);

/**
 * @brief Predict a unique alternative from the grammar-derived FIRST sets.
 *
 * Returns -1 when no alternative starts with the token or when multiple
 * alternatives share it and require additional lookahead/context.
 */
int grammar_predict_unique_alternative(Grammar* grammar, int rule_id,
                                       VJGrammarTokenType token_type);

/**
 * @brief Destroy grammar (if not using arena)
 */
void grammar_destroy(Grammar* grammar);

// ============================================================================
// Rule Construction API
// ============================================================================

/**
 * @brief Create a new grammar rule
 */
GrammarRule* rule_create(Arena* arena, const char* name, int rule_id);

/**
 * @brief Add an alternative to a rule
 */
void rule_add_alternative(GrammarRule* rule, Alternative* alt);

/**
 * @brief Set the executable direct parser that owns this rule's AST result.
 */
void rule_set_direct_action(GrammarRule* rule, RuleDirectActionFn action);

/**
 * @brief Create a rule with alternatives
 */
GrammarRule* rule_new(Arena* arena, const char* name, int alt_count, Alternative** alts);

// ============================================================================
// Alternative Construction API
// ============================================================================

/**
 * @brief Create a new alternative
 */
Alternative* alternative_create(Arena* arena);

/**
 * @brief Add an element to an alternative
 */
void alternative_add(Alternative* alt, RuleElement* element);

/**
 * @brief Set the action function for an alternative
 */
void alternative_set_action(Alternative* alt, ActionFn action);

/**
 * @brief Set an action that owns a variable-length AST child list.
 */
void alternative_set_list_action(Alternative* alt, ActionFn action);

/**
 * @brief Set the label for an alternative (optional)
 */
void alternative_set_label(Alternative* alt, const char* label);

// ============================================================================
// Element Construction API
// ============================================================================

/**
 * @brief Create a token element
 */
RuleElement* element_token(Arena* arena, VJGrammarTokenType type);

/**
 * @brief Create a token element with specific text
 */
RuleElement* element_token_text(Arena* arena, VJGrammarTokenType type, const char* text);

/**
 * @brief Create a rule reference element
 */
RuleElement* element_rule_ref(Arena* arena, int rule_id);

/**
 * @brief Create a rule reference element (by pointer)
 */
RuleElement* element_rule(Arena* arena, GrammarRule* rule);

/**
 * @brief Create an optional element (element?)
 */
RuleElement* element_optional(Arena* arena, RuleElement* sub);

/**
 * @brief Create a star element (element*)
 */
RuleElement* element_star(Arena* arena, RuleElement* sub);

/**
 * @brief Create a plus element (element+)
 */
RuleElement* element_plus(Arena* arena, RuleElement* sub);

/**
 * @brief Create a sequence element
 */
RuleElement* element_sequence(Arena* arena, int count, RuleElement** elements);

/**
 * @brief Create a choice element
 */
RuleElement* element_choice(Arena* arena, int count, RuleElement** elements);

// Convenience macros for sequence/choice
#define SEQ(...) element_sequence_va(arena, __VA_ARGS__, NULL)
#define CHOICE(...) element_choice_va(arena, __VA_ARGS__, NULL)

/**
 * @brief Create sequence from variadic args (NULL-terminated)
 */
RuleElement* element_sequence_va(Arena* arena, ...);

/**
 * @brief Create choice from variadic args (NULL-terminated)
 */
RuleElement* element_choice_va(Arena* arena, ...);

// ============================================================================
// Analysis & Queries
// ============================================================================

/**
 * @brief Check if element can match empty string
 */
bool element_is_nullable(RuleElement* element, Grammar* grammar);

/**
 * @brief Compute first set for an element
 */
void element_compute_first(RuleElement* element, Grammar* grammar, 
                           int* first_set, int* size);

/**
 * @brief Check if rule is left-recursive
 */
bool rule_is_left_recursive(GrammarRule* rule, Grammar* grammar);

/**
 * @brief Pretty-print a rule (for debugging)
 */
void rule_print(GrammarRule* rule);

/**
 * @brief Pretty-print an alternative
 */
void alternative_print(Alternative* alt);

/**
 * @brief Pretty-print an element
 */
void element_print(RuleElement* element);

/**
 * @brief Pretty-print entire grammar
 */
void grammar_print(Grammar* grammar);

// ============================================================================
// Validation
// ============================================================================

/**
 * @brief Validate grammar for correctness
 * 
 * Checks:
 * - All rule references are valid
 * - No undefined rules
 * - Left recursion detection
 * 
 * @return true if valid, false otherwise
 */
bool grammar_validate(Grammar* grammar);

/**
 * @brief Strict mode validation with additional checks
 * 
 * In addition to basic validation, checks:
 * - First set conflicts between alternatives
 * - Unreachable alternatives
 * - List rule structure (arg_list, generic_params, etc.)
 * 
 * @return true if valid, false otherwise
 */
bool grammar_validate_strict(Grammar* grammar);

/**
 * @brief Analyze rule reachability and structural completeness from one root.
 *
 * @return false only when the arguments are invalid; otherwise fills report.
 */
bool grammar_analyze_graph(Grammar* grammar, int root_rule_id,
                           GrammarGraphReport* report);

/**
 * @brief Return true when every registered rule is reachable and structurally
 * complete from root_rule_id.
 */
bool grammar_validate_reachability(Grammar* grammar, int root_rule_id);

/**
 * @brief Get validation error messages
 * @return String containing all validation errors
 */
const char* grammar_get_validation_errors(void);

#if defined(__clang__)
#pragma clang diagnostic pop
#endif

#endif // VJ_GRAMMAR_H
