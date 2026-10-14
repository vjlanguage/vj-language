/**
 * @file docgen_html.cpp
 * @brief VJ docgen — docgen_html (C++20 migration, Week 14 Day 70)
 *
 */

#include "../utils/vj_alloc.hpp"
#include "vj/docgen.hpp"
#include "vj/arena.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cerrno>

#include <sys/stat.h>
#include <unistd.h>

// ============================================================================
// CSS Generation - write directly to file to avoid string literal limits
// ============================================================================

static void write_css_base(FILE* f) {
    fprintf(f, "* { box-sizing: border-box; margin: 0; padding: 0; }\n\n");
    fprintf(f, "body {\n");
    fprintf(
        f, "    font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;\n");
    fprintf(f, "    line-height: 1.6;\n");
    fprintf(f, "    color: var(--text-color);\n");
    fprintf(f, "    background: var(--bg-color);\n");
    fprintf(f, "}\n\n");
    fprintf(f, ".container { display: flex; min-height: 100vh; }\n\n");
}

static void write_css_sidebar(FILE* f) {
    fprintf(f, ".sidebar {\n");
    fprintf(f, "    width: 280px;\n");
    fprintf(f, "    background: var(--sidebar-bg);\n");
    fprintf(f, "    border-right: 1px solid var(--border-color);\n");
    fprintf(f, "    padding: 20px;\n");
    fprintf(f, "    position: fixed;\n");
    fprintf(f, "    height: 100vh;\n");
    fprintf(f, "    overflow-y: auto;\n");
    fprintf(f, "}\n\n");
    fprintf(f,
            ".sidebar .logo h2 { color: var(--accent-color); font-size: 1.5rem; margin-bottom: "
            "5px; }\n");
    fprintf(f, ".sidebar .version { color: #666; font-size: 0.85rem; }\n");
    fprintf(f, ".search-box { margin: 20px 0; }\n");
    fprintf(f,
            ".search-box input { width: 100%%; padding: 8px 12px; border: 1px solid "
            "var(--border-color); border-radius: 4px; }\n\n");
}

static void write_css_nav(FILE* f) {
    fprintf(f, ".nav-list { list-style: none; }\n");
    fprintf(f, ".nav-list li { margin: 5px 0; }\n");
    fprintf(f,
            ".nav-list a { color: var(--sidebar-text); text-decoration: none; display: block; "
            "padding: 5px 10px; border-radius: 4px; }\n");
    fprintf(f, ".nav-list a:hover { background: rgba(0, 102, 204, 0.1); }\n");
    fprintf(f,
            ".nav-list .category { font-weight: 600; margin-top: 15px; color: #666; font-size: "
            "0.85rem; text-transform: uppercase; }\n\n");
}

static void write_css_content(FILE* f) {
    fprintf(f, ".content { flex: 1; margin-left: 280px; padding: 40px; max-width: 900px; }\n");
    fprintf(f, "h1 { font-size: 2rem; color: var(--heading-color); margin-bottom: 20px; }\n");
    fprintf(f,
            "h2 { font-size: 1.5rem; color: var(--heading-color); margin: 30px 0 15px; "
            "border-bottom: 1px solid var(--border-color); padding-bottom: 10px; }\n");
    fprintf(f, "h3 { font-size: 1.2rem; color: var(--heading-color); margin: 25px 0 10px; }\n\n");
}

static void write_css_item(FILE* f) {
    fprintf(f,
            ".item { margin: 30px 0; padding: 20px; background: var(--code-bg); border-radius: "
            "8px; border-left: 4px solid var(--accent-color); }\n");
    fprintf(f,
            ".item.deprecated { border-left-color: #ffc107; background: var(--deprecated-bg); }\n");
    fprintf(f,
            ".item .signature { font-family: monospace; font-size: 0.95rem; color: "
            "var(--heading-color); margin-bottom: 15px; padding: 10px; background: #fff; "
            "border-radius: 4px; overflow-x: auto; }\n");
    fprintf(f, ".item .brief { font-size: 1rem; margin-bottom: 10px; }\n");
    fprintf(f, ".item .description { color: #555; margin-bottom: 15px; }\n\n");
}

static void write_css_params(FILE* f) {
    fprintf(f, ".params, .returns, .throws { margin: 15px 0; }\n");
    fprintf(f,
            ".params h4, .returns h4, .throws h4 { font-size: 0.9rem; color: #666; margin-bottom: "
            "8px; }\n");
    fprintf(f, ".param-item { display: flex; margin: 5px 0; padding: 5px 0; }\n");
    fprintf(f,
            ".param-name { font-family: monospace; font-weight: 600; min-width: 120px; color: "
            "var(--accent-color); }\n");
    fprintf(f, ".param-desc { flex: 1; }\n\n");
}

static void write_css_example(FILE* f) {
    fprintf(f,
            ".example { margin: 15px 0; padding: 15px; background: #2d2d2d; color: #f8f8f2; "
            "border-radius: 4px; font-family: monospace; font-size: 0.9rem; overflow-x: auto; "
            "white-space: pre; }\n\n");
}

static void write_css_tags(FILE* f) {
    fprintf(f,
            ".tag { display: inline-block; padding: 2px 8px; border-radius: 3px; font-size: "
            "0.75rem; font-weight: 600; margin-right: 5px; }\n");
    fprintf(f, ".tag.deprecated { background: #ffc107; color: #333; }\n");
    fprintf(f, ".tag.internal { background: #6c757d; color: #fff; }\n");
    fprintf(f, ".tag.since { background: #28a745; color: #fff; }\n\n");
}

static void write_css_notes(FILE* f) {
    fprintf(f, ".note, .warning { padding: 15px; border-radius: 4px; margin: 15px 0; }\n");
    fprintf(f, ".note { background: var(--note-bg); border-left: 4px solid #17a2b8; }\n");
    fprintf(f, ".warning { background: var(--warning-bg); border-left: 4px solid #dc3545; }\n");
    fprintf(f,
            ".see-also { margin-top: 15px; padding-top: 15px; border-top: 1px dashed "
            "var(--border-color); }\n");
    fprintf(f, ".see-also a { color: var(--link-color); margin-right: 15px; }\n\n");
}

static void write_css_responsive(FILE* f) {
    fprintf(f,
            "@media (max-width: 768px) { .sidebar { display: none; } .content { margin-left: 0; "
            "padding: 20px; } }\n");
}

static void write_css_vars_light(FILE* f) {
    fprintf(f, ":root {\n");
    fprintf(f, "    --bg-color: #ffffff;\n");
    fprintf(f, "    --text-color: #333333;\n");
    fprintf(f, "    --sidebar-bg: #f5f5f5;\n");
    fprintf(f, "    --sidebar-text: #333333;\n");
    fprintf(f, "    --link-color: #0066cc;\n");
    fprintf(f, "    --code-bg: #f8f8f8;\n");
    fprintf(f, "    --border-color: #e0e0e0;\n");
    fprintf(f, "    --heading-color: #1a1a1a;\n");
    fprintf(f, "    --accent-color: #0066cc;\n");
    fprintf(f, "    --deprecated-bg: #fff3cd;\n");
    fprintf(f, "    --warning-bg: #f8d7da;\n");
    fprintf(f, "    --note-bg: #d1ecf1;\n");
    fprintf(f, "}\n\n");
}

static void write_css_vars_dark(FILE* f) {
    fprintf(f, ":root {\n");
    fprintf(f, "    --bg-color: #1a1a1a;\n");
    fprintf(f, "    --text-color: #e0e0e0;\n");
    fprintf(f, "    --sidebar-bg: #252525;\n");
    fprintf(f, "    --sidebar-text: #e0e0e0;\n");
    fprintf(f, "    --link-color: #66b3ff;\n");
    fprintf(f, "    --code-bg: #2d2d2d;\n");
    fprintf(f, "    --border-color: #404040;\n");
    fprintf(f, "    --heading-color: #ffffff;\n");
    fprintf(f, "    --accent-color: #66b3ff;\n");
    fprintf(f, "    --deprecated-bg: #3d3200;\n");
    fprintf(f, "    --warning-bg: #3d0000;\n");
    fprintf(f, "    --note-bg: #003d4d;\n");
    fprintf(f, "}\n\n");
}

static void write_css_vars_minimal(FILE* f) {
    fprintf(f, ":root {\n");
    fprintf(f, "    --bg-color: #ffffff;\n");
    fprintf(f, "    --text-color: #000000;\n");
    fprintf(f, "    --sidebar-bg: #ffffff;\n");
    fprintf(f, "    --sidebar-text: #000000;\n");
    fprintf(f, "    --link-color: #000000;\n");
    fprintf(f, "    --code-bg: #f0f0f0;\n");
    fprintf(f, "    --border-color: #cccccc;\n");
    fprintf(f, "    --heading-color: #000000;\n");
    fprintf(f, "    --accent-color: #000000;\n");
    fprintf(f, "    --deprecated-bg: #ffffcc;\n");
    fprintf(f, "    --warning-bg: #ffcccc;\n");
    fprintf(f, "    --note-bg: #ccffff;\n");
    fprintf(f, "}\n\n");
}

static void write_full_css(FILE* f, VjDocTheme theme) {
    switch (theme) {
        case VJ_DOC_THEME_DARK:
            write_css_vars_dark(f);
            break;
        case VJ_DOC_THEME_MINIMAL:
            write_css_vars_minimal(f);
            break;
        default:
            write_css_vars_light(f);
            break;
    }
    write_css_base(f);
    write_css_sidebar(f);
    write_css_nav(f);
    write_css_content(f);
    write_css_item(f);
    write_css_params(f);
    write_css_example(f);
    write_css_tags(f);
    write_css_notes(f);
    write_css_responsive(f);
}

// ============================================================================
// Theme CSS for API
// ============================================================================

const char* vj_doc_get_theme_css(VjDocTheme theme) {
    static const char* light =
        ":root { --bg-color: #fff; --text-color: #333; --code-bg: #f8f8f8; }\n";
    static const char* dark =
        ":root { --bg-color: #1a1a1a; --text-color: #e0e0e0; --code-bg: #2d2d2d; }\n";
    static const char* minimal =
        ":root { --bg-color: #fff; --text-color: #000; --code-bg: #f0f0f0; }\n";

    switch (theme) {
        case VJ_DOC_THEME_DARK:
            return dark;
        case VJ_DOC_THEME_MINIMAL:
            return minimal;
        default:
            return light;
    }
}

const char* vj_doc_load_custom_theme(Arena* arena, const char* path) {
    if (!arena || !path) {
        return nullptr;
    }

    FILE* f = fopen(path, "r");
    if (!f) {
        return nullptr;
    }

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    char* css = static_cast<char*>(arena_alloc(arena, size + 1));
    if (!css) {
        fclose(f);
        return nullptr;
    }

    fread(css, 1, size, f);
    css[size] = '\0';
    fclose(f);

    return css;
}

// ============================================================================
// HTML Item Writer
// ============================================================================

static void write_item_html(FILE* f, VjDocProject* project, VjDocItem* item) { // NOLINT(readability-function-size): HTML item rendering keeps formatting rules together.
    // Item container with potential deprecated class
    fprintf(f, "<div class=\"item%s\" id=\"%s\">\n",
            (item->doc && item->doc->is_deprecated) ? " deprecated" : "",
            vj_doc_slugify(project->arena, item->name, item->name_length));

    // Tags
    if (item->doc) {
        if (item->doc->is_deprecated) {
            fprintf(f, "<span class=\"tag deprecated\">Deprecated</span>\n");
        }
        if (item->doc->is_internal) {
            fprintf(f, "<span class=\"tag internal\">Internal</span>\n");
        }
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_SINCE) {
                fprintf(f, "<span class=\"tag since\">Since %.*s</span>\n", (int)tag->value_length,
                        tag->value);
                break;
            }
        }
    }

    // Signature
    fprintf(f, "<pre class=\"signature\">%s</pre>\n",
            vj_doc_escape_html(project->arena, item->signature, item->signature_length));

    // Brief and description
    if (item->doc) {
        if (item->doc->brief_length > 0) {
            fprintf(f, "<p class=\"brief\">%.*s</p>\n", (int)item->doc->brief_length,
                    item->doc->brief);
        }
        if (item->doc->description_length > 0) {
            fprintf(f, "<div class=\"description\">%.*s</div>\n",
                    (int)item->doc->description_length, item->doc->description);
        }

        // Parameters
        bool has_params = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_PARAM) {
                if (!has_params) {
                    fprintf(f, "<div class=\"params\"><h4>Parameters</h4>\n");
                    has_params = true;
                }
                fprintf(f, "<div class=\"param-item\">");
                fprintf(f, "<span class=\"param-name\">%.*s</span>", (int)tag->name_length,
                        tag->name);
                fprintf(f, "<span class=\"param-desc\">%.*s</span>", (int)tag->value_length,
                        tag->value);
                fprintf(f, "</div>\n");
            }
        }
        if (has_params) {
            fprintf(f, "</div>\n");
        }

        // Returns
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_RETURNS) {
                fprintf(f, "<div class=\"returns\"><h4>Returns</h4>");
                fprintf(f, "<p>%.*s</p></div>\n", (int)tag->value_length, tag->value);
                break;
            }
        }

        // Throws
        bool has_throws = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_THROWS) {
                if (!has_throws) {
                    fprintf(f, "<div class=\"throws\"><h4>Throws</h4>\n");
                    has_throws = true;
                }
                fprintf(f, "<p><code>%.*s</code>: %.*s</p>\n", (int)tag->name_length, tag->name,
                        (int)tag->value_length, tag->value);
            }
        }
        if (has_throws) {
            fprintf(f, "</div>\n");
        }

        // Examples
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_EXAMPLE) {
                fprintf(f, "<div class=\"example\">%s</div>\n",
                        vj_doc_escape_html(project->arena, tag->value, tag->value_length));
            }
        }

        // Notes and warnings
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_NOTE) {
                fprintf(f, "<div class=\"note\"><strong>Note:</strong> %.*s</div>\n",
                        (int)tag->value_length, tag->value);
            } else if (tag->type == VJ_DOC_TAG_WARNING) {
                fprintf(f, "<div class=\"warning\"><strong>Warning:</strong> %.*s</div>\n",
                        (int)tag->value_length, tag->value);
            }
        }

        // See also
        bool has_see = false;
        for (VjDocTag const* tag = item->doc->tags; tag; tag = tag->next) {
            if (tag->type == VJ_DOC_TAG_SEE) {
                if (!has_see) {
                    fprintf(f, "<div class=\"see-also\"><strong>See also:</strong> ");
                    has_see = true;
                }
                fprintf(f, "<a href=\"#%.*s\">%.*s</a>", (int)tag->value_length, tag->value,
                        (int)tag->value_length, tag->value);
            }
        }
        if (has_see) {
            fprintf(f, "</div>\n");
        }
    }

    // For structs, show fields and methods
    if (item->type == VJ_DOC_ITEM_STRUCT) {
        if (item->data.struct_def.field_count > 0) {
            fprintf(f, "<h4>Fields</h4>\n<ul>\n");
            for (size_t i = 0; i < item->data.struct_def.field_count; i++) {
                VjDocItem const* field = &item->data.struct_def.fields[i];
                fprintf(f, "<li><code>%.*s</code></li>\n", (int)field->name_length, field->name);
            }
            fprintf(f, "</ul>\n");
        }

        if (item->data.struct_def.method_count > 0) {
            fprintf(f, "<h4>Methods</h4>\n");
            for (size_t i = 0; i < item->data.struct_def.method_count; i++) {
                VjDocItem* method = &item->data.struct_def.methods[i];
                write_item_html(f, project, method);
            }
        }
    }

    fprintf(f, "</div>\n");
}

// ============================================================================
// HTML Generation
// ============================================================================

bool vj_doc_generate_html(VjDocProject* project, const char* output_dir) { // NOLINT(readability-function-size): output orchestration is intentionally linear.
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

    // Determine theme
    VjDocTheme theme = VJ_DOC_THEME_DEFAULT;
    if (project->config.theme) {
        if (strcmp(project->config.theme, "dark") == 0) {
            theme = VJ_DOC_THEME_DARK;
        } else if (strcmp(project->config.theme, "minimal") == 0) {
            theme = VJ_DOC_THEME_MINIMAL;
        }
    }

    // Write CSS file
    char css_path[512];
    snprintf(css_path, sizeof(css_path), "%s/style.css", output_dir);
    FILE* css_file = fopen(css_path, "w");
    if (!css_file) {
        fprintf(stderr, "Failed to create style.css\n");
        return false;
    }
    write_full_css(css_file, theme);

    // Append custom CSS if provided
    if (project->config.custom_css) {
        const char* custom = vj_doc_load_custom_theme(project->arena, project->config.custom_css);
        if (custom) {
            fprintf(css_file, "\n/* Custom CSS from %s */\n", project->config.custom_css);
            fprintf(css_file, "%s\n", custom);
        } else {
            fprintf(stderr, "Warning: Could not load custom CSS from %s\n",
                    project->config.custom_css);
        }
    }
    fclose(css_file);

    // Generate index.html
    char index_path[512];
    snprintf(index_path, sizeof(index_path), "%s/index.html", output_dir);
    FILE* idx = fopen(index_path, "w");
    if (!idx) {
        fprintf(stderr, "Failed to create index.html\n");
        return false;
    }

    // HTML Header
    fprintf(idx, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n");
    fprintf(idx, "    <meta charset=\"UTF-8\">\n");
    fprintf(idx,
            "    <meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n");
    fprintf(idx, "    <title>%s - Documentation</title>\n", project->config.project_name);
    fprintf(idx, "    <link rel=\"stylesheet\" href=\"style.css\">\n");
    fprintf(idx, "</head>\n<body>\n<div class=\"container\">\n");

    // Navigation sidebar
    fprintf(idx, "<nav class=\"sidebar\">\n");
    fprintf(idx, "    <div class=\"logo\">\n");
    fprintf(idx, "        <h2>%s</h2>\n", project->config.project_name);
    fprintf(idx, "        <span class=\"version\">v%s</span>\n", project->config.project_version);
    fprintf(idx, "    </div>\n");
    fprintf(idx, "    <div class=\"search-box\">\n");
    fprintf(idx, "        <input type=\"text\" id=\"search\" placeholder=\"Search...\" />\n");
    fprintf(idx, "    </div>\n");
    fprintf(idx, "    <ul class=\"nav-list\">\n");

    // Nav items
    fprintf(idx, "        <li class=\"category\">Modules</li>\n");
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        fprintf(idx, "        <li><a href=\"#module-%s\">%.*s</a></li>\n",
                vj_doc_slugify(project->arena, mod->name, mod->name_length), (int)mod->name_length,
                mod->name);
    }

    fprintf(idx, "        <li class=\"category\">Functions</li>\n");
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_FUNCTION) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                fprintf(idx, "        <li><a href=\"#%s\">%.*s</a></li>\n",
                        vj_doc_slugify(project->arena, item->name, item->name_length),
                        (int)item->name_length, item->name);
            }
        }
    }

    fprintf(idx, "        <li class=\"category\">Types</li>\n");
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        for (VjDocItem const* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_STRUCT || item->type == VJ_DOC_ITEM_ENUM) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                fprintf(idx, "        <li><a href=\"#%s\">%.*s</a></li>\n",
                        vj_doc_slugify(project->arena, item->name, item->name_length),
                        (int)item->name_length, item->name);
            }
        }
    }

    fprintf(idx, "    </ul>\n</nav>\n");

    // Main content
    fprintf(idx, "<main class=\"content\">\n");
    fprintf(idx, "<h1>%s Documentation</h1>\n", project->config.project_name);
    fprintf(idx, "<p>Version %s</p>\n", project->config.project_version);

    // Modules
    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        fprintf(idx, "<h2 id=\"module-%s\">Module: %.*s</h2>\n",
                vj_doc_slugify(project->arena, mod->name, mod->name_length), (int)mod->name_length,
                mod->name);

        if (mod->doc && mod->doc->brief_length > 0) {
            fprintf(idx, "<p>%.*s</p>\n", (int)mod->doc->brief_length, mod->doc->brief);
        }

        // Functions
        bool has_funcs = false;
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_FUNCTION) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                if (!has_funcs) {
                    fprintf(idx, "<h3>Functions</h3>\n");
                    has_funcs = true;
                }
                write_item_html(idx, project, item);
            }
        }

        // Types
        bool has_types = false;
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_STRUCT || item->type == VJ_DOC_ITEM_ENUM) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                if (!has_types) {
                    fprintf(idx, "<h3>Types</h3>\n");
                    has_types = true;
                }
                write_item_html(idx, project, item);
            }
        }

        // Variables
        bool has_vars = false;
        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->type == VJ_DOC_ITEM_VARIABLE) {
                if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                    continue;
                }
                if (!has_vars) {
                    fprintf(idx, "<h3>Variables</h3>\n");
                    has_vars = true;
                }
                write_item_html(idx, project, item);
            }
        }
    }

    fprintf(idx, "</main>\n");
    fprintf(idx, "</div>\n");
    fprintf(idx, "<script src=\"search.js\"></script>\n");
    fprintf(idx, "</body>\n</html>\n");

    fclose(idx);

    // Generate search index if enabled
    if (project->config.generate_search_index) {
        VjDocSearchIndex* search_idx = vj_doc_build_search_index(project);
        if (search_idx) {
            char search_path[512];
            snprintf(search_path, sizeof(search_path), "%s/search.json", output_dir);
            vj_doc_write_search_index(search_idx, search_path);
        }

        // Write search.js
        char search_js_path[512];
        snprintf(search_js_path, sizeof(search_js_path), "%s/search.js", output_dir);
        FILE* js = fopen(search_js_path, "w");
        if (js) {
            // Search functionality with dropdown UI
            fprintf(js, "let searchIndex = [];\n");
            fprintf(js, "let searchDropdown = null;\n");
            fprintf(js, "\n");
            fprintf(js, "// Initialize search\n");
            fprintf(js, "fetch('search.json').then(r => r.json()).then(data => {\n");
            fprintf(js, "    searchIndex = data;\n");
            fprintf(js, "    initSearch();\n");
            fprintf(js, "}).catch(e => console.error('Failed to load search index:', e));\n");
            fprintf(js, "\n");
            fprintf(js, "function initSearch() {\n");
            fprintf(js, "    const searchInput = document.getElementById('search');\n");
            fprintf(js, "    if (!searchInput) return;\n");
            fprintf(js, "\n");
            fprintf(js, "    // Create dropdown container\n");
            fprintf(js, "    searchDropdown = document.createElement('div');\n");
            fprintf(js, "    searchDropdown.className = 'search-dropdown';\n");
            fprintf(js,
                    "    searchDropdown.style.cssText = "
                    "'position:absolute;top:100%%;left:0;right:0;'\n");
            fprintf(
                js,
                "        + 'background:var(--bg-color);border:1px solid var(--border-color);'\n");
            fprintf(js, "        + 'border-radius:4px;box-shadow:0 4px 12px rgba(0,0,0,0.15);'\n");
            fprintf(js,
                    "        + 'max-height:400px;overflow-y:auto;display:none;z-index:1000;';\n");
            fprintf(js, "    searchInput.parentElement.style.position = 'relative';\n");
            fprintf(js, "    searchInput.parentElement.appendChild(searchDropdown);\n");
            fprintf(js, "\n");
            fprintf(js, "    // Event listeners\n");
            fprintf(js, "    searchInput.addEventListener('input', handleSearch);\n");
            fprintf(js, "    searchInput.addEventListener('focus', () => {\n");
            fprintf(js, "        if (searchInput.value.length >= 2) handleSearch();\n");
            fprintf(js, "    });\n");
            fprintf(js, "    searchInput.addEventListener('keydown', handleKeydown);\n");
            fprintf(js, "    document.addEventListener('click', (e) => {\n");
            fprintf(js,
                    "        if (!searchInput.contains(e.target) && "
                    "!searchDropdown.contains(e.target)) {\n");
            fprintf(js, "            searchDropdown.style.display = 'none';\n");
            fprintf(js, "        }\n");
            fprintf(js, "    });\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "let selectedIndex = -1;\n");
            fprintf(js, "\n");
            fprintf(js, "function handleKeydown(e) {\n");
            fprintf(js,
                    "    const items = searchDropdown.querySelectorAll('.search-result-item');\n");
            fprintf(js, "    if (e.key === 'ArrowDown') {\n");
            fprintf(js, "        e.preventDefault();\n");
            fprintf(js, "        selectedIndex = Math.min(selectedIndex + 1, items.length - 1);\n");
            fprintf(js, "        updateSelection(items);\n");
            fprintf(js, "    } else if (e.key === 'ArrowUp') {\n");
            fprintf(js, "        e.preventDefault();\n");
            fprintf(js, "        selectedIndex = Math.max(selectedIndex - 1, 0);\n");
            fprintf(js, "        updateSelection(items);\n");
            fprintf(js, "    } else if (e.key === 'Enter' && selectedIndex >= 0) {\n");
            fprintf(js, "        e.preventDefault();\n");
            fprintf(js, "        items[selectedIndex].click();\n");
            fprintf(js, "    } else if (e.key === 'Escape') {\n");
            fprintf(js, "        searchDropdown.style.display = 'none';\n");
            fprintf(js, "    }\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function updateSelection(items) {\n");
            fprintf(js, "    items.forEach((item, i) => {\n");
            fprintf(
                js,
                "        item.style.background = i === selectedIndex ? 'var(--nav-bg)' : '';\n");
            fprintf(js, "    });\n");
            fprintf(js, "    if (selectedIndex >= 0 && items[selectedIndex]) {\n");
            fprintf(js, "        items[selectedIndex].scrollIntoView({ block: 'nearest' });\n");
            fprintf(js, "    }\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function handleSearch() {\n");
            fprintf(
                js,
                "    const q = document.getElementById('search').value.toLowerCase().trim();\n");
            fprintf(js, "    selectedIndex = -1;\n");
            fprintf(js, "\n");
            fprintf(js, "    if (q.length < 2) {\n");
            fprintf(js, "        searchDropdown.style.display = 'none';\n");
            fprintf(js, "        return;\n");
            fprintf(js, "    }\n");
            fprintf(js, "\n");
            fprintf(js, "    // Score and filter results\n");
            fprintf(js, "    const results = searchIndex\n");
            fprintf(js, "        .map(item => ({\n");
            fprintf(js, "            ...item,\n");
            fprintf(js, "            score: getScore(item, q)\n");
            fprintf(js, "        }))\n");
            fprintf(js, "        .filter(item => item.score > 0)\n");
            fprintf(js, "        .sort((a, b) => b.score - a.score)\n");
            fprintf(js, "        .slice(0, 15);\n");
            fprintf(js, "\n");
            fprintf(js, "    if (results.length === 0) {\n");
            fprintf(js,
                    "        searchDropdown.innerHTML = '<div "
                    "style=\"padding:12px;color:var(--text-muted);\">'\n");
            fprintf(js, "            + 'No results found</div>';\n");
            fprintf(js, "    } else {\n");
            fprintf(js,
                    "        searchDropdown.innerHTML = results.map((item, idx) => "
                    "renderResult(item, q, idx)).join('');\n");
            fprintf(js, "    }\n");
            fprintf(js, "    searchDropdown.style.display = 'block';\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function getScore(item, q) {\n");
            fprintf(js, "    let score = 0;\n");
            fprintf(js, "    const name = item.name.toLowerCase();\n");
            fprintf(js, "    const brief = (item.brief || '').toLowerCase();\n");
            fprintf(js, "\n");
            fprintf(js, "    // Exact name match\n");
            fprintf(js, "    if (name === q) score += 100;\n");
            fprintf(js, "    // Name starts with query\n");
            fprintf(js, "    else if (name.startsWith(q)) score += 50;\n");
            fprintf(js, "    // Name contains query\n");
            fprintf(js, "    else if (name.includes(q)) score += 30;\n");
            fprintf(js, "\n");
            fprintf(js, "    // Brief contains query\n");
            fprintf(js, "    if (brief.includes(q)) score += 10;\n");
            fprintf(js, "\n");
            fprintf(js, "    // Type bonuses\n");
            fprintf(js, "    if (item.type === 'function') score += 5;\n");
            fprintf(js, "    if (item.type === 'struct') score += 4;\n");
            fprintf(js, "    if (item.type === 'enum') score += 3;\n");
            fprintf(js, "\n");
            fprintf(js, "    return score;\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function renderResult(item, q, idx) {\n");
            fprintf(js, "    const typeIcons = {\n");
            fprintf(js, "        'function': '\\u0192',\n");
            fprintf(js, "        'struct': 'S',\n");
            fprintf(js, "        'enum': 'E',\n");
            fprintf(js, "        'variable': 'V',\n");
            fprintf(js, "        'constant': 'C'\n");
            fprintf(js, "    };\n");
            fprintf(js, "    const icon = typeIcons[item.type] || '?';\n");
            fprintf(js, "    const highlightedName = highlightMatch(item.name, q);\n");
            fprintf(js, "    const brief = item.brief ? highlightMatch(item.brief, q) : '';\n");
            fprintf(js, "\n");
            fprintf(js, "    return `<a href=\"${item.url}\" class=\"search-result-item\" `\n");
            fprintf(js,
                    "        + `style=\"display:flex;align-items:flex-start;padding:10px 12px;`\n");
            fprintf(js,
                    "        + `text-decoration:none;color:inherit;border-bottom:1px solid "
                    "var(--border-color);`\n");
            fprintf(js, "        + `cursor:pointer;\">`\n");
            fprintf(js, "        + `<span style=\"width:24px;height:24px;border-radius:4px;`\n");
            fprintf(js, "        + `background:var(--accent-color);color:white;display:flex;`\n");
            fprintf(js, "        + `align-items:center;justify-content:center;font-size:12px;`\n");
            fprintf(
                js,
                "        + `font-weight:bold;margin-right:10px;flex-shrink:0;\">${icon}</span>`\n");
            fprintf(js, "        + `<div style=\"flex:1;min-width:0;\">`\n");
            fprintf(js, "        + `<div style=\"font-weight:500;\">${highlightedName}</div>`\n");
            fprintf(
                js,
                "        + (brief ? `<div style=\"font-size:0.85em;color:var(--text-muted);`\n");
            fprintf(js,
                    "        + `white-space:nowrap;overflow:hidden;text-overflow:ellipsis;\">`\n");
            fprintf(js, "        + `${brief}</div>` : '')\n");
            fprintf(js, "        + `</div>`\n");
            fprintf(js,
                    "        + `<span "
                    "style=\"font-size:0.75em;color:var(--text-muted);margin-left:8px;\">`\n");
            fprintf(js, "        + `${item.type}</span></a>`;\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function highlightMatch(text, q) {\n");
            fprintf(js, "    const idx = text.toLowerCase().indexOf(q);\n");
            fprintf(js, "    if (idx === -1) return escapeHtml(text);\n");
            fprintf(js, "    return escapeHtml(text.substring(0, idx))\n");
            fprintf(js,
                    "        + '<mark style=\"background:var(--accent-color);color:white;padding:0 "
                    "2px;border-radius:2px;\">'\n");
            fprintf(js, "        + escapeHtml(text.substring(idx, idx + q.length)) + '</mark>'\n");
            fprintf(js, "        + escapeHtml(text.substring(idx + q.length));\n");
            fprintf(js, "}\n");
            fprintf(js, "\n");
            fprintf(js, "function escapeHtml(text) {\n");
            fprintf(js, "    const div = document.createElement('div');\n");
            fprintf(js, "    div.textContent = text;\n");
            fprintf(js, "    return div.innerHTML;\n");
            fprintf(js, "}\n");
            fclose(js);
        }
    }

    printf("HTML documentation generated at: %s\n", output_dir);
    return true;
}

bool vj_doc_generate_html_single(VjDocProject* project, const char* output_path) {
    if (!project || !output_path) {
        return false;
    }

    // Create parent directory if needed
    char* dir = vj_heap_strdup(output_path);
    char* last_slash = strrchr(dir, '/');
    if (last_slash) {
        *last_slash = '\0';
        struct stat st;
        if (stat(dir, &st) != 0) {
#ifdef _WIN32
            mkdir(dir);
#else
            mkdir(dir, 0755);
#endif
        }
    }
    vj_heap_free(dir);

    FILE* f = fopen(output_path, "w");
    if (!f) {
        return false;
    }

    // Determine theme
    VjDocTheme theme = VJ_DOC_THEME_DEFAULT;
    if (project->config.theme) {
        if (strcmp(project->config.theme, "dark") == 0) {
            theme = VJ_DOC_THEME_DARK;
        } else if (strcmp(project->config.theme, "minimal") == 0) {
            theme = VJ_DOC_THEME_MINIMAL;
        }
    }

    // Inline CSS
    fprintf(f, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n");
    fprintf(f, "<meta charset=\"UTF-8\">\n");
    fprintf(f, "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1.0\">\n");
    fprintf(f, "<title>%s Documentation</title>\n", project->config.project_name);
    fprintf(f, "<style>\n");
    write_full_css(f, theme);
    fprintf(f, "</style>\n</head>\n<body>\n");
    fprintf(f, "<div class=\"content\" style=\"margin-left: 0; max-width: 100%%;\">\n");
    fprintf(f, "<h1>%s Documentation</h1>\n", project->config.project_name);
    fprintf(f, "<p>Version %s</p>\n", project->config.project_version);

    for (VjDocModule const* mod = project->modules; mod; mod = mod->next) {
        fprintf(f, "<h2>Module: %.*s</h2>\n", (int)mod->name_length, mod->name);

        for (VjDocItem* item = mod->items; item; item = item->next) {
            if (item->doc && item->doc->is_internal && !project->config.include_internal) {
                continue;
            }
            write_item_html(f, project, item);
        }
    }

    fprintf(f, "</div>\n</body>\n</html>\n");
    fclose(f);

    printf("Single-page HTML documentation generated at: %s\n", output_path);
    return true;
}

int vj_doc_render_item_html(VjDocProject* project, VjDocItem* item, char* buffer,
                            size_t buffer_size) {
    if (!project || !item || !buffer) {
        return -1;
    }

    // Use a temporary file
    char temp_path[64] = "/tmp/vjdoc_XXXXXX";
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

    write_item_html(f, project, item);

    fseek(f, 0, SEEK_END);
    long const size = ftell(f);
    fseek(f, 0, SEEK_SET);

    if ((size_t)size >= buffer_size) {
        fclose(f);
        unlink(temp_path);
        return -1;
    }

    size_t const nread = fread(buffer, 1, size, f);
    buffer[nread] = '\0';

    fclose(f);
    unlink(temp_path);

    return (int)nread;
}
