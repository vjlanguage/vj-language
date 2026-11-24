/**
 * @file test_docgen.cpp
 * @brief Tests for the VJ documentation generator
 */

#include "doctest/doctest.h"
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

TEST_CASE("docgen_parse_simple_line_comment") {
    setup();

    const char* source = "/// This is a simple doc comment.\n";
    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);
    REQUIRE(doc->brief != nullptr);
    REQUIRE(doc->brief_length > 0);

    teardown();
}

TEST_CASE("docgen_parse_multiline_comment") {
    setup();

    const char* source = 
        "/// First line of comment.\n"
        "/// Second line of comment.\n"
        "///\n"
        "/// Third line after blank.\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);
    REQUIRE(doc->brief != nullptr);
    REQUIRE(strstr(doc->brief, "First line") != nullptr);

    teardown();
}

TEST_CASE("docgen_parse_param_tag") {
    setup();

    const char* source = 
        "/// Function description.\n"
        "/// @param x The x coordinate\n"
        "/// @param y The y coordinate\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);
    REQUIRE(doc->tag_count >= 2);

    // Find param tags (tags is a linked list)
    int param_count = 0;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_PARAM) {
            param_count++;
        }
        tag = tag->next;
    }
    REQUIRE(param_count == 2);

    teardown();
}

TEST_CASE("docgen_parse_returns_tag") {
    setup();

    const char* source = 
        "/// Calculate the sum.\n"
        "/// @returns The sum of all arguments\n";

    VjDocComment* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);

    // Find returns tag
    const char* returns_val = find_tag_value(doc, VJ_DOC_TAG_RETURNS);
    REQUIRE(returns_val != nullptr);

    teardown();
}

TEST_CASE("docgen_parse_example_tag") {
    setup();

    const char* source = 
        "/// Add two numbers.\n"
        "/// @example\n"
        "/// let result = add(2, 3)\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);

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
    REQUIRE(found_example);

    teardown();
}

TEST_CASE("docgen_parse_since_tag") {
    setup();

    const char* source = 
        "/// Feature added in version 1.0.\n"
        "/// @since 1.0.0\n";

    VjDocComment* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);

    const char* since_val = find_tag_value(doc, VJ_DOC_TAG_SINCE);
    REQUIRE(since_val != nullptr);
    REQUIRE(strstr(since_val, "1.0.0") != nullptr);

    teardown();
}

TEST_CASE("docgen_parse_deprecated_tag") {
    setup();

    const char* source = 
        "/// Old function.\n"
        "/// @deprecated Use newFunction instead\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);
    REQUIRE(doc->is_deprecated);

    teardown();
}

TEST_CASE("docgen_parse_internal_tag") {
    setup();

    const char* source = 
        "/// Internal helper function.\n"
        "/// @internal\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);
    REQUIRE(doc->is_internal);

    teardown();
}

TEST_CASE("docgen_parse_throws_tag") {
    setup();

    const char* source = 
        "/// Dangerous operation.\n"
        "/// @throws ValueError if input is invalid\n"
        "/// @throws IOError if file cannot be read\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);

    int throws_count = 0;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_THROWS) {
            throws_count++;
        }
        tag = tag->next;
    }
    REQUIRE(throws_count == 2);

    teardown();
}

TEST_CASE("docgen_parse_note_warning_tags") {
    setup();

    const char* source = 
        "/// Important function.\n"
        "/// @note This is thread-safe\n"
        "/// @warning This modifies global state\n";

    VjDocComment const* doc = vj_doc_parse_comment(test_arena, source, strlen(source), 1, 1);

    REQUIRE(doc != nullptr);

    bool found_note = false;
    bool found_warning = false;
    VjDocTag const* tag = doc->tags;
    while (tag) {
        if (tag->type == VJ_DOC_TAG_NOTE) found_note = true;
        if (tag->type == VJ_DOC_TAG_WARNING) found_warning = true;
        tag = tag->next;
    }
    REQUIRE(found_note);
    REQUIRE(found_warning);

    teardown();
}

// ============================================================================
// Tag Type Name Tests
// ============================================================================

TEST_CASE("docgen_tag_type_names") {
    REQUIRE(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_PARAM), "param") == 0);
    REQUIRE(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_RETURNS), "returns") == 0);
    REQUIRE(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_THROWS), "throws") == 0);
    REQUIRE(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_EXAMPLE), "example") == 0);
    REQUIRE(strcmp(vj_doc_tag_type_name(VJ_DOC_TAG_DEPRECATED), "deprecated") == 0);
}

TEST_CASE("docgen_parse_tag_type") {
    REQUIRE(vj_doc_parse_tag_type("param", 5) == VJ_DOC_TAG_PARAM);
    REQUIRE(vj_doc_parse_tag_type("returns", 7) == VJ_DOC_TAG_RETURNS);
    REQUIRE(vj_doc_parse_tag_type("return", 6) == VJ_DOC_TAG_RETURNS);
    REQUIRE(vj_doc_parse_tag_type("throws", 6) == VJ_DOC_TAG_THROWS);
    REQUIRE(vj_doc_parse_tag_type("unknown", 7) == VJ_DOC_TAG_INVALID);
}

// ============================================================================
// Project Creation Tests
// ============================================================================

TEST_CASE("docgen_project_create") {
    setup();

    VjDocProject const* project = vj_doc_project_create(test_arena, nullptr);

    REQUIRE(project != nullptr);
    REQUIRE(project->arena == test_arena);
    REQUIRE(project->modules == nullptr);
    REQUIRE(project->module_count == 0);

    teardown();
}

TEST_CASE("docgen_project_create_with_config") {
    setup();

    VjDocConfig config = VJ_DOC_CONFIG_DEFAULT;
    config.project_name = "TestProject";
    config.project_version = "1.0.0";
    config.include_internal = true;

    VjDocProject const* project = vj_doc_project_create(test_arena, &config);

    REQUIRE(project != nullptr);
    REQUIRE(strcmp(project->config.project_name, "TestProject") == 0);
    REQUIRE(strcmp(project->config.project_version, "1.0.0") == 0);
    REQUIRE(project->config.include_internal == true);

    teardown();
}

// ============================================================================
// Utility Function Tests
// ============================================================================

TEST_CASE("docgen_slugify") {
    setup();

    const char* slug1 = vj_doc_slugify(test_arena, "Hello World", 11);
    REQUIRE(slug1 != nullptr);
    REQUIRE(strcmp(slug1, "hello-world") == 0);

    const char* slug2 = vj_doc_slugify(test_arena, "MyFunction", 10);
    REQUIRE(slug2 != nullptr);
    REQUIRE(strcmp(slug2, "myfunction") == 0);

    teardown();
}

TEST_CASE("docgen_escape_html") {
    setup();

    const char* escaped1 = vj_doc_escape_html(test_arena, "<div>", 5);
    REQUIRE(escaped1 != nullptr);
    REQUIRE(strcmp(escaped1, "&lt;div&gt;") == 0);

    const char* escaped2 = vj_doc_escape_html(test_arena, "a & b", 5);
    REQUIRE(escaped2 != nullptr);
    REQUIRE(strcmp(escaped2, "a &amp; b") == 0);

    teardown();
}

TEST_CASE("docgen_markdown_to_html") {
    setup();

    const char* html1 = vj_doc_markdown_to_html(test_arena, "**bold**", 8);
    REQUIRE(html1 != nullptr);
    REQUIRE(strstr(html1, "<strong>bold</strong>") != nullptr);

    const char* html2 = vj_doc_markdown_to_html(test_arena, "`code`", 6);
    REQUIRE(html2 != nullptr);
    REQUIRE(strstr(html2, "<code>code</code>") != nullptr);

    teardown();
}

// ============================================================================
// Search Index Tests
// ============================================================================

TEST_CASE("docgen_search_index_create") {
    setup();

    VjDocProject* project = vj_doc_project_create(test_arena, nullptr);
    REQUIRE(project != nullptr);

    VjDocSearchIndex const* index = vj_doc_build_search_index(project);
    REQUIRE(index != nullptr);
    // Empty project should have empty index
    REQUIRE(index->entry_count == 0);

    teardown();
}

// ============================================================================
// Theme Tests
// ============================================================================

TEST_CASE("docgen_get_theme_css") {
    const char* default_css = vj_doc_get_theme_css(VJ_DOC_THEME_DEFAULT);
    REQUIRE(default_css != nullptr);
    REQUIRE(strlen(default_css) > 0);

    const char* dark_css = vj_doc_get_theme_css(VJ_DOC_THEME_DARK);
    REQUIRE(dark_css != nullptr);

    const char* minimal_css = vj_doc_get_theme_css(VJ_DOC_THEME_MINIMAL);
    REQUIRE(minimal_css != nullptr);
}
