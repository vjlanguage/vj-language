/**
 * @file test_docgen.cpp
 * @brief Tests for the VJ documentation generator
 */

#include "test.h"
#include "vj/docgen.hpp"
#include "vj/arena.hpp"

#include <cstring>

// ============================================================================
// Test Utilities
// ============================================================================

static Arena* test_arena = nullptr;

static void setup(void) {
    test_arena = arena_create(static_cast<size_t>(64) * 1024);  // 64KB
}

static void teardown(void) {
    if (test_arena) {
        arena_destroy(test_arena);
        test_arena = nullptr;
    }
}

// Helper to find tag value by type (tags is a linked list)
static const char* find_tag_value(VjDocComment* doc, VjDocTagType type) {
    if (!doc || !doc->tags) return nullptr;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == type) {
            return tag->value;
        }
        tag = tag->next;
    }
    return nullptr;
}

// ============================================================================
// Doc Comment Parsing Tests
// ============================================================================

static void test_parse_simple_line_comment(void) {
    setup();
    
    const char* source = "/// This is a simple doc comment.\n";
    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    TEST_ASSERT(doc->brief != nullptr, "brief should not be nullptr");
    TEST_ASSERT(doc->brief_length > 0, "brief_length should be > 0");
    
    teardown();
}

static void test_parse_multiline_comment(void) {
    setup();
    
    const char* source = 
        "/// First line of comment.\n"
        "/// Second line of comment.\n"
        "///\n"
        "/// Third line after blank.\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    TEST_ASSERT(doc->brief != nullptr, "brief should not be nullptr");
    TEST_ASSERT(strstr(doc->brief, "First line") != nullptr, "brief should contain 'First line'");
    
    teardown();
}

static void test_parse_param_tag(void) {
    setup();
    
    const char* source = 
        "/// Function description.\n"
        "/// @param x The x coordinate\n"
        "/// @param y The y coordinate\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    TEST_ASSERT(doc->tag_count >= 2, "should have at least 2 tags");
    
    // Find param tags (tags is a linked list)
    int param_count = 0;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_PARAM) {
            param_count++;
        }
        tag = tag->next;
    }
    TEST_ASSERT(param_count == 2, "should have 2 param tags");
    
    teardown();
}

static void test_parse_returns_tag(void) {
    setup();
    
    const char* source = 
        "/// Calculate the sum.\n"
        "/// @returns The sum of all arguments\n";
    
    VjDocComment* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);
    
    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    
    // Find returns tag
    const char* returns_val = find_tag_value(doc, VJ_DOC_TAG_RETURNS);
    TEST_ASSERT(returns_val != nullptr, "should find @returns tag");
    
    teardown();
}

static void test_parse_example_tag(void) {
    setup();
    
    const char* source = 
        "/// Add two numbers.\n"
        "/// @example\n"
        "/// let result = add(2, 3)\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    
    // Find example tag (tags is a linked list)
    bool found_example = false;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_EXAMPLE) {
            found_example = true;
            break;
        }
        tag = tag->next;
    }
    TEST_ASSERT(found_example, "should find @example tag");
    
    teardown();
}

static void test_parse_since_tag(void) {
    setup();
    
    const char* source = 
        "/// Feature added in version 1.0.\n"
        "/// @since 1.0.0\n";
    
    VjDocComment* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);
    
    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    
    const char* since_val = find_tag_value(doc, VJ_DOC_TAG_SINCE);
    TEST_ASSERT(since_val != nullptr, "should find @since tag");
    TEST_ASSERT(strstr(since_val, "1.0.0") != nullptr, "since value should contain version");
    
    teardown();
}

static void test_parse_deprecated_tag(void) {
    setup();
    
    const char* source = 
        "/// Old function.\n"
        "/// @deprecated Use newFunction instead\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    TEST_ASSERT(doc->is_deprecated, "should be marked deprecated");
    
    teardown();
}

static void test_parse_internal_tag(void) {
    setup();
    
    const char* source = 
        "/// Internal helper function.\n"
        "/// @internal\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    TEST_ASSERT(doc->is_internal, "should be marked internal");
    
    teardown();
}

static void test_parse_throws_tag(void) {
    setup();
    
    const char* source = 
        "/// Dangerous operation.\n"
        "/// @throws ValueError if input is invalid\n"
        "/// @throws IOError if file cannot be read\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    
    int throws_count = 0;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_THROWS) {
            throws_count++;
        }
        tag = tag->next;
    }
    TEST_ASSERT(throws_count == 2, "should have 2 @throws tags");
    
    teardown();
}

static void test_parse_note_warning_tags(void) {
    setup();
    
    const char* source = 
        "/// Important function.\n"
        "/// @note This is thread-safe\n"
        "/// @warning This modifies global state\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    TEST_ASSERT(doc != nullptr, "doc should not be nullptr");
    
    bool found_note = false;
    bool found_warning = false;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_NOTE) found_note = true;
        if (tag->type == VJ_DOC_TAG_WARNING) found_warning = true;
        tag = tag->next;
    }
    TEST_ASSERT(found_note, "should find @note tag");
    TEST_ASSERT(found_warning, "should find @warning tag");
    
    teardown();
}

// ============================================================================
// Tag Type Name Tests
// ============================================================================

static void test_tag_type_names(void) {
    TEST_ASSERT(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_PARAM), "param") == 0, "param name");
    TEST_ASSERT(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_RETURNS), "returns") == 0, "returns name");
    TEST_ASSERT(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_THROWS), "throws") == 0, "throws name");
    TEST_ASSERT(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_EXAMPLE), "example") == 0, "example name");
    TEST_ASSERT(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_DEPRECATED), "deprecated") == 0, "deprecated name");
}

static void test_parse_tag_type(void) {
    TEST_ASSERT(vj_doc_parse_tag_type("param", 5) == VJ_DOC_TAG_PARAM, "parse param");
    TEST_ASSERT(vj_doc_parse_tag_type("returns", 7) == VJ_DOC_TAG_RETURNS, "parse returns");
    TEST_ASSERT(vj_doc_parse_tag_type("return", 6) == VJ_DOC_TAG_RETURNS, "parse return alias");
    TEST_ASSERT(vj_doc_parse_tag_type("throws", 6) == VJ_DOC_TAG_THROWS, "parse throws");
    TEST_ASSERT(vj_doc_parse_tag_type("unknown", 7) == VJ_DOC_TAG_INVALID, "unknown returns invalid");
}

// ============================================================================
// Project Creation Tests
// ============================================================================

static void test_project_create(void) {
    setup();

    VjDocProject const* project = vj_doc_project_create(test_arena, nullptr);

    TEST_ASSERT(project != nullptr, "project should not be nullptr");
    TEST_ASSERT(project->arena == test_arena, "arena should be set");
    TEST_ASSERT(project->modules == nullptr, "modules should start nullptr");
    TEST_ASSERT(project->module_count == 0, "module_count should start 0");
    
    teardown();
}

static void test_project_create_with_config(void) {
    setup();
    
    VjDocConfig config = VJ_DOC_CONFIG_DEFAULT;
    config.project_name = "TestProject";
    config.project_version = "1.0.0";
    config.include_internal = true;

    VjDocProject const* project = vj_doc_project_create(test_arena, &config);

    TEST_ASSERT(project != nullptr, "project should not be nullptr");
    TEST_ASSERT(strcmp(project->config.project_name, "TestProject") == 0, "project name");
    TEST_ASSERT(strcmp(project->config.project_version, "1.0.0") == 0, "project version");
    TEST_ASSERT(project->config.include_internal == true, "include_internal");
    
    teardown();
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static void test_slugify(void) {
    setup();
    
    const char* slug1 = vj_doc_slugify(test_arena, "Hello World", 11);
    TEST_ASSERT(slug1 != nullptr, "slug1 should not be nullptr");
    TEST_ASSERT(strcmp(slug1, "hello-world") == 0, "slug1 content");
    
    const char* slug2 = vj_doc_slugify(test_arena, "MyFunction", 10);
    TEST_ASSERT(slug2 != nullptr, "slug2 should not be nullptr");
    TEST_ASSERT(strcmp(slug2, "myfunction") == 0, "slug2 content");
    
    teardown();
}

static void test_escape_html(void) {
    setup();
    
    const char* escaped1 = vj_doc_escape_html(test_arena, "<div>", 5);
    TEST_ASSERT(escaped1 != nullptr, "escaped1 should not be nullptr");
    TEST_ASSERT(strcmp(escaped1, "&lt;div&gt;") == 0, "escaped1 content");
    
    const char* escaped2 = vj_doc_escape_html(test_arena, "a & b", 5);
    TEST_ASSERT(escaped2 != nullptr, "escaped2 should not be nullptr");
    TEST_ASSERT(strcmp(escaped2, "a &amp; b") == 0, "escaped2 content");
    
    teardown();
}

static void test_markdown_to_html(void) {
    setup();
    
    const char* html1 = vj_doc_markdown_to_html(test_arena, "**bold**", 8);
    TEST_ASSERT(html1 != nullptr, "html1 should not be nullptr");
    TEST_ASSERT(strstr(html1, "<strong>bold</strong>") != nullptr, "bold conversion");
    
    const char* html2 = vj_doc_markdown_to_html(test_arena, "`code`", 6);
    TEST_ASSERT(html2 != nullptr, "html2 should not be nullptr");
    TEST_ASSERT(strstr(html2, "<code>code</code>") != nullptr, "code conversion");
    
    teardown();
}

// ============================================================================
// Search Index Tests
// ============================================================================

static void test_search_index_create(void) {
    setup();
    
    VjDocProject* project = vj_doc_project_create(test_arena, nullptr);
    TEST_ASSERT(project != nullptr, "project should not be nullptr");

    VjDocSearchIndex const* index = vj_doc_build_search_index(project);
    TEST_ASSERT(index != nullptr, "index should not be nullptr");
    // Empty project should have empty index
    TEST_ASSERT(index->entry_count == 0, "empty project should have 0 entries");
    
    teardown();
}

// ============================================================================
// Theme Tests
// ============================================================================

static void test_get_theme_css(void) {
    const char* default_css = vj_doc_get_theme_css(VJ_DOC_THEME_DEFAULT);
    TEST_ASSERT(default_css != nullptr, "default CSS should not be nullptr");
    TEST_ASSERT(strlen(default_css) > 0, "default CSS should not be empty");
    
    const char* dark_css = vj_doc_get_theme_css(VJ_DOC_THEME_DARK);
    TEST_ASSERT(dark_css != nullptr, "dark CSS should not be nullptr");
    
    const char* minimal_css = vj_doc_get_theme_css(VJ_DOC_THEME_MINIMAL);
    TEST_ASSERT(minimal_css != nullptr, "minimal CSS should not be nullptr");
}

// ============================================================================
// Main
// ============================================================================

static void run_docgen_comment_tests(void) {
    TEST_RUN(test_parse_simple_line_comment);
    TEST_RUN(test_parse_multiline_comment);
    TEST_RUN(test_parse_param_tag);
    TEST_RUN(test_parse_returns_tag);
    TEST_RUN(test_parse_example_tag);
}

static void run_docgen_comment_detail_tests(void) {
    TEST_RUN(test_parse_since_tag);
    TEST_RUN(test_parse_deprecated_tag);
    TEST_RUN(test_parse_internal_tag);
    TEST_RUN(test_parse_throws_tag);
    TEST_RUN(test_parse_note_warning_tags);
}

static void run_docgen_project_tests(void) {
    TEST_RUN(test_tag_type_names);
    TEST_RUN(test_parse_tag_type);
    TEST_RUN(test_project_create);
    TEST_RUN(test_project_create_with_config);
}

static void run_docgen_output_tests(void) {
    TEST_RUN(test_slugify);
    TEST_RUN(test_escape_html);
    TEST_RUN(test_markdown_to_html);
    TEST_RUN(test_search_index_create);
    TEST_RUN(test_get_theme_css);
}

int main(void) {
    TEST_BEGIN();

    run_docgen_comment_tests();
    run_docgen_comment_detail_tests();
    run_docgen_project_tests();
    run_docgen_output_tests();
    
    TEST_END();
}
