/**
 * @file formatter.cpp
 * @brief VJ Code Formatter (C++20 migration, Week 14 Day 68)
 *
 */

#include "vj/token.hpp"
#include "vj/lexer/token.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/formatter.hpp"

using enum Visibility;
using enum ASTPatternKind;
using enum ASTTypeExprKind;
using enum ASTWorkflowControlKind;
#include "vj/ast.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"

#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <climits>
#include <cstring>
#include <cctype>

// ============================================================================
// Internal Structures
// ============================================================================

struct VjFormatter {
    Arena* arena;
    VjFormatterConfig config;
    VjFormatterBuffer* buffer;
    const char* source;  // Original source code for preserving literal formats
    size_t indent_level;
    bool at_line_start;
    size_t current_line_length;
    size_t consecutive_blank_lines;
    bool suppress_next_decl_leading_comment;
};

// ============================================================================
// Buffer Operations
// ============================================================================

static VjFormatterBuffer* buffer_create(Arena* arena) {
    VjFormatterBuffer* buf =
        static_cast<VjFormatterBuffer*>(arena_alloc(arena, sizeof(VjFormatterBuffer)));
    if (!buf) {
        return nullptr;
    }

    buf->capacity = 4096;
    buf->data = static_cast<decltype(buf->data)>(arena_alloc(arena, buf->capacity));
    buf->length = 0;
    buf->arena = arena;
    return buf;
}

static void buffer_append(VjFormatterBuffer* buf, const char* str, size_t len) {
    if (!buf || !str) {
        return;
    }

    // Grow if needed
    while (buf->length + len >= buf->capacity) {
        size_t const new_capacity = buf->capacity * 2;
        char* new_data = static_cast<char*>(arena_alloc(buf->arena, new_capacity));
        memcpy(new_data, buf->data, buf->length);
        buf->data = new_data;
        buf->capacity = new_capacity;
    }

    memcpy(buf->data + buf->length, str, len);
    buf->length += len;
    buf->data[buf->length] = '\0';
}

static void buffer_append_str(VjFormatterBuffer* buf, const char* str) {
    if (str) {
        buffer_append(buf, str, strlen(str));
    }
}

static void buffer_append_char(VjFormatterBuffer* buf, char c) {
    buffer_append(buf, &c, 1);
}

// ============================================================================
// Default Configuration
// ============================================================================

VjFormatterConfig vj_formatter_default_config(void) {
    VjFormatterConfig config = {
        .indent_size = 4,
        .use_tabs = false,
        .max_line_width = 100,
        .space_before_paren = false,
        .space_after_comma = true,
        .space_around_operators = true,
        .brace_same_line = true,
        .space_before_brace = true,
        .blank_lines_between_decls = 1,
        .blank_lines_in_functions = 1,
        .trailing_comma = true,
        .trim_trailing_whitespace = true,
        .insert_final_newline = true,
    };
    return config;
}

// ============================================================================
// Formatter Creation
// ============================================================================

VjFormatter* vj_formatter_create(Arena* arena) {
    VjFormatterConfig const config = vj_formatter_default_config();
    return vj_formatter_create_with_config(arena, &config);
}

VjFormatter* vj_formatter_create_with_config(Arena* arena, const VjFormatterConfig* config) {
    if (!arena || !config) {
        return nullptr;
    }

    VjFormatter* fmt = static_cast<VjFormatter*>(arena_alloc(arena, sizeof(VjFormatter)));
    if (!fmt) {
        return nullptr;
    }

    fmt->arena = arena;
    fmt->config = *config;
    fmt->buffer = buffer_create(arena);
    fmt->source = nullptr;
    fmt->indent_level = 0;
    fmt->at_line_start = true;
    fmt->current_line_length = 0;
    fmt->consecutive_blank_lines = 0;
    fmt->suppress_next_decl_leading_comment = false;

    return fmt;
}

VjFormatterConfig vj_formatter_load_config(const char* filepath, Arena* arena) {
    VjFormatterConfig config = vj_formatter_default_config();

    if (!filepath) {
        return config;
    }

    // Read config file
    FILE* fp = fopen(filepath, "r");
    if (!fp) {
        return config;
    }

    // Simple TOML parser for formatter config
    // Supports: key = value (where value is int, bool, or string)
    char line[256];
    while (fgets(line, sizeof(line), fp)) {
        // Skip comments and empty lines
        char const* p = line;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        if (*p == '#' || *p == '\n' || *p == '\0') {
            continue;
        }

        // Parse key = value
        char key[64] = {0};
        char value[64] = {0};
        if (sscanf(p, "%63[a-z_] = %63s", key, value) != 2) {
            continue;
        }

        // Handle boolean values
        bool const bool_val = (strcmp(value, "true") == 0 || strcmp(value, "1") == 0);
        char* int_end = nullptr;
        errno = 0;
        long const parsed_int = std::strtol(value, &int_end, 10);
        int const int_val = (int_end != value && *int_end == '\0' && errno != ERANGE &&
                             parsed_int >= INT_MIN && parsed_int <= INT_MAX)
                                ? static_cast<int>(parsed_int)
                                : 0;

        // Match config keys
        if (strcmp(key, "indent_size") == 0) {
            config.indent_size = int_val > 0 ? (size_t)int_val : 4;
        } else if (strcmp(key, "use_tabs") == 0) {
            config.use_tabs = bool_val;
        } else if (strcmp(key, "max_line_width") == 0) {
            config.max_line_width = int_val > 0 ? (size_t)int_val : 100;
        } else if (strcmp(key, "space_before_paren") == 0) {
            config.space_before_paren = bool_val;
        } else if (strcmp(key, "space_after_comma") == 0) {
            config.space_after_comma = bool_val;
        } else if (strcmp(key, "space_around_operators") == 0) {
            config.space_around_operators = bool_val;
        } else if (strcmp(key, "brace_same_line") == 0) {
            config.brace_same_line = bool_val;
        } else if (strcmp(key, "space_before_brace") == 0) {
            config.space_before_brace = bool_val;
        } else if (strcmp(key, "blank_lines_between_decls") == 0) {
            config.blank_lines_between_decls = int_val >= 0 ? (size_t)int_val : 1;
        } else if (strcmp(key, "blank_lines_in_functions") == 0) {
            config.blank_lines_in_functions = int_val >= 0 ? (size_t)int_val : 1;
        } else if (strcmp(key, "trailing_comma") == 0) {
            config.trailing_comma = bool_val;
        } else if (strcmp(key, "trim_trailing_whitespace") == 0) {
            config.trim_trailing_whitespace = bool_val;
        } else if (strcmp(key, "insert_final_newline") == 0) {
            config.insert_final_newline = bool_val;
        }
    }

    fclose(fp);
    (void)arena;  // Arena not needed for simple config loading
    return config;
}

// ============================================================================
// Output Helpers
// ============================================================================

static void emit_indent(VjFormatter* fmt) {
    if (!fmt->at_line_start) {
        return;
    }

    for (size_t i = 0; i < fmt->indent_level; i++) {
        if (fmt->config.use_tabs) {
            buffer_append_char(fmt->buffer, '\t');
            fmt->current_line_length += 4;  // Assume tab = 4 spaces
        } else {
            for (size_t j = 0; j < fmt->config.indent_size; j++) {
                buffer_append_char(fmt->buffer, ' ');
                fmt->current_line_length++;
            }
        }
    }
    fmt->at_line_start = false;
}

static void emit(VjFormatter* fmt, const char* str) {
    emit_indent(fmt);
    buffer_append_str(fmt->buffer, str);
    fmt->current_line_length += strlen(str);
}

static void emit_str(VjFormatter* fmt, const char* str, size_t len) {
    emit_indent(fmt);
    buffer_append(fmt->buffer, str, len);
    fmt->current_line_length += len;
}

static void emit_char(VjFormatter* fmt, char c);

static void emit_escaped_string(VjFormatter* fmt, const char* str, size_t len) {
    if (!str) {
        return;
    }
    for (size_t i = 0; i < len; ++i) {
        switch (str[i]) {
            case '\\':
                emit(fmt, "\\\\");
                break;
            case '"':
                emit(fmt, "\\\"");
                break;
            case '\n':
                emit(fmt, "\\n");
                break;
            case '\r':
                emit(fmt, "\\r");
                break;
            case '\t':
                emit(fmt, "\\t");
                break;
            case '\b':
                emit(fmt, "\\b");
                break;
            case '\f':
                emit(fmt, "\\f");
                break;
            default:
                emit_char(fmt, str[i]);
                break;
        }
    }
}

static void emit_char(VjFormatter* fmt, char c) {
    emit_indent(fmt);
    buffer_append_char(fmt->buffer, c);
    fmt->current_line_length++;
}

static void emit_newline(VjFormatter* fmt) {
    buffer_append_char(fmt->buffer, '\n');
    fmt->at_line_start = true;
    fmt->current_line_length = 0;
    fmt->consecutive_blank_lines++;
}

static void emit_blank_line(VjFormatter* fmt) {
    if (fmt->consecutive_blank_lines < fmt->config.blank_lines_between_decls + 1) {
        emit_newline(fmt);
    }
}

static void emit_space(VjFormatter* fmt) {
    if (!fmt->at_line_start) {
        emit_char(fmt, ' ');
    }
}

static void reset_blank_lines(VjFormatter* fmt) {
    fmt->consecutive_blank_lines = 0;
}

// ============================================================================
// Forward Declarations
// ============================================================================

static void format_expr(VjFormatter* fmt, ASTExpr* expr);
static void format_stmt(VjFormatter* fmt, ASTStmt* stmt);
static void format_decl(VjFormatter* fmt, ASTDecl* decl);
static void format_type_expr(VjFormatter* fmt, ASTTypeExpr* type);
static void format_pattern(VjFormatter* fmt, ASTPattern* pattern);
static void emit_leading_comments(VjFormatter* fmt, const Comment* comments, size_t count);
static void emit_trailing_comments(VjFormatter* fmt, const Comment* comments, size_t count);
static void format_for_init(VjFormatter* fmt, ASTStmt* init);

static void format_workflow_body(VjFormatter* fmt, ASTStmt* body) {
    if (!body || body->type != STMT_BLOCK) return;
    fmt->indent_level++;
    for (size_t i = 0; i < body->as.block.count; ++i) {
        format_stmt(fmt, body->as.block.statements[i]);
    }
    if (body->as.block.inner_comment_count > 0) {
        emit_leading_comments(fmt, body->as.block.inner_comments,
                              body->as.block.inner_comment_count);
    }
    fmt->indent_level--;
}

static void format_workflow_block(VjFormatter* fmt, ASTStmt* stmt) {
    ASTBlockStmt const* block = &stmt->as.block;
    auto emit_header_body = [&](const char* header, ASTStmt* body) {
        emit(fmt, header);
        emit_char(fmt, ':');
        emit_newline(fmt);
        format_workflow_body(fmt, body);
    };

    switch (block->workflow_control) {
        case AST_WORKFLOW_CONTROL_PARALLEL:
            emit_header_body("parallel", stmt);
            return;
        case AST_WORKFLOW_CONTROL_RACE:
            emit_header_body("race firstSuccess", stmt);
            return;
        case AST_WORKFLOW_CONTROL_JOIN:
            emit_header_body(block->workflow_join_mode == ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY
                                 ? "join any" : "join all", stmt);
            return;
        case AST_WORKFLOW_CONTROL_RETRY: {
            char header[128];
            if (block->workflow_retry_backoff_ms == 0) {
                snprintf(header, sizeof(header), "retry max %llu",
                         static_cast<unsigned long long>(block->workflow_retry_max_attempts));
            } else if (block->workflow_retry_backoff_ms % 1000 == 0) {
                snprintf(header, sizeof(header), "retry max %llu backoff %s%s %llus",
                         static_cast<unsigned long long>(block->workflow_retry_max_attempts),
                         block->workflow_retry_backoff_kind == 1 ? "fixed" : "exponential",
                         block->workflow_retry_backoff_kind == 3 ? " jitter" : "",
                         static_cast<unsigned long long>(block->workflow_retry_backoff_ms / 1000));
            } else {
                snprintf(header, sizeof(header), "retry max %llu backoff %s%s %llums",
                         static_cast<unsigned long long>(block->workflow_retry_max_attempts),
                         block->workflow_retry_backoff_kind == 1 ? "fixed" : "exponential",
                         block->workflow_retry_backoff_kind == 3 ? " jitter" : "",
                         static_cast<unsigned long long>(block->workflow_retry_backoff_ms));
            }
            emit(fmt, header);
            if (block->workflow_retry_predicate != nullptr) {
                emit(fmt, " when ");
                format_expr(fmt, block->workflow_retry_predicate);
            }
            emit_char(fmt, ':');
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            return;
        }
        case AST_WORKFLOW_CONTROL_ONCE:
            emit(fmt, "once with idempotencyKey ");
            format_expr(fmt, block->workflow_idempotency_key);
            emit_char(fmt, ':');
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            return;
        case AST_WORKFLOW_CONTROL_TIMEOUT: {
            char header[96];
            snprintf(header, sizeof(header), "timeout %llums body",
                     static_cast<unsigned long long>(block->workflow_timeout_ms));
            emit(fmt, header);
            emit_char(fmt, ':');
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            emit(fmt, "onTimeout:");
            emit_newline(fmt);
            format_workflow_body(fmt, block->workflow_timeout_handler);
            return;
        }
        case AST_WORKFLOW_CONTROL_WAIT:
            emit(fmt, "wait for ");
            format_expr(fmt, block->workflow_collection);
            emit_char(fmt, ';');
            emit_newline(fmt);
            return;
        case AST_WORKFLOW_CONTROL_DELAY:
        case AST_WORKFLOW_CONTROL_TIMER: {
            char header[96];
            snprintf(header, sizeof(header), "%s %llums",
                     block->workflow_control == AST_WORKFLOW_CONTROL_DELAY ? "delay" : "timer",
                     static_cast<unsigned long long>(block->workflow_duration_ms));
            emit(fmt, header);
            emit_newline(fmt);
            return;
        }
        case AST_WORKFLOW_CONTROL_AWAIT_EVENT:
            emit(fmt, "awaitEvent ");
            format_expr(fmt, block->workflow_event_selector);
            if (block->workflow_timeout_ms != 0) {
                char timeout[64];
                snprintf(timeout, sizeof(timeout), " timeout %llums",
                         static_cast<unsigned long long>(block->workflow_timeout_ms));
                emit(fmt, timeout);
            }
            emit_char(fmt, ';');
            emit_newline(fmt);
            return;
        case AST_WORKFLOW_CONTROL_CANCEL:
            emit(fmt, "cancel ");
            format_expr(fmt, block->workflow_collection);
            emit_char(fmt, ';');
            emit_newline(fmt);
            return;
        case AST_WORKFLOW_CONTROL_COMPENSATE:
            emit(fmt, "compensate:");
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            return;
        case AST_WORKFLOW_CONTROL_CHOOSE:
            emit(fmt, "choose");
            if (block->workflow_result_name != nullptr &&
                block->workflow_result_name_length != 0) {
                emit(fmt, " as ");
                emit_str(fmt, block->workflow_result_name, block->workflow_result_name_length);
            }
            emit_char(fmt, ':');
            emit_newline(fmt);
            fmt->indent_level++;
            for (size_t i = 0; i < block->workflow_choice_arm_count; ++i) {
                ASTWorkflowChoiceArm const* arm = &block->workflow_choice_arms[i];
                if (arm->is_else) {
                    emit(fmt, "else:");
                } else {
                    emit(fmt, "when ");
                    format_expr(fmt, arm->condition);
                    emit_char(fmt, ':');
                }
                emit_newline(fmt);
                format_workflow_body(fmt, arm->body);
            }
            fmt->indent_level--;
            return;
        case AST_WORKFLOW_CONTROL_FOR_EACH:
            emit(fmt, block->workflow_parallel_for ? "parallelFor " : "foreach ");
            emit_str(fmt, block->workflow_item_name, block->workflow_item_name_length);
            emit(fmt, " in ");
            format_expr(fmt, block->workflow_collection);
            if (block->workflow_parallel_for) {
                char limit[48];
                snprintf(limit, sizeof(limit), " limit %llu",
                         static_cast<unsigned long long>(block->workflow_max_concurrency));
                emit(fmt, limit);
            }
            emit_char(fmt, ':');
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            return;
        case AST_WORKFLOW_CONTROL_MAP: {
            emit(fmt, "map ");
            emit_str(fmt, block->workflow_item_name, block->workflow_item_name_length);
            emit(fmt, " in ");
            format_expr(fmt, block->workflow_collection);
            emit(fmt, " as ");
            emit_str(fmt, block->workflow_result_name, block->workflow_result_name_length);
            if (block->workflow_max_concurrency != 0) {
                char limit[48];
                snprintf(limit, sizeof(limit), " limit %llu",
                         static_cast<unsigned long long>(block->workflow_max_concurrency));
                emit(fmt, limit);
            }
            emit_char(fmt, ':');
            emit_newline(fmt);
            format_workflow_body(fmt, stmt);
            return;
        }
        case AST_WORKFLOW_CONTROL_REDUCE:
            emit(fmt, "reduce ");
            format_expr(fmt, block->workflow_collection);
            emit(fmt, " with ");
            emit_str(fmt, block->workflow_reducer_name, block->workflow_reducer_name_length);
            emit(fmt, " as ");
            emit_str(fmt, block->workflow_result_name, block->workflow_result_name_length);
            emit_newline(fmt);
            return;
        case AST_WORKFLOW_CONTROL_NONE:
            break;
    }
}

static void format_macro_body(VjFormatter* fmt, ASTStmt* body) {
    if (!body || body->type != STMT_BLOCK || body->as.block.count != 1 ||
        !body->as.block.statements[0] ||
        body->as.block.statements[0]->type != STMT_EXPRESSION) {
        format_stmt(fmt, body);
        return;
    }

    ASTStmt* expression_stmt = body->as.block.statements[0];
    emit(fmt, "{");
    emit_newline(fmt);
    fmt->indent_level++;
    if (expression_stmt->comments.leading_count > 0) {
        emit_leading_comments(fmt, expression_stmt->comments.leading,
                              expression_stmt->comments.leading_count);
    }
    format_expr(fmt, expression_stmt->as.expression.expr);
    if (expression_stmt->comments.trailing_count > 0) {
        emit_trailing_comments(fmt, expression_stmt->comments.trailing,
                               expression_stmt->comments.trailing_count);
    }
    emit_newline(fmt);
    fmt->indent_level--;
    emit_char(fmt, '}');
    emit_newline(fmt);
}

static void format_constraint(VjFormatter* fmt, ASTTypeExpr* type) {
    if (!type) {
        return;
    }

    // Special handling for union types in constraint context - use + instead of |
    if (type->kind == AST_TYPE_UNION) {
        for (size_t i = 0; i < type->as.union_type.member_count; i++) {
            if (i > 0) {
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                emit_char(fmt, '+');
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
            }
            format_type_expr(fmt, type->as.union_type.members[i]);
        }
    } else {
        format_type_expr(fmt, type);
    }
}

// ============================================================================
// Comment Formatting
// ============================================================================

/**
 * @brief Emit leading comments (standalone comments before a node)
 */
static void emit_leading_comments(VjFormatter* fmt, const Comment* comments, size_t count) {
    if (!comments || count == 0) {
        return;
    }
    for (size_t i = 0; i < count; i++) {
        emit_str(fmt, comments[i].text, comments[i].length);
        emit_newline(fmt);
    }
}

/**
 * @brief Emit trailing comments (inline comments after a node)
 */
static void emit_trailing_comments(VjFormatter* fmt, const Comment* comments, size_t count) {
    if (!comments || count == 0) {
        return;
    }
    for (size_t i = 0; i < count; i++) {
        emit(fmt, "  ");  // Two spaces before comment
        emit_str(fmt, comments[i].text, comments[i].length);
    }
}

// ============================================================================
// Type Expression Formatting
// ============================================================================

static void format_type_expr(VjFormatter* fmt, ASTTypeExpr* type) { // NOLINT(readability-function-size): type formatting is one exhaustive AST-kind dispatch.
    if (!type) {
        emit(fmt, "void");
        return;
    }

    switch (type->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            emit_str(fmt, type->as.named.name, type->as.named.length);
            break;

        case AST_TYPE_APPLIED: {
            format_type_expr(fmt, type->as.applied.base);
            emit_char(fmt, '<');
            for (size_t i = 0; i < type->as.applied.arg_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                format_type_expr(fmt, type->as.applied.type_args[i]);
            }
            emit_char(fmt, '>');
            break;
        }

        case AST_TYPE_ARRAY:
            emit_char(fmt, '[');
            format_type_expr(fmt, type->as.array.element_type);
            if (type->as.array.size >= 0) {
                emit_char(fmt, ';');
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                char size_buf[32];
                snprintf(size_buf, sizeof(size_buf), "%lld",
                         (long long)type->as.array.size);
                emit(fmt, size_buf);
            }
            emit_char(fmt, ']');
            break;

        case AST_TYPE_FUNCTION: {
            emit(fmt, "func(");
            for (size_t i = 0; i < type->as.function.param_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                // Output parameter name if present
                if (type->as.function.param_names && type->as.function.param_names[i]) {
                    emit_str(fmt, type->as.function.param_names[i],
                             type->as.function.param_name_lengths[i]);
                    emit(fmt, ":");
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                format_type_expr(fmt, type->as.function.param_types[i]);
                if (type->as.function.is_variadic &&
                    i + 1 == type->as.function.param_count) emit(fmt, "...");
            }
            emit(fmt, ")");
            if (type->as.function.return_type) {
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                emit(fmt, "->");
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                format_type_expr(fmt, type->as.function.return_type);
            }
            break;
        }

        case AST_TYPE_NULLABLE:
            if (type->as.nullable.inner &&
                (type->as.nullable.inner->kind == AST_TYPE_UNION ||
                 type->as.nullable.inner->kind == AST_TYPE_FUNCTION ||
                 type->as.nullable.inner->kind == AST_TYPE_POINTER ||
                 type->as.nullable.inner->kind == AST_TYPE_REFERENCE)) {
                emit_char(fmt, '(');
                format_type_expr(fmt, type->as.nullable.inner);
                emit_char(fmt, ')');
            } else {
                format_type_expr(fmt, type->as.nullable.inner);
            }
            emit_char(fmt, '?');
            break;

        case AST_TYPE_POINTER:
            emit_char(fmt, '*');
            format_type_expr(fmt, type->as.pointer.pointee);
            break;

        case AST_TYPE_REFERENCE:
            emit_char(fmt, '&');
            format_type_expr(fmt, type->as.pointer.pointee);
            break;

        case AST_TYPE_UNION:
            for (size_t i = 0; i < type->as.union_type.member_count; i++) {
                if (i > 0) {
                    if (fmt->config.space_around_operators) {
                        emit_space(fmt);
                    }
                    emit_char(fmt, '|');
                    if (fmt->config.space_around_operators) {
                        emit_space(fmt);
                    }
                }
                format_type_expr(fmt, type->as.union_type.members[i]);
            }
            break;
    }
}

// ============================================================================
// Expression Formatting
// ============================================================================

/**
 * @brief Extract original text for a literal from source using location
 * Preserves hex/binary/octal formats and numeric separators
 */
static const char* extract_literal_text(VjFormatter* fmt, Location loc, char* buf,
                                        size_t buf_size) {
    if (!fmt->source) {
        return nullptr;
    }

    const char* start = fmt->source + loc.offset;
    const char* p = start;

    // Scan the numeric literal
    // Handle hex (0x), binary (0b), octal (0o), float, and underscore separators
    if (*p >= '0' && *p <= '9') {
        // Check for special prefixes
        if (*p == '0' && (p[1] == 'x' || p[1] == 'X')) {
            // Hexadecimal: 0x...
            p += 2;
            while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
                   (*p >= 'A' && *p <= 'F') || *p == '_') {
                p++;
            }
        } else if (*p == '0' && (p[1] == 'b' || p[1] == 'B')) {
            // Binary: 0b...
            p += 2;
            while (*p == '0' || *p == '1' || *p == '_') {
                p++;
            }
        } else if (*p == '0' && (p[1] == 'o' || p[1] == 'O')) {
            // Octal: 0o...
            p += 2;
            while ((*p >= '0' && *p <= '7') || *p == '_') {
                p++;
            }
        } else {
            // Decimal integer or float
            while ((*p >= '0' && *p <= '9') || *p == '_') {
                p++;
            }

            // Check for float (decimal point or exponent)
            // BUT: Don't treat ".." as decimal point (it's a range operator)
            if (*p == '.' && p[1] != '.') {
                p++;
                while ((*p >= '0' && *p <= '9') || *p == '_') {
                    p++;
                }
            }
            if (*p == 'e' || *p == 'E') {
                p++;
                if (*p == '+' || *p == '-') {
                    p++;
                }
                while ((*p >= '0' && *p <= '9') || *p == '_') {
                    p++;
                }
            }
        }

        // Copy to buffer
        size_t const len = p - start;
        if (len > 0 && len < buf_size) {
            memcpy(buf, start, len);
            buf[len] = '\0';
            return buf;
        }
    }

    return nullptr;
}

// Preserve source-level literal spellings that are collapsed in the AST.
// In particular, the parser intentionally represents `undefined` as the same
// runtime-null node as `null`, and character literals share the string node.
// Re-emitting the decoded AST value would therefore change valid source text
// (and can change a character literal into a string literal).  The formatter
// owns layout, not literal meaning, so use the original token whenever the
// source location is available.
static bool emit_original_literal(VjFormatter* fmt, Location loc, bool string_like) {
    if (!fmt || !fmt->source) {
        return false;
    }

    size_t const source_length = std::strlen(fmt->source);
    if (loc.offset >= source_length) {
        return false;
    }

    const char* start = fmt->source + loc.offset;
    if (string_like) {
        char const quote = start[0];
        if (quote != '"' && quote != '\'' && quote != '`') {
            return false;
        }

        bool escaped = false;
        for (size_t i = 1; loc.offset + i < source_length; ++i) {
            char const current = start[i];
            if (escaped) {
                escaped = false;
                continue;
            }
            if (current == '\\') {
                escaped = true;
                continue;
            }
            if (current == quote) {
                emit_str(fmt, start, i + 1);
                return true;
            }
            if (current == '\n' || current == '\r') {
                return false;
            }
        }
        return false;
    }

    const char* spelling = nullptr;
    size_t spelling_length = 0;
    if (std::strncmp(start, "undefined", 9) == 0) {
        spelling = "undefined";
        spelling_length = 9;
    } else if (std::strncmp(start, "null", 4) == 0) {
        spelling = "null";
        spelling_length = 4;
    } else {
        return false;
    }

    size_t const end = loc.offset + spelling_length;
    if (end < source_length) {
        char const next = fmt->source[end];
        bool const identifier_char =
            (next >= 'a' && next <= 'z') || (next >= 'A' && next <= 'Z') ||
            (next >= '0' && next <= '9') || next == '_';
        if (identifier_char) {
            return false;
        }
    }
    emit_str(fmt, spelling, spelling_length);
    return true;
}

static void format_expr(VjFormatter* fmt, ASTExpr* expr) { // NOLINT(readability-function-size): expression formatting is one exhaustive AST-kind dispatch.
    if (!expr) {
        return;
    }

    switch (expr->type) {
        case EXPR_INTEGER: {
            // Try to preserve original format (hex, binary, octal, underscores)
            char buf[64];
            const char* original = extract_literal_text(fmt, expr->location, buf, sizeof(buf));
            if (original) {
                emit(fmt, original);
            } else {
                // Fallback to decimal if source not available
                char fallback[32];
                snprintf(fallback, sizeof(fallback), "%lld", expr->as.integer_lit.value);
                emit(fmt, fallback);
            }
            break;
        }

        case EXPR_FLOAT: {
            // Try to preserve original format
            char buf[64];
            const char* original = extract_literal_text(fmt, expr->location, buf, sizeof(buf));
            if (original) {
                emit(fmt, original);
            } else {
                // Fallback to standard format if source not available
                char fallback[32];
                snprintf(fallback, sizeof(fallback), "%.15g", expr->as.float_lit.value);
                emit(fmt, fallback);
            }
            break;
        }

        case EXPR_STRING:
            if (!emit_original_literal(fmt, expr->location, true)) {
                emit_char(fmt, '"');
                emit_escaped_string(fmt, expr->as.string_lit.value, expr->as.string_lit.length);
                emit_char(fmt, '"');
            }
            break;

        case EXPR_INTERPOLATED: {
            char quote = '"';
            if (fmt->source && expr->location.offset < std::strlen(fmt->source)) {
                const char original = fmt->source[expr->location.offset];
                if (original == '`' || original == '\'' || original == '"') quote = original;
            }
            emit_char(fmt, quote);
            for (size_t i = 0; i < expr->as.interpolated.part_count; i++) {
                ASTInterpPart const* part = &expr->as.interpolated.parts[i];
                if (part->is_literal) {
                    emit_str(fmt, part->as.string.value, part->as.string.length);
                } else {
                    emit(fmt, "${");
                    format_expr(fmt, part->as.expr);
                    emit_char(fmt, '}');
                }
            }
            emit_char(fmt, quote);
            break;
        }

        case EXPR_BOOL:
            emit(fmt, expr->as.bool_lit.value ? "true" : "false");
            break;

        case EXPR_NULL:
            if (!emit_original_literal(fmt, expr->location, false)) {
                emit(fmt, expr->as.null_literal_is_undefined ? "undefined" : "null");
            }
            break;

        case EXPR_IDENTIFIER:
            emit_str(fmt, expr->as.identifier.name, expr->as.identifier.length);
            break;

        case EXPR_BINARY: {
            format_expr(fmt, expr->as.binary.left);
            if (expr->as.binary.op == ast_token_kind(TOKEN_QUESTION_DOT)) {
                emit(fmt, "?.");
                format_expr(fmt, expr->as.binary.right);
                break;
            }
            bool const is_range_op =
                (expr->as.binary.op == ast_token_kind(TOKEN_DOT_DOT) ||
                 expr->as.binary.op == ast_token_kind(TOKEN_DOT_DOT_EQ) ||
                 expr->as.binary.op == ast_token_kind(TOKEN_ELLIPSIS));
            if (fmt->config.space_around_operators && !is_range_op) {
                emit_space(fmt);
            }
            emit(fmt, vj::lexer::token_type_name_impl(expr->as.binary.op).data());
            if (fmt->config.space_around_operators && !is_range_op) {
                emit_space(fmt);
            }
            format_expr(fmt, expr->as.binary.right);
            break;
        }

        case EXPR_UNARY:
            if (expr->as.unary.prefix) {
                emit(fmt, vj::lexer::token_type_name_impl(expr->as.unary.op).data());
                // Keyword unaries (`await`) need a separating space before the operand.
                if (expr->as.unary.op == ast_token_kind(TOKEN_KW_AWAIT)) {
                    emit_space(fmt);
                }
            }
            format_expr(fmt, expr->as.unary.operand);
            if (!expr->as.unary.prefix) {
                emit(fmt, vj::lexer::token_type_name_impl(expr->as.unary.op).data());
            }
            break;

        case EXPR_GROUPING:
            emit_char(fmt, '(');
            format_expr(fmt, expr->as.grouping.expr);
            emit_char(fmt, ')');
            break;

        case EXPR_CALL: {
            format_expr(fmt, expr->as.call.callee);
            if (expr->as.call.type_arg_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < expr->as.call.type_arg_count; i++) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    format_type_expr(fmt, expr->as.call.type_args[i]);
                }
                emit_char(fmt, '>');
            }
            if (fmt->config.space_before_paren) {
                emit_space(fmt);
            }
            emit_char(fmt, '(');
            const size_t positional_count = expr->as.call.workflow_with_expr != nullptr &&
                                                    expr->as.call.arg_count > 0
                                                ? expr->as.call.arg_count - 1
                                                : expr->as.call.arg_count;
            for (size_t i = 0; i < positional_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                format_expr(fmt, expr->as.call.arguments[i]);
            }
            emit_char(fmt, ')');
            if (expr->as.call.workflow_with_expr != nullptr) {
                emit_space(fmt);
                emit(fmt, "with");
                emit_space(fmt);
                format_expr(fmt, expr->as.call.workflow_with_expr);
            }
            break;
        }

        case EXPR_INDEX:
            format_expr(fmt, expr->as.index.array);
            emit_char(fmt, '[');
            format_expr(fmt, expr->as.index.index);
            emit_char(fmt, ']');
            break;

        case EXPR_MEMBER:
            format_expr(fmt, expr->as.member.object);
            emit_char(fmt, '.');
            emit_str(fmt, expr->as.member.member, expr->as.member.member_length);
            break;

        case EXPR_SCOPE_ACCESS:
            format_expr(fmt, expr->as.scope.object);
            emit(fmt, "::");
            emit_str(fmt, expr->as.scope.name, expr->as.scope.name_length);
            break;

        case EXPR_ARRAY: {
            emit_char(fmt, '[');
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                if (expr->as.array.is_spread && expr->as.array.is_spread[i]) {
                    emit(fmt, "...");
                }
                format_expr(fmt, expr->as.array.elements[i]);
            }
            emit_char(fmt, ']');
            break;
        }

        case EXPR_TUPLE: {
            emit_char(fmt, '(');
            for (size_t i = 0; i < expr->as.array.count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                if (expr->as.array.is_spread && expr->as.array.is_spread[i]) {
                    emit(fmt, "...");
                }
                format_expr(fmt, expr->as.array.elements[i]);
            }
            if (expr->as.array.count == 1) {
                emit_char(fmt, ',');
            }
            emit_char(fmt, ')');
            break;
        }

        case EXPR_OBJECT: {
            emit_char(fmt, '{');
            for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                if (expr->as.object_lit.fields[i].is_spread) {
                    emit(fmt, "...");
                    format_expr(fmt, expr->as.object_lit.fields[i].value);
                } else {
                    if (expr->as.object_lit.fields[i].key_is_string) {
                        emit_char(fmt, '"');
                        emit_escaped_string(fmt, expr->as.object_lit.fields[i].name,
                                            expr->as.object_lit.fields[i].name_length);
                        emit_char(fmt, '"');
                    } else {
                        emit_str(fmt, expr->as.object_lit.fields[i].name,
                                 expr->as.object_lit.fields[i].name_length);
                    }
                    emit_char(fmt, ':');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                    format_expr(fmt, expr->as.object_lit.fields[i].value);
                }
            }
            emit_char(fmt, '}');
            break;
        }

        case EXPR_ASSIGNMENT: {
            format_expr(fmt, expr->as.assign.target);
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }

            // Emit the correct assignment operator based on token type
            switch (expr->as.assign.op) {
                case ast_token_kind(TOKEN_ASSIGN):
                    emit_char(fmt, '=');
                    break;
                case ast_token_kind(TOKEN_PLUS_ASSIGN):
                    emit(fmt, "+=");
                    break;
                case ast_token_kind(TOKEN_MINUS_ASSIGN):
                    emit(fmt, "-=");
                    break;
                case ast_token_kind(TOKEN_STAR_ASSIGN):
                    emit(fmt, "*=");
                    break;
                case ast_token_kind(TOKEN_SLASH_ASSIGN):
                    emit(fmt, "/=");
                    break;
                case ast_token_kind(TOKEN_MODULO_ASSIGN):
                    emit(fmt, "%=");
                    break;
                default:
                    emit_char(fmt, '=');
                    break;
            }

            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            format_expr(fmt, expr->as.assign.value);
            break;
        }

        case EXPR_DESTRUCT_ASSIGN:
            format_pattern(fmt, expr->as.destruct_assign.pattern);
            emit(fmt, " = ");
            format_expr(fmt, expr->as.destruct_assign.value);
            break;

        case EXPR_TERNARY:
            format_expr(fmt, expr->as.ternary.condition);
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            emit_char(fmt, '?');
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            format_expr(fmt, expr->as.ternary.then_expr);
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            emit_char(fmt, ':');
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            format_expr(fmt, expr->as.ternary.else_expr);
            break;

        case EXPR_LAMBDA: {
            emit_char(fmt, '(');
            for (size_t i = 0; i < expr->as.lambda.param_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                emit_str(fmt, expr->as.lambda.params[i].name,
                         expr->as.lambda.params[i].name_length);
                if (expr->as.lambda.params[i].type_expr) {
                    emit(fmt, ":");
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                    format_type_expr(fmt, expr->as.lambda.params[i].type_expr);
                }
                if (expr->as.lambda.params[i].is_variadic) emit(fmt, "...");
                if (expr->as.lambda.params[i].default_expr) {
                    emit(fmt, " = ");
                    format_expr(fmt, expr->as.lambda.params[i].default_expr);
                }
            }
            emit_char(fmt, ')');
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            emit(fmt, "=>");
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            if (expr->as.lambda.is_expression && expr->as.lambda.body_expr) {
                format_expr(fmt, expr->as.lambda.body_expr);
            } else if (expr->as.lambda.body_block) {
                format_stmt(fmt, expr->as.lambda.body_block);
            }
            break;
        }

        case EXPR_STRUCT: {
            // Format struct literal: TypeName { field: value, field2: value2 }
            emit_str(fmt, expr->as.struct_lit.type_name, expr->as.struct_lit.type_name_length);
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            emit_char(fmt, '{');
            if (fmt->config.space_after_comma) {
                emit_space(fmt);
            }

            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                if (expr->as.struct_lit.fields[i].is_spread) {
                    emit(fmt, "...");
                    format_expr(fmt, expr->as.struct_lit.fields[i].value);
                    continue;
                }
                emit_str(fmt, expr->as.struct_lit.fields[i].name,
                         expr->as.struct_lit.fields[i].name_length);
                emit(fmt, ":");
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                format_expr(fmt, expr->as.struct_lit.fields[i].value);
            }

            if (fmt->config.space_after_comma) {
                emit_space(fmt);
            }
            emit_char(fmt, '}');
            break;
        }

        case EXPR_COMPTIME:
            emit(fmt, "comptime");
            emit_space(fmt);
            if (expr->as.comptime.is_block) {
                format_stmt(fmt, expr->as.comptime.block);
            } else {
                format_expr(fmt, expr->as.comptime.expr);
            }
            break;

        case EXPR_MACRO_CALL:
            emit_char(fmt, '@');
            emit_str(fmt, expr->as.macro_call.name, expr->as.macro_call.name_length);
            emit_char(fmt, '(');
            for (size_t i = 0; i < expr->as.macro_call.arg_count; i++) {
                if (i > 0) emit(fmt, ", ");
                format_expr(fmt, expr->as.macro_call.args[i]);
            }
            emit_char(fmt, ')');
            break;

        case EXPR_MATCH:
            emit(fmt, "match ");
            format_expr(fmt, expr->as.match.subject);
            emit(fmt, " {");
            emit_newline(fmt);
            fmt->indent_level++;
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                ASTMatchArm const* arm = &expr->as.match.arms[i];
                if (arm->comments.leading_count > 0) {
                    emit_leading_comments(fmt, arm->comments.leading, arm->comments.leading_count);
                }
                format_pattern(fmt, arm->pattern);
                emit(fmt, " => ");
                if (arm->is_block) {
                    format_stmt(fmt, arm->body);
                } else {
                    format_expr(fmt, arm->value);
                    emit_char(fmt, ',');
                    if (arm->comments.trailing_count > 0) {
                        emit_trailing_comments(fmt, arm->comments.trailing,
                                              arm->comments.trailing_count);
                    }
                    emit_newline(fmt);
                }
            }
            fmt->indent_level--;
            emit_char(fmt, '}');
            break;

        case EXPR_CAST:
            format_expr(fmt, expr->as.cast.operand);
            emit(fmt, " as ");
            format_type_expr(fmt, expr->as.cast.target_type);
            break;

        default:
            emit(fmt, "/* unsupported expression */");
            break;
    }
}

// ============================================================================
// Statement Formatting
// ============================================================================

static void format_stmt(VjFormatter* fmt, ASTStmt* stmt) { // NOLINT(readability-function-size): statement formatting is one exhaustive AST-kind dispatch.
    if (!stmt) {
        return;
    }

    // Emit leading comments
    if (stmt->comments.leading_count > 0) {
        emit_leading_comments(fmt, stmt->comments.leading, stmt->comments.leading_count);
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            format_expr(fmt, stmt->as.expression.expr);
            // A match expression used as a statement is parsed through the
            // dedicated match-statement entry point. Its closing brace is
            // the statement terminator; appending a semicolon here would be
            // reparsed as a separate empty statement on the next pass.
            if (!stmt->as.expression.expr || stmt->as.expression.expr->type != EXPR_MATCH) {
                emit_char(fmt, ';');
            }
            // Emit trailing comments before newline
            if (stmt->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            break;

        case STMT_BLOCK: {
            if (stmt->as.block.workflow_control != AST_WORKFLOW_CONTROL_NONE) {
                format_workflow_block(fmt, stmt);
                break;
            }
            emit_char(fmt, '{');
            // Emit trailing comments after opening brace
            if (stmt->comments.trailing_count > 0) {
                emit(fmt, "  ");
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            fmt->indent_level++;

            // Each statement will emit its own leading comments
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                format_stmt(fmt, stmt->as.block.statements[i]);
            }

            // Emit inner comments (comments after last statement, before '}')
            if (stmt->as.block.inner_comment_count > 0) {
                emit_leading_comments(fmt, stmt->as.block.inner_comments,
                                      stmt->as.block.inner_comment_count);
            }

            fmt->indent_level--;
            emit_char(fmt, '}');
            emit_newline(fmt);
            break;
        }

        case STMT_IF: {
            emit(fmt, "if");
            emit_space(fmt);
            if (stmt->as.if_stmt.binding_name && stmt->as.if_stmt.binding_value) {
                emit_char(fmt, '(');
                emit(fmt, "let");
                emit_space(fmt);
                emit_str(fmt, stmt->as.if_stmt.binding_name,
                         stmt->as.if_stmt.binding_name_length);
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                emit_char(fmt, '=');
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                format_expr(fmt, stmt->as.if_stmt.binding_value);
                emit_char(fmt, ')');
            } else {
                format_expr(fmt, stmt->as.if_stmt.condition);
            }
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.if_stmt.then_branch);
            if (stmt->as.if_stmt.else_branch) {
                // Remove trailing newline so 'else' stays on the same line as '}'
                if (fmt->buffer->length > 0 && fmt->buffer->data[fmt->buffer->length - 1] == '\n') {
                    fmt->buffer->length--;
                    fmt->buffer->data[fmt->buffer->length] = '\0';
                    fmt->at_line_start = false;
                }
                emit_space(fmt);
                emit(fmt, "else");
                if (fmt->config.space_before_brace) {
                    emit_space(fmt);
                }
                format_stmt(fmt, stmt->as.if_stmt.else_branch);
            }
            break;
        }

        case STMT_WHILE: {
            emit(fmt, "while");
            if (fmt->config.space_before_paren) {
                emit_space(fmt);
            }
            emit_char(fmt, '(');
            // The while grammar owns the outer condition parentheses. The
            // parser retains that pair as one grouping node, so do not emit
            // it again while formatting the statement condition.
            ASTExpr* condition = stmt->as.while_stmt.condition;
            if (condition && condition->type == EXPR_GROUPING) {
                condition = condition->as.grouping.expr;
            }
            format_expr(fmt, condition);
            emit_char(fmt, ')');
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.while_stmt.body);
            break;
        }

        case STMT_FOR: {
            emit(fmt, "for");
            if (fmt->config.space_before_paren) {
                emit_space(fmt);
            }
            emit_char(fmt, '(');
            if (stmt->as.for_stmt.init) {
                format_for_init(fmt, stmt->as.for_stmt.init);
            } else {
                emit_char(fmt, ';');
            }
            if (stmt->as.for_stmt.condition) {
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                format_expr(fmt, stmt->as.for_stmt.condition);
            }
            emit_char(fmt, ';');
            if (stmt->as.for_stmt.increment) {
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                format_expr(fmt, stmt->as.for_stmt.increment);
            }
            emit_char(fmt, ')');
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.for_stmt.body);
            break;
        }

        case STMT_FOR_IN: {
            emit(fmt, "for");
            emit_space(fmt);
            format_pattern(fmt, stmt->as.for_in.pattern);
            emit_space(fmt);
            emit(fmt, "in");
            emit_space(fmt);

            // The parser should have already extracted ranges into separate fields
            // If range_end is set, format as: iterable..range_end or iterable..=range_end
            // Otherwise, just format the iterable expression
            format_expr(fmt, stmt->as.for_in.iterable);
            if (stmt->as.for_in.range_end) {
                // Don't add spaces around range operators
                emit(fmt, stmt->as.for_in.range_inclusive ? "..=" : "..");
                format_expr(fmt, stmt->as.for_in.range_end);
            }
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.for_in.body);
            break;
        }

        case STMT_RETURN:
            if (stmt->as.return_stmt.is_workflow_output) {
                emit(fmt, "output");
                emit_space(fmt);
                emit_str(fmt, stmt->as.return_stmt.workflow_output_name,
                         stmt->as.return_stmt.workflow_output_name_length);
                emit_space(fmt);
                emit(fmt, "from");
            } else if (stmt->as.return_stmt.is_workflow_publish) {
                emit(fmt, "publish");
            } else if (stmt->as.return_stmt.is_workflow_artifact) {
                emit(fmt, "artifact");
                emit_space(fmt);
                emit_str(fmt, stmt->as.return_stmt.workflow_artifact_name,
                         stmt->as.return_stmt.workflow_artifact_name_length);
                emit_space(fmt);
                emit(fmt, "from");
            } else {
                emit(fmt, "return");
            }
            if (stmt->as.return_stmt.value) {
                emit_space(fmt);
                format_expr(fmt, stmt->as.return_stmt.value);
            }
            if (stmt->as.return_stmt.is_workflow_publish &&
                stmt->as.return_stmt.workflow_publish_name_length != 0) {
                emit_space(fmt);
                emit(fmt, "as");
                emit_space(fmt);
                emit_str(fmt, stmt->as.return_stmt.workflow_publish_name,
                         stmt->as.return_stmt.workflow_publish_name_length);
            }
            emit_char(fmt, ';');
            // Emit trailing comments before newline
            if (stmt->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            break;

        case STMT_THROW:
            emit(fmt, "throw");
            if (stmt->as.throw_stmt.value) {
                emit_space(fmt);
                format_expr(fmt, stmt->as.throw_stmt.value);
            }
            emit_char(fmt, ';');
            // Emit trailing comments before newline
            if (stmt->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            break;

        case STMT_BREAK:
            emit(fmt, "break;");
            // Emit trailing comments before newline
            if (stmt->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            break;

        case STMT_CONTINUE:
            emit(fmt, "continue;");
            // Emit trailing comments before newline
            if (stmt->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, stmt->comments.trailing, stmt->comments.trailing_count);
            }
            emit_newline(fmt);
            break;

        case STMT_DEFER:
            emit(fmt, "defer");
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.defer_stmt.stmt);
            break;

        case STMT_EMPTY:
            emit_char(fmt, ';');
            emit_newline(fmt);
            break;

        case STMT_COMPTIME:
            emit(fmt, "comptime");
            emit_space(fmt);
            format_stmt(fmt, stmt->as.comptime.body);
            break;

        case STMT_DECL:
            format_decl(fmt, stmt->as.decl_stmt.decl);
            // Note: format_decl already emits newline for variable decls, so no extra newline needed
            break;

        case STMT_TRY: {
            emit(fmt, "try");
            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            format_stmt(fmt, stmt->as.try_catch.try_body);

            // Format catch clauses
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                if (fmt->config.space_before_brace) {
                    emit_space(fmt);
                }
                emit(fmt, "catch");
                if (fmt->config.space_before_paren) {
                    emit_space(fmt);
                }
                emit_char(fmt, '(');

                // Format catch variable
                if (stmt->as.try_catch.catch_clauses[i].var_name) {
                    emit_str(fmt, stmt->as.try_catch.catch_clauses[i].var_name,
                             stmt->as.try_catch.catch_clauses[i].var_name_length);

                    // Optional type annotation. Structured type expressions carry
                    // applied generic, nullable, array, and union syntax that is
                    // not represented by the legacy type_name slice.
                    if (stmt->as.try_catch.catch_clauses[i].type_expr ||
                        stmt->as.try_catch.catch_clauses[i].type_name) {
                        emit(fmt, ":");
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                        if (stmt->as.try_catch.catch_clauses[i].type_expr) {
                            format_type_expr(fmt, stmt->as.try_catch.catch_clauses[i].type_expr);
                        } else {
                            emit_str(fmt, stmt->as.try_catch.catch_clauses[i].type_name,
                                     stmt->as.try_catch.catch_clauses[i].type_name_length);
                        }
                    }
                }

                emit_char(fmt, ')');
                if (fmt->config.space_before_brace) {
                    emit_space(fmt);
                }
                format_stmt(fmt, stmt->as.try_catch.catch_clauses[i].body);
            }

            // Format finally clause if present
            if (stmt->as.try_catch.finally_body) {
                if (fmt->config.space_before_brace) {
                    emit_space(fmt);
                }
                emit(fmt, "finally");
                if (fmt->config.space_before_brace) {
                    emit_space(fmt);
                }
                format_stmt(fmt, stmt->as.try_catch.finally_body);
            }
            break;
        }

        default:
            emit(fmt, "/* unsupported statement */");
            emit_newline(fmt);
            break;
    }
    reset_blank_lines(fmt);
}

// ============================================================================
// Declaration Formatting
// ============================================================================

static void format_pattern(VjFormatter* fmt, ASTPattern* pattern) {
    if (!fmt || !pattern) return;
    switch (pattern->kind) {
        case PATTERN_WILDCARD:
            emit_char(fmt, '_');
            break;
        case PATTERN_LITERAL:
            format_expr(fmt, pattern->as.literal.value);
            break;
        case PATTERN_IDENTIFIER:
            if (pattern->as.identifier.is_mutable) emit(fmt, "mut ");
            emit_str(fmt, pattern->as.identifier.name, pattern->as.identifier.name_length);
            break;
        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            const char open = pattern->kind == PATTERN_ARRAY ? '[' : '(';
            const char close = pattern->kind == PATTERN_ARRAY ? ']' : ')';
            emit_char(fmt, open);
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                if (i > 0) emit(fmt, ", ");
                format_pattern(fmt, pattern->as.array.elements[i]);
            }
            if (pattern->as.array.rest) {
                if (pattern->as.array.element_count > 0) emit(fmt, ", ");
                emit(fmt, "...");
                format_pattern(fmt, pattern->as.array.rest);
            }
            if (pattern->kind == PATTERN_TUPLE && pattern->as.array.element_count == 1) {
                emit_char(fmt, ',');
            }
            emit_char(fmt, close);
            break;
        }
        case PATTERN_STRUCT:
            if (pattern->as.struct_pattern.type_name) {
                emit_str(fmt, pattern->as.struct_pattern.type_name,
                         pattern->as.struct_pattern.type_name_length);
            }
            emit_char(fmt, '{');
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                if (i > 0) emit(fmt, ", ");
                ASTPatternField const* field = &pattern->as.struct_pattern.fields[i];
                emit_str(fmt, field->name, field->name_length);
                if (field->pattern) {
                    emit(fmt, ": ");
                    format_pattern(fmt, field->pattern);
                }
            }
            if (pattern->as.struct_pattern.rest) {
                if (pattern->as.struct_pattern.field_count > 0) emit(fmt, ", ");
                emit(fmt, "..");
            }
            emit_char(fmt, '}');
            break;
        case PATTERN_VARIANT:
            emit_str(fmt, pattern->as.variant.name, pattern->as.variant.name_length);
            if (pattern->as.variant.inner) {
                emit_char(fmt, '(');
                format_pattern(fmt, pattern->as.variant.inner);
                emit_char(fmt, ')');
            }
            break;
        case PATTERN_RANGE:
            format_expr(fmt, pattern->as.range.start);
            emit(fmt, pattern->as.range.inclusive ? "..=" : "..");
            format_expr(fmt, pattern->as.range.end);
            break;
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                if (i > 0) emit(fmt, " | ");
                format_pattern(fmt, pattern->as.or_pattern.patterns[i]);
            }
            break;
        case PATTERN_GUARD:
            format_pattern(fmt, pattern->as.guard.pattern);
            emit(fmt, " if ");
            format_expr(fmt, pattern->as.guard.condition);
            break;
    }
}

static void format_for_init(VjFormatter* fmt, ASTStmt* init) {
    if (!fmt || !init) {
        return;
    }

    if (init->type == STMT_EXPRESSION) {
        format_expr(fmt, init->as.expression.expr);
        emit_char(fmt, ';');
        return;
    }

    if (init->type == STMT_EMPTY) {
        emit_char(fmt, ';');
        return;
    }

    if (init->type != STMT_DECL || !init->as.decl_stmt.decl) {
        format_stmt(fmt, init);
        return;
    }

    ASTDecl* decl = init->as.decl_stmt.decl;
    if (decl->type == DECL_VARIABLE) {
        if (decl->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST) {
            emit(fmt, "const");
        } else {
            emit(fmt, "let");
            if (decl->as.var.binding_kind == ASTBindingKind::AST_BINDING_MUT) {
                emit_space(fmt);
                emit(fmt, "mut");
            }
        }
        emit_space(fmt);
        emit_str(fmt, decl->as.var.name, decl->as.var.name_length);
        if (decl->as.var.type_expr) {
            emit(fmt, ":");
            if (fmt->config.space_after_comma) {
                emit_space(fmt);
            }
            format_type_expr(fmt, decl->as.var.type_expr);
        }
        if (decl->as.var.initializer) {
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            emit_char(fmt, '=');
            if (fmt->config.space_around_operators) {
                emit_space(fmt);
            }
            format_expr(fmt, decl->as.var.initializer);
        }
        emit_char(fmt, ';');
        return;
    }

    if (decl->type == DECL_DESTRUCTURE) {
        if (decl->as.destruct.binding_kind == ASTBindingKind::AST_BINDING_CONST) {
            emit(fmt, "const");
        } else if (decl->as.destruct.binding_kind == ASTBindingKind::AST_BINDING_MUT) {
            emit(fmt, "let mut");
        } else {
            emit(fmt, "let");
        }
        emit_space(fmt);
        format_pattern(fmt, decl->as.destruct.pattern);
        emit(fmt, " = ");
        format_expr(fmt, decl->as.destruct.initializer);
        emit_char(fmt, ';');
        return;
    }

    format_stmt(fmt, init);
}

static void format_decl(VjFormatter* fmt, ASTDecl* decl) { // NOLINT(readability-function-size): declaration formatting is one exhaustive AST-kind dispatch.
    if (!decl) {
        return;
    }

    // Emit leading comments
    const bool suppress_leading_comment = fmt->suppress_next_decl_leading_comment;
    fmt->suppress_next_decl_leading_comment = false;
    if (!suppress_leading_comment && decl->comments.leading_count > 0) {
        emit_leading_comments(fmt, decl->comments.leading, decl->comments.leading_count);
    }

    switch (decl->visibility.level) {
        case VISIBILITY_PUBLIC: emit(fmt, "pub "); break;
        case VISIBILITY_CRATE: emit(fmt, "pub(crate) "); break;
        case VISIBILITY_SUPER: emit(fmt, "pub(super) "); break;
        case VISIBILITY_MODULE:
            emit(fmt, "pub(in ");
            emit_str(fmt, decl->visibility.module_path, decl->visibility.module_path_length);
            emit(fmt, ") ");
            break;
        case VISIBILITY_PRIVATE: break;
    }

    switch (decl->type) {
        case DECL_VARIABLE: {
            if (decl->as.var.is_workflow_input) {
                emit(fmt, "input");
            } else if (decl->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST) {
                emit(fmt, "const");
            } else {
                emit(fmt, "let");
                if (decl->as.var.binding_kind == ASTBindingKind::AST_BINDING_MUT) {
                    emit_space(fmt);
                    emit(fmt, "mut");
                }
            }
            emit_space(fmt);
            emit_str(fmt, decl->as.var.name, decl->as.var.name_length);

            if (decl->as.var.type_expr) {
                emit(fmt, ":");
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                format_type_expr(fmt, decl->as.var.type_expr);
            }

            if (decl->as.var.initializer) {
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                emit_char(fmt, '=');
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                format_expr(fmt, decl->as.var.initializer);
            }
            emit_char(fmt, ';');
            // Emit trailing comments before newline
            if (decl->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, decl->comments.trailing, decl->comments.trailing_count);
            }
            emit_newline(fmt);
            break;
        }

        case DECL_DESTRUCTURE: {
            if (decl->as.destruct.binding_kind == ASTBindingKind::AST_BINDING_CONST) {
                emit(fmt, "const");
            } else if (decl->as.destruct.binding_kind == ASTBindingKind::AST_BINDING_MUT) {
                emit(fmt, "let mut");
            } else {
                emit(fmt, "let");
            }
            emit_space(fmt);
            format_pattern(fmt, decl->as.destruct.pattern);
            emit(fmt, " = ");
            format_expr(fmt, decl->as.destruct.initializer);
            emit_char(fmt, ';');
            if (decl->comments.trailing_count > 0) {
                emit_trailing_comments(fmt, decl->comments.trailing, decl->comments.trailing_count);
            }
            emit_newline(fmt);
            break;
        }

        case DECL_FUNCTION: {
            if (decl->as.func.is_activity) {
                emit(fmt, "activity");
                emit_space(fmt);
            } else if (decl->as.func.is_async) {
                emit(fmt, "async");
                emit_space(fmt);
            }
            if (!decl->as.func.is_activity) {
                emit(fmt, "func");
                emit_space(fmt);
                if (decl->as.func.is_operator) emit(fmt, "operator");
            }
            emit_str(fmt, decl->as.func.name, decl->as.func.name_length);

            // Type parameters
            if (decl->as.func.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.func.type_param_count; i++) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    emit_str(fmt, decl->as.func.type_params[i].name,
                             decl->as.func.type_params[i].name_length);
                    // Format constraint
                    if (decl->as.func.type_params[i].constraint) {
                        emit(fmt, ":");
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                        format_constraint(fmt, decl->as.func.type_params[i].constraint);
                    }
                    // Format default type
                    if (decl->as.func.type_params[i].default_type) {
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        emit_char(fmt, '=');
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        format_type_expr(fmt, decl->as.func.type_params[i].default_type);
                    }
                }
                emit_char(fmt, '>');
            }

            if (fmt->config.space_before_paren) {
                emit_space(fmt);
            }
            emit_char(fmt, '(');
            for (size_t i = 0; i < decl->as.func.param_count; i++) {
                if (i > 0) {
                    emit_char(fmt, ',');
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                }
                emit_str(fmt, decl->as.func.params[i].name, decl->as.func.params[i].name_length);
                if (decl->as.func.params[i].type_expr) {
                    emit(fmt, ":");
                    if (fmt->config.space_after_comma) {
                        emit_space(fmt);
                    }
                    format_type_expr(fmt, decl->as.func.params[i].type_expr);
                }
                if (decl->as.func.params[i].is_variadic) emit(fmt, "...");
                if (decl->as.func.params[i].default_expr) {
                    emit(fmt, " = ");
                    format_expr(fmt, decl->as.func.params[i].default_expr);
                }
            }
            emit_char(fmt, ')');

            // Return type
            if (decl->as.func.return_type_expr) {
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                emit(fmt, "->");
                if (fmt->config.space_around_operators) {
                    emit_space(fmt);
                }
                format_type_expr(fmt, decl->as.func.return_type_expr);
            }

            if (decl->as.func.is_activity) {
                emit_space(fmt);
                emit(fmt, "effect");
                emit_space(fmt);
                emit_str(fmt, decl->as.func.activity_effect,
                         decl->as.func.activity_effect_length);
                if (decl->as.func.body) {
                    if (fmt->config.space_before_brace) emit_space(fmt);
                    format_stmt(fmt, decl->as.func.body);
                } else {
                    emit_char(fmt, ';');
                    if (decl->comments.trailing_count > 0) {
                        emit_trailing_comments(fmt, decl->comments.trailing,
                                               decl->comments.trailing_count);
                    }
                    emit_newline(fmt);
                }
                break;
            }

            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            if (decl->as.func.body) {
                format_stmt(fmt, decl->as.func.body);
            } else {
                emit_char(fmt, ';');
                // Emit trailing comments for function declarations without body
                if (decl->comments.trailing_count > 0) {
                    emit_trailing_comments(fmt, decl->comments.trailing,
                                           decl->comments.trailing_count);
                }
                emit_newline(fmt);
            }
            break;
        }

        case DECL_STRUCT: {
            emit(fmt, "struct");
            emit_space(fmt);
            emit_str(fmt, decl->as.struct_decl.name, decl->as.struct_decl.name_length);

            // Type parameters
            if (decl->as.struct_decl.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    emit_str(fmt, decl->as.struct_decl.type_params[i].name,
                             decl->as.struct_decl.type_params[i].name_length);
                    // Format constraint
                    if (decl->as.struct_decl.type_params[i].constraint) {
                        emit(fmt, ":");
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                        format_constraint(fmt, decl->as.struct_decl.type_params[i].constraint);
                    }
                    // Format default type
                    if (decl->as.struct_decl.type_params[i].default_type) {
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        emit_char(fmt, '=');
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        format_type_expr(fmt, decl->as.struct_decl.type_params[i].default_type);
                    }
                }
                emit_char(fmt, '>');
            }

            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            emit_char(fmt, '{');
            emit_newline(fmt);

            fmt->indent_level++;
            for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
                ASTStructFieldDecl const* field = &decl->as.struct_decl.fields[i];
                if (field->comments.leading_count > 0) {
                    emit_leading_comments(fmt, field->comments.leading,
                                         field->comments.leading_count);
                }
                if (field->is_public) emit(fmt, "pub ");
                if (field->is_readonly) emit(fmt, "readonly ");
                emit_str(fmt, field->name, field->name_length);
                emit(fmt, ":");
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                format_type_expr(fmt, field->type_expr);
                if (field->default_value) {
                    emit(fmt, " = ");
                    format_expr(fmt, field->default_value);
                }
                emit_char(fmt, ',');
                if (field->comments.trailing_count > 0) {
                    emit_trailing_comments(fmt, field->comments.trailing,
                                          field->comments.trailing_count);
                }
                emit_newline(fmt);
            }
            if (decl->as.struct_decl.inner_comment_count > 0) {
                emit_leading_comments(fmt, decl->as.struct_decl.inner_comments,
                                     decl->as.struct_decl.inner_comment_count);
            }
            for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
                format_decl(fmt, decl->as.struct_decl.methods[i]);
            }
            for (size_t i = 0; i < decl->as.struct_decl.accessor_count; i++) {
                ASTPropertyAccessor const* accessor = &decl->as.struct_decl.accessors[i];
                emit(fmt, accessor->is_getter ? "get " : "set ");
                emit_str(fmt, accessor->name, accessor->name_length);
                if (accessor->is_getter) {
                    if (accessor->return_type) {
                        emit(fmt, " -> ");
                        format_type_expr(fmt, accessor->return_type);
                    }
                } else if (accessor->param) {
                    emit_char(fmt, '(');
                    emit_str(fmt, accessor->param->name, accessor->param->name_length);
                    if (accessor->param->type_expr) {
                        emit(fmt, ": ");
                        format_type_expr(fmt, accessor->param->type_expr);
                    }
                    emit_char(fmt, ')');
                }
                emit_space(fmt);
                format_stmt(fmt, accessor->body);
            }
            fmt->indent_level--;

            emit_char(fmt, '}');
            emit_newline(fmt);
            break;
        }

        case DECL_ENUM: {
            emit(fmt, "enum ");
            emit_str(fmt, decl->as.enum_decl.name, decl->as.enum_decl.name_length);
            if (decl->as.enum_decl.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.enum_decl.type_param_count; i++) {
                    if (i > 0) emit(fmt, ", ");
                    ASTTypeParam const* param = &decl->as.enum_decl.type_params[i];
                    emit_str(fmt, param->name, param->name_length);
                    if (param->constraint) {
                        emit(fmt, ": ");
                        format_constraint(fmt, param->constraint);
                    }
                    if (param->default_type) {
                        emit(fmt, " = ");
                        format_type_expr(fmt, param->default_type);
                    }
                }
                emit_char(fmt, '>');
            }
            emit(fmt, " {");
            emit_newline(fmt);
            fmt->indent_level++;
            for (size_t i = 0; i < decl->as.enum_decl.variant_count; i++) {
                ASTEnumVariant const* variant = &decl->as.enum_decl.variants[i];
                if (variant->comments.leading_count > 0) {
                    emit_leading_comments(fmt, variant->comments.leading,
                                         variant->comments.leading_count);
                }
                emit_str(fmt, variant->name, variant->name_length);
                if (variant->has_data && variant->is_struct_variant) {
                    emit(fmt, " {");
                    for (size_t j = 0; j < variant->field_count; j++) {
                        if (j > 0) emit(fmt, ", ");
                        emit_str(fmt, variant->fields[j].name, variant->fields[j].name_length);
                        emit(fmt, ": ");
                        format_type_expr(fmt, variant->fields[j].type_expr);
                    }
                    emit_char(fmt, '}');
                } else if (variant->has_data) {
                    emit_char(fmt, '(');
                    for (size_t j = 0; j < variant->tuple_type_count; j++) {
                        if (j > 0) emit(fmt, ", ");
                        format_type_expr(fmt, variant->tuple_types[j]);
                    }
                    emit_char(fmt, ')');
                }
                emit_char(fmt, ',');
                if (variant->comments.trailing_count > 0) {
                    emit_trailing_comments(fmt, variant->comments.trailing,
                                          variant->comments.trailing_count);
                }
                emit_newline(fmt);
            }
            fmt->indent_level--;
            emit_char(fmt, '}');
            emit_newline(fmt);
            break;
        }

        case DECL_TYPE_ALIAS: {
            emit(fmt, "type");
            emit_space(fmt);
            emit_str(fmt, decl->as.type_alias.name, decl->as.type_alias.name_length);
            if (decl->as.type_alias.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.type_alias.type_param_count; ++i) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) emit_space(fmt);
                    }
                    ASTTypeParam const* param = &decl->as.type_alias.type_params[i];
                    emit_str(fmt, param->name, param->name_length);
                    if (param->constraint) {
                        emit_char(fmt, ':');
                        if (fmt->config.space_after_comma) emit_space(fmt);
                        format_constraint(fmt, param->constraint);
                    }
                    if (param->default_type) {
                        if (fmt->config.space_around_operators) emit_space(fmt);
                        emit_char(fmt, '=');
                        if (fmt->config.space_around_operators) emit_space(fmt);
                        format_type_expr(fmt, param->default_type);
                    }
                }
                emit_char(fmt, '>');
            }
            if (fmt->config.space_around_operators) emit_space(fmt);
            emit_char(fmt, '=');
            if (fmt->config.space_around_operators) emit_space(fmt);
            format_type_expr(fmt, decl->as.type_alias.aliased_type);
            emit_char(fmt, ';');
            emit_newline(fmt);
            break;
        }

        case DECL_INTERFACE: {
            emit(fmt, "interface");
            emit_space(fmt);
            emit_str(fmt, decl->as.interface_decl.name, decl->as.interface_decl.name_length);

            // Type parameters
            if (decl->as.interface_decl.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.interface_decl.type_param_count; i++) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    emit_str(fmt, decl->as.interface_decl.type_params[i].name,
                             decl->as.interface_decl.type_params[i].name_length);
                    // Format constraint
                    if (decl->as.interface_decl.type_params[i].constraint) {
                        emit(fmt, ":");
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                        format_constraint(fmt, decl->as.interface_decl.type_params[i].constraint);
                    }
                    // Format default type
                    if (decl->as.interface_decl.type_params[i].default_type) {
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        emit_char(fmt, '=');
                        if (fmt->config.space_around_operators) {
                            emit_space(fmt);
                        }
                        format_type_expr(fmt, decl->as.interface_decl.type_params[i].default_type);
                    }
                }
                emit_char(fmt, '>');
            }

            if (decl->as.interface_decl.base_count > 0) {
                emit(fmt, " : ");
                for (size_t i = 0; i < decl->as.interface_decl.base_count; i++) {
                    if (i > 0) emit(fmt, ", ");
                    format_type_expr(fmt, decl->as.interface_decl.base_interfaces[i]);
                }
            }

            if (fmt->config.space_before_brace) {
                emit_space(fmt);
            }
            emit_char(fmt, '{');
            emit_newline(fmt);

            fmt->indent_level++;
            for (size_t i = 0; i < decl->as.interface_decl.method_count; i++) {
                ASTInterfaceMethod const* method = &decl->as.interface_decl.methods[i];
                if (method->comments.leading_count > 0) {
                    emit_leading_comments(fmt, method->comments.leading,
                                         method->comments.leading_count);
                }
                if (method->is_static) emit(fmt, "static ");
                emit(fmt, "func");
                emit_space(fmt);
                emit_str(fmt, method->name, method->name_length);

                if (fmt->config.space_before_paren) {
                    emit_space(fmt);
                }
                emit_char(fmt, '(');

                // Format method parameters
                for (size_t j = 0; j < method->param_count; j++) {
                    if (j > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    emit_str(fmt, method->params[j].name, method->params[j].name_length);
                    if (method->params[j].type_expr) {
                        emit(fmt, ":");
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                        format_type_expr(fmt, method->params[j].type_expr);
                    }
                    if (method->params[j].is_variadic) emit(fmt, "...");
                    if (method->params[j].default_expr) {
                        emit(fmt, " = ");
                        format_expr(fmt, method->params[j].default_expr);
                    }
                }

                emit_char(fmt, ')');

                // Format return type
                if (method->return_type) {
                    if (fmt->config.space_around_operators) {
                        emit_space(fmt);
                    }
                    emit(fmt, "->");
                    if (fmt->config.space_around_operators) {
                        emit_space(fmt);
                    }
                    format_type_expr(fmt, method->return_type);
                }

                emit(fmt, ";");
                if (method->comments.trailing_count > 0) {
                    emit_trailing_comments(fmt, method->comments.trailing,
                                          method->comments.trailing_count);
                }
                emit_newline(fmt);
            }

            // Format interface fields
            for (size_t i = 0; i < decl->as.interface_decl.field_count; i++) {
                ASTInterfaceField const* field = &decl->as.interface_decl.fields[i];
                if (field->comments.leading_count > 0) {
                    emit_leading_comments(fmt, field->comments.leading,
                                         field->comments.leading_count);
                }
                if (field->is_readonly) {
                    emit(fmt, "readonly");
                    emit_space(fmt);
                }
                emit_str(fmt, field->name, field->name_length);
                emit(fmt, ":");
                if (fmt->config.space_after_comma) {
                    emit_space(fmt);
                }
                if (field->type) {
                    format_type_expr(fmt, field->type);
                }
                emit(fmt, ";");
                if (field->comments.trailing_count > 0) {
                    emit_trailing_comments(fmt, field->comments.trailing,
                                          field->comments.trailing_count);
                }
                emit_newline(fmt);
            }

            fmt->indent_level--;

            emit_char(fmt, '}');
            emit_newline(fmt);
            break;
        }

        case DECL_IMPL:
            emit(fmt, "impl");
            if (decl->as.impl.type_param_count > 0) {
                emit_char(fmt, '<');
                for (size_t i = 0; i < decl->as.impl.type_param_count; i++) {
                    if (i > 0) emit(fmt, ", ");
                    emit_str(fmt, decl->as.impl.type_params[i].name,
                             decl->as.impl.type_params[i].name_length);
                }
                emit_char(fmt, '>');
            }
            emit_space(fmt);
            if (decl->as.impl.interface_type) {
                format_type_expr(fmt, decl->as.impl.interface_type);
                emit(fmt, " for ");
            }
            format_type_expr(fmt, decl->as.impl.target_type);
            emit(fmt, " {");
            emit_newline(fmt);
            fmt->indent_level++;
            for (size_t i = 0; i < decl->as.impl.method_count; i++) {
                format_decl(fmt, decl->as.impl.methods[i]);
            }
            fmt->indent_level--;
            emit_char(fmt, '}');
            emit_newline(fmt);
            break;

        case DECL_MACRO:
            emit(fmt, "macro ");
            emit_str(fmt, decl->as.macro.name, decl->as.macro.name_length);
            emit_char(fmt, '(');
            for (size_t i = 0; i < decl->as.macro.param_count; i++) {
                if (i > 0) emit(fmt, ", ");
                emit_str(fmt, decl->as.macro.params[i].name,
                         decl->as.macro.params[i].name_length);
                if (decl->as.macro.params[i].type_expr) {
                    emit(fmt, ": ");
                    format_type_expr(fmt, decl->as.macro.params[i].type_expr);
                }
                if (decl->as.macro.params[i].default_expr) {
                    emit(fmt, " = ");
                    format_expr(fmt, decl->as.macro.params[i].default_expr);
                }
            }
            emit(fmt, ") ");
            format_macro_body(fmt, decl->as.macro.body);
            break;

        case DECL_MODULE:
            emit(fmt, "mod ");
            emit_str(fmt, decl->as.module.name, decl->as.module.name_length);
            emit(fmt, " {");
            emit_newline(fmt);
            fmt->indent_level++;
            for (size_t i = 0; i < decl->as.module.decl_count; i++) {
                format_decl(fmt, decl->as.module.declarations[i]);
            }
            fmt->indent_level--;
            emit_char(fmt, '}');
            emit_newline(fmt);
            break;

        case DECL_IMPORT: {
            VJImportDecl const* import = decl->as.import;
            if (!import) {
                break;
            }

            emit(fmt, "import");
            emit_space(fmt);

            if (import->kind == IMPORT_SIDE_EFFECT) {
                bool dotted_module_path = import->module_path_length > 0;
                for (size_t i = 0; dotted_module_path && i < import->module_path_length; ++i) {
                    const char c = import->module_path[i];
                    const bool identifier_char = (c >= 'a' && c <= 'z') ||
                                                 (c >= 'A' && c <= 'Z') ||
                                                 (c >= '0' && c <= '9') || c == '_';
                    if (c == '.') {
                        if (i == 0 || i + 1 == import->module_path_length ||
                            import->module_path[i - 1] == '.') {
                            dotted_module_path = false;
                        }
                    } else if (!identifier_char) {
                        dotted_module_path = false;
                    }
                }
                if (dotted_module_path) {
                    emit_str(fmt, import->module_path, import->module_path_length);
                } else {
                    emit_char(fmt, '"');
                    emit_str(fmt, import->module_path, import->module_path_length);
                    emit_char(fmt, '"');
                }
            } else if (import->kind == IMPORT_MODULE_ALIAS && import->specifier_count > 0 &&
                       import->specifiers[0].alias) {
                emit_str(fmt, import->specifiers[0].alias, import->specifiers[0].alias_length);
                emit_space(fmt);
                emit(fmt, "from");
                emit_space(fmt);
                emit_char(fmt, '"');
                emit_str(fmt, import->module_path, import->module_path_length);
                emit_char(fmt, '"');
            } else if (import->kind == IMPORT_NAMED) {
                emit_char(fmt, '{');
                if (fmt->config.space_after_comma && import->specifier_count > 0) {
                    emit_space(fmt);
                }

                for (size_t i = 0; i < import->specifier_count; i++) {
                    if (i > 0) {
                        emit_char(fmt, ',');
                        if (fmt->config.space_after_comma) {
                            emit_space(fmt);
                        }
                    }
                    emit_str(fmt, import->specifiers[i].name,
                             import->specifiers[i].name_length);
                    if (import->specifiers[i].alias) {
                        emit_space(fmt);
                        emit(fmt, "as");
                        emit_space(fmt);
                        emit_str(fmt, import->specifiers[i].alias,
                                 import->specifiers[i].alias_length);
                    }
                }

                if (fmt->config.space_after_comma && import->specifier_count > 0) {
                    emit_space(fmt);
                }
                emit_char(fmt, '}');
                emit_space(fmt);
                emit(fmt, "from");
                emit_space(fmt);
                emit_char(fmt, '"');
                emit_str(fmt, import->module_path, import->module_path_length);
                emit_char(fmt, '"');
            } else if (import->kind == IMPORT_NAMESPACE && import->namespace_alias) {
                emit(fmt, "* as");
                emit_space(fmt);
                emit_str(fmt, import->namespace_alias, import->namespace_alias_length);
                emit_space(fmt);
                emit(fmt, "from");
                emit_space(fmt);
                emit_char(fmt, '"');
                emit_str(fmt, import->module_path, import->module_path_length);
                emit_char(fmt, '"');
            } else {
                emit_str(fmt, import->module_path, import->module_path_length);
            }

            emit_newline(fmt);
            break;
        }

        case DECL_EXPORT: {
            VJExportDecl const* export_d = decl->as.export_decl;
            if (!export_d) break;
            emit(fmt, "export");
            emit_space(fmt);
            switch (export_d->kind) {
                case EXPORT_DECLARATION:
                    if (export_d->as.decl.declaration) {
                        // Export comment ownership belongs to the wrapper. The
                        // parser mirrors it onto the wrapped declaration so
                        // AST consumers can inspect either node, but emitting
                        // both copies would make formatting non-idempotent.
                        fmt->suppress_next_decl_leading_comment = true;
                        format_decl(fmt, export_d->as.decl.declaration);
                    }
                    break;
                case EXPORT_NAMED:
                    emit_char(fmt, '{');
                    if (fmt->config.space_after_comma &&
                        export_d->as.named.specifier_count > 0) {
                        emit_space(fmt);
                    }
                    for (size_t i = 0; i < export_d->as.named.specifier_count; i++) {
                        if (i > 0) {
                            emit_char(fmt, ',');
                            if (fmt->config.space_after_comma) emit_space(fmt);
                        }
                        VJExportSpecifier const* specifier = &export_d->as.named.specifiers[i];
                        emit_str(fmt, specifier->name, specifier->name_length);
                        if (specifier->alias) {
                            emit(fmt, " as ");
                            emit_str(fmt, specifier->alias, specifier->alias_length);
                        }
                    }
                    if (fmt->config.space_after_comma &&
                        export_d->as.named.specifier_count > 0) {
                        emit_space(fmt);
                    }
                    emit_char(fmt, '}');
                    if (export_d->as.named.from_module) {
                        emit(fmt, " from \"");
                        emit_str(fmt, export_d->as.named.from_module,
                                 export_d->as.named.from_module_length);
                        emit_char(fmt, '"');
                    }
                    emit_char(fmt, ';');
                    emit_newline(fmt);
                    break;
                case EXPORT_ALL:
                    emit(fmt, "* from \"");
                    emit_str(fmt, export_d->as.reexport.from_module,
                             export_d->as.reexport.from_module_length);
                    emit_char(fmt, '"');
                    emit_char(fmt, ';');
                    emit_newline(fmt);
                    break;
                case EXPORT_ALL_AS:
                    emit(fmt, "* as ");
                    emit_str(fmt, export_d->as.reexport.alias,
                             export_d->as.reexport.alias_length);
                    emit(fmt, " from \"");
                    emit_str(fmt, export_d->as.reexport.from_module,
                             export_d->as.reexport.from_module_length);
                    emit_char(fmt, '"');
                    emit_char(fmt, ';');
                    emit_newline(fmt);
                    break;
            }
            if (decl->comments.trailing_count > 0 && fmt->buffer->length > 0) {
                if (fmt->buffer->data[fmt->buffer->length - 1] == '\n') {
                    fmt->buffer->length--;
                    fmt->buffer->data[fmt->buffer->length] = '\0';
                    fmt->at_line_start = false;
                }
                emit_trailing_comments(fmt, decl->comments.trailing,
                                       decl->comments.trailing_count);
                emit_newline(fmt);
            }
            break;
        }

        default:
            emit(fmt, "/* unsupported declaration */");
            emit_newline(fmt);
            break;
    }

    reset_blank_lines(fmt);
}

// ============================================================================
// Public API
// ============================================================================

const char* vj_formatter_format_program(VjFormatter* fmt, ASTDecl** program, size_t count,
                                        const char* source) {
    if (!fmt || !program) {
        return nullptr;
    }

    // Store source for literal preservation
    fmt->source = source;

    for (size_t i = 0; i < count; i++) {
        ASTDecl* decl = program[i];
        if (decl) {
            format_decl(fmt, decl);
            if (i < count - 1) {
                // Don't insert blank line between consecutive imports
                ASTDecl const* next = program[i + 1];
                if (decl->type == DECL_IMPORT && next && next->type == DECL_IMPORT) {
                    // No blank line — keep imports grouped
                } else {
                    emit_blank_line(fmt);
                }
            }
        }
    }

    if (fmt->config.insert_final_newline && fmt->buffer->length > 0) {
        if (fmt->buffer->data[fmt->buffer->length - 1] != '\n') {
            emit_newline(fmt);
        }
    }

    return fmt->buffer->data;
}

const char* vj_formatter_format_ast_program(VjFormatter* fmt, ASTProgram* program,
                                            const char* source) {
    if (!fmt || !program) return nullptr;
    fmt->source = source;

    size_t decl_index = 0;
    size_t stmt_index = 0;
    while (decl_index < program->decl_count || stmt_index < program->stmt_count) {
        ASTDecl* decl = decl_index < program->decl_count ? program->declarations[decl_index]
                                                        : nullptr;
        ASTStmt* stmt = stmt_index < program->stmt_count ? program->statements[stmt_index]
                                                        : nullptr;
        bool const take_decl =
            (decl != nullptr) &&
            ((stmt == nullptr) || decl->location.offset <= stmt->location.offset);
        if (take_decl) {
            format_decl(fmt, decl);
            ++decl_index;
        } else if (stmt) {
            format_stmt(fmt, stmt);
            ++stmt_index;
        }

        bool const has_more = decl_index < program->decl_count || stmt_index < program->stmt_count;
        if (has_more) emit_blank_line(fmt);
    }

    if (program->module_comments.trailing_count > 0) {
        emit_leading_comments(fmt, program->module_comments.trailing,
                              program->module_comments.trailing_count);
    }

    if (fmt->config.insert_final_newline && fmt->buffer->length > 0 &&
        fmt->buffer->data[fmt->buffer->length - 1] != '\n') {
        emit_newline(fmt);
    }
    return fmt->buffer->data;
}

const char* vj_formatter_format_decl(VjFormatter* fmt, ASTDecl* decl) {
    if (!fmt || !decl) {
        return nullptr;
    }
    format_decl(fmt, decl);
    return fmt->buffer->data;
}

const char* vj_formatter_format_stmt(VjFormatter* fmt, ASTStmt* stmt) {
    if (!fmt || !stmt) {
        return nullptr;
    }
    format_stmt(fmt, stmt);
    return fmt->buffer->data;
}

const char* vj_formatter_format_expr(VjFormatter* fmt, ASTExpr* expr) {
    if (!fmt || !expr) {
        return nullptr;
    }
    format_expr(fmt, expr);
    return fmt->buffer->data;
}

bool vj_formatter_needs_formatting(const char* source, const char* formatted) {
    if (!source || !formatted) {
        return false;
    }
    return strcmp(source, formatted) != 0;
}

// Helper: Split string into lines (null-terminated array)
static char** split_lines(Arena* arena, const char* text, size_t* line_count) {
    if (!text) {
        *line_count = 0;
        return nullptr;
    }

    // Count lines
    size_t count = 1;
    for (const char* p = text; *p; p++) {
        if (*p == '\n') {
            count++;
        }
    }

    char** lines = static_cast<char**>(arena_alloc(arena, (count + 1) * sizeof(char*)));
    size_t idx = 0;
    const char* start = text;

    for (const char* p = text;; p++) {
        if (*p == '\n' || *p == '\0') {
            size_t const len = p - start;
            char* line = static_cast<char*>(arena_alloc(arena, len + 1));
            memcpy(line, start, len);
            line[len] = '\0';
            lines[idx++] = line;
            if (*p == '\0') {
                break;
            }
            start = p + 1;
        }
    }

    lines[idx] = nullptr;
    *line_count = idx;
    return lines;
}

const char* vj_formatter_diff(Arena* arena, const char* original, const char* formatted) {
    if (!arena || !original || !formatted) {
        return nullptr;
    }
    if (strcmp(original, formatted) == 0) {
        return nullptr;
    }

    // Unified diff generation
    // Split both texts into lines
    size_t orig_count = 0;
    size_t fmt_count = 0;
    char* const* orig_lines = split_lines(arena, original, &orig_count);
    char* const* fmt_lines = split_lines(arena, formatted, &fmt_count);

    // Simple diff output buffer
    VjFormatterBuffer* diff = buffer_create(arena);
    buffer_append_str(diff, "--- original\n");
    buffer_append_str(diff, "+++ formatted\n");

    // Simple line-by-line diff (Myers algorithm approximation)
    // For a production diff, consider implementing full Myers or patience diff
    size_t i = 0;
    size_t j = 0;
    int hunk_start_orig = -1;
    int hunk_start_fmt = -1;
    VjFormatterBuffer* hunk = buffer_create(arena);

    while (i < orig_count || j < fmt_count) {
        if (i < orig_count && j < fmt_count && strcmp(orig_lines[i], fmt_lines[j]) == 0) {
            // Lines match - flush any pending hunk
            if (hunk->length > 0) {
                char header[64];
                snprintf(header, sizeof(header), "@@ -%d,%zu +%d,%zu @@\n", hunk_start_orig + 1,
                         i - hunk_start_orig, hunk_start_fmt + 1, j - hunk_start_fmt);
                buffer_append_str(diff, header);
                buffer_append(diff, hunk->data, hunk->length);
                hunk->length = 0;  // Reset hunk
            }
            hunk_start_orig = -1;
            i++;
            j++;
        } else {
            // Start or continue hunk
            if (hunk_start_orig < 0) {
                hunk_start_orig = (int)i;
                hunk_start_fmt = (int)j;
            }

            // Simple approach: mark removed lines from original, added from formatted
            // until we find matching lines again
            bool found_match = false;

            // Look ahead for match
            for (size_t look = 1; look < 3 && !found_match; look++) {
                if (i + look < orig_count && j < fmt_count &&
                    strcmp(orig_lines[i + look], fmt_lines[j]) == 0) {
                    // Original has extra lines - mark as removed
                    for (size_t k = 0; k < look; k++) {
                        buffer_append_char(hunk, '-');
                        buffer_append_str(hunk, orig_lines[i + k]);
                        buffer_append_char(hunk, '\n');
                    }
                    i += look;
                    found_match = true;
                } else if (j + look < fmt_count && i < orig_count &&
                           strcmp(orig_lines[i], fmt_lines[j + look]) == 0) {
                    // Formatted has extra lines - mark as added
                    for (size_t k = 0; k < look; k++) {
                        buffer_append_char(hunk, '+');
                        buffer_append_str(hunk, fmt_lines[j + k]);
                        buffer_append_char(hunk, '\n');
                    }
                    j += look;
                    found_match = true;
                }
            }

            if (!found_match) {
                // Mark as change: remove from orig, add from fmt
                if (i < orig_count) {
                    buffer_append_char(hunk, '-');
                    buffer_append_str(hunk, orig_lines[i]);
                    buffer_append_char(hunk, '\n');
                    i++;
                }
                if (j < fmt_count) {
                    buffer_append_char(hunk, '+');
                    buffer_append_str(hunk, fmt_lines[j]);
                    buffer_append_char(hunk, '\n');
                    j++;
                }
            }
        }
    }

    // Flush final hunk if any
    if (hunk->length > 0) {
        char header[64];
        snprintf(header, sizeof(header), "@@ -%d,%zu +%d,%zu @@\n", hunk_start_orig + 1,
                 i - hunk_start_orig, hunk_start_fmt + 1, j - hunk_start_fmt);
        buffer_append_str(diff, header);
        buffer_append(diff, hunk->data, hunk->length);
    }

    return diff->data;
}
