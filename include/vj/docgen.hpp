/**
 * @file docgen.hpp
 * @brief VJ Language Documentation Generator
 *
 * Generates API documentation from VJ source files with doc comments.
 * Supports HTML, Markdown, and JSON output formats.
 *
 * ## Doc Comment Syntax
 *
 * VJ uses triple-slash for single-line doc comments and block comments for multi-line:
 *
 * ```vj
 * /// Brief description of the function.
 * ///
 * /// Detailed description goes here. Can span multiple lines
 * /// and supports **Markdown** formatting.
 * ///
 * /// @param x The first operand
 * /// @param y The second operand
 * /// @returns The sum of x and y
 * /// @throws ArithmeticError If overflow occurs
 * /// @example
 * ///     let result = add(1, 2);
 * ///     assert(result == 3);
 * /// @see subtract, multiply
 * /// @since 1.0.0
 * /// @deprecated Use addSafe instead
 * func add(x: int, y: int) -> int { ... }
 * ```
 *
 * ## Supported Tags
 *
 * - `@param name description` - Parameter documentation
 * - `@returns description` - Return value documentation
 * - `@throws type description` - Exception documentation
 * - `@example` - Code example (following lines until next tag)
 * - `@see name, name2` - Cross-references
 * - `@since version` - Version introduced
 * - `@deprecated message` - Deprecation notice
 * - `@author name` - Author information
 * - `@note message` - Important note
 * - `@warning message` - Warning message
 * - `@todo message` - TODO item
 * - `@internal` - Internal API (hidden by default)
 * - `@category name` - Categorization for organization
 */

#ifndef VJ_DOCGEN_HPP
#define VJ_DOCGEN_HPP

#include "vj/arena.hpp"
#include "ast.hpp"
#include <stdbool.h>
#include <stddef.h>

// ============================================================================
// Doc Comment Tag Types
// ============================================================================

/**
 * Types of documentation tags
 */
enum VjDocTagType {
    VJ_DOC_TAG_INVALID = -1,   ///< Unknown or invalid tag type
    VJ_DOC_TAG_PARAM,       ///< @param - Parameter description
    VJ_DOC_TAG_RETURNS,     ///< @returns - Return value description
    VJ_DOC_TAG_THROWS,      ///< @throws - Exception documentation
    VJ_DOC_TAG_EXAMPLE,     ///< @example - Code example
    VJ_DOC_TAG_SEE,         ///< @see - Cross-reference
    VJ_DOC_TAG_SINCE,       ///< @since - Version introduced
    VJ_DOC_TAG_DEPRECATED,  ///< @deprecated - Deprecation notice
    VJ_DOC_TAG_AUTHOR,      ///< @author - Author information
    VJ_DOC_TAG_NOTE,        ///< @note - Important note
    VJ_DOC_TAG_WARNING,     ///< @warning - Warning message
    VJ_DOC_TAG_TODO,        ///< @todo - TODO item
    VJ_DOC_TAG_INTERNAL,    ///< @internal - Internal API marker
    VJ_DOC_TAG_CATEGORY,    ///< @category - Category for organization
    VJ_DOC_TAG_VERSION,     ///< @version - Current version
    VJ_DOC_TAG_LICENSE,     ///< @license - License information
    VJ_DOC_TAG_COUNT        ///< Number of tag types
};

/**
 * A single documentation tag
 */
struct VjDocTag {
    VjDocTagType type;          ///< Tag type
    const char* name;           ///< Optional name (e.g., param name)
    size_t name_length;         ///< Length of name
    const char* value;          ///< Tag value/description
    size_t value_length;        ///< Length of value
    struct VjDocTag* next;      ///< Next tag in list
};

/**
 * Parsed documentation comment
 */
struct VjDocComment {
    const char* brief;          ///< Brief description (first paragraph)
    size_t brief_length;        ///< Length of brief
    const char* description;    ///< Full description (after brief)
    size_t description_length;  ///< Length of description
    VjDocTag* tags;             ///< Linked list of tags
    size_t tag_count;           ///< Number of tags
    bool is_internal;           ///< Has @internal tag
    bool is_deprecated;         ///< Has @deprecated tag
    size_t line;                ///< Source line number
    size_t column;              ///< Source column number
};

// ============================================================================
// Documented Item Types
// ============================================================================

/**
 * Type of documented item
 */
enum VjDocItemType {
    VJ_DOC_ITEM_MODULE,         ///< Module documentation
    VJ_DOC_ITEM_FUNCTION,       ///< Function documentation
    VJ_DOC_ITEM_STRUCT,         ///< Struct documentation
    VJ_DOC_ITEM_ENUM,           ///< Enum documentation
    VJ_DOC_ITEM_VARIABLE,       ///< Variable/constant documentation
    VJ_DOC_ITEM_FIELD,          ///< Struct field documentation
    VJ_DOC_ITEM_METHOD,         ///< Method documentation
    VJ_DOC_ITEM_TYPE_ALIAS,     ///< Type alias documentation
    VJ_DOC_ITEM_MACRO           ///< Macro documentation
};

/**
 * Parameter documentation
 */
struct VjDocParam {
    const char* name;           ///< Parameter name
    size_t name_length;         ///< Length of name
    const char* type;           ///< Parameter type (as string)
    size_t type_length;         ///< Length of type
    const char* description;    ///< Description from @param
    size_t description_length;  ///< Length of description
    bool is_optional;           ///< Has default value
    const char* default_value;  ///< Default value (if optional)
    size_t default_length;      ///< Length of default value
};

struct VjDocFunctionData {
    VjDocParam* params;
    size_t param_count;
    const char* return_type;
    size_t return_length;
    bool is_async;
    bool is_variadic;
};

struct VjDocStructData {
    struct VjDocItem* fields;
    size_t field_count;
    struct VjDocItem* methods;
    size_t method_count;
    const char** type_params;
    size_t type_param_count;
};

struct VjDocEnumData {
    const char** variants;
    size_t variant_count;
    const char** variant_docs;
};

struct VjDocVariableData {
    const char* var_type;
    size_t type_length;
    bool is_const;
};

/**
 * A documented item (function, struct, etc.)
 */
struct VjDocItem {
    VjDocItemType type;         ///< Item type
    const char* name;           ///< Item name
    size_t name_length;         ///< Length of name
    const char* qualified_name; ///< Fully qualified name (module.name)
    size_t qualified_length;    ///< Length of qualified name
    const char* signature;      ///< Full signature string
    size_t signature_length;    ///< Length of signature
    VjDocComment* doc;          ///< Parsed documentation
    const char* source_file;    ///< Source file path
    size_t line;                ///< Line number in source
    
    // Type-specific data
    union {
        // Function/method specific
        VjDocFunctionData func;
        
        // Struct specific
        VjDocStructData struct_def;
        
        // Enum specific
        VjDocEnumData enum_def;
        
        // Variable specific
        VjDocVariableData var;
    } data;
    
    struct VjDocItem* next;     ///< Next item in list
};

// ============================================================================
// Documentation Module
// ============================================================================

/**
 * A documented module (file or logical module)
 */
struct VjDocModule {
    const char* name;               ///< Module name
    size_t name_length;             ///< Length of name
    const char* path;               ///< File path
    size_t path_length;             ///< Length of path
    VjDocComment* doc;              ///< Module-level documentation
    VjDocItem* items;               ///< Documented items
    size_t item_count;              ///< Number of items
    const char** categories;        ///< Categories in this module
    size_t category_count;          ///< Number of categories
    struct VjDocModule* next;       ///< Next module in list
};

// ============================================================================
// Documentation Project
// ============================================================================

/**
 * Configuration for documentation generation
 */
struct VjDocConfig {
    const char* project_name;       ///< Project name
    const char* project_version;    ///< Project version
    const char* output_dir;         ///< Output directory
    const char* template_dir;       ///< Custom template directory (NULL for default)
    const char* theme;              ///< Theme name ("default", "dark", "minimal")
    bool include_internal;          ///< Include @internal items
    bool include_private;           ///< Include private items
    bool include_source;            ///< Include source code snippets
    bool generate_search_index;     ///< Generate search.json
    bool generate_toc;              ///< Generate table of contents
    bool syntax_highlight;          ///< Enable syntax highlighting
    const char* logo_path;          ///< Path to logo image
    const char* favicon_path;       ///< Path to favicon
    const char* custom_css;         ///< Path to custom CSS
    const char* custom_js;          ///< Path to custom JavaScript
    const char** extra_links;       ///< Extra navigation links
    size_t extra_link_count;        ///< Number of extra links
};

/**
 * Default configuration
 */
extern const VjDocConfig VJ_DOC_CONFIG_DEFAULT;

/**
 * A complete documentation project
 */
struct VjDocProject {
    Arena* arena;                   ///< Memory arena
    VjDocConfig config;             ///< Configuration
    VjDocModule* modules;           ///< Documented modules
    size_t module_count;            ///< Number of modules
    const char** all_categories;    ///< All categories across modules
    size_t category_count;          ///< Total categories
};

// ============================================================================
// Output Format
// ============================================================================

/**
 * Output format for documentation
 */
enum VjDocFormat {
    VJ_DOC_FORMAT_HTML,         ///< Multi-page HTML
    VJ_DOC_FORMAT_HTML_SINGLE,  ///< Single-page HTML
    VJ_DOC_FORMAT_MARKDOWN,     ///< Markdown files
    VJ_DOC_FORMAT_JSON,         ///< JSON (for tooling)
    VJ_DOC_FORMAT_MAN           ///< Man pages (Unix)
};

// ============================================================================
// Search Index
// ============================================================================

/**
 * Search index entry
 */
struct VjDocSearchEntry {
    const char* name;           ///< Item name
    const char* qualified_name; ///< Fully qualified name
    const char* type;           ///< Item type ("function", "struct", etc.)
    const char* brief;          ///< Brief description
    const char* url;            ///< URL/path to documentation
    const char* category;       ///< Category
    float score_boost;          ///< Search score boost
};

/**
 * Complete search index
 */
struct VjDocSearchIndex {
    VjDocSearchEntry* entries;  ///< Search entries
    size_t entry_count;         ///< Number of entries
    size_t capacity;            ///< Capacity
};

// ============================================================================
// Doc Comment Parser API
// ============================================================================

/**
 * Parse a doc comment from source text.
 *
 * @param arena Memory arena for allocations
 * @param comment The raw comment text (including comment markers)
 * @param length Length of comment
 * @param line Line number in source
 * @param column Column number in source
 * @returns Parsed documentation comment, or NULL on error
 */
VjDocComment* vj_doc_parse_comment(Arena* arena, const char* comment,
                                    size_t length, size_t line, size_t column);

/**
 * Extract doc comment preceding a declaration.
 *
 * @param arena Memory arena for allocations
 * @param source Full source text
 * @param decl_offset Offset of declaration in source
 * @returns Doc comment if found, or NULL
 */
VjDocComment* vj_doc_extract_preceding(Arena* arena, const char* source,
                                        size_t decl_offset);

/**
 * Get tag type name as string.
 *
 * @param type Tag type
 * @returns Human-readable name
 */
const char* vj_doc_tag_type_name(VjDocTagType type);

/**
 * Parse tag type from string.
 *
 * @param name Tag name (without @)
 * @param length Length of name
 * @returns Tag type, or -1 if unknown
 */
VjDocTagType vj_doc_parse_tag_type(const char* name, size_t length);

// ============================================================================
// Documentation Extraction API
// ============================================================================

/**
 * Create a new documentation project.
 *
 * @param arena Memory arena for allocations
 * @param config Configuration (NULL for defaults)
 * @returns New project
 */
VjDocProject* vj_doc_project_create(Arena* arena, const VjDocConfig* config);

/**
 * Add a source file to the project.
 *
 * @param project The project
 * @param file_path Path to VJ source file
 * @param module_name Module name (NULL to derive from path)
 * @returns true on success
 */
bool vj_doc_project_add_file(VjDocProject* project, const char* file_path,
                              const char* module_name);

/**
 * Add a directory of source files.
 *
 * @param project The project
 * @param dir_path Directory path
 * @param recursive Include subdirectories
 * @returns Number of files added
 */
size_t vj_doc_project_add_directory(VjDocProject* project, const char* dir_path,
                                     bool recursive);

/**
 * Extract documentation from an AST program.
 *
 * @param project The project
 * @param program Parsed AST
 * @param file_path Source file path
 * @param source Source text (for comment extraction)
 * @param module_name Module name
 * @returns Created module, or NULL on error
 */
VjDocModule* vj_doc_extract_from_ast(VjDocProject* project, ASTProgram* program,
                                      const char* file_path, const char* source,
                                      const char* module_name);

// ============================================================================
// HTML Generation API
// ============================================================================

/**
 * Generate HTML documentation.
 *
 * @param project The project
 * @param output_dir Output directory
 * @returns true on success
 */
bool vj_doc_generate_html(VjDocProject* project, const char* output_dir);

/**
 * Generate single-page HTML documentation.
 *
 * @param project The project
 * @param output_path Output file path
 * @returns true on success
 */
bool vj_doc_generate_html_single(VjDocProject* project, const char* output_path);

/**
 * Render a single item to HTML.
 *
 * @param project The project
 * @param item The item to render
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @returns Length written, or -1 on error
 */
int vj_doc_render_item_html(VjDocProject* project, VjDocItem* item,
                            char* buffer, size_t buffer_size);

// ============================================================================
// Markdown Generation API
// ============================================================================

/**
 * Generate Markdown documentation.
 *
 * @param project The project
 * @param output_dir Output directory
 * @returns true on success
 */
bool vj_doc_generate_markdown(VjDocProject* project, const char* output_dir);

/**
 * Render a single item to Markdown.
 *
 * @param project The project
 * @param item The item to render
 * @param buffer Output buffer
 * @param buffer_size Buffer size
 * @returns Length written, or -1 on error
 */
int vj_doc_render_item_markdown(VjDocProject* project, VjDocItem* item,
                                 char* buffer, size_t buffer_size);

// ============================================================================
// JSON Generation API
// ============================================================================

/**
 * Generate JSON documentation.
 *
 * @param project The project
 * @param output_path Output file path
 * @returns true on success
 */
bool vj_doc_generate_json(VjDocProject* project, const char* output_path);

// ============================================================================
// Search Index API
// ============================================================================

/**
 * Build search index from project.
 *
 * @param project The project
 * @returns Search index
 */
VjDocSearchIndex* vj_doc_build_search_index(VjDocProject* project);

/**
 * Generate search.json file.
 *
 * @param index The search index
 * @param output_path Output file path
 * @returns true on success
 */
bool vj_doc_write_search_index(VjDocSearchIndex* index, const char* output_path);

/**
 * Search the index.
 *
 * @param index The search index
 * @param query Search query
 * @param results Output array for results
 * @param max_results Maximum results to return
 * @returns Number of results found
 */
size_t vj_doc_search(VjDocSearchIndex* index, const char* query,
                     VjDocSearchEntry** results, size_t max_results);

// ============================================================================
// Theme API
// ============================================================================

/**
 * Built-in themes
 */
enum VjDocTheme {
    VJ_DOC_THEME_DEFAULT,       ///< Light theme with blue accents
    VJ_DOC_THEME_DARK,          ///< Dark theme
    VJ_DOC_THEME_MINIMAL,       ///< Minimal black/white
    VJ_DOC_THEME_CUSTOM         ///< Custom theme from file
};

/**
 * Get CSS for a built-in theme.
 *
 * @param theme Theme to get
 * @returns CSS string (static, do not free)
 */
const char* vj_doc_get_theme_css(VjDocTheme theme);

/**
 * Load custom theme from file.
 *
 * @param arena Memory arena
 * @param path Path to CSS file
 * @returns CSS string, or NULL on error
 */
const char* vj_doc_load_custom_theme(Arena* arena, const char* path);

// ============================================================================
// Utility Functions
// ============================================================================

/**
 * Generate a URL-safe slug from a name.
 *
 * @param arena Memory arena
 * @param name Name to slugify
 * @param length Length of name
 * @returns Slug string
 */
const char* vj_doc_slugify(Arena* arena, const char* name, size_t length);

/**
 * Escape HTML special characters.
 *
 * @param arena Memory arena
 * @param text Text to escape
 * @param length Length of text
 * @returns Escaped string
 */
const char* vj_doc_escape_html(Arena* arena, const char* text, size_t length);

/**
 * Render Markdown to HTML.
 *
 * @param arena Memory arena
 * @param markdown Markdown text
 * @param length Length of markdown
 * @returns HTML string
 */
const char* vj_doc_markdown_to_html(Arena* arena, const char* markdown, size_t length);

/**
 * Format signature for display.
 *
 * @param arena Memory arena
 * @param item Item to format
 * @returns Formatted signature
 */
const char* vj_doc_format_signature(Arena* arena, VjDocItem* item);

/**
 * Print documentation statistics.
 *
 * @param project The project
 */
void vj_doc_print_stats(VjDocProject* project);

#endif // VJ_DOCGEN_HPP
