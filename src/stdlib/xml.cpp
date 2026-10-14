/**
 * @file xml.cpp
 * @brief XML parsing and serialization implementation
 */

#include "../utils/vj_alloc.hpp"
#include "vj/xml.hpp"

#include <cstdlib>

#include <cstring>
#include <cstdio>
#include <cctype>

#include "vj/xml_impl.hpp"

#define vj_xml_parse vj_xml_parse_impl
#define vj_xml_parse_n vj_xml_parse_n_impl
#define vj_xml_element vj_xml_element_impl
#define vj_xml_text vj_xml_text_impl
#define vj_xml_comment vj_xml_comment_impl
#define vj_xml_cdata vj_xml_cdata_impl
#define vj_xml_document vj_xml_document_impl
#define vj_xml_append_child vj_xml_append_child_impl
#define vj_xml_insert_before vj_xml_insert_before_impl
#define vj_xml_remove vj_xml_remove_impl
#define vj_xml_set_attr vj_xml_set_attr_impl
#define vj_xml_get_attr vj_xml_get_attr_impl
#define vj_xml_has_attr vj_xml_has_attr_impl
#define vj_xml_remove_attr vj_xml_remove_attr_impl
#define vj_xml_root vj_xml_root_impl
#define vj_xml_find_child vj_xml_find_child_impl
#define vj_xml_find_children vj_xml_find_children_impl
#define vj_xml_find_path vj_xml_find_path_impl
#define vj_xml_get_text vj_xml_get_text_impl
#define vj_xml_child_count vj_xml_child_count_impl
#define vj_xml_stringify vj_xml_stringify_impl
#define vj_xml_stringify_pretty vj_xml_stringify_pretty_impl
#define vj_xml_free vj_xml_free_impl
#define vj_xml_result_free vj_xml_result_free_impl
#define vj_xml_clone vj_xml_clone_impl

namespace vj::stdlib {


// ============================================================================
// String Builder
// ============================================================================

struct StringBuilder {
    char* data;
    size_t len;
    size_t capacity;
};

static StringBuilder* sb_new(void) {
    StringBuilder* sb = static_cast<StringBuilder*>(vj_heap_alloc(sizeof(StringBuilder)));
    if (!sb) return nullptr;
    sb->capacity = 64;
    sb->data = static_cast<decltype(sb->data)>(vj_heap_alloc(sb->capacity));
    if (!sb->data) {
        vj_heap_free(sb);
        return nullptr;
    }
    sb->len = 0;
    sb->data[0] = '\0';
    return sb;
}

static void sb_free(StringBuilder* sb) {
    if (sb) {
        vj_heap_free(sb->data);
        vj_heap_free(sb);
    }
}

static char* sb_take(StringBuilder* sb) {
    char* data = sb->data;
    vj_heap_free(sb);
    return data;
}

static bool sb_grow(StringBuilder* sb, size_t needed) {
    if (sb->len + needed < sb->capacity) return true;
    size_t new_cap = sb->capacity * 2;
    while (new_cap < sb->len + needed + 1) {
        new_cap *= 2;
    }
    char* new_data = static_cast<char*>(vj_heap_realloc(sb->data, new_cap));
    if (!new_data) return false;
    sb->data = new_data;
    sb->capacity = new_cap;
    return true;
}

static bool sb_append(StringBuilder* sb, const char* str) {
    size_t const len = strlen(str);
    if (!sb_grow(sb, len)) return false;
    memcpy(sb->data + sb->len, str, len + 1);
    sb->len += len;
    return true;
}

static bool sb_append_char(StringBuilder* sb, char c) {
    if (!sb_grow(sb, 1)) return false;
    sb->data[sb->len++] = c;
    sb->data[sb->len] = '\0';
    return true;
}

// ============================================================================
// Node Constructors
// ============================================================================

static VjXmlNode* node_new(VjXmlNodeType type) {
    VjXmlNode* node = static_cast<VjXmlNode*>(vj_heap_calloc(1, sizeof(VjXmlNode)));
    if (node) {
        node->type = type;
    }
    return node;
}

VjXmlNode* vj_xml_element(const char* name) {
    if (!name) return nullptr;
    VjXmlNode* node = node_new(VJ_XML_ELEMENT);
    if (node) {
        node->name = vj_heap_strdup(name);
        if (!node->name) {
            vj_heap_free(node);
            return nullptr;
        }
    }
    return node;
}

VjXmlNode* vj_xml_text(const char* content) {
    if (!content) return nullptr;
    VjXmlNode* node = node_new(VJ_XML_TEXT);
    if (node) {
        node->content = vj_heap_strdup(content);
        if (!node->content) {
            vj_heap_free(node);
            return nullptr;
        }
    }
    return node;
}

VjXmlNode* vj_xml_comment(const char* content) {
    if (!content) return nullptr;
    VjXmlNode* node = node_new(VJ_XML_COMMENT);
    if (node) {
        node->content = vj_heap_strdup(content);
        if (!node->content) {
            vj_heap_free(node);
            return nullptr;
        }
    }
    return node;
}

VjXmlNode* vj_xml_cdata(const char* content) {
    if (!content) return nullptr;
    VjXmlNode* node = node_new(VJ_XML_CDATA);
    if (node) {
        node->content = vj_heap_strdup(content);
        if (!node->content) {
            vj_heap_free(node);
            return nullptr;
        }
    }
    return node;
}

VjXmlNode* vj_xml_document(void) {
    return node_new(VJ_XML_DOCUMENT);
}

// ============================================================================
// Memory Management
// ============================================================================

static void free_attributes(VjXmlAttribute* attr) {
    while (attr) {
        VjXmlAttribute* next = attr->next;
        vj_heap_free(attr->name);
        vj_heap_free(attr->value);
        vj_heap_free(attr);
        attr = next;
    }
}

void vj_xml_free(VjXmlNode* node) {
    if (!node) return;
    
    // Free children first
    VjXmlNode* child = node->children;
    while (child) {
        VjXmlNode* next = child->next;
        vj_xml_free(child);
        child = next;
    }
    
    // Free attributes
    free_attributes(node->attributes);
    
    // Free name and content
    vj_heap_free(node->name);
    vj_heap_free(node->content);
    vj_heap_free(node);
}

void vj_xml_result_free(VjXmlResult* result) {
    if (!result) return;
    vj_xml_free(result->document);
    vj_heap_free(result->error);
    result->document = nullptr;
    result->error = nullptr;
}

// ============================================================================
// Node Manipulation
// ============================================================================

bool vj_xml_append_child(VjXmlNode* parent, VjXmlNode* child) {
    if (!parent || !child) return false;
    
    child->parent = parent;
    child->next = nullptr;
    
    if (!parent->children) {
        parent->children = child;
    } else {
        VjXmlNode* last = parent->children;
        while (last->next) {
            last = last->next;
        }
        last->next = child;
    }
    
    return true;
}

bool vj_xml_insert_before(VjXmlNode* parent, VjXmlNode* child, VjXmlNode* before) {
    if (!parent || !child) return false;
    
    if (!before) {
        return vj_xml_append_child(parent, child);
    }
    
    child->parent = parent;
    
    if (parent->children == before) {
        child->next = before;
        parent->children = child;
    } else {
        VjXmlNode* prev = parent->children;
        while (prev && prev->next != before) {
            prev = prev->next;
        }
        if (!prev) return false;
        
        child->next = before;
        prev->next = child;
    }
    
    return true;
}

bool vj_xml_remove(VjXmlNode* child) {
    if (!child || !child->parent) return false;
    
    VjXmlNode* parent = child->parent;
    
    if (parent->children == child) {
        parent->children = child->next;
    } else {
        VjXmlNode* prev = parent->children;
        while (prev && prev->next != child) {
            prev = prev->next;
        }
        if (!prev) return false;
        prev->next = child->next;
    }
    
    child->parent = nullptr;
    child->next = nullptr;
    return true;
}

// ============================================================================
// Attribute Operations
// ============================================================================

bool vj_xml_set_attr(VjXmlNode* node, const char* name, const char* value) {
    if (!node || node->type != VJ_XML_ELEMENT || !name || !value) return false;
    
    // Check for existing attribute
    VjXmlAttribute* attr = node->attributes;
    while (attr) {
        if (strcmp(attr->name, name) == 0) {
            vj_heap_free(attr->value);
            attr->value = vj_heap_strdup(value);
            return attr->value != nullptr;
        }
        attr = attr->next;
    }
    
    // Create new attribute
    VjXmlAttribute* new_attr = static_cast<VjXmlAttribute*>(vj_heap_alloc(sizeof(VjXmlAttribute)));
    if (!new_attr) return false;
    
    new_attr->name = vj_heap_strdup(name);
    new_attr->value = vj_heap_strdup(value);
    
    if (!new_attr->name || !new_attr->value) {
        vj_heap_free(new_attr->name);
        vj_heap_free(new_attr->value);
        vj_heap_free(new_attr);
        return false;
    }
    
    new_attr->next = node->attributes;
    node->attributes = new_attr;
    return true;
}

const char* vj_xml_get_attr(const VjXmlNode* node, const char* name) {
    if (!node || node->type != VJ_XML_ELEMENT || !name) return nullptr;

    VjXmlAttribute const* attr = node->attributes;
    while (attr) {
        if (strcmp(attr->name, name) == 0) {
            return attr->value;
        }
        attr = attr->next;
    }
    
    return nullptr;
}

bool vj_xml_has_attr(const VjXmlNode* node, const char* name) {
    return vj_xml_get_attr(node, name) != nullptr;
}

bool vj_xml_remove_attr(VjXmlNode* node, const char* name) {
    if (!node || node->type != VJ_XML_ELEMENT || !name) return false;
    
    VjXmlAttribute** pp = &node->attributes;
    while (*pp) {
        if (strcmp((*pp)->name, name) == 0) {
            VjXmlAttribute* to_remove = *pp;
            *pp = to_remove->next;
            vj_heap_free(to_remove->name);
            vj_heap_free(to_remove->value);
            vj_heap_free(to_remove);
            return true;
        }
        pp = &(*pp)->next;
    }
    
    return false;
}

// ============================================================================
// Node Queries
// ============================================================================

VjXmlNode* vj_xml_root(const VjXmlNode* doc) {
    if (!doc || doc->type != VJ_XML_DOCUMENT) return nullptr;
    
    VjXmlNode* child = doc->children;
    while (child) {
        if (child->type == VJ_XML_ELEMENT) {
            return child;
        }
        child = child->next;
    }
    
    return nullptr;
}

VjXmlNode* vj_xml_find_child(const VjXmlNode* node, const char* name) {
    if (!node || !name) return nullptr;
    
    VjXmlNode* child = node->children;
    while (child) {
        if (child->type == VJ_XML_ELEMENT && child->name && strcmp(child->name, name) == 0) {
            return child;
        }
        child = child->next;
    }
    
    return nullptr;
}

VjXmlNode** vj_xml_find_children(const VjXmlNode* node, const char* name, size_t* count) {
    *count = 0;
    if (!node || !name) return nullptr;
    
    // Count matches
    VjXmlNode* child = node->children;
    size_t n = 0;
    while (child) {
        if (child->type == VJ_XML_ELEMENT && child->name && strcmp(child->name, name) == 0) {
            n++;
        }
        child = child->next;
    }
    
    if (n == 0) return nullptr;
    
    // Allocate and fill array
    VjXmlNode** result = static_cast<VjXmlNode**>(vj_heap_alloc(sizeof(VjXmlNode*) * n));
    if (!result) return nullptr;
    
    child = node->children;
    size_t i = 0;
    while (child && i < n) {
        if (child->type == VJ_XML_ELEMENT && child->name && strcmp(child->name, name) == 0) {
            result[i++] = child;
        }
        child = child->next;
    }
    
    *count = n;
    return result;
}

VjXmlNode* vj_xml_find_path(const VjXmlNode* node, const char* path) {
    if (!node || !path) return nullptr;
    
    VjXmlNode* current = (VjXmlNode*)node;
    const char* p = path;
    
    while (*p && current) {
        // Skip leading slashes
        while (*p == '/') p++;
        if (!*p) break;
        
        // Find end of segment
        const char* end = p;
        while (*end && *end != '/') end++;
        
        // Extract segment name
        size_t const len = end - p;
        char* name = static_cast<char*>(vj_heap_alloc(len + 1));
        if (!name) return nullptr;
        memcpy(name, p, len);
        name[len] = '\0';
        
        current = vj_xml_find_child(current, name);
        vj_heap_free(name);
        
        p = end;
    }
    
    return current;
}

char* vj_xml_get_text(const VjXmlNode* node) {
    if (!node) return nullptr;
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;

    VjXmlNode const* child = node->children;
    while (child) {
        if (child->type == VJ_XML_TEXT && child->content) {
            sb_append(sb, child->content);
        }
        child = child->next;
    }
    
    return sb_take(sb);
}

size_t vj_xml_child_count(const VjXmlNode* node) {
    if (!node) return 0;
    
    size_t count = 0;
    VjXmlNode const* child = node->children;
    while (child) {
        if (child->type == VJ_XML_ELEMENT) {
            count++;
        }
        child = child->next;
    }
    
    return count;
}

// ============================================================================
// Parser
// ============================================================================

struct Parser {
    const char* xml;
    size_t pos;
    size_t len;
    size_t line;
    size_t col;
    char* error;
};

static void parser_set_error(Parser* p, const char* msg) {
    if (p->error) return;
    p->error = vj_heap_strdup(msg);
}

static char parser_peek(Parser* p) {
    return p->pos < p->len ? p->xml[p->pos] : '\0';
}

static char parser_peek_n(Parser* p, size_t n) {
    return (p->pos + n) < p->len ? p->xml[p->pos + n] : '\0';
}

static char parser_advance(Parser* p) {
    if (p->pos >= p->len) return '\0';
    char const c = p->xml[p->pos++];
    if (c == '\n') {
        p->line++;
        p->col = 1;
    } else {
        p->col++;
    }
    return c;
}

static void parser_skip_whitespace(Parser* p) {
    while (p->pos < p->len) {
        char const c = p->xml[p->pos];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            parser_advance(p);
        } else {
            break;
        }
    }
}

static bool parser_match(Parser* p, const char* str) {
    size_t const len = strlen(str);
    if (p->pos + len > p->len) return false;
    if (strncmp(p->xml + p->pos, str, len) == 0) {
        for (size_t i = 0; i < len; i++) {
            parser_advance(p);
        }
        return true;
    }
    return false;
}

static void append_xml_entity(Parser* p, StringBuilder* sb) {
    struct Entity {
        const char* encoded;
        char decoded;
    };
    static constexpr Entity entities[] = {
        {"lt;", '<'}, {"gt;", '>'}, {"amp;", '&'}, {"apos;", '\''}, {"quot;", '"'},
    };
    for (Entity const& entity : entities) {
        if (parser_match(p, entity.encoded)) {
            sb_append_char(sb, entity.decoded);
            return;
        }
    }
    sb_append_char(sb, '&');
}

static bool is_name_start_char(char c) {
    return (isalpha((unsigned char)c) != 0) || c == '_' || c == ':';
}

static bool is_name_char(char c) {
    return (isalnum((unsigned char)c) != 0) || c == '_' || c == ':' || c == '-' || c == '.';
}

static char* parse_name(Parser* p) {
    if (!is_name_start_char(parser_peek(p))) {
        return nullptr;
    }

    size_t const start = p->pos;
    while (is_name_char(parser_peek(p))) {
        parser_advance(p);
    }

    size_t const len = p->pos - start;
    char* name = static_cast<char*>(vj_heap_alloc(len + 1));
    if (!name) return nullptr;
    memcpy(name, p->xml + start, len);
    name[len] = '\0';
    return name;
}

static char* parse_attr_value(Parser* p) {
    char const quote = parser_peek(p);
    if (quote != '"' && quote != '\'') {
        parser_set_error(p, "Expected quote");
        return nullptr;
    }
    parser_advance(p);
    
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    while (parser_peek(p) != quote && parser_peek(p) != '\0') {
        char const c = parser_advance(p);

        if (c == '&') {
            append_xml_entity(p, sb);
        } else {
            sb_append_char(sb, c);
        }
    }
    
    if (parser_peek(p) != quote) {
        parser_set_error(p, "Unterminated attribute value");
        sb_free(sb);
        return nullptr;
    }
    parser_advance(p);
    
    return sb_take(sb);
}

static bool parse_attributes(Parser* p, VjXmlNode* element) {
    while (1) {
        parser_skip_whitespace(p);
        
        if (parser_peek(p) == '/' || parser_peek(p) == '>' || parser_peek(p) == '\0') {
            break;
        }
        
        char* name = parse_name(p);
        if (!name) {
            parser_set_error(p, "Expected attribute name");
            return false;
        }
        
        parser_skip_whitespace(p);
        if (parser_peek(p) != '=') {
            parser_set_error(p, "Expected '='");
            vj_heap_free(name);
            return false;
        }
        parser_advance(p);
        parser_skip_whitespace(p);
        
        char* value = parse_attr_value(p);
        if (!value) {
            vj_heap_free(name);
            return false;
        }
        
        vj_xml_set_attr(element, name, value);
        vj_heap_free(name);
        vj_heap_free(value);
    }
    
    return true;
}

static VjXmlNode* parse_element(Parser* p) { // NOLINT(readability-function-size): parser state/error cleanup kept in one audited flow.
    if (parser_peek(p) != '<') return nullptr;
    parser_advance(p);
    
    // Check for special elements
    if (parser_peek(p) == '!') {
        parser_advance(p);
        
        // Comment
        if (parser_match(p, "--")) {
            size_t const start = p->pos;
            while ((parser_peek(p) != '-' || parser_peek_n(p, 1) != '-' ||
                    parser_peek_n(p, 2) != '>') &&
                   parser_peek(p) != '\0') {
                parser_advance(p);
            }
            size_t const len = p->pos - start;

            char* content = static_cast<char*>(vj_heap_alloc(len + 1));
            if (!content) return nullptr;
            memcpy(content, p->xml + start, len);
            content[len] = '\0';
            
            if (!parser_match(p, "-->")) {
                parser_set_error(p, "Unterminated comment");
                vj_heap_free(content);
                return nullptr;
            }
            
            VjXmlNode* node = vj_xml_comment(content);
            vj_heap_free(content);
            return node;
        }
        
        // CDATA
        if (parser_match(p, "[CDATA[")) {
            size_t const start = p->pos;
            while ((parser_peek(p) != ']' || parser_peek_n(p, 1) != ']' ||
                    parser_peek_n(p, 2) != '>') &&
                   parser_peek(p) != '\0') {
                parser_advance(p);
            }
            size_t const len = p->pos - start;

            char* content = static_cast<char*>(vj_heap_alloc(len + 1));
            if (!content) return nullptr;
            memcpy(content, p->xml + start, len);
            content[len] = '\0';
            
            if (!parser_match(p, "]]>")) {
                parser_set_error(p, "Unterminated CDATA");
                vj_heap_free(content);
                return nullptr;
            }
            
            VjXmlNode* node = vj_xml_cdata(content);
            vj_heap_free(content);
            return node;
        }
        
        // Skip DOCTYPE and other declarations
        while (parser_peek(p) != '>' && parser_peek(p) != '\0') {
            parser_advance(p);
        }
        if (parser_peek(p) == '>') parser_advance(p);
        return nullptr;  // Skip these nodes
    }
    
    // Processing instruction
    if (parser_peek(p) == '?') {
        while ((parser_peek(p) != '?' || parser_peek_n(p, 1) != '>') && parser_peek(p) != '\0') {
            parser_advance(p);
        }
        parser_match(p, "?>");
        return nullptr;  // Skip PI
    }
    
    // Parse element name
    char* name = parse_name(p);
    if (!name) {
        parser_set_error(p, "Expected element name");
        return nullptr;
    }
    
    VjXmlNode* element = vj_xml_element(name);
    vj_heap_free(name);
    if (!element) return nullptr;
    
    // Parse attributes
    if (!parse_attributes(p, element)) {
        vj_xml_free(element);
        return nullptr;
    }
    
    parser_skip_whitespace(p);
    
    // Self-closing element
    if (parser_match(p, "/>")) {
        return element;
    }
    
    if (parser_peek(p) != '>') {
        parser_set_error(p, "Expected '>'");
        vj_xml_free(element);
        return nullptr;
    }
    parser_advance(p);
    
    // Parse content
    while (1) {
        parser_skip_whitespace(p);
        
        if (parser_peek(p) == '<' && parser_peek_n(p, 1) == '/') {
            // End tag
            parser_advance(p);
            parser_advance(p);
            
            char* end_name = parse_name(p);
            if (!end_name || strcmp(end_name, element->name) != 0) {
                parser_set_error(p, "Mismatched end tag");
                vj_heap_free(end_name);
                vj_xml_free(element);
                return nullptr;
            }
            vj_heap_free(end_name);
            
            parser_skip_whitespace(p);
            if (parser_peek(p) != '>') {
                parser_set_error(p, "Expected '>'");
                vj_xml_free(element);
                return nullptr;
            }
            parser_advance(p);
            break;
        }
        
        if (parser_peek(p) == '<') {
            // Child element
            VjXmlNode* child = parse_element(p);
            if (p->error) {
                vj_xml_free(element);
                return nullptr;
            }
            if (child) {
                vj_xml_append_child(element, child);
            }
        } else if (parser_peek(p) != '\0') {
            // Text content
            StringBuilder* sb = sb_new();
            if (!sb) {
                vj_xml_free(element);
                return nullptr;
            }
            
            while (parser_peek(p) != '<' && parser_peek(p) != '\0') {
                char const c = parser_advance(p);
                if (c == '&') {
                    append_xml_entity(p, sb);
                } else {
                    sb_append_char(sb, c);
                }
            }
            
            char* text = sb_take(sb);
            
            // Only add non-whitespace text nodes
            bool has_content = false;
            for (char const* t = text; *t; t++) {
                if (!isspace((unsigned char)*t)) {
                    has_content = true;
                    break;
                }
            }

            if (has_content) {
                VjXmlNode* text_node = vj_xml_text(text);
                if (text_node) {
                    vj_xml_append_child(element, text_node);
                }
            }
            vj_heap_free(text);
        } else {
            parser_set_error(p, "Unexpected end of input");
            vj_xml_free(element);
            return nullptr;
        }
    }
    
    return element;
}

VjXmlResult vj_xml_parse(const char* xml) {
    if (!xml) {
        VjXmlResult r = { nullptr, vj_heap_strdup("nullptr input"), 0, 0 };
        return r;
    }
    return vj_xml_parse_n(xml, strlen(xml));
}

VjXmlResult vj_xml_parse_n(const char* xml, size_t len) {
    VjXmlResult result = { nullptr, nullptr, 0, 0 };
    
    Parser p = {
        .xml = xml,
        .pos = 0,
        .len = len,
        .line = 1,
        .col = 1,
        .error = nullptr
    };
    
    VjXmlNode* doc = vj_xml_document();
    if (!doc) {
        result.error = vj_heap_strdup("Failed to create document");
        return result;
    }
    
    while (p.pos < p.len && !p.error) {
        parser_skip_whitespace(&p);
        if (p.pos >= p.len) break;
        
        if (parser_peek(&p) == '<') {
            VjXmlNode* node = parse_element(&p);
            if (p.error) {
                vj_xml_free(doc);
                result.error = p.error;
                result.error_line = p.line;
                result.error_col = p.col;
                return result;
            }
            if (node) {
                vj_xml_append_child(doc, node);
            }
        } else {
            break;
        }
    }
    
    result.document = doc;
    return result;
}

// ============================================================================
// Serialization
// ============================================================================

static void escape_text(StringBuilder* sb, const char* text) {
    while (*text) {
        switch (*text) {
            case '<': sb_append(sb, "&lt;"); break;
            case '>': sb_append(sb, "&gt;"); break;
            case '&': sb_append(sb, "&amp;"); break;
            default: sb_append_char(sb, *text); break;
        }
        text++;
    }
}

static void escape_attr(StringBuilder* sb, const char* text) {
    while (*text) {
        switch (*text) {
            case '<': sb_append(sb, "&lt;"); break;
            case '>': sb_append(sb, "&gt;"); break;
            case '&': sb_append(sb, "&amp;"); break;
            case '"': sb_append(sb, "&quot;"); break;
            default: sb_append_char(sb, *text); break;
        }
        text++;
    }
}

static void stringify_indent(StringBuilder* sb, int indent, int depth) {
    if (indent <= 0) return;
    sb_append_char(sb, '\n');
    for (int i = 0; i < indent * depth; i++) {
        sb_append_char(sb, ' ');
    }
}

static void stringify_node(StringBuilder* sb, const VjXmlNode* node, int indent, int depth) {
    if (!node) return;
    
    switch (node->type) {
        case VJ_XML_DOCUMENT: {
            VjXmlNode const* child = node->children;
            while (child) {
                stringify_node(sb, child, indent, depth);
                child = child->next;
            }
            break;
        }
        
        case VJ_XML_ELEMENT: {
            if (indent > 0 && depth > 0) {
                stringify_indent(sb, indent, depth);
            }
            
            sb_append_char(sb, '<');
            sb_append(sb, node->name);
            
            // Attributes
            VjXmlAttribute const* attr = node->attributes;
            while (attr) {
                sb_append_char(sb, ' ');
                sb_append(sb, attr->name);
                sb_append(sb, "=\"");
                escape_attr(sb, attr->value);
                sb_append_char(sb, '"');
                attr = attr->next;
            }
            
            if (!node->children) {
                sb_append(sb, "/>");
            } else {
                sb_append_char(sb, '>');
                
                bool has_element_children = false;
                VjXmlNode const* child = node->children;
                while (child) {
                    if (child->type == VJ_XML_ELEMENT) {
                        has_element_children = true;
                        break;
                    }
                    child = child->next;
                }
                
                child = node->children;
                while (child) {
                    stringify_node(sb, child, has_element_children ? indent : 0, depth + 1);
                    child = child->next;
                }
                
                if (has_element_children && indent > 0) {
                    stringify_indent(sb, indent, depth);
                }
                
                sb_append(sb, "</");
                sb_append(sb, node->name);
                sb_append_char(sb, '>');
            }
            break;
        }
        
        case VJ_XML_TEXT:
            escape_text(sb, node->content);
            break;
            
        case VJ_XML_COMMENT:
            if (indent > 0 && depth > 0) {
                stringify_indent(sb, indent, depth);
            }
            sb_append(sb, "<!--");
            sb_append(sb, node->content);
            sb_append(sb, "-->");
            break;
            
        case VJ_XML_CDATA:
            sb_append(sb, "<![CDATA[");
            sb_append(sb, node->content);
            sb_append(sb, "]]>");
            break;
    }
}

char* vj_xml_stringify(const VjXmlNode* node) {
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    stringify_node(sb, node, 0, 0);
    
    return sb_take(sb);
}

char* vj_xml_stringify_pretty(const VjXmlNode* node, int indent) {
    StringBuilder* sb = sb_new();
    if (!sb) return nullptr;
    
    stringify_node(sb, node, indent, 0);
    
    return sb_take(sb);
}

// ============================================================================
// Clone
// ============================================================================

VjXmlNode* vj_xml_clone(const VjXmlNode* node) {
    if (!node) return nullptr;
    
    VjXmlNode* clone = nullptr;
    
    switch (node->type) {
        case VJ_XML_DOCUMENT:
            clone = vj_xml_document();
            break;
        case VJ_XML_ELEMENT:
            clone = vj_xml_element(node->name);
            break;
        case VJ_XML_TEXT:
            clone = vj_xml_text(node->content);
            break;
        case VJ_XML_COMMENT:
            clone = vj_xml_comment(node->content);
            break;
        case VJ_XML_CDATA:
            clone = vj_xml_cdata(node->content);
            break;
    }
    
    if (!clone) return nullptr;
    
    // Clone attributes
    VjXmlAttribute const* attr = node->attributes;
    while (attr) {
        vj_xml_set_attr(clone, attr->name, attr->value);
        attr = attr->next;
    }
    
    // Clone children
    VjXmlNode const* child = node->children;
    while (child) {
        VjXmlNode* child_clone = vj_xml_clone(child);
        if (child_clone) {
            vj_xml_append_child(clone, child_clone);
        }
        child = child->next;
    }
    
    return clone;
}

} // namespace vj::stdlib

#undef vj_xml_parse
#undef vj_xml_parse_n
#undef vj_xml_element
#undef vj_xml_text
#undef vj_xml_comment
#undef vj_xml_cdata
#undef vj_xml_document
#undef vj_xml_append_child
#undef vj_xml_insert_before
#undef vj_xml_remove
#undef vj_xml_set_attr
#undef vj_xml_get_attr
#undef vj_xml_has_attr
#undef vj_xml_remove_attr
#undef vj_xml_root
#undef vj_xml_find_child
#undef vj_xml_find_children
#undef vj_xml_find_path
#undef vj_xml_get_text
#undef vj_xml_child_count
#undef vj_xml_stringify
#undef vj_xml_stringify_pretty
#undef vj_xml_free
#undef vj_xml_result_free
#undef vj_xml_clone
