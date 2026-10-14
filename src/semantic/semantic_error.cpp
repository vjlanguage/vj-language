/**
 * @file semantic_error.c
 * @brief Semantic Error Recovery System Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "vj/arena.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
#include "vj/semantic_error.hpp"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

namespace vj::semantic {


// ============================================================================
// Default Configuration
// ============================================================================

#define DEFAULT_ERROR_CAPACITY 32
#define DEFAULT_MAX_ERRORS 100
#define DEFAULT_MAX_WARNINGS 200

// ============================================================================
// Helper Functions
// ============================================================================

static SemanticErrorCategory code_to_category(SemanticErrorCode code) {
    if (code >= 1000 && code < 1100) {
        return SEMANTIC_CAT_TYPE;
    }
    if (code >= 1100 && code < 1200) {
        return SEMANTIC_CAT_NAME;
    }
    if (code >= 1200 && code < 1300) {
        return SEMANTIC_CAT_SCOPE;
    }
    if (code >= 1300 && code < 1400) {
        return SEMANTIC_CAT_DECLARATION;
    }
    if (code >= 1400 && code < 1500) {
        return SEMANTIC_CAT_CONTROL_FLOW;
    }
    if (code >= 1500 && code < 1600) {
        return SEMANTIC_CAT_USAGE;
    }
    if (code >= 1600 && code < 1700) {
        return SEMANTIC_CAT_STYLE;
    }
    return SEMANTIC_CAT_TYPE;
}

static const char* get_source_line(const char* source, size_t line_num, size_t* out_len) {
    if (!source || line_num == 0) {
        if (out_len) {
            *out_len = 0;
        }
        return nullptr;
    }

    const char* p = source;
    size_t current_line = 1;

    // Skip to the target line
    while (*p && current_line < line_num) {
        if (*p == '\n') {
            current_line++;
        }
        p++;
    }

    if (!*p) {
        if (out_len) {
            *out_len = 0;
        }
        return nullptr;
    }

    // Find end of line
    const char* line_start = p;
    while (*p && *p != '\n') {
        p++;
    }

    if (out_len) {
        *out_len = p - line_start;
    }
    return line_start;
}

// ============================================================================
// Error Collector Initialization
// ============================================================================

bool error_collector_init(SemanticErrorCollector* collector, Arena* arena) {
    if (!collector || !arena) {
        return false;
    }

    memset(collector, 0, sizeof(SemanticErrorCollector));
    collector->arena = arena;

    // Allocate initial error array
    collector->error_capacity = DEFAULT_ERROR_CAPACITY;
    collector->errors = static_cast<SemanticError*>(
        arena_alloc(arena, collector->error_capacity * sizeof(SemanticError)));
    if (!collector->errors) {
        return false;
    }

    // Set defaults
    collector->max_errors = DEFAULT_MAX_ERRORS;
    collector->max_warnings = DEFAULT_MAX_WARNINGS;
    collector->recovery_mode = RECOVERY_FULL;

    return true;
}

void error_collector_destroy(SemanticErrorCollector* collector) {
    if (!collector) {
        return;
    }
    // Arena handles memory cleanup
    memset(collector, 0, sizeof(SemanticErrorCollector));
}

void error_collector_reset(SemanticErrorCollector* collector) {
    if (!collector) {
        return;
    }

    collector->error_count = 0;
    collector->fatal_count = 0;
    collector->error_count_by_severity = 0;
    collector->warning_count = 0;
    collector->info_count = 0;
    collector->hint_count = 0;
    collector->type_errors = 0;
    collector->name_errors = 0;
    collector->scope_errors = 0;
    collector->decl_errors = 0;
    collector->usage_warnings = 0;
    collector->limit_reached = false;
    collector->has_fatal = false;
}

void error_set_source(SemanticErrorCollector* collector, const char* file,
                               const char* source) {
    if (!collector) {
        return;
    }
    collector->source_file = file;
    collector->source_code = source;
}

void error_set_limits(SemanticErrorCollector* collector, size_t max_errors,
                               size_t max_warnings) {
    if (!collector) {
        return;
    }
    collector->max_errors = max_errors > 0 ? max_errors : DEFAULT_MAX_ERRORS;
    collector->max_warnings = max_warnings > 0 ? max_warnings : DEFAULT_MAX_WARNINGS;
}

void error_set_recovery(SemanticErrorCollector* collector, RecoveryMode mode) {
    if (!collector) {
        return;
    }
    collector->recovery_mode = mode;
}

// ============================================================================
// Error Reporting
// ============================================================================

static bool grow_error_array(SemanticErrorCollector* collector) {
    size_t const new_capacity = collector->error_capacity * 2;
    SemanticError* new_errors = static_cast<SemanticError*>(
        arena_alloc(collector->arena, new_capacity * sizeof(SemanticError)));
    if (!new_errors) {
        return false;
    }

    memcpy(new_errors, collector->errors, collector->error_count * sizeof(SemanticError));
    collector->errors = new_errors;
    collector->error_capacity = new_capacity;
    return true;
}

SemanticError* error_add(SemanticErrorCollector* collector, SemanticSeverity severity,
                                  SemanticErrorCode code, Location location, const char* message) {
    if (!collector) {
        return nullptr;
    }

    // Check limits
    if (severity == SEMANTIC_SEVERITY_ERROR || severity == SEMANTIC_SEVERITY_FATAL) {
        if (collector->max_errors > 0 &&
            collector->error_count_by_severity >= collector->max_errors) {
            collector->limit_reached = true;
            return nullptr;
        }
    }

    // Grow array if needed
    if (collector->error_count >= collector->error_capacity) {
        if (!grow_error_array(collector)) {
            return nullptr;
        }
    }

    // Create error
    SemanticError* error = &collector->errors[collector->error_count++];
    memset(error, 0, sizeof(SemanticError));

    error->severity = severity;
    error->code = code;
    error->category = code_to_category(code);
    error->location = location;
    error->message = message;

    // Get source line if available
    if (collector->source_code) {
        size_t line_len;
        error->source_line = get_source_line(collector->source_code, location.line, &line_len);
    }

    // Update statistics
    switch (severity) {
        case SEMANTIC_SEVERITY_FATAL:
            collector->fatal_count++;
            collector->error_count_by_severity++;
            collector->has_fatal = true;
            break;
        case SEMANTIC_SEVERITY_ERROR:
            collector->error_count_by_severity++;
            break;
        case SEMANTIC_SEVERITY_WARNING:
            collector->warning_count++;
            break;
        case SEMANTIC_SEVERITY_INFO:
            collector->info_count++;
            break;
        case SEMANTIC_SEVERITY_HINT:
            collector->hint_count++;
            break;
    }

    // Update category stats
    switch (error->category) {
        case SEMANTIC_CAT_TYPE:
            collector->type_errors++;
            break;
        case SEMANTIC_CAT_NAME:
            collector->name_errors++;
            break;
        case SEMANTIC_CAT_SCOPE:
            collector->scope_errors++;
            break;
        case SEMANTIC_CAT_DECLARATION:
            collector->decl_errors++;
            break;
        case SEMANTIC_CAT_USAGE:
        case SEMANTIC_CAT_STYLE:
            collector->usage_warnings++;
            break;
        default:
            break;
    }

    return error;
}

SemanticError* error_add_type(SemanticErrorCollector* collector, SemanticErrorCode code,
                                       Location location, const char* message, const Type* expected,
                                       const Type* actual) {
    SemanticError* error =
        semantic_error_add(collector, SEMANTIC_SEVERITY_ERROR, code, location, message);
    if (error) {
        error->expected_type = expected;
        error->actual_type = actual;
    }
    return error;
}

SemanticError* error_add_name(SemanticErrorCollector* collector, SemanticErrorCode code,
                                       Location location, const char* message, const char* name,
                                       size_t name_len) {
    SemanticError* error =
        semantic_error_add(collector, SEMANTIC_SEVERITY_ERROR, code, location, message);
    if (error) {
        error->identifier = name;
        error->identifier_len = name_len;
    }
    return error;
}

void error_add_related(SemanticError* error, Location location, const char* message) {
    if (!error || error->related_count >= MAX_RELATED_INFO) {
        return;
    }

    RelatedInfo* info = &error->related[error->related_count++];
    info->location = location;
    info->message = message;
}

void error_add_fix(SemanticError* error, FixSuggestionType type, const char* description,
                            Location start, Location end, const char* replacement) {
    if (!error || error->fix_count >= MAX_FIX_SUGGESTIONS) {
        return;
    }

    FixSuggestion* fix = &error->fixes[error->fix_count++];
    fix->type = type;
    fix->description = description;
    fix->start = start;
    fix->end = end;
    fix->replacement = replacement;
    fix->new_name = nullptr;
}

// ============================================================================
// Error Query
// ============================================================================

bool error_should_continue(const SemanticErrorCollector* collector) {
    if (!collector) {
        return false;
    }

    // Never continue after fatal error
    if (collector->has_fatal) {
        return false;
    }

    // Check error limit
    if (collector->limit_reached) {
        return false;
    }

    // Check recovery mode
    switch (collector->recovery_mode) {
        case RECOVERY_NONE:
            return collector->error_count_by_severity == 0;
        case RECOVERY_STATEMENT:
        case RECOVERY_DECLARATION:
        case RECOVERY_FULL:
            return true;
    }

    return true;
}

bool error_has_errors(const SemanticErrorCollector* collector) {
    return (collector != nullptr) && collector->error_count_by_severity > 0;
}

bool error_has_warnings(const SemanticErrorCollector* collector) {
    return (collector != nullptr) && collector->warning_count > 0;
}

size_t error_count(const SemanticErrorCollector* collector) {
    return collector ? collector->error_count : 0;
}

const SemanticError* error_get(const SemanticErrorCollector* collector, size_t index) {
    if (!collector || index >= collector->error_count) {
        return nullptr;
    }
    return &collector->errors[index];
}

// ============================================================================
// Error Display
// ============================================================================

const char* severity_name(SemanticSeverity severity) {
    switch (severity) {
        case SEMANTIC_SEVERITY_HINT:
            return "hint";
        case SEMANTIC_SEVERITY_INFO:
            return "info";
        case SEMANTIC_SEVERITY_WARNING:
            return "warning";
        case SEMANTIC_SEVERITY_ERROR:
            return "error";
        case SEMANTIC_SEVERITY_FATAL:
            return "fatal";
    }
    return "unknown";
}

const char* error_code_name(SemanticErrorCode code) {
    switch (code) {
        case SEM_WARN_INFINITE_LOOP_TRUE:
            return "infinite_loop_true";
        case SEM_WARN_INFINITE_LOOP_COND:
            return "infinite_loop_cond";
        // Type errors
        case SEM_ERR_TYPE_MISMATCH:
            return "type_mismatch";
        case SEM_ERR_TYPE_CANNOT_INFER:
            return "cannot_infer_type";
        case SEM_ERR_TYPE_NOT_CALLABLE:
            return "not_callable";
        case SEM_ERR_TYPE_NOT_INDEXABLE:
            return "not_indexable";
        case SEM_ERR_TYPE_NOT_ITERABLE:
            return "not_iterable";
        case SEM_ERR_TYPE_INVALID_BINARY_OP:
            return "invalid_binary_op";
        case SEM_ERR_TYPE_INVALID_UNARY_OP:
            return "invalid_unary_op";
        case SEM_ERR_TYPE_INVALID_CAST:
            return "invalid_cast";
        case SEM_ERR_TYPE_INCOMPATIBLE_RETURN:
            return "incompatible_return";
        case SEM_ERR_TYPE_INCOMPATIBLE_ASSIGN:
            return "incompatible_assign";
        case SEM_ERR_TYPE_NO_COMMON_TYPE:
            return "no_common_type";
        case SEM_ERR_TYPE_NULL_DEREF:
            return "null_dereference";
        case SEM_ERR_TYPE_UNION_NOT_EXHAUSTIVE:
            return "union_not_exhaustive";

        // Name errors
        case SEM_ERR_NAME_UNDEFINED:
            return "undefined";
        case SEM_ERR_NAME_REDEFINITION:
            return "redefinition";
        case SEM_ERR_NAME_SHADOWING:
            return "shadowing";
        case SEM_ERR_NAME_AMBIGUOUS:
            return "ambiguous";
        case SEM_ERR_NAME_NOT_EXPORTED:
            return "not_exported";
        case SEM_ERR_NAME_CIRCULAR_REF:
            return "circular_reference";

        // Scope errors
        case SEM_ERR_SCOPE_BREAK_OUTSIDE:
            return "break_outside_loop";
        case SEM_ERR_SCOPE_CONTINUE_OUTSIDE:
            return "continue_outside_loop";
        case SEM_ERR_SCOPE_RETURN_OUTSIDE:
            return "return_outside_function";
        case SEM_ERR_SCOPE_INVALID_ACCESS:
            return "invalid_access";

        // Declaration errors
        case SEM_ERR_DECL_MISSING_TYPE:
            return "missing_type";
        case SEM_ERR_DECL_MISSING_INIT:
            return "missing_initializer";
        case SEM_ERR_DECL_CONST_NO_INIT:
            return "const_no_init";
        case SEM_ERR_DECL_DUPLICATE_PARAM:
            return "duplicate_param";
        case SEM_ERR_DECL_INVALID_DEFAULT:
            return "invalid_default";

        // Function errors
        case SEM_ERR_FUNC_MISSING_RETURN:
            return "missing_return";
        case SEM_ERR_FUNC_UNREACHABLE_CODE:
            return "unreachable_code";
        case SEM_ERR_FUNC_WRONG_ARGC:
            return "wrong_argument_count";
        case SEM_ERR_FUNC_WRONG_ARG_TYPE:
            return "wrong_argument_type";
        case SEM_ERR_FUNC_RECURSIVE_NO_BASE:
            return "recursive_no_base";

        // Usage warnings
        case SEM_WARN_UNUSED_VAR:
            return "unused_variable";
        case SEM_WARN_UNUSED_PARAM:
            return "unused_parameter";
        case SEM_WARN_UNUSED_FUNC:
            return "unused_function";
        case SEM_WARN_DEAD_CODE:
            return "dead_code";
        case SEM_WARN_IMPLICIT_CONVERSION:
            return "implicit_conversion";
        case SEM_WARN_SHADOWED_VAR:
            return "shadowed_variable";
        case SEM_WARN_POSSIBLE_NULL:
            return "possible_null";

        // Style hints
        case SEM_HINT_PREFER_CONST:
            return "prefer_const";
        case SEM_HINT_SIMPLIFY_EXPR:
            return "simplify_expression";
        case SEM_HINT_EXPLICIT_TYPE:
            return "explicit_type";
        case SEM_HINT_USE_PATTERN_MATCH:
            return "use_pattern_match";
    }
    return "unknown";
}

const char* category_name(SemanticErrorCategory category) {
    switch (category) {
        case SEMANTIC_CAT_TYPE:
            return "type";
        case SEMANTIC_CAT_NAME:
            return "name";
        case SEMANTIC_CAT_SCOPE:
            return "scope";
        case SEMANTIC_CAT_CONTROL_FLOW:
            return "control_flow";
        case SEMANTIC_CAT_DECLARATION:
            return "declaration";
        case SEMANTIC_CAT_USAGE:
            return "usage";
        case SEMANTIC_CAT_STYLE:
            return "style";
    }
    return "unknown";
}

const char* fix_type_name(FixSuggestionType type) {
    switch (type) {
        case FIX_NONE:
            return "none";
        case FIX_REPLACE:
            return "replace";
        case FIX_INSERT:
            return "insert";
        case FIX_DELETE:
            return "delete";
        case FIX_RENAME:
            return "rename";
        case FIX_ADD_TYPE:
            return "add_type";
        case FIX_CAST:
            return "cast";
        case FIX_ADD_IMPORT:
            return "add_import";
        case FIX_REMOVE_UNUSED:
            return "remove_unused";
        case FIX_ADD_RETURN:
            return "add_return";
        case FIX_ADD_NULL_CHECK:
            return "add_null_check";
        case FIX_CHANGE_MUTABILITY:
            return "change_mutability";
    }
    return "unknown";
}

void error_print(const SemanticError* error, const char* file, const char* source) {
    if (!error) {
        return;
    }

    const char* sev_name = semantic_severity_name(error->severity);
    const char* code_name = semantic_error_code_name(error->code);

    // ANSI color codes
    const char* color_reset = "\033[0m";
    const char* color_bold = "\033[1m";
    const char* color_red = "\033[31m";
    const char* color_yellow = "\033[33m";
    const char* color_cyan = "\033[36m";
    const char* color_green = "\033[32m";

    const char* sev_color;
    switch (error->severity) {
        case SEMANTIC_SEVERITY_ERROR:
        case SEMANTIC_SEVERITY_FATAL:
            sev_color = color_red;
            break;
        case SEMANTIC_SEVERITY_WARNING:
            sev_color = color_yellow;
            break;
        case SEMANTIC_SEVERITY_INFO:
            sev_color = color_cyan;
            break;
        case SEMANTIC_SEVERITY_HINT:
            sev_color = color_green;
            break;
        default:
            sev_color = "";
    }

    // Print main error line
    fprintf(stderr, "%s%s%s:%zu:%zu: %s%s%s[%s]%s: %s\n", color_bold, file ? file : "<source>",
            color_reset, error->location.line, error->location.column, color_bold, sev_color,
            sev_name, code_name, color_reset, error->message);

    // Print source line with indicator
    if (error->source_line || source) {
        size_t line_len = 0;
        const char* line = error->source_line;
        if (!line && source) {
            line = get_source_line(source, error->location.line, &line_len);
        } else if (line) {
            // Find length of source_line
            const char* p = line;
            while (*p && *p != '\n') {
                p++;
                line_len++;
            }
        }

        if (line && line_len > 0) {
            // Print line number and source
            fprintf(stderr, " %4zu | %.*s\n", error->location.line, (int)line_len, line);

            // Print indicator
            fprintf(stderr, "      | ");
            for (size_t i = 1; i < error->location.column; i++) {
                fputc(' ', stderr);
            }
            fprintf(stderr, "%s^%s", sev_color, color_reset);

            // Underline if we know the length
            if (error->identifier_len > 1) {
                for (size_t i = 1; i < error->identifier_len; i++) {
                    fprintf(stderr, "%s~%s", sev_color, color_reset);
                }
            }
            fputc('\n', stderr);
        }
    }

    // Print type information
    if (error->expected_type && error->actual_type) {
        char expected_buf[128];
        char actual_buf[128];
        type_to_string(error->expected_type, expected_buf, sizeof(expected_buf));
        type_to_string(error->actual_type, actual_buf, sizeof(actual_buf));
        fprintf(stderr, "      = expected: %s%s%s\n", color_cyan, expected_buf, color_reset);
        fprintf(stderr, "      =   actual: %s%s%s\n", color_red, actual_buf, color_reset);
    }

    // Print related info
    for (size_t i = 0; i < error->related_count; i++) {
        const RelatedInfo* rel = &error->related[i];
        fprintf(stderr, "      %s--> %s%s:%zu:%zu: %s\n", color_cyan, color_reset,
                file ? file : "<source>", rel->location.line, rel->location.column, rel->message);
    }

    // Print fix suggestions
    for (size_t i = 0; i < error->fix_count; i++) {
        const FixSuggestion* fix = &error->fixes[i];
        fprintf(stderr, "      %shelp%s: %s\n", color_green, color_reset, fix->description);
        if (fix->replacement) {
            fprintf(stderr, "      %s|%s   %s\n", color_green, color_reset, fix->replacement);
        }
    }
}

void error_print_all(const SemanticErrorCollector* collector) {
    if (!collector) {
        return;
    }

    for (size_t i = 0; i < collector->error_count; i++) {
        semantic_error_print(&collector->errors[i], collector->source_file, collector->source_code);
        if (i < collector->error_count - 1) {
            fputc('\n', stderr);
        }
    }

    // Print summary
    if (collector->error_count > 0) {
        fprintf(stderr, "\n");
        if (collector->error_count_by_severity > 0) {
            fprintf(stderr, "\033[1;31m%zu error%s\033[0m", collector->error_count_by_severity,
                    collector->error_count_by_severity > 1 ? "s" : "");
        }
        if (collector->warning_count > 0) {
            if (collector->error_count_by_severity > 0) {
                fprintf(stderr, ", ");
            }
            fprintf(stderr, "\033[1;33m%zu warning%s\033[0m", collector->warning_count,
                    collector->warning_count > 1 ? "s" : "");
        }
        fprintf(stderr, " generated.\n");

        if (collector->limit_reached) {
            fprintf(stderr, "\033[1;31mError limit reached, stopping.\033[0m\n");
        }
    }
}

size_t error_format(const SemanticError* error, char* buffer, size_t size,
                             const char* file, const char* source) {
    (void)source;
    if (!error || !buffer || size == 0) {
        return 0;
    }

    size_t written = 0;

    written += snprintf(buffer + written, size - written, "%s:%zu:%zu: %s[%s]: %s",
                        file ? file : "<source>", error->location.line, error->location.column,
                        semantic_severity_name(error->severity),
                        semantic_error_code_name(error->code), error->message);

    if (error->expected_type && error->actual_type && written < size) {
        char expected_buf[64];
        char actual_buf[64];
        type_to_string(error->expected_type, expected_buf, sizeof(expected_buf));
        type_to_string(error->actual_type, actual_buf, sizeof(actual_buf));
        written += snprintf(buffer + written, size - written, " (expected %s, got %s)",
                            expected_buf, actual_buf);
    }

    return written;
}

// ============================================================================
// Error Suggestion Generators
// ============================================================================

void suggest_similar_name(SemanticErrorCollector* collector, SemanticError* error,
                                   const char* name, size_t name_len, const char** similar_names,
                                   size_t similar_count) {
    (void)name_len;
    if (!error || !name || similar_count == 0 || !similar_names) {
        return;
    }

    // Add fix for each similar name
    for (size_t i = 0; i < similar_count && i < MAX_FIX_SUGGESTIONS; i++) {
        char* desc = static_cast<char*>(arena_alloc(collector->arena, 64));
        if (!desc) {
            continue;
        }
        snprintf(desc, 64, "Did you mean '%s'?", similar_names[i]);

        semantic_error_add_fix(error, FIX_RENAME, desc, error->location, error->location,
                               similar_names[i]);
    }
}

void suggest_type_fix(SemanticErrorCollector* collector, SemanticError* error,
                               const Type* expected, const Type* actual, Location location) {
    if (!collector || !error || !expected || !actual) {
        return;
    }

    // Check if a cast would work
    if (type_is_numeric(expected) && type_is_numeric(actual)) {
        char expected_buf[64];
        type_to_string(expected, expected_buf, sizeof(expected_buf));

        char* desc = static_cast<char*>(arena_alloc(collector->arena, 128));
        if (!desc) {
            return;
        }
        snprintf(desc, 128, "Add explicit cast to %s", expected_buf);

        char* replacement = static_cast<char*>(arena_alloc(collector->arena, 128));
        if (!replacement) {
            return;
        }
        snprintf(replacement, 128, "(%s)", expected_buf);

        semantic_error_add_fix(error, FIX_CAST, desc, location, location, replacement);
    }

    // Check if nullable handling is needed
    if (type_is_nullable(expected) && !type_is_nullable(actual)) {
        semantic_error_add_fix(error, FIX_ADD_NULL_CHECK, "Value may be null, add null check",
                               location, location, nullptr);
    }
}

void suggest_add_return(SemanticErrorCollector* collector, SemanticError* error,
                                 const Type* return_type, Location func_end) {
    if (!collector || !error || !return_type) {
        return;
    }

    char type_buf[64];
    type_to_string(return_type, type_buf, sizeof(type_buf));

    char* desc = static_cast<char*>(arena_alloc(collector->arena, 128));
    if (!desc) {
        return;
    }
    snprintf(desc, 128, "Add return statement with type '%s'", type_buf);

    semantic_error_add_fix(error, FIX_ADD_RETURN, desc, func_end, func_end, nullptr);
}

}  // namespace vj::semantic
