/**
 * @file linter.h
 * @brief VJ Language Linter - Static Analysis for Code Quality
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * The VJ Linter provides static analysis to detect:
 * - Code quality issues (unused variables, dead code)
 * - Style violations (naming conventions, formatting)
 * - Potential bugs (unreachable code, shadowing)
 * - Best practice violations
 *
 * Features:
 * - Configurable rules with severity levels
 * - Auto-fix capabilities for common issues
 * - Custom rule API for extensions
 * - Integration with build system
 */

#ifndef VJ_LINTER_HPP
#define VJ_LINTER_HPP

#include "vj/ast.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// Forward Declarations
// ============================================================================

struct VjLinter;
struct VjLintRule;
struct VjLintDiagnostic;
struct VjLintFix;
struct VjLintConfig;

// ============================================================================
// Lint Severity Levels
// ============================================================================

/**
 * @brief Severity level for lint diagnostics
 */
enum VjLintSeverity {
    VJ_LINT_OFF = 0,        ///< Rule is disabled
    VJ_LINT_INFO = 1,       ///< Informational hint
    VJ_LINT_WARNING = 2,    ///< Warning - doesn't fail build
    VJ_LINT_ERROR = 3,      ///< Error - fails build
};

// ============================================================================
// Lint Rule Categories
// ============================================================================

/**
 * @brief Categories for organizing lint rules
 */
enum VjLintCategory {
    VJ_LINT_CAT_CORRECTNESS,    ///< Potential bugs and errors
    VJ_LINT_CAT_STYLE,          ///< Code style and formatting
    VJ_LINT_CAT_PERFORMANCE,    ///< Performance-related issues
    VJ_LINT_CAT_COMPLEXITY,     ///< Code complexity warnings
    VJ_LINT_CAT_SECURITY,       ///< Security-related issues
    VJ_LINT_CAT_DEPRECATED,     ///< Deprecated usage
    VJ_LINT_CAT_BEST_PRACTICE,  ///< Best practice recommendations
    VJ_LINT_CAT_CUSTOM,         ///< User-defined rules
};

// ============================================================================
// Built-in Rule IDs
// ============================================================================

/**
 * @brief Built-in lint rule identifiers
 */
enum VjLintRuleId {
    // Correctness rules (C001-C099)
    VJ_RULE_UNUSED_VARIABLE = 1001,
    VJ_RULE_UNUSED_FUNCTION = 1002,
    VJ_RULE_UNUSED_PARAMETER = 1003,
    VJ_RULE_UNUSED_IMPORT = 1004,
    VJ_RULE_DEAD_CODE = 1005,
    VJ_RULE_UNREACHABLE_CODE = 1006,
    VJ_RULE_SHADOW_VARIABLE = 1007,
    VJ_RULE_SHADOW_BUILTIN = 1008,
    VJ_RULE_UNDEFINED_REFERENCE = 1009,
    VJ_RULE_TYPE_MISMATCH = 1010,
    VJ_RULE_MISSING_RETURN = 1011,
    VJ_RULE_INFINITE_LOOP = 1012,
    VJ_RULE_EMPTY_BLOCK = 1013,
    VJ_RULE_CONSTANT_CONDITION = 1014,
    VJ_RULE_DUPLICATE_KEY = 1015,
    
    // Style rules (S001-S099)
    VJ_RULE_NAMING_VARIABLE = 2001,      // User-facing VJ naming convention rule (camelCase-first)
    VJ_RULE_NAMING_FUNCTION = 2002,      // User-facing VJ naming convention rule (camelCase-first)
    VJ_RULE_NAMING_TYPE = 2003,          // Types should be PascalCase
    VJ_RULE_NAMING_CONSTANT = 2004,      // Constants should be UPPER_CASE
    VJ_RULE_NAMING_MODULE = 2005,        // Module declaration name should be lowerCamelCase
    VJ_RULE_MAX_LINE_LENGTH = 2006,
    VJ_RULE_MAX_FUNCTION_LENGTH = 2007,
    VJ_RULE_MAX_PARAMETERS = 2008,
    VJ_RULE_TRAILING_WHITESPACE = 2009,
    VJ_RULE_MIXED_INDENTATION = 2010,
    VJ_RULE_MISSING_SEMICOLON = 2011,
    VJ_RULE_EXTRA_SEMICOLON = 2012,
    VJ_RULE_BRACE_STYLE = 2013,
    
    // Performance rules (P001-P099)
    VJ_RULE_INEFFICIENT_LOOP = 3001,
    VJ_RULE_REDUNDANT_OPERATION = 3002,
    VJ_RULE_STRING_CONCAT_LOOP = 3003,
    VJ_RULE_EXPENSIVE_COPY = 3004,
    
    // Complexity rules (X001-X099)
    VJ_RULE_CYCLOMATIC_COMPLEXITY = 4001,
    VJ_RULE_COGNITIVE_COMPLEXITY = 4002,
    VJ_RULE_NESTING_DEPTH = 4003,
    VJ_RULE_FILE_LENGTH = 4004,
    
    // Security rules (SEC001-SEC099)
    VJ_RULE_HARDCODED_SECRET = 5001,
    VJ_RULE_UNSAFE_OPERATION = 5002,
    
    // Best practice rules (BP001-BP099)
    VJ_RULE_PREFER_CONST = 6001,
    VJ_RULE_EXPLICIT_RETURN = 6002,
    VJ_RULE_NO_MAGIC_NUMBERS = 6003,
    VJ_RULE_TODO_COMMENT = 6004,
    VJ_RULE_MISSING_DOC = 6005,
    
    // Custom rule range (starting at 10000)
    VJ_RULE_CUSTOM_BASE = 10000,
    VJ_RULE_CUSTOM_FIRST = VJ_RULE_CUSTOM_BASE + 1,
};

// ============================================================================
// Lint Fix (Auto-fix)
// ============================================================================

/**
 * @brief Text edit for auto-fix
 */
struct VjLintTextEdit {
    size_t start_offset;    ///< Start offset in source
    size_t end_offset;      ///< End offset in source
    const char* new_text;   ///< Replacement text
    size_t new_text_len;    ///< Length of replacement text
};

/**
 * @brief Auto-fix for a lint diagnostic
 */
struct VjLintFix {
    const char* description;        ///< Human-readable fix description
    VjLintTextEdit* edits;          ///< Array of text edits
    size_t edit_count;              ///< Number of edits
    bool is_preferred;              ///< Is this the preferred fix?
};

// ============================================================================
// Lint Diagnostic
// ============================================================================

/**
 * @brief A single lint diagnostic (warning/error)
 */
struct VjLintDiagnostic {
    VjLintRuleId rule_id;           ///< Rule that triggered this
    VjLintSeverity severity;        ///< Severity level
    VjLintCategory category;        ///< Category
    const char* message;            ///< Human-readable message
    const char* file_path;          ///< Source file path
    Location location;              ///< Location in source
    
    // Related information
    Location* related_locations;    ///< Related code locations
    size_t related_count;           ///< Number of related locations
    
    // Auto-fix
    VjLintFix* fixes;               ///< Available auto-fixes
    size_t fix_count;               ///< Number of fixes
    
    // For linked list
    struct VjLintDiagnostic* next;
};

// ============================================================================
// Lint Rule Definition
// ============================================================================

/**
 * @brief Rule check context passed to rule callbacks
 */
struct VjLintContext {
    VjLinter* linter;               ///< Parent linter
    SymbolTable* symbols;           ///< Symbol table
    const char* file_path;          ///< Current file path
    const char* source;             ///< Source code
    size_t source_len;              ///< Source code length
    Arena* arena;                   ///< Memory arena
    void* user_data;                ///< Rule-specific data
};

/**
 * @brief Callback for visiting expressions
 */
using VjLintExprVisitor = void(VjLintContext* ctx, ASTExpr* expr);

/**
 * @brief Callback for visiting statements
 */
using VjLintStmtVisitor = void(VjLintContext* ctx, ASTStmt* stmt);

/**
 * @brief Callback for visiting declarations
 */
using VjLintDeclVisitor = void(VjLintContext* ctx, ASTDecl* decl);

/**
 * @brief Callback for rule initialization
 */
using VjLintRuleInit = void(VjLintContext* ctx);

/**
 * @brief Callback for rule finalization (report accumulated issues)
 */
using VjLintRuleFinalize = void(VjLintContext* ctx);

/**
 * @brief Lint rule definition
 */
struct VjLintRule {
    VjLintRuleId id;                ///< Unique rule ID
    const char* name;               ///< Rule name (e.g., "unused-variable")
    const char* description;        ///< Rule description
    VjLintCategory category;        ///< Rule category
    VjLintSeverity default_severity; ///< Default severity
    
    // Rule callbacks
    VjLintRuleInit* init;           ///< Called before analysis
    VjLintRuleFinalize* finalize;   ///< Called after analysis
    VjLintExprVisitor* visit_expr;  ///< Expression visitor
    VjLintStmtVisitor* visit_stmt;  ///< Statement visitor
    VjLintDeclVisitor* visit_decl;  ///< Declaration visitor
    
    // Configuration
    bool fixable;                   ///< Can this rule auto-fix?
    void* config;                   ///< Rule-specific configuration
};

// ============================================================================
// Lint Configuration
// ============================================================================

/**
 * @brief Rule override in configuration
 */
struct VjLintRuleOverride {
    VjLintRuleId rule_id;           ///< Rule to override
    VjLintSeverity severity;        ///< New severity
    void* options;                  ///< Rule-specific options
};

/**
 * @brief Linter configuration
 */
struct VjLintConfig {
    // Global settings
    VjLintSeverity default_severity; ///< Default severity for all rules
    bool fix_enabled;               ///< Enable auto-fix
    bool strict_mode;               ///< Treat warnings as errors
    
    // File patterns
    const char** include_patterns;  ///< Glob patterns to include
    size_t include_count;
    const char** exclude_patterns;  ///< Glob patterns to exclude
    size_t exclude_count;
    
    // Rule overrides
    VjLintRuleOverride* overrides;  ///< Rule severity overrides
    size_t override_count;
    
    // Style settings
    size_t max_line_length;         ///< Max line length (default: 120)
    size_t max_function_length;     ///< Max function lines (default: 50)
    size_t max_parameters;          ///< Max function parameters (default: 5)
    size_t max_nesting_depth;       ///< Max nesting depth (default: 4)
    size_t max_cyclomatic;          ///< Max cyclomatic complexity (default: 10)
    
    // Naming conventions
    const char* variable_pattern;   ///< Regex for variable names
    const char* function_pattern;   ///< Regex for function names
    const char* type_pattern;       ///< Regex for type names
    const char* constant_pattern;   ///< Regex for constant names
};

// ============================================================================
// Linter Results
// ============================================================================

/**
 * @brief Summary of lint results
 */
struct VjLintSummary {
    size_t files_checked;           ///< Number of files checked
    size_t error_count;             ///< Number of errors
    size_t warning_count;           ///< Number of warnings
    size_t info_count;              ///< Number of info diagnostics
    size_t fixes_applied;           ///< Number of fixes applied
    uint64_t duration_ms;           ///< Duration in milliseconds
};

// ============================================================================
// Linter API
// ============================================================================

/**
 * @brief Create a new linter with default configuration
 * @return New linter instance
 */
VjLinter* vj_linter_create(void);

/**
 * @brief Create a linter with custom configuration
 * @param config Configuration settings
 * @return New linter instance
 */
VjLinter* vj_linter_create_with_config(const VjLintConfig* config);

/**
 * @brief Destroy a linter and free resources
 * @param linter Linter to destroy
 */
void vj_linter_destroy(VjLinter* linter);

/**
 * @brief Load configuration from a file (vjlint.json or .vjlintrc)
 * @param linter Linter instance
 * @param path Path to configuration file
 * @return true if loaded successfully
 */
bool vj_linter_load_config(VjLinter* linter, const char* path);

/**
 * @brief Get the default configuration
 * @return Default configuration
 */
VjLintConfig vj_linter_default_config(void);

// ============================================================================
// Rule Management
// ============================================================================

/**
 * @brief Register a custom lint rule
 * @param linter Linter instance
 * @param rule Rule definition
 * @return true if registered successfully
 */
bool vj_linter_register_rule(VjLinter* linter, const VjLintRule* rule);

/**
 * @brief Enable a rule
 * @param linter Linter instance
 * @param rule_id Rule ID
 * @param severity Severity level
 */
void vj_linter_enable_rule(VjLinter* linter, VjLintRuleId rule_id, VjLintSeverity severity);

/**
 * @brief Disable a rule
 * @param linter Linter instance
 * @param rule_id Rule ID
 */
void vj_linter_disable_rule(VjLinter* linter, VjLintRuleId rule_id);

/**
 * @brief Get a rule by ID
 * @param linter Linter instance
 * @param rule_id Rule ID
 * @return Rule or NULL if not found
 */
const VjLintRule* vj_linter_get_rule(const VjLinter* linter, VjLintRuleId rule_id);

/**
 * @brief Get all registered rules
 * @param linter Linter instance
 * @param count Output: number of rules
 * @return Array of rules
 */
const VjLintRule** vj_linter_get_rules(const VjLinter* linter, size_t* count);

// ============================================================================
// Linting Operations
// ============================================================================

/**
 * @brief Lint a parsed AST
 * @param linter Linter instance
 * @param program AST root node (ASTProgram)
 * @param file_path Source file path
 * @param source Source code
 * @param symbols Optional symbol table
 * @return Linked list of diagnostics
 */
VjLintDiagnostic* vj_linter_check(VjLinter* linter, 
                                  ASTProgram* program,
                                  const char* file_path,
                                  const char* source,
                                  SymbolTable* symbols);

/**
 * @brief Lint source code (parses and checks)
 * @param linter Linter instance
 * @param source Source code
 * @param source_len Source code length
 * @param file_path Source file path
 * @return Linked list of diagnostics
 */
VjLintDiagnostic* vj_linter_check_source(VjLinter* linter,
                                          const char* source,
                                          size_t source_len,
                                          const char* file_path);

/**
 * @brief Lint a file
 * @param linter Linter instance
 * @param file_path Path to file
 * @return Linked list of diagnostics
 */
VjLintDiagnostic* vj_linter_check_file(VjLinter* linter, const char* file_path);

/**
 * @brief Lint multiple files
 * @param linter Linter instance
 * @param file_paths Array of file paths
 * @param file_count Number of files
 * @return Linked list of diagnostics
 */
VjLintDiagnostic* vj_linter_check_files(VjLinter* linter,
                                         const char** file_paths,
                                         size_t file_count);

/**
 * @brief Get lint summary
 * @param linter Linter instance
 * @return Summary of lint results
 */
VjLintSummary vj_linter_get_summary(const VjLinter* linter);

/**
 * @brief Clear all diagnostics
 * @param linter Linter instance
 */
void vj_linter_clear(VjLinter* linter);

// ============================================================================
// Auto-Fix Operations
// ============================================================================

/**
 * @brief Apply all available fixes to source
 * @param linter Linter instance
 * @param source Source code
 * @param source_len Source code length
 * @param diagnostics Diagnostics with fixes
 * @param result_len Output: result length
 * @return Fixed source code (caller must free)
 */
char* vj_linter_apply_fixes(VjLinter* linter,
                            const char* source,
                            size_t source_len,
                            VjLintDiagnostic* diagnostics,
                            size_t* result_len);

/**
 * @brief Apply fixes and write to file
 * @param linter Linter instance
 * @param file_path Path to file
 * @param diagnostics Diagnostics with fixes
 * @return true if file was modified
 */
bool vj_linter_fix_file(VjLinter* linter,
                        const char* file_path,
                        VjLintDiagnostic* diagnostics);

// ============================================================================
// Diagnostic Reporting
// ============================================================================

/**
 * @brief Report a diagnostic from within a rule
 * @param ctx Lint context
 * @param rule_id Rule ID
 * @param severity Severity level
 * @param location Source location
 * @param message Format string
 * @param ... Format arguments
 */
void vj_lint_report(VjLintContext* ctx,
                    VjLintRuleId rule_id,
                    VjLintSeverity severity,
                    Location location,
                    const char* message, ...);

/**
 * @brief Report a diagnostic with auto-fix
 * @param ctx Lint context
 * @param rule_id Rule ID
 * @param severity Severity level
 * @param location Source location
 * @param message Message
 * @param fix Fix to apply
 */
void vj_lint_report_with_fix(VjLintContext* ctx,
                             VjLintRuleId rule_id,
                             VjLintSeverity severity,
                             Location location,
                             const char* message,
                             const VjLintFix* fix);

/**
 * @brief Create a text edit for auto-fix
 * @param ctx Lint context
 * @param start Start offset
 * @param end End offset
 * @param text Replacement text
 * @return Text edit
 */
VjLintTextEdit vj_lint_make_edit(VjLintContext* ctx,
                                  size_t start,
                                  size_t end,
                                  const char* text);

/**
 * @brief Create a fix with multiple edits
 * @param ctx Lint context
 * @param description Fix description
 * @param edits Array of edits
 * @param edit_count Number of edits
 * @return Fix structure
 */
VjLintFix* vj_lint_make_fix(VjLintContext* ctx,
                            const char* description,
                            VjLintTextEdit* edits,
                            size_t edit_count);

// ============================================================================
// Diagnostic Output
// ============================================================================

/**
 * @brief Output format for diagnostics
 */
enum VjLintOutputFormat {
    VJ_LINT_OUTPUT_TEXT,        ///< Human-readable text
    VJ_LINT_OUTPUT_JSON,        ///< JSON format
    VJ_LINT_OUTPUT_CHECKSTYLE,  ///< Checkstyle XML format
    VJ_LINT_OUTPUT_SARIF,       ///< SARIF format
    VJ_LINT_OUTPUT_GITHUB,      ///< GitHub Actions format
};

/**
 * @brief Format diagnostics for output
 * @param diagnostics Linked list of diagnostics
 * @param format Output format
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @return Number of bytes written
 */
size_t vj_linter_format_diagnostics(VjLintDiagnostic* diagnostics,
                                    VjLintOutputFormat format,
                                    char* buffer,
                                    size_t buffer_size);

/**
 * @brief Print diagnostics to stdout
 * @param diagnostics Linked list of diagnostics
 * @param format Output format
 * @param use_color Use ANSI color codes
 */
void vj_linter_print_diagnostics(VjLintDiagnostic* diagnostics,
                                  VjLintOutputFormat format,
                                  bool use_color);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * @brief Get rule name from ID
 * @param rule_id Rule ID
 * @return Rule name or NULL
 */
const char* vj_lint_rule_name(VjLintRuleId rule_id);

/**
 * @brief Get severity name
 * @param severity Severity level
 * @return Severity name
 */
const char* vj_lint_severity_name(VjLintSeverity severity);

/**
 * @brief Get category name
 * @param category Category
 * @return Category name
 */
const char* vj_lint_category_name(VjLintCategory category);

/**
 * @brief Check if identifier follows naming convention
 * @param name Identifier name
 * @param convention Convention type
 * @return true if name follows convention
 */
bool vj_lint_check_naming(const char* name, VjLintRuleId convention);

/**
 * @brief Free a diagnostic list
 * @param diagnostics Linked list of diagnostics
 */
void vj_linter_free_diagnostics(VjLintDiagnostic* diagnostics);

#endif // VJ_LINTER_H
