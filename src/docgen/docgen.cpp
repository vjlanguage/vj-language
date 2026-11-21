/**
 * @file docgen.cpp
 * @brief VJ docgen — docgen (C++20 migration, Week 14 Day 70)
 *
 */

#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/docgen.hpp"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/module.hpp"
#include "vj/preprocessor.hpp"

#include "vj/parser/parser_session.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include <cerrno>
#include <filesystem>
#include <cstddef>
#include <string>
#include <system_error>

// ============================================================================
// Default Configuration
// ============================================================================

const VjDocConfig VJ_DOC_CONFIG_DEFAULT = {.project_name = "VJ Project",
                                           .project_version = "1.0.0",
                                           .output_dir = "./docs",
                                           .template_dir = nullptr,
                                           .theme = "default",
                                           .include_internal = false,
                                           .include_private = false,
                                           .include_source = true,
                                           .generate_search_index = true,
                                           .generate_toc = true,
                                           .syntax_highlight = true,
                                           .logo_path = nullptr,
                                           .favicon_path = nullptr,
                                           .custom_css = nullptr,
                                           .custom_js = nullptr,
                                           .extra_links = nullptr,
                                           .extra_link_count = 0};

// ============================================================================
// Tag Name Mapping
// ============================================================================

static const char* tag_names[] = {"param", "returns",    "throws",   "example", "see",
                                  "since", "deprecated", "author",   "note",    "warning",
                                  "todo",  "internal",   "category", "version", "license"};

const char* vj_doc_tag_type_name(VjDocTagType type) {
    if (type >= 0 && type < VJ_DOC_TAG_COUNT) {
        return tag_names[type];
    }
    return "unknown";
}

VjDocTagType vj_doc_parse_tag_type(const char* name, size_t length) {
    for (int i = 0; i < VJ_DOC_TAG_COUNT; i++) {
        if (strlen(tag_names[i]) == length && strncmp(tag_names[i], name, length) == 0) {
            return (VjDocTagType)i;
        }
    }
    // Check aliases
    if (length == 6 && strncmp(name, "return", 6) == 0) {
        return VJ_DOC_TAG_RETURNS;
    }
    if (length == 5 && strncmp(name, "throw", 5) == 0) {
        return VJ_DOC_TAG_THROWS;
    }

    return VJ_DOC_TAG_INVALID;
}

// ============================================================================
// Helper Functions
// ============================================================================

static char* arena_strdup(Arena* arena, const char* str, size_t len) {
    char* dup = static_cast<char*>(arena_alloc(arena, len + 1));
    if (dup) {
        memcpy(dup, str, len);
        dup[len] = '\0';
    }
    return dup;
}

static bool starts_with(const char* str, const char* prefix) {
    return strncmp(str, prefix, strlen(prefix)) == 0;
}

// ============================================================================
// Doc Comment Parser
// ============================================================================

/**
 * Parse content of a /// style comment
 */
static const char* parse_line_doc_content(Arena* arena, const char* text, size_t length,
                                          size_t* out_len) {
    // Build up content from multiple /// lines
    char* buffer = static_cast<char*>(arena_alloc(arena, length + 1));
    size_t buf_len = 0;

    const char* p = text;
    const char* end = text + length;

    while (p < end) {
        // Skip whitespace at line start
        while (p < end && (*p == ' ' || *p == '\t')) {
            p++;
        }

        // Check for /// marker
        if (p + 3 <= end && p[0] == '/' && p[1] == '/' && p[2] == '/') {
            p += 3;
            // Skip one optional space after ///
            if (p < end && *p == ' ') {
                p++;
            }

            // Copy content until newline
            while (p < end && *p != '\n') {
                buffer[buf_len++] = *p++;
            }
            buffer[buf_len++] = '\n';
        }

        // Skip to next line
        while (p < end && *p != '\n') {
            p++;
        }
        if (p < end) {
            p++;  // Skip newline
        }
    }

    // Remove trailing newline
    if (buf_len > 0 && buffer[buf_len - 1] == '\n') {
        buf_len--;
    }

    buffer[buf_len] = '\0';
    *out_len = buf_len;
    return buffer;
}

/**
 * Parse content of a block doc comment
 */
static const char* parse_block_doc_content(Arena* arena, const char* text, size_t length,
                                           size_t* out_len) {
    // Skip opening /** and find closing */
    if (length < 5) {
        *out_len = 0;
        return "";
    }

    const char* start = text + 3;         // Skip /**
    const char* end = text + length - 2;  // Before */

    // Skip leading whitespace/newline
    while (start < end && isspace((unsigned char)*start)) {
        start++;
    }

    // Build content, stripping leading * from lines
    size_t const capacity = end - start + 1;
    char* buffer = static_cast<char*>(arena_alloc(arena, capacity));
    size_t buf_len = 0;

    const char* p = start;
    bool at_line_start = true;

    while (p < end) {
        if (at_line_start) {
            // Skip leading whitespace
            while (p < end && (*p == ' ' || *p == '\t')) {
                p++;
            }
            // Skip optional leading *
            if (p < end && *p == '*') {
                p++;
                // Skip one optional space after *
                if (p < end && *p == ' ') {
                    p++;
                }
            }
            at_line_start = false;
        }

        if (p >= end) {
            break;
        }

        if (*p == '\n') {
            buffer[buf_len++] = '\n';
            at_line_start = true;
            p++;
        } else {
            buffer[buf_len++] = *p++;
        }
    }

    // Trim trailing whitespace
    while (buf_len > 0 && isspace((unsigned char)buffer[buf_len - 1])) {
        buf_len--;
    }

    buffer[buf_len] = '\0';
    *out_len = buf_len;
    return buffer;
}

/**
 * Parse a single tag from content starting at @
 */
static VjDocTag* parse_tag(Arena* arena, const char** pp, const char* end) {
    const char* p = *pp;

    // Must start with @
    if (p >= end || *p != '@') {
        return nullptr;
    }
    p++;  // Skip @

    // Parse tag name
    const char* tag_start = p;
    while (p < end && (isalnum((unsigned char)*p) || *p == '_')) {
        p++;
    }
    size_t const tag_len = p - tag_start;

    if (tag_len == 0) {
        return nullptr;
    }

    VjDocTagType const type = vj_doc_parse_tag_type(tag_start, tag_len);
    if ((int)type < 0) {
        // Unknown tag, skip to next line
        while (p < end && *p != '\n') {
            p++;
        }
        *pp = p;
        return nullptr;
    }

    VjDocTag* tag = static_cast<VjDocTag*>(arena_alloc(arena, sizeof(VjDocTag)));
    tag->type = type;
    tag->name = nullptr;
    tag->name_length = 0;
    tag->value = nullptr;
    tag->value_length = 0;
    tag->next = nullptr;

    // Skip whitespace after tag name
    while (p < end && (*p == ' ' || *p == '\t')) {
        p++;
    }

    // For @param, @throws: first word is the name
    if (type == VJ_DOC_TAG_PARAM || type == VJ_DOC_TAG_THROWS) {
        const char* name_start = p;
        while (p < end && !isspace((unsigned char)*p)) {
            p++;
        }
        tag->name = arena_strdup(arena, name_start, p - name_start);
        tag->name_length = p - name_start;

        // Skip whitespace
        while (p < end && (*p == ' ' || *p == '\t')) {
            p++;
        }
    }

    // Collect value until next @tag or end
    const char* value_start = p;
    const char* value_end = p;

    while (p < end) {
        // Check for new tag at start of line
        if (*p == '\n') {
            p++;
            // Skip whitespace at start of new line
            while (p < end && (*p == ' ' || *p == '\t')) {
                p++;
            }
            // Check for @ (new tag)
            if (p < end && *p == '@') {
                // Check if it's a known tag
                const char* test = p + 1;
                while (test < end && isalnum((unsigned char)*test)) {
                    test++;
                }
                VjDocTagType const next_type = vj_doc_parse_tag_type(p + 1, test - p - 1);
                if ((int)next_type >= 0) {
                    // This is a new tag, stop here
                    break;
                }
            }
            value_end = p;
        } else {
            value_end = ++p;
        }
    }

    // Trim trailing whitespace from value
    while (value_end > value_start && isspace((unsigned char)value_end[-1])) {
        value_end--;
    }

    tag->value = arena_strdup(arena, value_start, value_end - value_start);
    tag->value_length = value_end - value_start;

    *pp = p;
    return tag;
}

VjDocComment* vj_doc_parse_comment(Arena* arena, const char* comment, size_t length, size_t line, // NOLINT(readability-function-size): comment parsing is kept in one stateful pass.
                                   size_t column) {
    if (!arena || !comment || length == 0) {
        return nullptr;
    }

    VjDocComment* doc = static_cast<VjDocComment*>(arena_alloc(arena, sizeof(VjDocComment)));
    memset(doc, 0, sizeof(VjDocComment));
    doc->line = line;
    doc->column = column;

    // Extract content based on comment style
    const char* content;
    size_t content_len;

    if (starts_with(comment, "///")) {
        content = parse_line_doc_content(arena, comment, length, &content_len);
    } else if (starts_with(comment, "/**")) {
        content = parse_block_doc_content(arena, comment, length, &content_len);
    } else {
        return nullptr;  // Not a doc comment
    }

    if (content_len == 0) {
        return doc;
    }

    // Parse content: brief is first paragraph (until empty line or first @tag)
    const char* p = content;
    const char* end = content + content_len;

    // Find end of brief (first empty line or @tag)
    const char* brief_start = p;
    const char* brief_end = p;

    while (p < end) {
        if (*p == '\n') {
            const char* next = p + 1;
            // Check for empty line
            while (next < end && (*next == ' ' || *next == '\t')) {
                next++;
            }
            if (next < end && *next == '\n') {
                brief_end = p;
                p = next + 1;
                break;
            }
            // Check for @tag
            if (next < end && *next == '@') {
                brief_end = p;
                p = next;
                break;
            }
        } else if (*p == '@') {
            brief_end = p;
            break;
        }
        p++;
    }

    if (brief_end == brief_start) {
        brief_end = p;
    }

    // Trim whitespace from brief
    while (brief_start < brief_end && isspace((unsigned char)*brief_start)) {
        brief_start++;
    }
    while (brief_end > brief_start && isspace((unsigned char)brief_end[-1])) {
        brief_end--;
    }

    doc->brief = arena_strdup(arena, brief_start, brief_end - brief_start);
    doc->brief_length = brief_end - brief_start;

    // Skip empty lines
    while (p < end && isspace((unsigned char)*p)) {
        p++;
    }

    // Find description (until first @tag)
    const char* desc_start = p;
    const char* desc_end = p;

    while (p < end) {
        if (*p == '@') {
            // Check if it's a known tag
            const char* test = p + 1;
            while (test < end && isalnum((unsigned char)*test)) {
                test++;
            }
            VjDocTagType const type = vj_doc_parse_tag_type(p + 1, test - p - 1);
            if ((int)type >= 0) {
                desc_end = p;
                break;
            }
        }
        if (*p == '\n') {
            desc_end = p + 1;
        }
        p++;
    }

    if (desc_end == desc_start && p > desc_start) {
        desc_end = p;
    }

    // Trim whitespace from description
    while (desc_start < desc_end && isspace((unsigned char)*desc_start)) {
        desc_start++;
    }
    while (desc_end > desc_start && isspace((unsigned char)desc_end[-1])) {
        desc_end--;
    }

    if (desc_end > desc_start) {
        doc->description = arena_strdup(arena, desc_start, desc_end - desc_start);
        doc->description_length = desc_end - desc_start;
    }

    // Parse tags
    VjDocTag* last_tag = nullptr;
    while (p < end) {
        // Skip whitespace
        while (p < end && isspace((unsigned char)*p)) {
            p++;
        }
        if (p >= end) {
            break;
        }

        if (*p == '@') {
            VjDocTag* tag = parse_tag(arena, &p, end);
            if (tag) {
                if (last_tag) {
                    last_tag->next = tag;
                } else {
                    doc->tags = tag;
                }
                last_tag = tag;
                doc->tag_count++;

                // Set flags
                if (tag->type == VJ_DOC_TAG_INTERNAL) {
                    doc->is_internal = true;
                } else if (tag->type == VJ_DOC_TAG_DEPRECATED) {
                    doc->is_deprecated = true;
                }
            }
        } else {
            p++;
        }
    }

    return doc;
}

VjDocComment* vj_doc_extract_preceding(Arena* arena, const char* source, size_t decl_offset) {
    if (!arena || !source || decl_offset == 0) {
        return nullptr;
    }

    // Search backwards from declaration for doc comment
    const char* start = source;
    const char* decl = source + decl_offset;

    // Skip backwards over whitespace
    const char* p = decl - 1;
    while (p >= start && (*p == ' ' || *p == '\t')) {
        p--;
    }

    // Need to be at end of a line
    if (p < start || *p != '\n') {
        return nullptr;
    }
    p--;

    // Skip more whitespace
    while (p >= start && (*p == ' ' || *p == '\t')) {
        p--;
    }

    // Look for doc comment ending
    if (p >= start + 1 && p[-1] == '*' && p[0] == '/') {
        // Block comment - find opening /**
        const char* end = p + 1;
        p -= 2;
        while (p >= start + 1) {
            if (p[0] == '/' && p[1] == '*' && p[2] == '*') {
                size_t line = 1;
                for (const char* q = start; q < p; q++) {
                    if (*q == '\n') {
                        line++;
                    }
                }
                return vj_doc_parse_comment(arena, p, end - p, line, 1);
            }
            p--;
        }
    } else {
        // Line comment - find all preceding /// lines
        const char* end = p + 1;
        // Find line start
        const char* line_start = p;
        while (line_start > start && line_start[-1] != '\n') {
            line_start--;
        }
        while (line_start < end && (*line_start == ' ' || *line_start == '\t')) {
            line_start++;
        }
        if (end - line_start < 3 || !starts_with(line_start, "///")) {
            return nullptr;
        }

        // Go backwards collecting /// lines
        const char* comment_start = line_start;
        while (comment_start > start) {
            // Skip whitespace at start of previous line
            const char* prev_line = comment_start - 1;
            while (prev_line > start && prev_line[-1] != '\n') {
                prev_line--;
            }
            const char* test = prev_line;
            while (test < comment_start && (*test == ' ' || *test == '\t')) {
                test++;
            }

            if (test + 3 <= comment_start && test[0] == '/' && test[1] == '/' && test[2] == '/') {
                comment_start = prev_line;
            } else {
                break;
            }
        }

        size_t line = 1;
        for (const char* q = start; q < comment_start; q++) {
            if (*q == '\n') {
                line++;
            }
        }
        return vj_doc_parse_comment(arena, comment_start, end - comment_start, line, 1);
    }

    return nullptr;
}

// ============================================================================
// Project Management
// ============================================================================

VjDocProject* vj_doc_project_create(Arena* arena, const VjDocConfig* config) {
    VjDocProject* project = static_cast<VjDocProject*>(arena_alloc(arena, sizeof(VjDocProject)));
    project->arena = arena;
    project->config = config ? *config : VJ_DOC_CONFIG_DEFAULT;
    project->modules = nullptr;
    project->module_count = 0;
    project->all_categories = nullptr;
    project->category_count = 0;
    return project;
}

// ============================================================================
// Documentation Extraction from AST
// ============================================================================

static VjDocItem* create_doc_item(Arena* arena, VjDocItemType type, const char* name,
                                  size_t name_len) {
    VjDocItem* item = static_cast<VjDocItem*>(arena_alloc(arena, sizeof(VjDocItem)));
    memset(item, 0, sizeof(VjDocItem));
    item->type = type;
    item->name = arena_strdup(arena, name, name_len);
    item->name_length = name_len;
    return item;
}

static void extract_function_doc(Arena* arena, VjDocItem* item, ASTDecl* decl, const char* source) {
    (void)source;  // Reserved for future use
    if (decl->type != DECL_FUNCTION) {
        return;
    }

    item->data.func.param_count = decl->as.func.param_count;
    if (item->data.func.param_count > 0) {
        item->data.func.params = static_cast<decltype(item->data.func.params)>(
            arena_alloc(arena, item->data.func.param_count * sizeof(VjDocParam)));

        for (size_t i = 0; i < decl->as.func.param_count; i++) {
            ASTParam const* param = &decl->as.func.params[i];
            item->data.func.params[i].name = arena_strdup(arena, param->name, param->name_length);
            item->data.func.params[i].name_length = param->name_length;

            if (param->type_name) {
                item->data.func.params[i].type =
                    arena_strdup(arena, param->type_name, param->type_name_length);
                item->data.func.params[i].type_length = param->type_name_length;
            }

            item->data.func.params[i].is_optional = (param->default_expr != nullptr);

            // Extract default value string representation if present
            if (param->default_expr) {
                // Format the default value expression as a string
                char default_buf[256];
                size_t default_len = 0;

                // Handle common expression types for default values
                switch (param->default_expr->type) {
                    case EXPR_INTEGER:
                        default_len =
                            snprintf(default_buf, sizeof(default_buf), "%lld",
                                     param->default_expr->as.integer_lit.value);
                        break;
                    case EXPR_FLOAT:
                        default_len = snprintf(default_buf, sizeof(default_buf), "%g",
                                               param->default_expr->as.float_lit.value);
                        break;
                    case EXPR_STRING:
                        default_len = snprintf(default_buf, sizeof(default_buf), "\"%.*s\"",
                                               (int)param->default_expr->as.string_lit.length,
                                               param->default_expr->as.string_lit.value);
                        break;
                    case EXPR_BOOL:
                        default_len =
                            snprintf(default_buf, sizeof(default_buf), "%s",
                                     param->default_expr->as.bool_lit.value ? "true" : "false");
                        break;
                    case EXPR_NULL:
                        default_len = snprintf(default_buf, sizeof(default_buf), "null");
                        break;
                    case EXPR_IDENTIFIER:
                        default_len = snprintf(default_buf, sizeof(default_buf), "%.*s",
                                               (int)param->default_expr->as.identifier.length,
                                               param->default_expr->as.identifier.name);
                        break;
                    default:
                        default_len = snprintf(default_buf, sizeof(default_buf), "...");
                        break;
                }

                if (default_len > 0) {
                    item->data.func.params[i].default_value =
                        arena_strdup(arena, default_buf, default_len);
                    item->data.func.params[i].default_length = default_len;
                } else {
                    item->data.func.params[i].default_value = nullptr;
                    item->data.func.params[i].default_length = 0;
                }
            } else {
                item->data.func.params[i].default_value = nullptr;
                item->data.func.params[i].default_length = 0;
            }
        }
    }

    item->data.func.is_variadic = decl->as.func.is_variadic;

    if (decl->as.func.return_type) {
        item->data.func.return_type =
            arena_strdup(arena, decl->as.func.return_type, decl->as.func.return_type_length);
        item->data.func.return_length = decl->as.func.return_type_length;
    }

    // Build signature
    char sig_buf[1024];
    int len = snprintf(sig_buf, sizeof(sig_buf), "func %.*s(", (int)item->name_length, item->name);

    for (size_t i = 0; i < item->data.func.param_count; i++) {
        if (i > 0) {
            len += snprintf(sig_buf + len, sizeof(sig_buf) - len, ", ");
        }
        VjDocParam const* p = &item->data.func.params[i];
        if (p->type) {
            len += snprintf(sig_buf + len, sizeof(sig_buf) - len, "%.*s: %.*s", (int)p->name_length,
                            p->name, (int)p->type_length, p->type);
        } else {
            len += snprintf(sig_buf + len, sizeof(sig_buf) - len, "%.*s", (int)p->name_length,
                            p->name);
        }
    }

    len += snprintf(sig_buf + len, sizeof(sig_buf) - len, ")");

    if (item->data.func.return_type) {
        len += snprintf(sig_buf + len, sizeof(sig_buf) - len, " -> %.*s",
                        (int)item->data.func.return_length, item->data.func.return_type);
    }

    item->signature = arena_strdup(arena, sig_buf, len);
    item->signature_length = len;
}

static void extract_struct_doc(Arena* arena, VjDocItem* item, ASTDecl* decl, const char* source) {
    if (decl->type != DECL_STRUCT) {
        return;
    }

    // Build signature
    char sig_buf[256];
    int len = snprintf(sig_buf, sizeof(sig_buf), "struct %.*s", (int)item->name_length, item->name);

    // Add type params if any
    if (decl->as.struct_decl.type_param_count > 0) {
        len += snprintf(sig_buf + len, sizeof(sig_buf) - len, "<");
        for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
            if (i > 0) {
                len += snprintf(sig_buf + len, sizeof(sig_buf) - len, ", ");
            }
            ASTTypeParam const* tp = &decl->as.struct_decl.type_params[i];
            len += snprintf(sig_buf + len, sizeof(sig_buf) - len, "%.*s", (int)tp->name_length,
                            tp->name);
        }
        len += snprintf(sig_buf + len, sizeof(sig_buf) - len, ">");
    }

    item->signature = arena_strdup(arena, sig_buf, len);
    item->signature_length = len;

    // Extract field documentation
    item->data.struct_def.field_count = decl->as.struct_decl.field_count;
    if (item->data.struct_def.field_count > 0) {
        item->data.struct_def.fields = static_cast<decltype(item->data.struct_def.fields)>(
            arena_alloc(arena, item->data.struct_def.field_count * sizeof(VjDocItem)));

        for (size_t i = 0; i < decl->as.struct_decl.field_count; i++) {
            ASTStructFieldDecl const* field = &decl->as.struct_decl.fields[i];
            VjDocItem* field_item = &item->data.struct_def.fields[i];
            memset(field_item, 0, sizeof(VjDocItem));
            field_item->type = VJ_DOC_ITEM_FIELD;
            field_item->name = arena_strdup(arena, field->name, field->name_length);
            field_item->name_length = field->name_length;
        }
    }

    // Extract method documentation
    item->data.struct_def.method_count = decl->as.struct_decl.method_count;
    if (item->data.struct_def.method_count > 0) {
        item->data.struct_def.methods = static_cast<decltype(item->data.struct_def.methods)>(
            arena_alloc(arena, item->data.struct_def.method_count * sizeof(VjDocItem)));

        for (size_t i = 0; i < decl->as.struct_decl.method_count; i++) {
            ASTDecl* method = decl->as.struct_decl.methods[i];
            VjDocItem* method_item = &item->data.struct_def.methods[i];
            memset(method_item, 0, sizeof(VjDocItem));
            method_item->type = VJ_DOC_ITEM_METHOD;
            method_item->name =
                arena_strdup(arena, method->as.func.name, method->as.func.name_length);
            method_item->name_length = method->as.func.name_length;
            extract_function_doc(arena, method_item, method, source);
        }
    }

    // Type params
    item->data.struct_def.type_param_count = decl->as.struct_decl.type_param_count;
    if (item->data.struct_def.type_param_count > 0) {
        item->data.struct_def.type_params =
            static_cast<decltype(item->data.struct_def.type_params)>(
                arena_alloc(arena, item->data.struct_def.type_param_count * sizeof(char*)));

        for (size_t i = 0; i < decl->as.struct_decl.type_param_count; i++) {
            ASTTypeParam const* tp = &decl->as.struct_decl.type_params[i];
            item->data.struct_def.type_params[i] = arena_strdup(arena, tp->name, tp->name_length);
        }
    }
}

static void extract_variable_doc(Arena* arena, VjDocItem* item, ASTDecl* decl, const char* source) {
    (void)source;  // Reserved for future use
    if (decl->type != DECL_VARIABLE) {
        return;
    }

    item->data.var.is_const = !decl->as.var.is_mutable;

    if (decl->as.var.type_name) {
        item->data.var.var_type =
            arena_strdup(arena, decl->as.var.type_name, decl->as.var.type_name_length);
        item->data.var.type_length = decl->as.var.type_name_length;
    }

    // Build signature
    char sig_buf[256];
    const char* keyword = item->data.var.is_const ? "const" : "let";
    int len;

    if (item->data.var.var_type) {
        len = snprintf(sig_buf, sizeof(sig_buf), "%s %.*s: %.*s", keyword, (int)item->name_length,
                       item->name, (int)item->data.var.type_length, item->data.var.var_type);
    } else {
        len = snprintf(sig_buf, sizeof(sig_buf), "%s %.*s", keyword, (int)item->name_length,
                       item->name);
    }

    item->signature = arena_strdup(arena, sig_buf, len);
    item->signature_length = len;
}

VjDocModule* vj_doc_extract_from_ast(VjDocProject* project, ASTProgram* program,
                                     const char* file_path, const char* source,
                                     const char* module_name) {
    if (!project || !program) {
        return nullptr;
    }

    Arena* arena = project->arena;

    VjDocModule* module = static_cast<VjDocModule*>(arena_alloc(arena, sizeof(VjDocModule)));
    memset(module, 0, sizeof(VjDocModule));

    module->name = module_name ? arena_strdup(arena, module_name, strlen(module_name)) : "main";
    module->name_length = strlen(module->name);
    module->path = file_path ? arena_strdup(arena, file_path, strlen(file_path)) : nullptr;
    module->path_length = module->path ? strlen(module->path) : 0;

    // Extract items from declarations
    VjDocItem* last_item = nullptr;

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        const auto location = decl->location;
        if (decl->type == DECL_EXPORT) {
            const auto* exported = decl->as.export_decl;
            if (!exported || exported->kind != EXPORT_DECLARATION) continue;
            decl = exported->as.decl.declaration;
            if (!decl) continue;
        }
        VjDocItem* item = nullptr;

        switch (decl->type) {
            case DECL_FUNCTION: {
                item = create_doc_item(arena, VJ_DOC_ITEM_FUNCTION, decl->as.func.name,
                                       decl->as.func.name_length);
                extract_function_doc(arena, item, decl, source);
                break;
            }
            case DECL_STRUCT: {
                item = create_doc_item(arena, VJ_DOC_ITEM_STRUCT, decl->as.struct_decl.name,
                                       decl->as.struct_decl.name_length);
                extract_struct_doc(arena, item, decl, source);
                break;
            }
            case DECL_VARIABLE: {
                item = create_doc_item(arena, VJ_DOC_ITEM_VARIABLE, decl->as.var.name,
                                       decl->as.var.name_length);
                extract_variable_doc(arena, item, decl, source);
                break;
            }
            default:
                continue;
        }

        if (item) {
            // Extract doc comment
            if (source) {
                // Calculate offset - approximate using line number
                size_t offset = 0;
                size_t line = location.line;
                const char* p = source;
                while (*p && line > 1) {
                    if (*p == '\n') {
                        line--;
                    }
                    p++;
                    offset++;
                }
                item->doc = vj_doc_extract_preceding(arena, source, offset);
            }

            item->source_file = module->path;
            item->line = location.line;

            // Build qualified name
            char qname[512];
            int const qlen = snprintf(qname, sizeof(qname), "%s.%.*s", module->name,
                                      (int)item->name_length, item->name);
            item->qualified_name = arena_strdup(arena, qname, qlen);
            item->qualified_length = qlen;

            // Link to list
            if (last_item) {
                last_item->next = item;
            } else {
                module->items = item;
            }
            last_item = item;
            module->item_count++;
        }
    }

    // Link module to project
    module->next = project->modules;
    project->modules = module;
    project->module_count++;

    return module;
}

bool vj_doc_project_add_file(VjDocProject* project, const char* file_path,
                             const char* module_name) {
    if (!project || !file_path) {
        return false;
    }

    // Read file
    FILE* f = fopen(file_path, "r");
    if (!f) {
        return false;
    }

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* source = static_cast<char*>(arena_alloc(project->arena, size + 1));
    size_t const read = fread(source, 1, size, f);
    fclose(f);
    source[read] = '\0';

    Arena* parse_arena = arena_create(size_t{64} * 1024);
    Preprocessor* pp = preprocessor_create(parse_arena);
    if (pp) {
        preprocessor_add_predefined_macros(pp, file_path);
    }
    vj::parser::ParserSession* parser =
        vj::parser::ParserSession::create(source, parse_arena, pp);
    ASTProgram* program = parser ? parser->parse_program() : nullptr;

    bool success = false;
    if (program && parser && !parser->has_errors()) {
        // Derive module name from path if not provided
        const char* mod_name = module_name;
        if (!mod_name) {
            const char* base = strrchr(file_path, '/');
            base = base ? base + 1 : file_path;
            const char* dot = strrchr(base, '.');
            size_t const len = dot ? (size_t)(dot - base) : strlen(base);
            mod_name = arena_strdup(project->arena, base, len);
        }

        VjDocModule const* module =
            vj_doc_extract_from_ast(project, program, file_path, source, mod_name);
        success = (module != nullptr);
    }

    arena_destroy(parse_arena);
    return success;
}

size_t vj_doc_project_add_directory(VjDocProject* project, const char* dir_path, bool recursive) {
    if (!project || !dir_path) {
        return 0;
    }

    size_t count = 0;
    std::error_code error;
    std::filesystem::directory_iterator entries{
        std::filesystem::path(dir_path), error};
    if (error) {
        return 0;
    }

    std::filesystem::directory_iterator const end;
    while (!error && entries != end) {
        std::string const name = entries->path().filename().string();
        if (name.empty() || name[0] == '.') {
            entries.increment(error);
            continue;
        }

        std::string const path = entries->path().string();
        if (path.size() >= 1024) {
            entries.increment(error);
            continue;
        }

        std::filesystem::file_status const status = entries->status(error);
        if (error) break;
        if (std::filesystem::is_directory(status)) {
            if (recursive) {
                count += vj_doc_project_add_directory(project, path.c_str(), true);
            }
        } else if (std::filesystem::is_regular_file(status)) {
            // Check for .vj extension
            size_t const len = name.size();
            if (len > 3 && name.compare(len - 3, 3, ".vj") == 0) {
                if (vj_doc_project_add_file(project, path.c_str(), nullptr)) {
                    count++;
                }
            }
        }
        entries.increment(error);
    }
    return count;
}

// ============================================================================
// Utility Functions
// ============================================================================

const char* vj_doc_slugify(Arena* arena, const char* name, size_t length) {
    char* slug = static_cast<char*>(arena_alloc(arena, length + 1));
    size_t j = 0;

    for (size_t i = 0; i < length; i++) {
        char const c = name[i];
        if (isalnum((unsigned char)c)) {
            slug[j++] = static_cast<char>(tolower(static_cast<unsigned char>(c)));
        } else if (c == ' ' || c == '_' || c == '-') {
            if (j > 0 && slug[j - 1] != '-') {
                slug[j++] = '-';
            }
        }
    }

    // Remove trailing dash
    if (j > 0 && slug[j - 1] == '-') {
        j--;
    }
    slug[j] = '\0';

    return slug;
}

const char* vj_doc_escape_html(Arena* arena, const char* text, size_t length) {
    // Count how much space we need
    size_t extra = 0;
    for (size_t i = 0; i < length; i++) {
        switch (text[i]) {
            case '<':
            case '>':
                extra += 3;
                break;
            case '&':
                extra += 4;
                break;  // &amp;
            case '"':
                extra += 5;
                break;  // &quot;
            default:
                break;
        }
    }

    char* escaped = static_cast<char*>(arena_alloc(arena, length + extra + 1));
    size_t j = 0;

    for (size_t i = 0; i < length; i++) {
        switch (text[i]) {
            case '<':
                memcpy(escaped + j, "&lt;", 4);
                j += 4;
                break;
            case '>':
                memcpy(escaped + j, "&gt;", 4);
                j += 4;
                break;
            case '&':
                memcpy(escaped + j, "&amp;", 5);
                j += 5;
                break;
            case '"':
                memcpy(escaped + j, "&quot;", 6);
                j += 6;
                break;
            default:
                escaped[j++] = text[i];
                break;
        }
    }

    escaped[j] = '\0';
    return escaped;
}

const char* vj_doc_format_signature(Arena* arena, VjDocItem* item) {
    (void)arena;  // Reserved for future use
    if (!item) {
        return "";
    }
    if (item->signature) {
        return item->signature;
    }
    return item->name;
}

void vj_doc_print_stats(VjDocProject* project) {
    if (!project) {
        return;
    }

    printf("\n╔════════════════════════════════════════════════════════════════╗\n");
    printf("║              Documentation Project Statistics                   ║\n");
    printf("╠════════════════════════════════════════════════════════════════╣\n");
    printf("║ Project: %-54s ║\n", project->config.project_name);
    printf("║ Version: %-54s ║\n", project->config.project_version);
    printf("╠════════════════════════════════════════════════════════════════╣\n");
    printf("║ Modules: %-54zu ║\n", project->module_count);

    size_t total_items = 0;
    size_t func_count = 0;
    size_t struct_count = 0;
    size_t var_count = 0;
    size_t documented = 0;

    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            total_items++;
            if (item->doc && item->doc->brief_length > 0) {
                documented++;
            }

            switch (item->type) {
                case VJ_DOC_ITEM_FUNCTION:
                    func_count++;
                    break;
                case VJ_DOC_ITEM_STRUCT:
                    struct_count++;
                    break;
                case VJ_DOC_ITEM_VARIABLE:
                    var_count++;
                    break;
                default:
                    break;
            }
        }
    }

    printf("║ Functions: %-52zu ║\n", func_count);
    printf("║ Structs: %-54zu ║\n", struct_count);
    printf("║ Variables: %-52zu ║\n", var_count);
    printf("║ Total Items: %-50zu ║\n", total_items);
    printf("║ Documented: %-51zu ║\n", documented);
    if (total_items > 0) {
        printf("║ Coverage: %-53.1f%% ║\n",
               static_cast<double>(documented) / static_cast<double>(total_items) * 100);
    }
    printf("╚════════════════════════════════════════════════════════════════╝\n");
}

// ============================================================================
// Search Index
// ============================================================================

VjDocSearchIndex* vj_doc_build_search_index(VjDocProject* project) {
    if (!project) {
        return nullptr;
    }

    VjDocSearchIndex* index =
        static_cast<VjDocSearchIndex*>(arena_alloc(project->arena, sizeof(VjDocSearchIndex)));
    memset(index, 0, sizeof(VjDocSearchIndex));

    // Count total items
    size_t total = 0;
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                continue;
            }
            total++;
        }
    }

    if (total == 0) {
        return index;
    }

    index->entries = static_cast<decltype(index->entries)>(
        arena_alloc(project->arena, total * sizeof(VjDocSearchEntry)));
    index->capacity = total;

    size_t i = 0;
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                continue;
            }

            VjDocSearchEntry* entry = &index->entries[i++];
            entry->name = item->name;
            entry->qualified_name = item->qualified_name;
            entry->url = vj_doc_slugify(project->arena, item->name, item->name_length);
            entry->brief = item->doc ? item->doc->brief : "";

            switch (item->type) {
                case VJ_DOC_ITEM_FUNCTION:
                    entry->type = "function";
                    break;
                case VJ_DOC_ITEM_STRUCT:
                    entry->type = "struct";
                    break;
                case VJ_DOC_ITEM_ENUM:
                    entry->type = "enum";
                    break;
                case VJ_DOC_ITEM_VARIABLE:
                    entry->type = "variable";
                    break;
                case VJ_DOC_ITEM_METHOD:
                    entry->type = "method";
                    break;
                default:
                    entry->type = "other";
                    break;
            }
        }
    }

    index->entry_count = i;
    return index;
}

bool vj_doc_write_search_index(VjDocSearchIndex* index, const char* path) {
    if (!index || !path) {
        return false;
    }

    FILE* f = fopen(path, "w");
    if (!f) {
        return false;
    }

    fprintf(f, "[\n");
    for (size_t i = 0; i < index->entry_count; i++) {
        VjDocSearchEntry const* e = &index->entries[i];
        fprintf(f, "  {\"name\": \"%s\", \"type\": \"%s\", \"url\": \"#%s\"",
                e->name ? e->name : "", e->type ? e->type : "", e->url ? e->url : "");
        if (e->brief && strlen(e->brief) > 0) {
            // Simple escape for JSON
            fprintf(f, ", \"brief\": \"");
            for (const char* p = e->brief; *p; p++) {
                if (*p == '"') {
                    fprintf(f, "\\\"");
                } else if (*p == '\\') {
                    fprintf(f, "\\\\");
                } else if (*p == '\n') {
                    fprintf(f, "\\n");
                } else {
                    fputc(*p, f);
                }
            }
            fprintf(f, "\"");
        }
        fprintf(f, "}%s\n", i + 1 < index->entry_count ? "," : "");
    }
    fprintf(f, "]\n");

    fclose(f);
    return true;
}

size_t vj_doc_search(VjDocSearchIndex* index, const char* query, VjDocSearchEntry** results,
                     size_t max_results) {
    if (!index || !query || !results || max_results == 0) {
        return 0;
    }

    size_t const query_len = strlen(query);
    if (query_len == 0) {
        return 0;
    }

    // Create lowercase query for case-insensitive matching
    char* query_lower = static_cast<char*>(vj_heap_alloc(query_len + 1));
    if (!query_lower) {
        return 0;
    }
    for (size_t i = 0; i <= query_len; i++) {
        query_lower[i] = (char)tolower((unsigned char)query[i]);
    }

    // Score and collect matching entries
    typedef struct ScoredEntry {
        VjDocSearchEntry* entry;
        int score;
    } ScoredEntry;

    ScoredEntry* scored =
        static_cast<ScoredEntry*>(vj_heap_alloc(index->entry_count * sizeof(ScoredEntry)));
    if (!scored) {
        vj_heap_free(query_lower);
        return 0;
    }

    size_t match_count = 0;

    for (size_t i = 0; i < index->entry_count; i++) {
        VjDocSearchEntry* entry = &index->entries[i];
        int score = 0;

        // Create lowercase name for matching
        size_t const name_len = strlen(entry->name);
        char* name_lower = static_cast<char*>(vj_heap_alloc(name_len + 1));
        if (!name_lower) {
            continue;
        }
        for (size_t j = 0; j <= name_len; j++) {
            name_lower[j] = (char)tolower((unsigned char)entry->name[j]);
        }

        // Exact match: highest priority
        if (strcmp(name_lower, query_lower) == 0) {
            score = 100;
        }
        // Name starts with query
        else if (strncmp(name_lower, query_lower, query_len) == 0) {
            score = 75;
        }
        // Name contains query
        else if (strstr(name_lower, query_lower) != nullptr) {
            score = 50;
        }

        vj_heap_free(name_lower);

        // Also check brief description if no name match
        if (score == 0 && entry->brief) {
            size_t const brief_len = strlen(entry->brief);
            char* brief_lower = static_cast<char*>(vj_heap_alloc(brief_len + 1));
            if (brief_lower) {
                for (size_t j = 0; j <= brief_len; j++) {
                    brief_lower[j] = (char)tolower((unsigned char)entry->brief[j]);
                }
                if (strstr(brief_lower, query_lower) != nullptr) {
                    score = 25;
                }
                vj_heap_free(brief_lower);
            }
        }

        // Type bonuses
        if (score > 0) {
            if (strcmp(entry->type, "function") == 0) {
                score += 5;
            } else if (strcmp(entry->type, "struct") == 0) {
                score += 4;
            } else if (strcmp(entry->type, "enum") == 0) {
                score += 3;
            }

            scored[match_count].entry = entry;
            scored[match_count].score = score;
            match_count++;
        }
    }

    vj_heap_free(query_lower);

    // Sort by score (simple bubble sort for small result sets)
    for (size_t i = 0; i < match_count; i++) {
        for (size_t j = i + 1; j < match_count; j++) {
            if (scored[j].score > scored[i].score) {
                ScoredEntry const temp = scored[i];
                scored[i] = scored[j];
                scored[j] = temp;
            }
        }
    }

    // Copy top results
    size_t const result_count = match_count < max_results ? match_count : max_results;
    for (size_t i = 0; i < result_count; i++) {
        results[i] = scored[i].entry;
    }

    vj_heap_free(scored);
    return result_count;
}
