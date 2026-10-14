/**
 * @file docgen_output.cpp
 * @brief VJ docgen — docgen_output (C++20 migration, Week 14 Day 70)
 *
 */

#include "vj/docgen.hpp"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <sys/stat.h>
#include <unistd.h>

// ============================================================================
// Markdown Generation Helpers
// ============================================================================

static void write_item_markdown(FILE* f, VjDocItem* item, int heading_level) { // NOLINT(readability-function-size): Markdown rendering keeps formatting rules together.
    // Heading
    for (int i = 0; i < heading_level; i++) {
        fputc('#', f);
    }
    fprintf(f, " %.*s\n\n", (int)item->name_length, item->name);

    // Tags
    if (item->doc) {
        if (item->doc->is_deprecated) {
            fprintf(f, "> ⚠️ **Deprecated**\n\n");
        }

        // Find @since tag
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_SINCE) {
                fprintf(f, "_Since version %.*s_\n\n", (int)tag->value_length, tag->value);
                break;
            }
        }
    }

    // Signature
    fprintf(f, "```vj\n%.*s\n```\n\n", (int)item->signature_length, item->signature);

    // Brief and description
    if (item->doc) {
        if (item->doc->brief_length > 0) {
            fprintf(f, "%.*s\n\n", (int)item->doc->brief_length, item->doc->brief);
        }
        if (item->doc->description_length > 0) {
            fprintf(f, "%.*s\n\n", (int)item->doc->description_length, item->doc->description);
        }

        // Parameters
        bool has_params = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_PARAM) {
                if (!has_params) {
                    fprintf(f, "**Parameters:**\n\n");
                    fprintf(f, "| Name | Description |\n");
                    fprintf(f, "|------|-------------|\n");
                    has_params = true;
                }
                fprintf(f, "| `%.*s` | %.*s |\n", (int)tag->name_length, tag->name,
                        (int)tag->value_length, tag->value);
            }
        }
        if (has_params) {
            fprintf(f, "\n");
        }

        // Returns
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_RETURNS) {
                fprintf(f, "**Returns:** %.*s\n\n", (int)tag->value_length, tag->value);
                break;
            }
        }

        // Throws
        bool has_throws = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_THROWS) {
                if (!has_throws) {
                    fprintf(f, "**Throws:**\n\n");
                    has_throws = true;
                }
                fprintf(f, "- `%.*s`: %.*s\n", (int)tag->name_length, tag->name,
                        (int)tag->value_length, tag->value);
            }
        }
        if (has_throws) {
            fprintf(f, "\n");
        }

        // Examples
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_EXAMPLE) {
                fprintf(f, "**Example:**\n\n```vj\n%.*s\n```\n\n", (int)tag->value_length,
                        tag->value);
            }
        }

        // Notes and warnings
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_NOTE) {
                fprintf(f, "> 📝 **Note:** %.*s\n\n", (int)tag->value_length, tag->value);
            } else if (tag->type == VJ_DOC_TAG_WARNING) {
                fprintf(f, "> ⚠️ **Warning:** %.*s\n\n", (int)tag->value_length, tag->value);
            }
        }

        // See also
        bool has_see = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_SEE) {
                if (!has_see) {
                    fprintf(f, "**See also:** ");
                    has_see = true;
                } else {
                    fprintf(f, ", ");
                }
                fprintf(f, "[%.*s](#%.*s)", (int)tag->value_length, tag->value,
                        (int)tag->value_length, tag->value);
            }
        }
        if (has_see) {
            fprintf(f, "\n\n");
        }
    }

    // For structs, show fields and methods
    if (item->type == VJ_DOC_ITEM_STRUCT) {
        if (item->data.struct_def.field_count > 0) {
            fprintf(f, "**Fields:**\n\n");
            for (size_t i = 0; i < item->data.struct_def.field_count; i++) {
                VjDocItem const* field = &item->data.struct_def.fields[i];
                fprintf(f, "- `%.*s`\n", (int)field->name_length, field->name);
            }
            fprintf(f, "\n");
        }

        if (item->data.struct_def.method_count > 0) {
            fprintf(f, "**Methods:**\n\n");
            for (size_t i = 0; i < item->data.struct_def.method_count; i++) {
                VjDocItem* method = &item->data.struct_def.methods[i];
                write_item_markdown(f, method, heading_level + 1);
            }
        }
    }

    fprintf(f, "---\n\n");
}

// ============================================================================
// Markdown Generation
// ============================================================================

bool vj_doc_generate_markdown(VjDocProject* project, const char* output_dir) { // NOLINT(readability-function-size): output orchestration is intentionally linear.
    if (!project || !output_dir) {
        return false;
    }

    // Create output directory
    struct stat st;
    if (stat(output_dir, &st) != 0) {
#ifdef _WIN32
        mkdir(output_dir);
#else
        mkdir(output_dir, 0755);
#endif
    }

    // Generate index/README.md
    char readme_path[512];
    snprintf(readme_path, sizeof(readme_path), "%s/README.md", output_dir);
    FILE* readme = fopen(readme_path, "w");
    if (!readme) {
        return false;
    }

    fprintf(readme, "# %s\n\n", project->config.project_name);
    fprintf(readme, "Version: %s\n\n", project->config.project_version);
    fprintf(readme, "## Table of Contents\n\n");

    // TOC - Modules
    fprintf(readme, "### Modules\n\n");
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        fprintf(readme, "- [%.*s](%.*s.md)\n", (int)mod->name_length, mod->name,
                (int)mod->name_length, mod->name);
    }
    fprintf(readme, "\n");

    // TOC - Quick reference
    fprintf(readme, "### Quick Reference\n\n");
    fprintf(readme, "| Name | Type | Module |\n");
    fprintf(readme, "|------|------|--------|\n");

    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                continue;
            }
            const char* type_name;
            switch (item->type) {
                case VJ_DOC_ITEM_FUNCTION:
                    type_name = "function";
                    break;
                case VJ_DOC_ITEM_STRUCT:
                    type_name = "struct";
                    break;
                case VJ_DOC_ITEM_ENUM:
                    type_name = "enum";
                    break;
                case VJ_DOC_ITEM_VARIABLE:
                    type_name = "variable";
                    break;
                default:
                    type_name = "other";
                    break;
            }
            fprintf(readme, "| [%.*s](%.*s.md#%.*s) | %s | %.*s |\n", (int)item->name_length,
                    item->name, (int)mod->name_length, mod->name, (int)item->name_length,
                    item->name, type_name, (int)mod->name_length, mod->name);
        }
    }

    fclose(readme);

    // Generate per-module files
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        char mod_path[512];
        snprintf(mod_path, sizeof(mod_path), "%s/%.*s.md", output_dir, (int)mod->name_length,
                 mod->name);

        FILE* f = fopen(mod_path, "w");
        if (!f) {
            continue;
        }

        fprintf(f, "# Module: %.*s\n\n", (int)mod->name_length, mod->name);

        if (mod->doc && mod->doc->brief_length > 0) {
            fprintf(f, "%.*s\n\n", (int)mod->doc->brief_length, mod->doc->brief);
        }

        if (mod->path) {
            fprintf(f, "_Source: `%.*s`_\n\n", (int)mod->path_length, mod->path);
        }

        // Table of contents for this module
        fprintf(f, "## Contents\n\n");

        bool has_funcs = false;
        bool has_types = false;
        bool has_vars = false;
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                continue;
            }
            switch (item->type) {
                case VJ_DOC_ITEM_FUNCTION:
                    if (!has_funcs) {
                        fprintf(f, "### Functions\n\n");
                        has_funcs = true;
                    }
                    fprintf(f, "- [%.*s](#%.*s)\n", (int)item->name_length, item->name,
                            (int)item->name_length, item->name);
                    break;
                case VJ_DOC_ITEM_STRUCT:
                case VJ_DOC_ITEM_ENUM:
                    if (!has_types) {
                        fprintf(f, "### Types\n\n");
                        has_types = true;
                    }
                    fprintf(f, "- [%.*s](#%.*s)\n", (int)item->name_length, item->name,
                            (int)item->name_length, item->name);
                    break;
                case VJ_DOC_ITEM_VARIABLE:
                    if (!has_vars) {
                        fprintf(f, "### Variables\n\n");
                        has_vars = true;
                    }
                    fprintf(f, "- [%.*s](#%.*s)\n", (int)item->name_length, item->name,
                            (int)item->name_length, item->name);
                    break;
                default:
                    break;
            }
        }
        fprintf(f, "\n---\n\n");

        // Full documentation
        fprintf(f, "## Functions\n\n");
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_FUNCTION) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                write_item_markdown(f, item, 3);
            }
        }

        fprintf(f, "## Types\n\n");
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_STRUCT || item->type == VJ_DOC_ITEM_ENUM) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                write_item_markdown(f, item, 3);
            }
        }

        fprintf(f, "## Variables\n\n");
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_VARIABLE) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                write_item_markdown(f, item, 3);
            }
        }

        fclose(f);
    }

    printf("Markdown documentation generated at: %s\n", output_dir);
    return true;
}

int vj_doc_render_item_markdown(VjDocProject* project, VjDocItem* item, char* buffer,
                                size_t buffer_size) {
    if (!project || !item || !buffer) {
        return -1;
    }

    // Use a temporary file
    char temp_path[64] = "/tmp/vjdoc_md_XXXXXX";
    int const fd = mkstemp(temp_path);
    if (fd < 0) {
        return -1;
    }

    // NOLINTNEXTLINE(misc-include-cleaner) -- fdopen is provided by the POSIX stdio SDK.
    FILE* f = fdopen(fd, "w+");
    if (!f) {
        close(fd);
        return -1;
    }

    write_item_markdown(f, item, 2);

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if ((size_t)size >= buffer_size) {
        fclose(f);
        unlink(temp_path);
        return -1;
    }

    size_t const read = fread(buffer, 1, size, f);
    buffer[read] = '\0';

    fclose(f);
    unlink(temp_path);

    return (int)read;
}

// ============================================================================
// JSON Generation
// ============================================================================

static void write_json_string(FILE* f, const char* str, size_t len) {
    fputc('"', f);
    for (size_t i = 0; i < len; i++) {
        char const c = str[i];
        switch (c) {
            case '"':
                fputs("\\\"", f);
                break;
            case '\\':
                fputs("\\\\", f);
                break;
            case '\n':
                fputs("\\n", f);
                break;
            case '\r':
                fputs("\\r", f);
                break;
            case '\t':
                fputs("\\t", f);
                break;
            default:
                if (c >= 32 && c < 127) {
                    fputc(c, f);
                } else {
                    fprintf(f, "\\u%04x", (unsigned char)c);
                }
                break;
        }
    }
    fputc('"', f);
}

static void write_item_json(FILE* f, VjDocItem* item, bool first) {
    if (!first) {
        fprintf(f, ",\n");
    }

    fprintf(f, "    {\n");
    fprintf(f, "      \"name\": ");
    write_json_string(f, item->name, item->name_length);
    fprintf(f, ",\n");

    fprintf(f, "      \"qualified_name\": ");
    write_json_string(f, item->qualified_name, item->qualified_length);
    fprintf(f, ",\n");

    const char* type_str;
    switch (item->type) {
        case VJ_DOC_ITEM_FUNCTION:
            type_str = "function";
            break;
        case VJ_DOC_ITEM_STRUCT:
            type_str = "struct";
            break;
        case VJ_DOC_ITEM_ENUM:
            type_str = "enum";
            break;
        case VJ_DOC_ITEM_VARIABLE:
            type_str = "variable";
            break;
        case VJ_DOC_ITEM_METHOD:
            type_str = "method";
            break;
        case VJ_DOC_ITEM_FIELD:
            type_str = "field";
            break;
        default:
            type_str = "unknown";
            break;
    }
    fprintf(f, "      \"type\": \"%s\",\n", type_str);

    fprintf(f, "      \"signature\": ");
    write_json_string(f, item->signature, item->signature_length);
    fprintf(f, ",\n");

    fprintf(f, "      \"line\": %zu,\n", item->line);

    if (item->doc) {
        fprintf(f, "      \"brief\": ");
        write_json_string(f, item->doc->brief ? item->doc->brief : "", item->doc->brief_length);
        fprintf(f, ",\n");

        fprintf(f, "      \"description\": ");
        write_json_string(f, item->doc->description ? item->doc->description : "",
                          item->doc->description_length);
        fprintf(f, ",\n");

        fprintf(f, "      \"deprecated\": %s,\n", item->doc->is_deprecated ? "true" : "false");
        fprintf(f, "      \"internal\": %s,\n", item->doc->is_internal ? "true" : "false");

        // Tags
        fprintf(f, "      \"tags\": [");
        bool first_tag = true;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (!first_tag) {
                fprintf(f, ", ");
            }
            fprintf(f, "{\"type\": \"%s\"", vj_doc_tag_type_name(tag->type));
            if (tag->name) {
                fprintf(f, ", \"name\": ");
                write_json_string(f, tag->name, tag->name_length);
            }
            fprintf(f, ", \"value\": ");
            write_json_string(f, tag->value, tag->value_length);
            fprintf(f, "}");
            first_tag = false;
        }
        fprintf(f, "]\n");
    } else {
        fprintf(f, "      \"brief\": \"\",\n");
        fprintf(f, "      \"description\": \"\",\n");
        fprintf(f, "      \"deprecated\": false,\n");
        fprintf(f, "      \"internal\": false,\n");
        fprintf(f, "      \"tags\": []\n");
    }

    fprintf(f, "    }");
}

bool vj_doc_generate_json(VjDocProject* project, const char* output_path) {
    if (!project || !output_path) {
        return false;
    }

    char output_dir[512];
    snprintf(output_dir, sizeof(output_dir), "%s", output_path);
    char* separator = strrchr(output_dir, '/');
    if (separator) {
        *separator = '\0';
        if (output_dir[0] != '\0') {
            struct stat st;
            if (stat(output_dir, &st) != 0 && mkdir(output_dir, 0755) != 0) {
                return false;
            }
        }
    }

    FILE* f = fopen(output_path, "w");
    if (!f) {
        return false;
    }

    fprintf(f, "{\n");
    fprintf(f, "  \"project\": {\n");
    fprintf(f, "    \"name\": \"%s\",\n", project->config.project_name);
    fprintf(f, "    \"version\": \"%s\"\n", project->config.project_version);
    fprintf(f, "  },\n");

    fprintf(f, "  \"modules\": [\n");

    bool first_mod = true;
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        if (!first_mod) {
            fprintf(f, ",\n");
        }
        first_mod = false;

        fprintf(f, "  {\n");
        fprintf(f, "    \"name\": ");
        write_json_string(f, mod->name, mod->name_length);
        fprintf(f, ",\n");

        if (mod->path) {
            fprintf(f, "    \"path\": ");
            write_json_string(f, mod->path, mod->path_length);
            fprintf(f, ",\n");
        }

        fprintf(f, "    \"items\": [\n");

        bool first_item = true;
        for (VjDocItem* item = mod->items; item; item = item->next) {
            write_item_json(f, item, first_item);
            first_item = false;
        }

        fprintf(f, "\n    ]\n");
        fprintf(f, "  }");
    }

    fprintf(f, "\n  ]\n");
    fprintf(f, "}\n");

    fclose(f);

    printf("JSON documentation generated at: %s\n", output_path);
    return true;
}

// ============================================================================
// Simple Markdown to HTML Converter
// ============================================================================

const char* vj_doc_markdown_to_html(Arena* arena, const char* markdown, size_t length) { // NOLINT(readability-function-size): conversion preserves the complete Markdown state machine.
    if (!arena || !markdown || length == 0) {
        return "";
    }

    // Allocate output buffer (HTML is typically larger than markdown)
    size_t const capacity = length * 3;
    char* html = static_cast<char*>(arena_alloc(arena, capacity));
    size_t out_len = 0;

    const char* p = markdown;
    const char* end = markdown + length;
    bool in_paragraph = false;
    bool in_code_block = false;
    bool in_inline_code = false;

    while (p < end) {
        // Check for code block
        if (p + 3 <= end && p[0] == '`' && p[1] == '`' && p[2] == '`') {
            if (in_code_block) {
                out_len += snprintf(html + out_len, capacity - out_len, "</pre>");
                in_code_block = false;
            } else {
                if (in_paragraph) {
                    out_len += snprintf(html + out_len, capacity - out_len, "</p>");
                    in_paragraph = false;
                }
                out_len += snprintf(html + out_len, capacity - out_len, "<pre><code>");
                in_code_block = true;
            }
            p += 3;
            // Skip language identifier
            while (p < end && *p != '\n') {
                p++;
            }
            if (p < end) {
                p++;
            }
            continue;
        }

        if (in_code_block) {
            // Escape and copy
            if (*p == '<') {
                out_len += snprintf(html + out_len, capacity - out_len, "&lt;");
            } else if (*p == '>') {
                out_len += snprintf(html + out_len, capacity - out_len, "&gt;");
            } else if (*p == '&') {
                out_len += snprintf(html + out_len, capacity - out_len, "&amp;");
            } else {
                html[out_len++] = *p;
            }
            p++;
            continue;
        }

        // Check for inline code
        if (*p == '`') {
            if (in_inline_code) {
                out_len += snprintf(html + out_len, capacity - out_len, "</code>");
                in_inline_code = false;
            } else {
                out_len += snprintf(html + out_len, capacity - out_len, "<code>");
                in_inline_code = true;
            }
            p++;
            continue;
        }

        // Check for bold
        if (p + 2 <= end && p[0] == '*' && p[1] == '*') {
            // Find closing **
            const char* close = p + 2;
            while (close + 1 < end && (close[0] != '*' || close[1] != '*')) {
                close++;
            }
            if (close + 1 < end) {
                out_len += snprintf(html + out_len, capacity - out_len, "<strong>");
                for (const char* t = p + 2; t < close; t++) {
                    html[out_len++] = *t;
                }
                out_len += snprintf(html + out_len, capacity - out_len, "</strong>");
                p = close + 2;
                continue;
            }
        }

        // Check for italic (single *)
        if (*p == '*' && (p + 1 >= end || p[1] != '*')) {
            // Find closing *
            const char* close = p + 1;
            while (close < end && *close != '*') {
                close++;
            }
            if (close < end) {
                out_len += snprintf(html + out_len, capacity - out_len, "<em>");
                for (const char* t = p + 1; t < close; t++) {
                    html[out_len++] = *t;
                }
                out_len += snprintf(html + out_len, capacity - out_len, "</em>");
                p = close + 1;
                continue;
            }
        }

        // Check for newline (paragraph handling)
        if (*p == '\n') {
            if (p + 1 < end && p[1] == '\n') {
                // Double newline = paragraph break
                if (in_paragraph) {
                    out_len += snprintf(html + out_len, capacity - out_len, "</p>");
                    in_paragraph = false;
                }
                p += 2;
                continue;
            }  // Single newline = space
            html[out_len++] = ' ';
            p++;
            continue;
        }

        // Regular character
        if (!in_paragraph && !in_code_block && !in_inline_code) {
            out_len += snprintf(html + out_len, capacity - out_len, "<p>");
            in_paragraph = true;
        }

        if (*p == '<') {
            out_len += snprintf(html + out_len, capacity - out_len, "&lt;");
        } else if (*p == '>') {
            out_len += snprintf(html + out_len, capacity - out_len, "&gt;");
        } else if (*p == '&') {
            out_len += snprintf(html + out_len, capacity - out_len, "&amp;");
        } else {
            html[out_len++] = *p;
        }
        p++;
    }

    if (in_paragraph) {
        out_len += snprintf(html + out_len, capacity - out_len, "</p>");
    }
    if (in_code_block) {
        out_len += snprintf(html + out_len, capacity - out_len, "</code></pre>");
    }

    html[out_len] = '\0';
    return html;
}
