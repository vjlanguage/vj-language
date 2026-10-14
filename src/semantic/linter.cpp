/**
 * @file linter.c
 * @brief VJ Language Linter Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include <algorithm>
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include <cstdint>
#include <ctime>
#include "../utils/vj_alloc.hpp"
#include "vj/token.hpp"
#include "vj/ast.hpp"
#include "vj/ast_visitor.hpp"
using enum ASTVisitorResult;
using enum ASTVisitorOrder;
#include "vj/symbol_table.hpp"
#include "vj/preprocessor.hpp"
#include "vj/linter.hpp"
#include "vj/arena.hpp"
#include "vj/hashtable.hpp"

#include "vj/parser/parser_session.hpp"
#include "vj/parser/ast_visitor_view.hpp"
#include "vj/linter_impl.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <time.h>
#include "vendor/yyjson/src/yyjson.h"

#define vj_linter_create vj_linter_create_impl
#define vj_linter_create_with_config vj_linter_create_with_config_impl
#define vj_linter_destroy vj_linter_destroy_impl
#define vj_linter_load_config vj_linter_load_config_impl
#define vj_linter_default_config vj_linter_default_config_impl
#define vj_linter_register_rule vj_linter_register_rule_impl
#define vj_linter_enable_rule vj_linter_enable_rule_impl
#define vj_linter_disable_rule vj_linter_disable_rule_impl
#define vj_linter_get_rule vj_linter_get_rule_impl
#define vj_linter_get_rules vj_linter_get_rules_impl
#define vj_linter_check vj_linter_check_impl
#define vj_linter_check_source vj_linter_check_source_impl
#define vj_linter_check_file vj_linter_check_file_impl
#define vj_linter_check_files vj_linter_check_files_impl
#define vj_linter_get_summary vj_linter_get_summary_impl
#define vj_linter_clear vj_linter_clear_impl
#define vj_linter_apply_fixes vj_linter_apply_fixes_impl
#define vj_linter_fix_file vj_linter_fix_file_impl
#define vj_lint_report vj_lint_report_impl
#define vj_lint_report_with_fix vj_lint_report_with_fix_impl
#define vj_lint_make_edit vj_lint_make_edit_impl
#define vj_lint_make_fix vj_lint_make_fix_impl
#define vj_linter_format_diagnostics vj_linter_format_diagnostics_impl
#define vj_linter_print_diagnostics vj_linter_print_diagnostics_impl
#define vj_lint_rule_name vj_lint_rule_name_impl
#define vj_lint_severity_name vj_lint_severity_name_impl
#define vj_lint_category_name vj_lint_category_name_impl
#define vj_lint_check_naming vj_lint_check_naming_impl
#define vj_linter_free_diagnostics vj_linter_free_diagnostics_impl

// ============================================================================
// String Duplication Helpers (arena-based)
// ============================================================================

static char* arena_strdup(Arena* arena, const char* str) {
    if (!arena || !str) {
        return nullptr;
    }
    size_t const len = strlen(str) + 1;
    char* result = static_cast<char*>(arena_alloc(arena, len));
    if (result) {
        memcpy(result, str, len);
    }
    return result;
}

static char* arena_strndup(Arena* arena, const char* str, size_t n) {
    if (!arena || !str) {
        return nullptr;
    }
    size_t len = strlen(str);
    len = std::min(len, n);
    char* result = static_cast<char*>(arena_alloc(arena, len + 1));
    if (result) {
        memcpy(result, str, len);
        result[len] = '\0';
    }
    return result;
}

// ============================================================================
// Internal Structures
// ============================================================================

#define MAX_RULES 256
#define MAX_DIAGNOSTICS 4096

/**
 * @brief Tracked variable for usage analysis
 */
struct TrackedSymbol {
    const char* name;
    size_t name_len;
    Location definition;
    bool is_used;
    bool is_parameter;
    bool is_assigned;
    struct TrackedSymbol* next;
};

/**
 * @brief Rule state with severity override
 */
struct RuleState {
    VjLintRule rule;
    VjLintSeverity severity;
    bool enabled;
};

/**
 * @brief Linter instance
 */
struct VjLinter {
    Arena* arena;
    VjLintConfig config;

    // Rules
    RuleState rules[MAX_RULES];
    size_t rule_count;
    HashTable* rule_by_id;

    // Diagnostics
    VjLintDiagnostic* diagnostics;
    VjLintDiagnostic* diagnostics_tail;
    size_t diagnostic_count;

    // Summary
    VjLintSummary summary;

    // Symbol tracking for unused variable detection
    TrackedSymbol* tracked_symbols;
    int scope_depth;
};

// ============================================================================
// Rule Name Mappings
// ============================================================================

namespace vj::semantic {

struct BuiltinRuleInfo {
    VjLintRuleId id;
    const char* name;
    const char* description;
    VjLintCategory category;
    VjLintSeverity default_severity;
};

static const BuiltinRuleInfo BUILTIN_RULE_INFO[] = {
    // Correctness
    {VJ_RULE_UNUSED_VARIABLE, "unused-variable", "Variable is declared but never used",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_UNUSED_FUNCTION, "unused-function", "Function is declared but never called",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_UNUSED_PARAMETER, "unused-parameter", "Parameter is declared but never used",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_UNUSED_IMPORT, "unused-import", "Import is declared but never used",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_DEAD_CODE, "dead-code", "Code that can never be executed", VJ_LINT_CAT_CORRECTNESS,
     VJ_LINT_WARNING},
    {VJ_RULE_UNREACHABLE_CODE, "unreachable-code", "Code after return/break/continue",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_SHADOW_VARIABLE, "shadow-variable", "Variable shadows another in outer scope",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_SHADOW_BUILTIN, "shadow-builtin", "Variable shadows a builtin name",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_EMPTY_BLOCK, "empty-block", "Block statement is empty", VJ_LINT_CAT_CORRECTNESS,
     VJ_LINT_INFO},
    {VJ_RULE_CONSTANT_CONDITION, "constant-condition", "Condition is always true or false",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_WARNING},
    {VJ_RULE_MISSING_RETURN, "missing-return", "Function may not return a value",
     VJ_LINT_CAT_CORRECTNESS, VJ_LINT_ERROR},

    // Style
    {VJ_RULE_NAMING_VARIABLE, "naming-variable", "Variable name should be lowerCamelCase",
     VJ_LINT_CAT_STYLE, VJ_LINT_INFO},
    {VJ_RULE_NAMING_FUNCTION, "naming-function", "Function name should be lowerCamelCase",
     VJ_LINT_CAT_STYLE, VJ_LINT_INFO},
    {VJ_RULE_NAMING_MODULE, "naming-module", "Module name should be lowerCamelCase",
     VJ_LINT_CAT_STYLE, VJ_LINT_INFO},
    {VJ_RULE_NAMING_TYPE, "naming-type", "Type name should be PascalCase", VJ_LINT_CAT_STYLE,
     VJ_LINT_INFO},
    {VJ_RULE_NAMING_CONSTANT, "naming-constant", "Constant should be UPPER_CASE", VJ_LINT_CAT_STYLE,
     VJ_LINT_INFO},
    {VJ_RULE_MAX_LINE_LENGTH, "max-line-length", "Line exceeds maximum length", VJ_LINT_CAT_STYLE,
     VJ_LINT_INFO},
    {VJ_RULE_MAX_FUNCTION_LENGTH, "max-function-length", "Function exceeds maximum length",
     VJ_LINT_CAT_STYLE, VJ_LINT_INFO},
    {VJ_RULE_MAX_PARAMETERS, "max-parameters", "Function has too many parameters",
     VJ_LINT_CAT_STYLE, VJ_LINT_INFO},

    // Complexity
    {VJ_RULE_CYCLOMATIC_COMPLEXITY, "cyclomatic-complexity",
     "Function has high cyclomatic complexity", VJ_LINT_CAT_COMPLEXITY, VJ_LINT_WARNING},
    {VJ_RULE_NESTING_DEPTH, "nesting-depth", "Code has excessive nesting depth",
     VJ_LINT_CAT_COMPLEXITY, VJ_LINT_WARNING},

    // Best practice
    {VJ_RULE_PREFER_CONST, "prefer-const", "Variable never reassigned, use const",
     VJ_LINT_CAT_BEST_PRACTICE, VJ_LINT_INFO},
    {VJ_RULE_NO_MAGIC_NUMBERS, "no-magic-numbers", "Avoid magic numbers, use named constants",
     VJ_LINT_CAT_BEST_PRACTICE, VJ_LINT_INFO},
    {VJ_RULE_TODO_COMMENT, "todo-comment", "TODO/FIXME comment found", VJ_LINT_CAT_BEST_PRACTICE,
     VJ_LINT_INFO},

    {(VjLintRuleId)0, nullptr, nullptr, (VjLintCategory)0, (VjLintSeverity)0}  // Sentinel
};

// ============================================================================
// Helper Functions
// ============================================================================

static uint64_t get_time_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>((static_cast<uint64_t>(ts.tv_sec) * 1000ULL) +
                                 (static_cast<uint64_t>(ts.tv_nsec) / 1000000ULL));
}

static bool is_lower_camel_case(const char* name, size_t len) {
    if (len == 0) {
        return false;
    }
    if (name[0] < 'a' || name[0] > 'z') {
        return false;
    }

    for (size_t i = 1; i < len; i++) {
        char const c = name[i];
        if (c == '_') {
            return false;
        }
    }
    return true;
}

static bool is_pascal_case(const char* name, size_t len) {
    if (len == 0) {
        return false;
    }
    if (name[0] < 'A' || name[0] > 'Z') {
        return false;  // Must start uppercase
    }

    for (size_t i = 0; i < len; i++) {
        char const c = name[i];
        if (c == '_') {
            return false;  // No underscores
        }
    }
    return true;
}

static bool is_upper_case(const char* name, size_t len) {
    if (len == 0) {
        return false;
    }

    for (size_t i = 0; i < len; i++) {
        char const c = name[i];
        if (c >= 'a' && c <= 'z') {
            return false;  // No lowercase
        }
    }
    return true;
}

static TrackedSymbol* find_tracked_symbol(VjLinter* linter, const char* name, size_t len) {
    TrackedSymbol* sym = linter->tracked_symbols;
    while (sym) {
        if (sym->name_len == len && strncmp(sym->name, name, len) == 0) {
            return sym;
        }
        sym = sym->next;
    }
    return nullptr;
}

static TrackedSymbol* add_tracked_symbol(VjLinter* linter, const char* name, size_t len,
                                         Location loc, bool is_param) {
    TrackedSymbol* sym =
        static_cast<TrackedSymbol*>(arena_alloc(linter->arena, sizeof(TrackedSymbol)));
    sym->name = arena_strndup(linter->arena, name, len);
    sym->name_len = len;
    sym->definition = loc;
    sym->is_used = false;
    sym->is_parameter = is_param;
    sym->is_assigned = false;
    sym->next = linter->tracked_symbols;
    linter->tracked_symbols = sym;
    return sym;
}

// ============================================================================
// Diagnostic Creation
// ============================================================================

static void add_diagnostic(VjLinter* linter, VjLintRuleId rule_id, VjLintSeverity severity,
                           VjLintCategory category, const char* file_path, Location location,
                           const char* message) {
    VjLintDiagnostic* diag =
        static_cast<VjLintDiagnostic*>(arena_alloc(linter->arena, sizeof(VjLintDiagnostic)));
    memset(diag, 0, sizeof(VjLintDiagnostic));

    diag->rule_id = rule_id;
    diag->severity = severity;
    diag->category = category;
    diag->message = arena_strdup(linter->arena, message);
    diag->file_path = file_path ? arena_strdup(linter->arena, file_path) : nullptr;
    diag->location = location;
    diag->next = nullptr;

    // Add to linked list
    if (linter->diagnostics_tail) {
        linter->diagnostics_tail->next = diag;
    } else {
        linter->diagnostics = diag;
    }
    linter->diagnostics_tail = diag;
    linter->diagnostic_count++;

    // Update summary
    switch (severity) {
        case VJ_LINT_ERROR:
            linter->summary.error_count++;
            break;
        case VJ_LINT_WARNING:
            linter->summary.warning_count++;
            break;
        case VJ_LINT_INFO:
            linter->summary.info_count++;
            break;
        default:
            break;
    }
}

// ============================================================================
// Rule: Unused Variable Detection
// ============================================================================

static void track_variable_decl(VjLinter* linter, const char* name, size_t len, Location loc,
                                bool is_param) {
    // Check for shadowing
    TrackedSymbol const* existing = find_tracked_symbol(linter, name, len);
    if (existing) {
        // Check if enabled
        for (size_t i = 0; i < linter->rule_count; i++) {
            if (linter->rules[i].rule.id == VJ_RULE_SHADOW_VARIABLE && linter->rules[i].enabled) {
                char msg[256];
                snprintf(msg, sizeof(msg), "'%.*s' shadows variable from outer scope (line %zu)",
                         (int)len, name, existing->definition.line);
                add_diagnostic(linter, VJ_RULE_SHADOW_VARIABLE, linter->rules[i].severity,
                               VJ_LINT_CAT_CORRECTNESS, nullptr, loc, msg);
                break;
            }
        }
    }

    add_tracked_symbol(linter, name, len, loc, is_param);
}

static void mark_variable_used(VjLinter* linter, const char* name, size_t len) {
    TrackedSymbol* sym = find_tracked_symbol(linter, name, len);
    if (sym) {
        sym->is_used = true;
    }
}

static void report_unused_variables(VjLinter* linter, const char* file_path) {
    TrackedSymbol const* sym = linter->tracked_symbols;
    while (sym) {
        if (!sym->is_used) {
            VjLintRuleId const rule_id =
                sym->is_parameter ? VJ_RULE_UNUSED_PARAMETER : VJ_RULE_UNUSED_VARIABLE;
            VjLintSeverity severity = VJ_LINT_WARNING;

            // Find rule to get severity
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == rule_id && linter->rules[i].enabled) {
                    severity = linter->rules[i].severity;

                    char msg[256];
                    if (sym->is_parameter) {
                        snprintf(msg, sizeof(msg), "Parameter '%s' is never used", sym->name);
                    } else {
                        snprintf(msg, sizeof(msg), "Variable '%s' is declared but never used",
                                 sym->name);
                    }

                    add_diagnostic(linter, rule_id, severity, VJ_LINT_CAT_CORRECTNESS, file_path,
                                   sym->definition, msg);
                    break;
                }
            }
        }
        sym = sym->next;
    }
}

// ============================================================================
// AST Visitor Callbacks for Lint Analysis
// ============================================================================

struct LintVisitorContext {
    VjLinter* linter;
    const char* file_path;
    const char* source;
    size_t source_len;
    bool in_function;
    int nesting_depth;
    int max_nesting;
    int cyclomatic_complexity;
    bool after_return;
};

static ASTVisitorResult lint_visit_expr(ASTExpr* expr, LintVisitorContext* vctx) {
    VjLinter* linter = vctx->linter;

    if (!expr) {
        return AST_VISIT_CONTINUE;
    }

    switch (expr->type) {
        case EXPR_IDENTIFIER: {
            // Mark variable as used
            mark_variable_used(linter, expr->as.identifier.name, expr->as.identifier.length);
            break;
        }

        case EXPR_INTEGER: {
            // Check for magic numbers
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == VJ_RULE_NO_MAGIC_NUMBERS &&
                    linter->rules[i].enabled) {
                    int64_t const val = expr->as.integer_lit.value;
                    // Allow common non-magic numbers: 0, 1, 2, -1
                    if (val != 0 && val != 1 && val != 2 && val != -1) {
                        char msg[128];
                        snprintf(msg, sizeof(msg),
                                 "Magic number %lld, consider using a named constant",
                                 (long long)val);
                        add_diagnostic(linter, VJ_RULE_NO_MAGIC_NUMBERS, linter->rules[i].severity,
                                       VJ_LINT_CAT_BEST_PRACTICE, vctx->file_path, expr->location,
                                       msg);
                    }
                    break;
                }
            }
            break;
        }

        case EXPR_BINARY: {
            // Increment cyclomatic complexity for logical operators
            if (expr->as.binary.op == ASTTokenKind::AND ||
                expr->as.binary.op == ASTTokenKind::OR) {
                vctx->cyclomatic_complexity++;
            }
            break;
        }

        default:
            break;
    }

    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult lint_visit_stmt(ASTStmt* stmt, LintVisitorContext* vctx) {
    VjLinter* linter = vctx->linter;

    if (!stmt) {
        return AST_VISIT_CONTINUE;
    }

    // Check for unreachable code
    if (vctx->after_return) {
        for (size_t i = 0; i < linter->rule_count; i++) {
            if (linter->rules[i].rule.id == VJ_RULE_UNREACHABLE_CODE && linter->rules[i].enabled) {
                add_diagnostic(linter, VJ_RULE_UNREACHABLE_CODE, linter->rules[i].severity,
                               VJ_LINT_CAT_CORRECTNESS, vctx->file_path, stmt->location,
                               "Unreachable code after return statement");
                break;
            }
        }
    }

    switch (stmt->type) {
        case STMT_BLOCK: {
            vctx->nesting_depth++;
            vctx->max_nesting = std::max(vctx->nesting_depth, vctx->max_nesting);

            // Check for empty block
            if (stmt->as.block.count == 0) {
                for (size_t i = 0; i < linter->rule_count; i++) {
                    if (linter->rules[i].rule.id == VJ_RULE_EMPTY_BLOCK &&
                        linter->rules[i].enabled) {
                        add_diagnostic(linter, VJ_RULE_EMPTY_BLOCK, linter->rules[i].severity,
                                       VJ_LINT_CAT_CORRECTNESS, vctx->file_path, stmt->location,
                                       "Empty block statement");
                        break;
                    }
                }
            }
            break;
        }

        case STMT_IF: {
            vctx->cyclomatic_complexity++;

            // Check for constant condition
            ASTExpr const* condition = stmt->as.if_stmt.condition;
            while (condition && condition->type == EXPR_GROUPING) {
                condition = condition->as.grouping.expr;
            }
            if (condition && condition->type == EXPR_BOOL) {
                for (size_t i = 0; i < linter->rule_count; i++) {
                    if (linter->rules[i].rule.id == VJ_RULE_CONSTANT_CONDITION &&
                        linter->rules[i].enabled) {
                        bool const val = condition->as.bool_lit.value;
                        char msg[128];
                        snprintf(msg, sizeof(msg), "Condition is always %s",
                                 val ? "true" : "false");
                        add_diagnostic(linter, VJ_RULE_CONSTANT_CONDITION,
                                       linter->rules[i].severity, VJ_LINT_CAT_CORRECTNESS,
                                       vctx->file_path, stmt->as.if_stmt.condition->location, msg);
                        break;
                    }
                }
            }
            break;
        }

        case STMT_WHILE:
        case STMT_FOR:
            vctx->cyclomatic_complexity++;
            break;

        case STMT_RETURN:
        case STMT_THROW:
            // Similar to return - execution stops
            vctx->after_return = true;
            break;

        case STMT_TRY:
            // Try-catch increases complexity (multiple paths)
            vctx->cyclomatic_complexity +=
                static_cast<int>(stmt->as.try_catch.catch_count);
            break;

        default:
            break;
    }

    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult lint_visit_stmt_post(ASTStmt* stmt, LintVisitorContext* vctx) {

    if (!stmt) {
        return AST_VISIT_CONTINUE;
    }

    if (stmt->type == STMT_BLOCK) {
        vctx->nesting_depth--;
    }

    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult lint_visit_decl(ASTDecl* decl, LintVisitorContext* vctx) { // NOLINT(readability-function-size): declaration linting is one complete rule dispatch.
    VjLinter* linter = vctx->linter;

    if (!decl) {
        return AST_VISIT_CONTINUE;
    }

    switch (decl->type) {
        case DECL_VARIABLE: {
            // Track variable for unused detection
            const char* name = decl->as.var.name;
            size_t const len = decl->as.var.name_length;
            bool const is_const = decl->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST;
            track_variable_decl(linter, name, len, decl->location, false);

            // Check naming convention
            if (is_const) {
                // Constants should be UPPER_CASE
                for (size_t i = 0; i < linter->rule_count; i++) {
                    if (linter->rules[i].rule.id == VJ_RULE_NAMING_CONSTANT &&
                        linter->rules[i].enabled) {
                        if (!is_upper_case(name, len)) {
                            char msg[256];
                            snprintf(msg, sizeof(msg),
                                     "Constant '%.*s' should use UPPER_CASE naming", (int)len,
                                     name);
                            add_diagnostic(linter, VJ_RULE_NAMING_CONSTANT,
                                           linter->rules[i].severity, VJ_LINT_CAT_STYLE,
                                           vctx->file_path, decl->location, msg);
                        }
                        break;
                    }
                }
            } else {
                // Variables should be lowerCamelCase
                for (size_t i = 0; i < linter->rule_count; i++) {
                    if (linter->rules[i].rule.id == VJ_RULE_NAMING_VARIABLE &&
                        linter->rules[i].enabled) {
                        if (!is_lower_camel_case(name, len)) {
                            char msg[256];
                            snprintf(msg, sizeof(msg),
                                     "Variable '%.*s' should use lowerCamelCase naming", (int)len,
                                     name);
                            add_diagnostic(linter, VJ_RULE_NAMING_VARIABLE,
                                           linter->rules[i].severity, VJ_LINT_CAT_STYLE,
                                           vctx->file_path, decl->location, msg);
                        }
                        break;
                    }
                }
            }
            break;
        }

        case DECL_FUNCTION: {
            // Reset function-level state
            vctx->in_function = true;
            vctx->nesting_depth = 0;
            vctx->max_nesting = 0;
            vctx->cyclomatic_complexity = 1;  // Start at 1
            vctx->after_return = false;

            const char* name = decl->as.func.name;
            size_t const len = decl->as.func.name_length;

            // Check function naming
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == VJ_RULE_NAMING_FUNCTION &&
                    linter->rules[i].enabled) {
                    if (!is_lower_camel_case(name, len)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg),
                                 "Function '%.*s' should use lowerCamelCase naming", (int)len,
                                 name);
                        add_diagnostic(linter, VJ_RULE_NAMING_FUNCTION, linter->rules[i].severity,
                                       VJ_LINT_CAT_STYLE, vctx->file_path, decl->location, msg);
                    }
                    break;
                }
            }

            // Check max parameters
            size_t const param_count = decl->as.func.param_count;
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == VJ_RULE_MAX_PARAMETERS &&
                    linter->rules[i].enabled) {
                    if (param_count > linter->config.max_parameters) {
                        char msg[128];
                        snprintf(msg, sizeof(msg), "Function has %zu parameters, maximum is %zu",
                                 param_count, linter->config.max_parameters);
                        add_diagnostic(linter, VJ_RULE_MAX_PARAMETERS, linter->rules[i].severity,
                                       VJ_LINT_CAT_STYLE, vctx->file_path, decl->location, msg);
                    }
                    break;
                }
            }

            // Track parameters
            for (size_t i = 0; i < param_count; i++) {
                ASTParam const* param = &decl->as.func.params[i];
                track_variable_decl(linter, param->name, param->name_length, decl->location, true);
            }
            break;
        }

        case DECL_STRUCT: {
            const char* name = decl->as.struct_decl.name;
            size_t const len = decl->as.struct_decl.name_length;

            // Check type naming (PascalCase)
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == VJ_RULE_NAMING_TYPE && linter->rules[i].enabled) {
                    if (!is_pascal_case(name, len)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "Type '%.*s' should use PascalCase naming",
                                 (int)len, name);
                        add_diagnostic(linter, VJ_RULE_NAMING_TYPE, linter->rules[i].severity,
                                       VJ_LINT_CAT_STYLE, vctx->file_path, decl->location, msg);
                    }
                    break;
                }
            }
            break;
        }

        case DECL_MODULE: {
            const char* name = decl->as.module.name;
            size_t const len = decl->as.module.name_length;

            if (!name || len == 0) {
                break;
            }

            // Modules should be lowerCamelCase
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.id == VJ_RULE_NAMING_MODULE &&
                    linter->rules[i].enabled) {
                    if (!is_lower_camel_case(name, len)) {
                        char msg[256];
                        snprintf(msg, sizeof(msg), "Module '%.*s' should use lowerCamelCase naming",
                                 (int)len, name);
                        add_diagnostic(linter, VJ_RULE_NAMING_MODULE,
                                       linter->rules[i].severity, VJ_LINT_CAT_STYLE,
                                       vctx->file_path, decl->location, msg);
                    }
                    break;
                }
            }
            break;
        }

        default:
            break;
    }

    return AST_VISIT_CONTINUE;
}

static ASTVisitorResult lint_visit_decl_post(ASTDecl* decl, LintVisitorContext* vctx) {
    VjLinter* linter = vctx->linter;

    if (!decl) {
        return AST_VISIT_CONTINUE;
    }

    if (decl->type == DECL_FUNCTION) {
        // Check cyclomatic complexity
        for (size_t i = 0; i < linter->rule_count; i++) {
            if (linter->rules[i].rule.id == VJ_RULE_CYCLOMATIC_COMPLEXITY &&
                linter->rules[i].enabled) {
                if ((size_t)vctx->cyclomatic_complexity > linter->config.max_cyclomatic) {
                    char msg[128];
                    snprintf(msg, sizeof(msg),
                             "Function has cyclomatic complexity of %d, maximum is %zu",
                             vctx->cyclomatic_complexity, linter->config.max_cyclomatic);
                    add_diagnostic(linter, VJ_RULE_CYCLOMATIC_COMPLEXITY, linter->rules[i].severity,
                                   VJ_LINT_CAT_COMPLEXITY, vctx->file_path, decl->location, msg);
                }
                break;
            }
        }

        // Check nesting depth
        for (size_t i = 0; i < linter->rule_count; i++) {
            if (linter->rules[i].rule.id == VJ_RULE_NESTING_DEPTH && linter->rules[i].enabled) {
                if ((size_t)vctx->max_nesting > linter->config.max_nesting_depth) {
                    char msg[128];
                    snprintf(msg, sizeof(msg), "Function has nesting depth of %d, maximum is %zu",
                             vctx->max_nesting, linter->config.max_nesting_depth);
                    add_diagnostic(linter, VJ_RULE_NESTING_DEPTH, linter->rules[i].severity,
                                   VJ_LINT_CAT_COMPLEXITY, vctx->file_path, decl->location, msg);
                }
                break;
            }
        }

        vctx->in_function = false;
    }

    return AST_VISIT_CONTINUE;
}

// ============================================================================
// Core Linter API
// ============================================================================

VjLintConfig vj_linter_default_config(void) {
    VjLintConfig config = {
        .default_severity = VJ_LINT_WARNING,
        .fix_enabled = false,
        .strict_mode = false,
        .include_patterns = nullptr,
        .include_count = 0,
        .exclude_patterns = nullptr,
        .exclude_count = 0,
        .overrides = nullptr,
        .override_count = 0,
        .max_line_length = 120,
        .max_function_length = 50,
        .max_parameters = 5,
        .max_nesting_depth = 4,
        .max_cyclomatic = 10,
        .variable_pattern = nullptr,
        .function_pattern = nullptr,
        .type_pattern = nullptr,
        .constant_pattern = nullptr,
    };
    return config;
}

VjLinter* vj_linter_create(void) {
    return vj_linter_create_with_config(nullptr);
}

VjLinter* vj_linter_create_with_config(const VjLintConfig* config) {
    VjLinter* linter = static_cast<VjLinter*>(vj_heap_calloc(1, sizeof(VjLinter)));
    if (!linter) {
        return nullptr;
    }

    linter->arena = arena_create(static_cast<size_t>(64ULL * 1024ULL));  // 64KB initial
    if (!linter->arena) {
        vj_heap_free(linter);
        return nullptr;
    }

    linter->config = config ? *config : vj_linter_default_config();
    linter->rule_by_id = hashtable_create(64);

    // Register built-in rules
    for (size_t i = 0; BUILTIN_RULE_INFO[i].name != nullptr; i++) {
        RuleState* rs = &linter->rules[linter->rule_count++];
        rs->rule.id = BUILTIN_RULE_INFO[i].id;
        rs->rule.name = BUILTIN_RULE_INFO[i].name;
        rs->rule.description = BUILTIN_RULE_INFO[i].description;
        rs->rule.category = BUILTIN_RULE_INFO[i].category;
        rs->rule.default_severity = BUILTIN_RULE_INFO[i].default_severity;
        rs->severity = BUILTIN_RULE_INFO[i].default_severity;
        rs->enabled = (BUILTIN_RULE_INFO[i].default_severity != VJ_LINT_OFF);

        // Add to lookup table
        char key[32];
        snprintf(key, sizeof(key), "%d", (int)rs->rule.id);
        hashtable_set(linter->rule_by_id, key, rs);
    }

    return linter;
}

void vj_linter_destroy(VjLinter* linter) {
    if (!linter) {
        return;
    }

    if (linter->rule_by_id) {
        hashtable_destroy(linter->rule_by_id);
    }

    if (linter->arena) {
        arena_destroy(linter->arena);
    }

    vj_heap_free(linter);
}

bool vj_linter_load_config(VjLinter* linter, const char* path) { // NOLINT(readability-function-size): linter configuration parsing and validation form one bounded JSON pass.
    if (!linter || !path) {
        return false;
    }

    // Read file
    FILE* f = fopen(path, "r");
    if (!f) {
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long const size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    size_t const content_size = static_cast<size_t>(size);
    char* content = static_cast<char*>(vj_heap_alloc(content_size + 1));
    if (!content) {
        fclose(f);
        return false;
    }

    if (content_size > 0 && fread(content, content_size, 1, f) != 1) {
        fclose(f);
        vj_heap_free(content);
        return false;
    }
    content[content_size] = '\0';
    fclose(f);

    // Parse JSON configuration using yyjson
    yyjson_doc* doc = yyjson_read(content, content_size, 0);
    vj_heap_free(content);

    if (!doc) {
        return false;
    }

    yyjson_val* root = yyjson_doc_get_root(doc);
    if (!root || !yyjson_is_obj(root)) {
        yyjson_doc_free(doc);
        return false;
    }

    // Parse "rules" section
    yyjson_val* rules = yyjson_obj_get(root, "rules");
    if (rules && yyjson_is_obj(rules)) {
        yyjson_obj_iter rule_iter = yyjson_obj_iter_with(rules);
        yyjson_val* rule_key = nullptr;
        while ((rule_key = yyjson_obj_iter_next(&rule_iter))) {
            yyjson_val* rule = yyjson_obj_iter_get_val(rule_key);
            const char* rule_name = yyjson_get_str(rule_key);
            if (!rule_name) {
                continue;
            }

            // Get rule by name and configure it
            VjLintSeverity severity = VJ_LINT_OFF;

            // Parse severity value
            if (yyjson_is_str(rule)) {
                const char* val = yyjson_get_str(rule);
                if (strcmp(val, "off") == 0) {
                    severity = VJ_LINT_OFF;
                } else if (strcmp(val, "warn") == 0 || strcmp(val, "warning") == 0) {
                    severity = VJ_LINT_WARNING;
                } else if (strcmp(val, "error") == 0) {
                    severity = VJ_LINT_ERROR;
                } else if (strcmp(val, "info") == 0) {
                    severity = VJ_LINT_INFO;
                }
            } else if (yyjson_is_num(rule)) {
                int const val = (int)yyjson_get_sint(rule);
                if (val >= 0 && val <= 3) {
                    severity = (VjLintSeverity)val;
                }
            }

            // Find the rule by name and update its settings
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (strcmp(vj_lint_rule_name(linter->rules[i].rule.id), rule_name) == 0) {
                    const VjLintRuleId rule_id = linter->rules[i].rule.id;
                    if (severity == VJ_LINT_OFF) {
                        vj_linter_disable_rule(linter, rule_id);
                    } else {
                        vj_linter_enable_rule(linter, rule_id, severity);
                    }
                    break;
                }
            }
        }
    }

    // Parse "extends" for preset configs
    yyjson_val* extends = yyjson_obj_get(root, "extends");
    if (extends && yyjson_is_str(extends)) {
        const char* preset = yyjson_get_str(extends);
        if (strcmp(preset, "recommended") == 0) {
            // Apply recommended preset (already default)
        } else if (strcmp(preset, "strict") == 0) {
            // Enable all rules as errors
            for (size_t i = 0; i < linter->rule_count; i++) {
                linter->rules[i].enabled = true;
                linter->rules[i].severity = VJ_LINT_ERROR;
            }
        } else if (strcmp(preset, "minimal") == 0) {
            // Only critical rules
            for (size_t i = 0; i < linter->rule_count; i++) {
                if (linter->rules[i].rule.category != VJ_LINT_CAT_CORRECTNESS) {
                    linter->rules[i].enabled = false;
                }
            }
        }
    }

    // Parse "env" for environment settings
    yyjson_val* env = yyjson_obj_get(root, "env");
    if (env && yyjson_is_obj(env)) {
        // Environment settings like "browser", "node", etc.
        // Can be used to adjust rule behavior
    }

    yyjson_doc_free(doc);
    return true;
}

// ============================================================================
// Rule Management
// ============================================================================

bool vj_linter_register_rule(VjLinter* linter, const VjLintRule* rule) {
    if (!linter || !rule) {
        return false;
    }
    if (linter->rule_count >= MAX_RULES) {
        return false;
    }

    RuleState* rs = &linter->rules[linter->rule_count++];
    rs->rule = *rule;
    rs->severity = rule->default_severity;
    rs->enabled = (rule->default_severity != VJ_LINT_OFF);

    char key[32];
    snprintf(key, sizeof(key), "%d", (int)rule->id);
    hashtable_set(linter->rule_by_id, key, rs);

    return true;
}

void vj_linter_enable_rule(VjLinter* linter, VjLintRuleId rule_id, VjLintSeverity severity) {
    if (!linter) {
        return;
    }

    for (size_t i = 0; i < linter->rule_count; i++) {
        if (linter->rules[i].rule.id == rule_id) {
            linter->rules[i].enabled = true;
            linter->rules[i].severity = severity;
            return;
        }
    }
}

void vj_linter_disable_rule(VjLinter* linter, VjLintRuleId rule_id) {
    if (!linter) {
        return;
    }

    for (size_t i = 0; i < linter->rule_count; i++) {
        if (linter->rules[i].rule.id == rule_id) {
            linter->rules[i].enabled = false;
            return;
        }
    }
}

const VjLintRule* vj_linter_get_rule(const VjLinter* linter, VjLintRuleId rule_id) {
    if (!linter) {
        return nullptr;
    }

    for (size_t i = 0; i < linter->rule_count; i++) {
        if (linter->rules[i].rule.id == rule_id) {
            return &linter->rules[i].rule;
        }
    }
    return nullptr;
}

const VjLintRule** vj_linter_get_rules(const VjLinter* linter, size_t* count) {
    if (!linter || !count) {
        return nullptr;
    }

    *count = linter->rule_count;
    const VjLintRule** rules = static_cast<decltype(rules)>(
        arena_alloc(linter->arena, linter->rule_count * sizeof(VjLintRule*)));
    for (size_t i = 0; i < linter->rule_count; i++) {
        rules[i] = &linter->rules[i].rule;
    }
    return rules;
}

// ============================================================================
// Linting Operations
// ============================================================================

VjLintDiagnostic* vj_linter_check(VjLinter* linter, ASTProgram* program, const char* file_path,
                                  const char* source, SymbolTable* symbols) {
    if (!linter || !program) {
        return nullptr;
    }
    (void)symbols;  // Reserved for future use

    uint64_t const start_time = get_time_ms();

    // Clear previous state
    linter->tracked_symbols = nullptr;

    // Set up visitor context
    LintVisitorContext vctx = {
        .linter = linter,
        .file_path = file_path,
        .source = source,
        .source_len = source ? strlen(source) : 0,
        .in_function = false,
        .nesting_depth = 0,
        .max_nesting = 0,
        .cyclomatic_complexity = 1,
        .after_return = false,
    };

    // Create visitor
    vj::parser::ASTVisitorAdapter visitor;
    visitor.set_order(AST_VISIT_BOTH);
    visitor.set_expr_callback([&vctx](ASTExpr* expr) {
        return lint_visit_expr(expr, &vctx);
    });
    visitor.set_stmt_callback([&vctx](ASTStmt* stmt) {
        return lint_visit_stmt(stmt, &vctx);
    });
    visitor.set_stmt_post_callback([&vctx](ASTStmt* stmt) {
        return lint_visit_stmt_post(stmt, &vctx);
    });
    visitor.set_decl_callback([&vctx](ASTDecl* decl) {
        return lint_visit_decl(decl, &vctx);
    });
    visitor.set_decl_post_callback([&vctx](ASTDecl* decl) {
        return lint_visit_decl_post(decl, &vctx);
    });

    // Visit the AST
    visitor.visit_program(program);

    // Report unused variables
    report_unused_variables(linter, file_path);

    // Update summary
    linter->summary.files_checked++;
    linter->summary.duration_ms += (get_time_ms() - start_time);

    return linter->diagnostics;
}

VjLintDiagnostic* vj_linter_check_source(VjLinter* linter, const char* source, size_t source_len,
                                         const char* file_path) {
    if (!linter || !source) {
        return nullptr;
    }
    (void)source_len;  // Used implicitly in parsing

    Arena* parse_arena = arena_create(static_cast<size_t>(32ULL * 1024ULL));
    Preprocessor* pp = preprocessor_create(parse_arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, file_path ? file_path : "<input>");
    }
    vj::parser::ParserSession* parser =
        vj::parser::ParserSession::create(source, parse_arena, pp);
    ASTProgram* program = parser ? parser->parse_program() : nullptr;

    VjLintDiagnostic* result = nullptr;

    if (program && parser && !parser->has_errors()) {
        result = vj_linter_check(linter, program, file_path, source, nullptr);
    }

    arena_destroy(parse_arena);

    return result;
}

VjLintDiagnostic* vj_linter_check_file(VjLinter* linter, const char* file_path) {
    if (!linter || !file_path) {
        return nullptr;
    }

    // Read file
    FILE* f = fopen(file_path, "r");
    if (!f) {
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* source = static_cast<char*>(arena_alloc(linter->arena, size + 1));
    fread(source, 1, size, f);
    source[size] = '\0';
    fclose(f);

    return vj_linter_check_source(linter, source, size, file_path);
}

VjLintDiagnostic* vj_linter_check_files(VjLinter* linter, const char** file_paths,
                                        size_t file_count) {
    if (!linter || !file_paths) {
        return nullptr;
    }

    for (size_t i = 0; i < file_count; i++) {
        vj_linter_check_file(linter, file_paths[i]);
    }

    return linter->diagnostics;
}

VjLintSummary vj_linter_get_summary(const VjLinter* linter) {
    if (!linter) {
        VjLintSummary empty{};
        return empty;
    }
    return linter->summary;
}

void vj_linter_clear(VjLinter* linter) {
    if (!linter) {
        return;
    }

    linter->diagnostics = nullptr;
    linter->diagnostics_tail = nullptr;
    linter->diagnostic_count = 0;
    linter->tracked_symbols = nullptr;
    memset(&linter->summary, 0, sizeof(VjLintSummary));

    // Reset arena (keeps allocated memory for reuse)
    arena_reset(linter->arena);
}

// ============================================================================
// Auto-Fix Operations
// ============================================================================

char* vj_linter_apply_fixes(VjLinter* linter, const char* source, size_t source_len,
                            VjLintDiagnostic* diagnostics, size_t* result_len) {
    if (!linter || !source) {
        if (result_len) {
            *result_len = 0;
        }
        return nullptr;
    }

    // Collect all edits
    size_t edit_capacity = 64;
    size_t edit_count = 0;
    VjLintTextEdit* all_edits =
        static_cast<VjLintTextEdit*>(vj_heap_alloc(edit_capacity * sizeof(VjLintTextEdit)));

    VjLintDiagnostic const* diag = diagnostics;
    while (diag) {
        for (size_t i = 0; i < diag->fix_count; i++) {
            VjLintFix const* fix = &diag->fixes[i];
            for (size_t j = 0; j < fix->edit_count; j++) {
                if (edit_count >= edit_capacity) {
                    edit_capacity *= 2;
                    all_edits = static_cast<decltype(all_edits)>(
                        vj_heap_realloc(all_edits, edit_capacity * sizeof(VjLintTextEdit)));
                }
                all_edits[edit_count++] = fix->edits[j];
            }
        }
        diag = diag->next;
    }

    // Sort edits by position (reverse order for safe application)
    for (size_t i = 0; i < edit_count; i++) {
        for (size_t j = i + 1; j < edit_count; j++) {
            if (all_edits[j].start_offset > all_edits[i].start_offset) {
                VjLintTextEdit const tmp = all_edits[i];
                all_edits[i] = all_edits[j];
                all_edits[j] = tmp;
            }
        }
    }

    // Apply edits. Grow the buffer from the actual post-edit length instead of
    // relying on a fixed estimate, since a replacement may expand arbitrarily.
    size_t result_capacity = source_len + 1;
    char* result = static_cast<char*>(vj_heap_alloc(result_capacity));
    if (!result) {
        vj_heap_free(all_edits);
        return nullptr;
    }
    memcpy(result, source, source_len);
    size_t current_len = source_len;

    for (size_t i = 0; i < edit_count; i++) {
        VjLintTextEdit const* edit = &all_edits[i];
        if (edit->start_offset > edit->end_offset || edit->end_offset > current_len ||
            (edit->new_text_len > 0 && !edit->new_text)) {
            vj_heap_free(result);
            vj_heap_free(all_edits);
            return nullptr;
        }
        size_t const old_len = edit->end_offset - edit->start_offset;
        size_t const new_len = edit->new_text_len;
        size_t const next_len = current_len - old_len + new_len;

        if (next_len + 1 > result_capacity) {
            size_t new_capacity = result_capacity;
            while (new_capacity < next_len + 1) {
                if (new_capacity > SIZE_MAX / 2) {
                    new_capacity = next_len + 1;
                    break;
                }
                new_capacity *= 2;
            }
            char* expanded = static_cast<char*>(vj_heap_realloc(result, new_capacity));
            if (!expanded) {
                vj_heap_free(result);
                vj_heap_free(all_edits);
                return nullptr;
            }
            result = expanded;
            result_capacity = new_capacity;
        }

        // Move tail
        memmove(result + edit->start_offset + new_len, result + edit->end_offset,
                current_len - edit->end_offset);

        // Insert new text
        memcpy(result + edit->start_offset, edit->new_text, new_len);

        current_len = next_len;
        linter->summary.fixes_applied++;
    }

    result[current_len] = '\0';
    vj_heap_free(all_edits);

    if (result_len) {
        *result_len = current_len;
    }
    return result;
}

bool vj_linter_fix_file(VjLinter* linter, const char* file_path, VjLintDiagnostic* diagnostics) {
    if (!linter || !file_path) {
        return false;
    }

    // Read original
    FILE* f = fopen(file_path, "r");
    if (!f) {
        return false;
    }

    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long const size = ftell(f);
    if (size < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fclose(f);
        return false;
    }

    size_t const source_size = static_cast<size_t>(size);
    char* source = static_cast<char*>(vj_heap_alloc(source_size + 1));
    if (!source) {
        fclose(f);
        return false;
    }
    if (source_size > 0 && fread(source, source_size, 1, f) != 1) {
        fclose(f);
        vj_heap_free(source);
        return false;
    }
    source[source_size] = '\0';
    fclose(f);

    // Apply fixes
    size_t result_len;
    char* fixed = vj_linter_apply_fixes(linter, source, source_size, diagnostics, &result_len);
    vj_heap_free(source);

    if (!fixed) {
        return false;
    }

    // Write back
    f = fopen(file_path, "w");
    if (!f) {
        vj_heap_free(fixed);
        return false;
    }

    bool const write_ok =
        result_len == 0 ||
        fwrite(fixed, result_len, 1, f) == 1; // NOLINT(clang-analyzer-unix.StdCLibraryFunctions): capacity is validated by vj_linter_apply_fixes
    fclose(f);
    vj_heap_free(fixed);

    return write_ok;
}

// ============================================================================
// Diagnostic Reporting
// ============================================================================

void vj_lint_report_impl_v(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                           Location location, const char* message, va_list args) {
    if (!ctx || !ctx->linter) {
        return;
    }

    char formatted[512];
    vsnprintf(formatted, sizeof(formatted), message, args);

    // Find category
    VjLintCategory category = VJ_LINT_CAT_CORRECTNESS;
    const VjLintRule* rule = vj_linter_get_rule(ctx->linter, rule_id);
    if (rule) {
        category = rule->category;
    }

    add_diagnostic(ctx->linter, rule_id, severity, category, ctx->file_path, location, formatted);
}

void vj_lint_report(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                    Location location, const char* message, ...) {
    if (!ctx || !ctx->linter) {
        return;
    }

    va_list args;
    va_start(args, message);
    vj_lint_report_impl_v(ctx, rule_id, severity, location, message, args);
    va_end(args);
}

void vj_lint_report_with_fix(VjLintContext* ctx, VjLintRuleId rule_id, VjLintSeverity severity,
                             Location location, const char* message, const VjLintFix* fix) {
    // Report the diagnostic first
    vj_lint_report(ctx, rule_id, severity, location, "%s", message);

    // Attach fix to last diagnostic
    if (ctx->linter->diagnostics_tail && fix) {
        VjLintDiagnostic* diag = ctx->linter->diagnostics_tail;
        diag->fixes = static_cast<VjLintFix*>(arena_alloc(ctx->arena, sizeof(VjLintFix)));
        diag->fixes[0] = *fix;
        diag->fix_count = 1;
    }
}

VjLintTextEdit vj_lint_make_edit(VjLintContext* ctx, size_t start, size_t end, const char* text) {
    VjLintTextEdit edit = {
        .start_offset = start,
        .end_offset = end,
        .new_text = text ? arena_strdup(ctx->arena, text) : "",
        .new_text_len = text ? strlen(text) : 0,
    };
    return edit;
}

VjLintFix* vj_lint_make_fix(VjLintContext* ctx, const char* description, VjLintTextEdit* edits,
                            size_t edit_count) {
    VjLintFix* fix = static_cast<VjLintFix*>(arena_alloc(ctx->arena, sizeof(VjLintFix)));
    fix->description = description ? arena_strdup(ctx->arena, description) : nullptr;
    fix->edits =
        static_cast<VjLintTextEdit*>(arena_alloc(ctx->arena, edit_count * sizeof(VjLintTextEdit)));
    memcpy(fix->edits, edits, edit_count * sizeof(VjLintTextEdit));
    fix->edit_count = edit_count;
    fix->is_preferred = true;
    return fix;
}

// ============================================================================
// Diagnostic Output
// ============================================================================

void vj_linter_print_diagnostics(VjLintDiagnostic* diagnostics, VjLintOutputFormat format,
                                 bool use_color) {
    VjLintDiagnostic const* diag = diagnostics;

    const char* color_error = use_color ? "\033[31m" : "";
    const char* color_warning = use_color ? "\033[33m" : "";
    const char* color_info = use_color ? "\033[36m" : "";
    const char* color_reset = use_color ? "\033[0m" : "";
    const char* color_file = use_color ? "\033[1m" : "";

    if (format == VJ_LINT_OUTPUT_JSON) {
        printf("[\n");
        bool first = true;
        while (diag) {
            if (!first) {
                printf(",\n");
            }
            first = false;
            printf("  {\n");
            printf("    \"file\": \"%s\",\n", diag->file_path ? diag->file_path : "");
            printf("    \"line\": %zu,\n", diag->location.line);
            printf("    \"column\": %zu,\n", diag->location.column);
            printf("    \"severity\": \"%s\",\n", vj_lint_severity_name(diag->severity));
            printf("    \"rule\": \"%s\",\n", vj_lint_rule_name(diag->rule_id));
            printf("    \"message\": \"%s\"\n", diag->message);
            printf("  }");
            diag = diag->next;
        }
        printf("\n]\n");
        return;
    }

    // Text format
    while (diag) {
        const char* sev_color;
        const char* sev_name;

        switch (diag->severity) {
            case VJ_LINT_ERROR:
                sev_color = color_error;
                sev_name = "error";
                break;
            case VJ_LINT_WARNING:
                sev_color = color_warning;
                sev_name = "warning";
                break;
            default:
                sev_color = color_info;
                sev_name = "info";
                break;
        }

        printf("%s%s%s:%zu:%zu: %s%s%s: %s [%s]\n", color_file,
               diag->file_path ? diag->file_path : "<input>", color_reset, diag->location.line,
               diag->location.column, sev_color, sev_name, color_reset, diag->message,
               vj_lint_rule_name(diag->rule_id));

        diag = diag->next;
    }
}

size_t vj_linter_format_diagnostics(VjLintDiagnostic* diagnostics, VjLintOutputFormat format, // NOLINT(readability-function-size): diagnostic formatting keeps all output formats in one stable contract.
                                    char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size == 0) {
        return 0;
    }

    size_t written = 0;
    size_t remaining = buffer_size - 1;  // Reserve space for null terminator

#define WRITE_FMT(...)                                                     \
    do {                                                                   \
        int const n = snprintf(buffer + written, remaining, __VA_ARGS__);  \
        if (n > 0) {                                                       \
            size_t const to_add = (size_t)n < remaining ? (size_t)n : remaining; \
            written += to_add;                                             \
            remaining -= to_add;                                           \
        }                                                                  \
    } while (0)

    switch (format) {
        case VJ_LINT_OUTPUT_JSON: {
            // JSON array format
            WRITE_FMT("[\n");
            VjLintDiagnostic const* diag = diagnostics;
            bool first = true;
            while (diag && remaining > 0) {
                if (!first) {
                    WRITE_FMT(",\n");
                }
                first = false;

                WRITE_FMT("  {\n");
                WRITE_FMT("    \"file\": \"%s\",\n", diag->file_path ? diag->file_path : "<input>");
                WRITE_FMT("    \"line\": %zu,\n", diag->location.line);
                WRITE_FMT("    \"column\": %zu,\n", diag->location.column);
                WRITE_FMT("    \"severity\": \"%s\",\n", vj_lint_severity_name(diag->severity));
                WRITE_FMT("    \"rule\": \"%s\",\n", vj_lint_rule_name(diag->rule_id));
                WRITE_FMT("    \"message\": \"%s\"\n", diag->message);
                WRITE_FMT("  }");

                diag = diag->next;
            }
            WRITE_FMT("\n]\n");
            break;
        }

        case VJ_LINT_OUTPUT_CHECKSTYLE: {
            // Checkstyle XML format
            WRITE_FMT("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
            WRITE_FMT("<checkstyle version=\"4.3\">\n");

            const char* current_file = nullptr;
            VjLintDiagnostic const* diag = diagnostics;

            while (diag && remaining > 0) {
                // Group by file
                if (!current_file ||
                    (diag->file_path && strcmp(current_file, diag->file_path) != 0)) {
                    if (current_file) {
                        WRITE_FMT("  </file>\n");
                    }
                    current_file = diag->file_path ? diag->file_path : "<input>";
                    WRITE_FMT("  <file name=\"%s\">\n", current_file);
                }

                const char* sev = "warning";
                if (diag->severity == VJ_LINT_ERROR) {
                    sev = "error";
                } else if (diag->severity == VJ_LINT_INFO) {
                    sev = "info";
                }

                WRITE_FMT(
                    "    <error line=\"%zu\" column=\"%zu\" severity=\"%s\" message=\"%s\" "
                    "source=\"%s\"/>\n",
                    diag->location.line, diag->location.column, sev, diag->message,
                    vj_lint_rule_name(diag->rule_id));

                diag = diag->next;
            }

            if (current_file) {
                WRITE_FMT("  </file>\n");
            }
            WRITE_FMT("</checkstyle>\n");
            break;
        }

        case VJ_LINT_OUTPUT_SARIF: {
            // SARIF 2.1.0 format (Static Analysis Results Interchange Format)
            WRITE_FMT("{\n");
            WRITE_FMT(
                "  \"$schema\": "
                "\"https://raw.githubusercontent.com/oasis-tcs/sarif-spec/master/Schemata/"
                "sarif-schema-2.1.0.json\",\n");
            WRITE_FMT("  \"version\": \"2.1.0\",\n");
            WRITE_FMT("  \"runs\": [{\n");
            WRITE_FMT("    \"tool\": {\n");
            WRITE_FMT("      \"driver\": {\n");
            WRITE_FMT("        \"name\": \"vj-linter\",\n");
            WRITE_FMT("        \"version\": \"1.0.0\"\n");
            WRITE_FMT("      }\n");
            WRITE_FMT("    },\n");
            WRITE_FMT("    \"results\": [\n");

            VjLintDiagnostic const* diag = diagnostics;
            bool first = true;
            while (diag && remaining > 0) {
                if (!first) {
                    WRITE_FMT(",\n");
                }
                first = false;

                const char* level = "warning";
                if (diag->severity == VJ_LINT_ERROR) {
                    level = "error";
                } else if (diag->severity == VJ_LINT_INFO) {
                    level = "note";
                }

                WRITE_FMT("      {\n");
                WRITE_FMT("        \"ruleId\": \"%s\",\n", vj_lint_rule_name(diag->rule_id));
                WRITE_FMT("        \"level\": \"%s\",\n", level);
                WRITE_FMT("        \"message\": { \"text\": \"%s\" },\n", diag->message);
                WRITE_FMT("        \"locations\": [{\n");
                WRITE_FMT("          \"physicalLocation\": {\n");
                WRITE_FMT("            \"artifactLocation\": { \"uri\": \"%s\" },\n",
                          diag->file_path ? diag->file_path : "<input>");
                WRITE_FMT("            \"region\": { \"startLine\": %zu, \"startColumn\": %zu }\n",
                          diag->location.line, diag->location.column);
                WRITE_FMT("          }\n");
                WRITE_FMT("        }]\n");
                WRITE_FMT("      }");

                diag = diag->next;
            }

            WRITE_FMT("\n    ]\n");
            WRITE_FMT("  }]\n");
            WRITE_FMT("}\n");
            break;
        }

        case VJ_LINT_OUTPUT_GITHUB: {
            // GitHub Actions workflow command format
            VjLintDiagnostic const* diag = diagnostics;
            while (diag && remaining > 0) {
                const char* level = "warning";
                if (diag->severity == VJ_LINT_ERROR) {
                    level = "error";
                } else if (diag->severity == VJ_LINT_INFO) {
                    level = "notice";
                }

                WRITE_FMT("::%s file=%s,line=%zu,col=%zu::%s (%s)\n", level,
                          diag->file_path ? diag->file_path : "<input>", diag->location.line,
                          diag->location.column, diag->message, vj_lint_rule_name(diag->rule_id));

                diag = diag->next;
            }
            break;
        }

        case VJ_LINT_OUTPUT_TEXT:
        default: {
            // Human-readable text format
            VjLintDiagnostic const* diag = diagnostics;
            while (diag && remaining > 0) {
                const char* sev = "info";
                if (diag->severity == VJ_LINT_ERROR) {
                    sev = "error";
                } else if (diag->severity == VJ_LINT_WARNING) {
                    sev = "warning";
                }

                WRITE_FMT("%s:%zu:%zu: %s: %s [%s]\n",
                          diag->file_path ? diag->file_path : "<input>", diag->location.line,
                          diag->location.column, sev, diag->message,
                          vj_lint_rule_name(diag->rule_id));

                diag = diag->next;
            }
            break;
        }
    }

#undef WRITE_FMT

    buffer[written] = '\0';
    return written;
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* vj_lint_rule_name(VjLintRuleId rule_id) {
    for (size_t i = 0; BUILTIN_RULE_INFO[i].name != nullptr; i++) {
        if (BUILTIN_RULE_INFO[i].id == rule_id) {
            return BUILTIN_RULE_INFO[i].name;
        }
    }
    return "unknown";
}

const char* vj_lint_severity_name(VjLintSeverity severity) {
    switch (severity) {
        case VJ_LINT_OFF:
            return "off";
        case VJ_LINT_INFO:
            return "info";
        case VJ_LINT_WARNING:
            return "warning";
        case VJ_LINT_ERROR:
            return "error";
        default:
            return "unknown";
    }
}

const char* vj_lint_category_name(VjLintCategory category) {
    switch (category) {
        case VJ_LINT_CAT_CORRECTNESS:
            return "correctness";
        case VJ_LINT_CAT_STYLE:
            return "style";
        case VJ_LINT_CAT_PERFORMANCE:
            return "performance";
        case VJ_LINT_CAT_COMPLEXITY:
            return "complexity";
        case VJ_LINT_CAT_SECURITY:
            return "security";
        case VJ_LINT_CAT_DEPRECATED:
            return "deprecated";
        case VJ_LINT_CAT_BEST_PRACTICE:
            return "best-practice";
        case VJ_LINT_CAT_CUSTOM:
            return "custom";
        default:
            return "unknown";
    }
}

bool vj_lint_check_naming(const char* name, VjLintRuleId convention) {
    if (!name) {
        return false;
    }
    size_t const len = strlen(name);

    switch (convention) {
    case VJ_RULE_NAMING_VARIABLE:
    case VJ_RULE_NAMING_FUNCTION:
    case VJ_RULE_NAMING_MODULE:
        return is_lower_camel_case(name, len);
        case VJ_RULE_NAMING_TYPE:
            return is_pascal_case(name, len);
        case VJ_RULE_NAMING_CONSTANT:
            return is_upper_case(name, len);
        default:
            return true;
    }
}

void vj_linter_free_diagnostics(VjLintDiagnostic* diagnostics) {
    // Diagnostics are arena-allocated, so this is a no-op
    // They'll be freed when the arena is destroyed
    (void)diagnostics;
}

}  // namespace vj::semantic
