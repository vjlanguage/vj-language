/**
 * @file xml.h
 * @brief XML parsing and serialization library for VJ Language
 * 
 * Provides a simple XML implementation supporting:
 * - Parsing XML strings to VjXmlNode tree structures
 * - Serializing VjXmlNode back to XML strings
 * - Elements, text nodes, attributes, comments
 * - XPath-like queries for finding elements
 * - Pretty printing with configurable indentation
 */

#ifndef VJ_XML_HPP
#define VJ_XML_HPP

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ============================================================================
// XML Node Types
// ============================================================================

enum VjXmlNodeType {
    VJ_XML_ELEMENT,
    VJ_XML_TEXT,
    VJ_XML_COMMENT,
    VJ_XML_CDATA,
    VJ_XML_DOCUMENT,
};

struct VjXmlNode;
struct VjXmlAttribute;

/**
 * @brief XML attribute
 */
struct VjXmlAttribute {
    char* name;
    char* value;
    struct VjXmlAttribute* next;
};

/**
 * @brief XML node (element, text, comment, etc.)
 */
struct VjXmlNode {
    VjXmlNodeType type;
    char* name;                    // Element tag name or NULL
    char* content;                 // Text content for text/comment/cdata nodes
    VjXmlAttribute* attributes;    // List of attributes (for elements)
    VjXmlNode* children;           // First child
    VjXmlNode* next;               // Next sibling
    VjXmlNode* parent;             // Parent node
};

// ============================================================================
// XML Parser
// ============================================================================

/**
 * @brief Parser result with error handling
 */
struct VjXmlResult {
    VjXmlNode* document;
    char* error;
    size_t error_line;
    size_t error_col;
};

/**
 * @brief Parse an XML string into a VjXmlNode tree
 * 
 * @param xml The XML string to parse
 * @return VjXmlResult with parsed document or error
 */
VjXmlResult vj_xml_parse(const char* xml);

/**
 * @brief Parse an XML string with length
 * 
 * @param xml The XML string to parse
 * @param len Length of the XML string
 * @return VjXmlResult with parsed document or error
 */
VjXmlResult vj_xml_parse_n(const char* xml, size_t len);

// ============================================================================
// XML Node Constructors
// ============================================================================

/**
 * @brief Create an element node
 */
VjXmlNode* vj_xml_element(const char* name);

/**
 * @brief Create a text node
 */
VjXmlNode* vj_xml_text(const char* content);

/**
 * @brief Create a comment node
 */
VjXmlNode* vj_xml_comment(const char* content);

/**
 * @brief Create a CDATA node
 */
VjXmlNode* vj_xml_cdata(const char* content);

/**
 * @brief Create a document node
 */
VjXmlNode* vj_xml_document(void);

// ============================================================================
// XML Node Manipulation
// ============================================================================

/**
 * @brief Append a child node to a parent
 * 
 * @param parent The parent node
 * @param child The child to append
 * @return true if successful
 */
bool vj_xml_append_child(VjXmlNode* parent, VjXmlNode* child);

/**
 * @brief Insert a child node before a reference node
 * 
 * @param parent The parent node
 * @param child The child to insert
 * @param before The reference node to insert before (NULL = append)
 * @return true if successful
 */
bool vj_xml_insert_before(VjXmlNode* parent, VjXmlNode* child, VjXmlNode* before);

/**
 * @brief Remove a child node from its parent
 * 
 * @param child The child to remove
 * @return true if successful
 */
bool vj_xml_remove(VjXmlNode* child);

// ============================================================================
// Attribute Operations
// ============================================================================

/**
 * @brief Set an attribute on an element
 * 
 * @param node The element node
 * @param name The attribute name
 * @param value The attribute value
 * @return true if successful
 */
bool vj_xml_set_attr(VjXmlNode* node, const char* name, const char* value);

/**
 * @brief Get an attribute value from an element
 * 
 * @param node The element node
 * @param name The attribute name
 * @return The attribute value, or NULL if not found
 */
const char* vj_xml_get_attr(const VjXmlNode* node, const char* name);

/**
 * @brief Check if an element has an attribute
 */
bool vj_xml_has_attr(const VjXmlNode* node, const char* name);

/**
 * @brief Remove an attribute from an element
 * 
 * @param node The element node
 * @param name The attribute name
 * @return true if the attribute was found and removed
 */
bool vj_xml_remove_attr(VjXmlNode* node, const char* name);

// ============================================================================
// Node Queries
// ============================================================================

/**
 * @brief Get the root element of a document
 * 
 * @param doc The document node
 * @return The root element, or NULL if none
 */
VjXmlNode* vj_xml_root(const VjXmlNode* doc);

/**
 * @brief Find first child element with a given tag name
 * 
 * @param node The parent node
 * @param name The tag name to find
 * @return The first matching child, or NULL
 */
VjXmlNode* vj_xml_find_child(const VjXmlNode* node, const char* name);

/**
 * @brief Find all children with a given tag name
 * 
 * @param node The parent node
 * @param name The tag name to find
 * @param count Output: number of matching children
 * @return Array of matching nodes (caller must free)
 */
VjXmlNode** vj_xml_find_children(const VjXmlNode* node, const char* name, size_t* count);

/**
 * @brief Find element by simple path (e.g., "root/child/grandchild")
 * 
 * @param node The starting node
 * @param path The path separated by '/'
 * @return The matching element, or NULL
 */
VjXmlNode* vj_xml_find_path(const VjXmlNode* node, const char* path);

/**
 * @brief Get the text content of an element (concatenated child text nodes)
 * 
 * @param node The element node
 * @return Newly allocated string (caller must free), or NULL
 */
char* vj_xml_get_text(const VjXmlNode* node);

/**
 * @brief Count child elements
 */
size_t vj_xml_child_count(const VjXmlNode* node);

// ============================================================================
// XML Serialization
// ============================================================================

/**
 * @brief Serialize an XML node to a string
 * 
 * @param node The XML node to serialize
 * @return Newly allocated string (caller must free)
 */
char* vj_xml_stringify(const VjXmlNode* node);

/**
 * @brief Serialize an XML node to a pretty-printed string
 * 
 * @param node The XML node to serialize
 * @param indent Number of spaces for indentation
 * @return Newly allocated string (caller must free)
 */
char* vj_xml_stringify_pretty(const VjXmlNode* node, int indent);

// ============================================================================
// Memory Management
// ============================================================================

/**
 * @brief Free an XML node and all its children/attributes
 */
void vj_xml_free(VjXmlNode* node);

/**
 * @brief Free an XML parse result
 */
void vj_xml_result_free(VjXmlResult* result);

/**
 * @brief Deep clone an XML node
 */
VjXmlNode* vj_xml_clone(const VjXmlNode* node);

#endif // VJ_XML_H
