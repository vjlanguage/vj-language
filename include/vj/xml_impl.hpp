#pragma once

#include "vj/xml.hpp"

namespace vj::stdlib {

VjXmlResult vj_xml_parse_impl(const char* xml);
VjXmlResult vj_xml_parse_n_impl(const char* xml, size_t len);
VjXmlNode* vj_xml_element_impl(const char* name);
VjXmlNode* vj_xml_text_impl(const char* content);
VjXmlNode* vj_xml_comment_impl(const char* content);
VjXmlNode* vj_xml_cdata_impl(const char* content);
VjXmlNode* vj_xml_document_impl(void);
bool vj_xml_append_child_impl(VjXmlNode* parent, VjXmlNode* child);
bool vj_xml_insert_before_impl(VjXmlNode* parent, VjXmlNode* child, VjXmlNode* before);
bool vj_xml_remove_impl(VjXmlNode* child);
bool vj_xml_set_attr_impl(VjXmlNode* node, const char* name, const char* value);
const char* vj_xml_get_attr_impl(const VjXmlNode* node, const char* name);
bool vj_xml_has_attr_impl(const VjXmlNode* node, const char* name);
bool vj_xml_remove_attr_impl(VjXmlNode* node, const char* name);
VjXmlNode* vj_xml_root_impl(const VjXmlNode* doc);
VjXmlNode* vj_xml_find_child_impl(const VjXmlNode* node, const char* name);
VjXmlNode** vj_xml_find_children_impl(const VjXmlNode* node, const char* name, size_t* count);
VjXmlNode* vj_xml_find_path_impl(const VjXmlNode* node, const char* path);
char* vj_xml_get_text_impl(const VjXmlNode* node);
size_t vj_xml_child_count_impl(const VjXmlNode* node);
char* vj_xml_stringify_impl(const VjXmlNode* node);
char* vj_xml_stringify_pretty_impl(const VjXmlNode* node, int indent);
void vj_xml_free_impl(VjXmlNode* node);
void vj_xml_result_free_impl(VjXmlResult* result);
VjXmlNode* vj_xml_clone_impl(const VjXmlNode* node);

} // namespace vj::stdlib
