/**
 * @file test_xml.cpp
 * @brief Tests for XML library
 */

#include <cstdio>
#include "doctest/doctest.h"
#include "vj/xml.hpp"
#include "vj/xml_view.hpp"

#include <cstdlib>
#include <cstring>


// ============================================================================
// Node Construction Tests
// ============================================================================

TEST_CASE("test_xml_element") {
    vj::XmlNodeGuard node(vj_xml_element("div"));
    vj::XmlNodeView const view(node.get());
    REQUIRE(node);
    REQUIRE(view.type() == vj::XmlNodeType::element);
    REQUIRE(strcmp(view.name(), "div") == 0);
}

TEST_CASE("test_xml_text") {
    VjXmlNode* node = vj_xml_text("Hello World");
    REQUIRE(node != nullptr);
    REQUIRE(node->type == VJ_XML_TEXT);
    REQUIRE(strcmp(node->content, "Hello World") == 0);
    vj_xml_free(node);
}

TEST_CASE("test_xml_comment") {
    VjXmlNode* node = vj_xml_comment("This is a comment");
    REQUIRE(node != nullptr);
    REQUIRE(node->type == VJ_XML_COMMENT);
    vj_xml_free(node);
}

// ============================================================================
// Attribute Tests
// ============================================================================

TEST_CASE("test_xml_attributes") {
    VjXmlNode* elem = vj_xml_element("div");
    
    vj_xml_set_attr(elem, "id", "main");
    vj_xml_set_attr(elem, "class", "container");
    
    REQUIRE(vj_xml_has_attr(elem, "id"));
    REQUIRE(vj_xml_has_attr(elem, "class"));
    REQUIRE(strcmp(vj_xml_get_attr(elem, "id"), "main") == 0);
    
    vj_xml_remove_attr(elem, "id");
    REQUIRE(!vj_xml_has_attr(elem, "id"));
    
    vj_xml_free(elem);
}

// ============================================================================
// Tree Manipulation Tests
// ============================================================================

TEST_CASE("test_xml_tree") {
    VjXmlNode* doc = vj_xml_document();
    VjXmlNode* root = vj_xml_element("root");
    VjXmlNode* child1 = vj_xml_element("child");
    VjXmlNode* child2 = vj_xml_element("child");
    
    vj_xml_append_child(doc, root);
    vj_xml_append_child(root, child1);
    vj_xml_append_child(root, child2);
    
    REQUIRE(vj_xml_root(doc) == root);
    REQUIRE(vj_xml_child_count(root) == 2);
    
    vj_xml_free(doc);
}

TEST_CASE("test_xml_remove") {
    VjXmlNode* parent = vj_xml_element("parent");
    VjXmlNode* child = vj_xml_element("child");
    
    vj_xml_append_child(parent, child);
    REQUIRE(vj_xml_child_count(parent) == 1);
    
    vj_xml_remove(child);
    REQUIRE(vj_xml_child_count(parent) == 0);
    
    vj_xml_free(parent);
    vj_xml_free(child);
}

// ============================================================================
// Parsing Tests
// ============================================================================

TEST_CASE("test_xml_parse_simple") {
    vj::XmlResultGuard r(vj_xml_parse("<root></root>"));
    REQUIRE(r.error() == nullptr);
    REQUIRE(r);

    vj::XmlNodeView const root = r.view().root();
    REQUIRE(root);
    REQUIRE(strcmp(root.name(), "root") == 0);
}

TEST_CASE("test_xml_parse_self_closing") {
    VjXmlResult r = vj_xml_parse("<br/>");
    REQUIRE(r.error == nullptr);

    VjXmlNode const* root = vj_xml_root(r.document);
    REQUIRE(strcmp(root->name, "br") == 0);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_attributes") {
    VjXmlResult r = vj_xml_parse("<div id=\"main\" class=\"container\"></div>");
    REQUIRE(r.error == nullptr);

    VjXmlNode const* root = vj_xml_root(r.document);
    REQUIRE(strcmp(vj_xml_get_attr(root, "id"), "main") == 0);
    REQUIRE(strcmp(vj_xml_get_attr(root, "class"), "container") == 0);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_text_content") {
    VjXmlResult r = vj_xml_parse("<p>Hello World</p>");
    REQUIRE(r.error == nullptr);

    VjXmlNode const* root = vj_xml_root(r.document);
    char* text = vj_xml_get_text(root);
    REQUIRE(strcmp(text, "Hello World") == 0);
    free(text);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_nested") {
    const char* xml = "<root><parent><child>text</child></parent></root>";
    VjXmlResult r = vj_xml_parse(xml);
    REQUIRE(r.error == nullptr);

    VjXmlNode const* child = vj_xml_find_path(r.document, "root/parent/child");
    REQUIRE(child != nullptr);
    
    char* text = vj_xml_get_text(child);
    REQUIRE(strcmp(text, "text") == 0);
    free(text);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_siblings") {
    const char* xml = "<root><item>1</item><item>2</item><item>3</item></root>";
    VjXmlResult r = vj_xml_parse(xml);
    REQUIRE(r.error == nullptr);

    VjXmlNode const* root = vj_xml_root(r.document);
    REQUIRE(vj_xml_child_count(root) == 3);
    
    size_t count;
    VjXmlNode** items = vj_xml_find_children(root, "item", &count);
    REQUIRE(count == 3);
    free(reinterpret_cast<void*>(items));
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_comment") {
    VjXmlResult r = vj_xml_parse("<root><!-- comment --><child/></root>");
    REQUIRE(r.error == nullptr);
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_cdata") {
    VjXmlResult r = vj_xml_parse("<root><![CDATA[<special>content</special>]]></root>");
    REQUIRE(r.error == nullptr);
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_entities") {
    VjXmlResult r = vj_xml_parse("<root>&lt;test&gt; &amp; &quot;value&quot;</root>");
    REQUIRE(r.error == nullptr);

    VjXmlNode const* root = vj_xml_root(r.document);
    char* text = vj_xml_get_text(root);
    REQUIRE(strstr(text, "<test>") != nullptr);
    REQUIRE(strstr(text, "&") != nullptr);
    free(text);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_parse_error") {
    VjXmlResult r = vj_xml_parse("<root><unclosed>");
    REQUIRE(r.error != nullptr);
    vj_xml_result_free(&r);
}

// ============================================================================
// Serialization Tests
// ============================================================================

TEST_CASE("test_xml_stringify") {
    VjXmlNode* elem = vj_xml_element("div");
    vj_xml_set_attr(elem, "id", "test");
    vj_xml_append_child(elem, vj_xml_text("content"));
    
    char* xml = vj_xml_stringify(elem);
    REQUIRE(strstr(xml, "<div") != nullptr);
    REQUIRE(strstr(xml, "id=\"test\"") != nullptr);
    REQUIRE(strstr(xml, "</div>") != nullptr);
    
    free(xml);
    vj_xml_free(elem);
}

TEST_CASE("test_xml_roundtrip") {
    const char* original = "<root id=\"main\"><item>one</item><item>two</item></root>";
    
    VjXmlResult r = vj_xml_parse(original);
    REQUIRE(r.error == nullptr);
    
    char* serialized = vj_xml_stringify(vj_xml_root(r.document));
    
    VjXmlResult r2 = vj_xml_parse(serialized);
    REQUIRE(r2.error == nullptr);

    VjXmlNode const* root1 = vj_xml_root(r.document);
    VjXmlNode const* root2 = vj_xml_root(r2.document);

    REQUIRE(strcmp(root1->name, root2->name) == 0);
    REQUIRE(vj_xml_child_count(root1) == vj_xml_child_count(root2));
    
    free(serialized);
    vj_xml_result_free(&r);
    vj_xml_result_free(&r2);
}

// ============================================================================
// Query Tests
// ============================================================================

TEST_CASE("test_xml_find_child") {
    const char* xml = "<root><first/><second/><third/></root>";
    VjXmlResult r = vj_xml_parse(xml);

    VjXmlNode const* root = vj_xml_root(r.document);
    VjXmlNode const* second = vj_xml_find_child(root, "second");

    REQUIRE(second != nullptr);
    REQUIRE(strcmp(second->name, "second") == 0);

    VjXmlNode const* missing = vj_xml_find_child(root, "missing");
    REQUIRE(missing == nullptr);
    
    vj_xml_result_free(&r);
}

TEST_CASE("test_xml_find_path") {
    const char* xml = "<a><b><c id=\"target\"></c></b></a>";
    VjXmlResult r = vj_xml_parse(xml);

    VjXmlNode const* c = vj_xml_find_path(r.document, "a/b/c");
    REQUIRE(c != nullptr);
    REQUIRE(strcmp(vj_xml_get_attr(c, "id"), "target") == 0);
    
    vj_xml_result_free(&r);
}

// ============================================================================
// Clone Tests
// ============================================================================

TEST_CASE("test_xml_clone") {
    const char* xml = "<root attr=\"value\"><child>text</child></root>";
    VjXmlResult r = vj_xml_parse(xml);
    
    VjXmlNode* clone = vj_xml_clone(vj_xml_root(r.document));
    REQUIRE(clone != nullptr);
    REQUIRE(clone != vj_xml_root(r.document));
    REQUIRE(strcmp(clone->name, "root") == 0);
    REQUIRE(strcmp(vj_xml_get_attr(clone, "attr"), "value") == 0);
    
    vj_xml_free(clone);
    vj_xml_result_free(&r);
}

// ============================================================================
