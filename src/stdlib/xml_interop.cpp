#include "vj/xml_impl.hpp"

#define VJ_XML_FACADE(ret, name, params, args) \
    ret name params { return vj::stdlib::name##_impl args; }
#define VJ_XML_VOID_FACADE(name, params, args) \
    void name params { vj::stdlib::name##_impl args; }

VJ_XML_FACADE(VjXmlResult, vj_xml_parse, (const char* xml), (xml))
VJ_XML_FACADE(VjXmlResult, vj_xml_parse_n, (const char* xml, size_t len), (xml, len))
VJ_XML_FACADE(VjXmlNode*, vj_xml_element, (const char* name), (name))
VJ_XML_FACADE(VjXmlNode*, vj_xml_text, (const char* content), (content))
VJ_XML_FACADE(VjXmlNode*, vj_xml_comment, (const char* content), (content))
VJ_XML_FACADE(VjXmlNode*, vj_xml_cdata, (const char* content), (content))
VJ_XML_FACADE(VjXmlNode*, vj_xml_document, (void), ())
VJ_XML_FACADE(bool, vj_xml_append_child,
              (VjXmlNode* parent, VjXmlNode* child), (parent, child))
VJ_XML_FACADE(bool, vj_xml_insert_before,
              (VjXmlNode* parent, VjXmlNode* child, VjXmlNode* before),
              (parent, child, before))
VJ_XML_FACADE(bool, vj_xml_remove, (VjXmlNode* child), (child))
VJ_XML_FACADE(bool, vj_xml_set_attr,
              (VjXmlNode* node, const char* name, const char* value), (node, name, value))
VJ_XML_FACADE(const char*, vj_xml_get_attr,
              (const VjXmlNode* node, const char* name), (node, name))
VJ_XML_FACADE(bool, vj_xml_has_attr,
              (const VjXmlNode* node, const char* name), (node, name))
VJ_XML_FACADE(bool, vj_xml_remove_attr,
              (VjXmlNode* node, const char* name), (node, name))
VJ_XML_FACADE(VjXmlNode*, vj_xml_root, (const VjXmlNode* doc), (doc))
VJ_XML_FACADE(VjXmlNode*, vj_xml_find_child,
              (const VjXmlNode* node, const char* name), (node, name))
VJ_XML_FACADE(VjXmlNode**, vj_xml_find_children,
              (const VjXmlNode* node, const char* name, size_t* count), (node, name, count))
VJ_XML_FACADE(VjXmlNode*, vj_xml_find_path,
              (const VjXmlNode* node, const char* path), (node, path))
VJ_XML_FACADE(char*, vj_xml_get_text, (const VjXmlNode* node), (node))
VJ_XML_FACADE(size_t, vj_xml_child_count, (const VjXmlNode* node), (node))
VJ_XML_FACADE(char*, vj_xml_stringify, (const VjXmlNode* node), (node))
VJ_XML_FACADE(char*, vj_xml_stringify_pretty,
              (const VjXmlNode* node, int indent), (node, indent))
VJ_XML_VOID_FACADE(vj_xml_free, (VjXmlNode* node), (node))
VJ_XML_VOID_FACADE(vj_xml_result_free, (VjXmlResult* result), (result))
VJ_XML_FACADE(VjXmlNode*, vj_xml_clone, (const VjXmlNode* node), (node))

#undef VJ_XML_FACADE
#undef VJ_XML_VOID_FACADE
