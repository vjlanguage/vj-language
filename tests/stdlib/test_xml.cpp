/**
 * @file test_xml.cpp
 * @brief Tests for XML library
 */

#include <cstdio>
#include "../test.h"
#include "vj/xml.hpp"
#include "vj/xml_view.hpp"

#include <cstdlib>
#include <cstring>


// ============================================================================
// Node Construction Tests
// ============================================================================

TEST(test_xml_element) {
    vj::XmlNodeGuard node(vj_xml_element("div"));
    vj::XmlNodeView const view(node.get());
    TEST_ASSERT(node, "Should create element");
    TEST_ASSERT(view.type() == vj::XmlNodeType::element, "Should be element type");
    TEST_ASSERT(strcmp(view.name(), "div") == 0, "Name should be 'div'");
}

TEST(test_xml_text) {
    VjXmlNode* node = vj_xml_text("Hello World");
    TEST_ASSERT(node != nullptr, "Should create text node");
    TEST_ASSERT(node->type == VJ_XML_TEXT, "Should be text type");
    TEST_ASSERT(strcmp(node->content, "Hello World") == 0, "Content should match");
    vj_xml_free(node);
}

TEST(test_xml_comment) {
    VjXmlNode* node = vj_xml_comment("This is a comment");
    TEST_ASSERT(node != nullptr, "Should create comment");
    TEST_ASSERT(node->type == VJ_XML_COMMENT, "Should be comment type");
    vj_xml_free(node);
}

// ============================================================================
// Attribute Tests
// ============================================================================

TEST(test_xml_attributes) {
    VjXmlNode* elem = vj_xml_element("div");
    
    vj_xml_set_attr(elem, "id", "main");
    vj_xml_set_attr(elem, "class", "container");
    
    TEST_ASSERT(vj_xml_has_attr(elem, "id"), "Should have 'id' attr");
    TEST_ASSERT(vj_xml_has_attr(elem, "class"), "Should have 'class' attr");
    TEST_ASSERT(strcmp(vj_xml_get_attr(elem, "id"), "main") == 0, "id should be 'main'");
    
    vj_xml_remove_attr(elem, "id");
    TEST_ASSERT(!vj_xml_has_attr(elem, "id"), "Should not have 'id' after removal");
    
    vj_xml_free(elem);
}

// ============================================================================
// Tree Manipulation Tests
// ============================================================================

TEST(test_xml_tree) {
    VjXmlNode* doc = vj_xml_document();
    VjXmlNode* root = vj_xml_element("root");
    VjXmlNode* child1 = vj_xml_element("child");
    VjXmlNode* child2 = vj_xml_element("child");
    
    vj_xml_append_child(doc, root);
    vj_xml_append_child(root, child1);
    vj_xml_append_child(root, child2);
    
    TEST_ASSERT(vj_xml_root(doc) == root, "Root should be 'root' element");
    TEST_ASSERT(vj_xml_child_count(root) == 2, "Should have 2 children");
    
    vj_xml_free(doc);
}

TEST(test_xml_remove) {
    VjXmlNode* parent = vj_xml_element("parent");
    VjXmlNode* child = vj_xml_element("child");
    
    vj_xml_append_child(parent, child);
    TEST_ASSERT(vj_xml_child_count(parent) == 1, "Should have 1 child");
    
    vj_xml_remove(child);
    TEST_ASSERT(vj_xml_child_count(parent) == 0, "Should have 0 children after removal");
    
    vj_xml_free(parent);
    vj_xml_free(child);
}

// ============================================================================
// Parsing Tests
// ============================================================================

TEST(test_xml_parse_simple) {
    vj::XmlResultGuard r(vj_xml_parse("<root></root>"));
    TEST_ASSERT(r.error() == nullptr, "Should not have error");
    TEST_ASSERT(r, "Should have document");

    vj::XmlNodeView const root = r.view().root();
    TEST_ASSERT(root, "Should have root element");
    TEST_ASSERT(strcmp(root.name(), "root") == 0, "Root name should be 'root'");
}

TEST(test_xml_parse_self_closing) {
    VjXmlResult r = vj_xml_parse("<br/>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* root = vj_xml_root(r.document);
    TEST_ASSERT(strcmp(root->name, "br") == 0, "Root should be 'br'");
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_attributes) {
    VjXmlResult r = vj_xml_parse("<div id=\"main\" class=\"container\"></div>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* root = vj_xml_root(r.document);
    TEST_ASSERT(strcmp(vj_xml_get_attr(root, "id"), "main") == 0, "id should be 'main'");
    TEST_ASSERT(strcmp(vj_xml_get_attr(root, "class"), "container") == 0, "class should be 'container'");
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_text_content) {
    VjXmlResult r = vj_xml_parse("<p>Hello World</p>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* root = vj_xml_root(r.document);
    char* text = vj_xml_get_text(root);
    TEST_ASSERT(strcmp(text, "Hello World") == 0, "Text should be 'Hello World'");
    free(text);
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_nested) {
    const char* xml = "<root><parent><child>text</child></parent></root>";
    VjXmlResult r = vj_xml_parse(xml);
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* child = vj_xml_find_path(r.document, "root/parent/child");
    TEST_ASSERT(child != nullptr, "Should find nested child");
    
    char* text = vj_xml_get_text(child);
    TEST_ASSERT(strcmp(text, "text") == 0, "Child text should be 'text'");
    free(text);
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_siblings) {
    const char* xml = "<root><item>1</item><item>2</item><item>3</item></root>";
    VjXmlResult r = vj_xml_parse(xml);
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* root = vj_xml_root(r.document);
    TEST_ASSERT(vj_xml_child_count(root) == 3, "Should have 3 children");
    
    size_t count;
    VjXmlNode** items = vj_xml_find_children(root, "item", &count);
    TEST_ASSERT(count == 3, "Should find 3 items");
    free(reinterpret_cast<void*>(items));
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_comment) {
    VjXmlResult r = vj_xml_parse("<root><!-- comment --><child/></root>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_cdata) {
    VjXmlResult r = vj_xml_parse("<root><![CDATA[<special>content</special>]]></root>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_entities) {
    VjXmlResult r = vj_xml_parse("<root>&lt;test&gt; &amp; &quot;value&quot;</root>");
    TEST_ASSERT(r.error == nullptr, "Should not have error");

    VjXmlNode const* root = vj_xml_root(r.document);
    char* text = vj_xml_get_text(root);
    TEST_ASSERT(strstr(text, "<test>") != nullptr, "Should decode &lt; and &gt;");
    TEST_ASSERT(strstr(text, "&") != nullptr, "Should decode &amp;");
    free(text);
    
    vj_xml_result_free(&r);
}

TEST(test_xml_parse_error) {
    VjXmlResult r = vj_xml_parse("<root><unclosed>");
    TEST_ASSERT(r.error != nullptr, "Should have error");
    vj_xml_result_free(&r);
}

// ============================================================================
// Serialization Tests
// ============================================================================

TEST(test_xml_stringify) {
    VjXmlNode* elem = vj_xml_element("div");
    vj_xml_set_attr(elem, "id", "test");
    vj_xml_append_child(elem, vj_xml_text("content"));
    
    char* xml = vj_xml_stringify(elem);
    TEST_ASSERT(strstr(xml, "<div") != nullptr, "Should have opening tag");
    TEST_ASSERT(strstr(xml, "id=\"test\"") != nullptr, "Should have attribute");
    TEST_ASSERT(strstr(xml, "</div>") != nullptr, "Should have closing tag");
    
    free(xml);
    vj_xml_free(elem);
}

TEST(test_xml_roundtrip) {
    const char* original = "<root id=\"main\"><item>one</item><item>two</item></root>";
    
    VjXmlResult r = vj_xml_parse(original);
    TEST_ASSERT(r.error == nullptr, "Should parse original");
    
    char* serialized = vj_xml_stringify(vj_xml_root(r.document));
    
    VjXmlResult r2 = vj_xml_parse(serialized);
    TEST_ASSERT(r2.error == nullptr, "Should parse serialized");

    VjXmlNode const* root1 = vj_xml_root(r.document);
    VjXmlNode const* root2 = vj_xml_root(r2.document);

    TEST_ASSERT(strcmp(root1->name, root2->name) == 0, "Root names should match");
    TEST_ASSERT(vj_xml_child_count(root1) == vj_xml_child_count(root2), "Child counts should match");
    
    free(serialized);
    vj_xml_result_free(&r);
    vj_xml_result_free(&r2);
}

// ============================================================================
// Query Tests
// ============================================================================

TEST(test_xml_find_child) {
    const char* xml = "<root><first/><second/><third/></root>";
    VjXmlResult r = vj_xml_parse(xml);

    VjXmlNode const* root = vj_xml_root(r.document);
    VjXmlNode const* second = vj_xml_find_child(root, "second");

    TEST_ASSERT(second != nullptr, "Should find 'second'");
    TEST_ASSERT(strcmp(second->name, "second") == 0, "Name should be 'second'");

    VjXmlNode const* missing = vj_xml_find_child(root, "missing");
    TEST_ASSERT(missing == nullptr, "Should not find 'missing'");
    
    vj_xml_result_free(&r);
}

TEST(test_xml_find_path) {
    const char* xml = "<a><b><c id=\"target\"></c></b></a>";
    VjXmlResult r = vj_xml_parse(xml);

    VjXmlNode const* c = vj_xml_find_path(r.document, "a/b/c");
    TEST_ASSERT(c != nullptr, "Should find 'c' by path");
    TEST_ASSERT(strcmp(vj_xml_get_attr(c, "id"), "target") == 0, "Should be the correct 'c'");
    
    vj_xml_result_free(&r);
}

// ============================================================================
// Clone Tests
// ============================================================================

TEST(test_xml_clone) {
    const char* xml = "<root attr=\"value\"><child>text</child></root>";
    VjXmlResult r = vj_xml_parse(xml);
    
    VjXmlNode* clone = vj_xml_clone(vj_xml_root(r.document));
    TEST_ASSERT(clone != nullptr, "Should create clone");
    TEST_ASSERT(clone != vj_xml_root(r.document), "Clone should be different pointer");
    TEST_ASSERT(strcmp(clone->name, "root") == 0, "Clone name should match");
    TEST_ASSERT(strcmp(vj_xml_get_attr(clone, "attr"), "value") == 0, "Clone attr should match");
    
    vj_xml_free(clone);
    vj_xml_result_free(&r);
}

// ============================================================================
// Main
// ============================================================================

static void run_xml_construction_tests(void) {
    printf("\n-- Node Construction Tests --\n");
    TEST_RUN(test_xml_element);
    TEST_RUN(test_xml_text);
    TEST_RUN(test_xml_comment);
    
    printf("\n-- Attribute Tests --\n");
    TEST_RUN(test_xml_attributes);
    
    printf("\n-- Tree Manipulation Tests --\n");
    TEST_RUN(test_xml_tree);
    TEST_RUN(test_xml_remove);
}

static void run_xml_parsing_tests(void) {
    printf("\n-- Parsing Tests --\n");
    TEST_RUN(test_xml_parse_simple);
    TEST_RUN(test_xml_parse_self_closing);
    TEST_RUN(test_xml_parse_attributes);
    TEST_RUN(test_xml_parse_text_content);
}

static void run_xml_advanced_parsing_tests(void) {
    TEST_RUN(test_xml_parse_nested);
    TEST_RUN(test_xml_parse_siblings);
    TEST_RUN(test_xml_parse_comment);
    TEST_RUN(test_xml_parse_cdata);
    TEST_RUN(test_xml_parse_entities);
    TEST_RUN(test_xml_parse_error);
}

static void run_xml_serialization_tests(void) {
    printf("\n-- Serialization Tests --\n");
    TEST_RUN(test_xml_stringify);
    TEST_RUN(test_xml_roundtrip);
}

static void run_xml_query_tests(void) {
    printf("\n-- Query Tests --\n");
    TEST_RUN(test_xml_find_child);
    TEST_RUN(test_xml_find_path);
    
    printf("\n-- Clone Tests --\n");
    TEST_RUN(test_xml_clone);
}

int main(void) {
    TEST_BEGIN();
    run_xml_construction_tests();
    run_xml_parsing_tests();
    run_xml_advanced_parsing_tests();
    run_xml_serialization_tests();
    run_xml_query_tests();
    
    TEST_END();
}
