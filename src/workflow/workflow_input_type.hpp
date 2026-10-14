#ifndef VJ_WORKFLOW_INPUT_TYPE_HPP
#define VJ_WORKFLOW_INPUT_TYPE_HPP

#include <cstddef>
#include <cstring>
#include <limits>

enum class VjWorkflowInputLeafKind {
    Invalid,
    Any,
    Integer,
    Float,
    Boolean,
    String,
    Null,
    Object,
};

struct VjWorkflowInputTypeIdentity {
    VjWorkflowInputLeafKind leaf = VjWorkflowInputLeafKind::Invalid;
    size_t array_depth = 0;
    const char* named_leaf = nullptr;
    size_t named_leaf_length = 0;
    bool is_array = false;
    bool outer_array_is_fixed = false;
    size_t outer_array_size = 0;
    const char* element_type = nullptr;
    size_t element_type_length = 0;
    bool is_nullable = false;
    const char* inner_type = nullptr;
    size_t inner_type_length = 0;
};

static inline void vj_workflow_trim_type_slice(const char* text, size_t* begin,
                                               size_t* end) {
    while (*begin < *end &&
           (text[*begin] == ' ' || text[*begin] == '\t' ||
            text[*begin] == '\r' || text[*begin] == '\n')) {
        ++*begin;
    }
    while (*begin < *end &&
           (text[*end - 1] == ' ' || text[*end - 1] == '\t' ||
            text[*end - 1] == '\r' || text[*end - 1] == '\n')) {
        --*end;
    }
}

static inline VjWorkflowInputTypeIdentity vj_workflow_parse_input_type_identity(
    const char* type_name, size_t type_name_length) {
    VjWorkflowInputTypeIdentity identity{};
    if (type_name == nullptr || type_name_length == 0) return identity;

    size_t begin = 0;
    size_t end = type_name_length;
    vj_workflow_trim_type_slice(type_name, &begin, &end);
    if (begin == end) return identity;

    if (type_name[end - 1] == '?') {
        if (end - begin <= 1) return VjWorkflowInputTypeIdentity{};
        identity = vj_workflow_parse_input_type_identity(
            type_name + begin, end - begin - 1);
        if (identity.leaf == VjWorkflowInputLeafKind::Invalid &&
            (identity.named_leaf == nullptr || identity.named_leaf_length == 0)) {
            return VjWorkflowInputTypeIdentity{};
        }
        identity.is_nullable = true;
        identity.inner_type = type_name + begin;
        identity.inner_type_length = end - begin - 1;
        return identity;
    }

    if (type_name[begin] == '[') {
        if (end - begin < 3 || type_name[end - 1] != ']') return identity;
        size_t nested_depth = 0;
        size_t separator = end;
        for (size_t index = begin + 1; index + 1 < end; ++index) {
            if (type_name[index] == '[') {
                ++nested_depth;
            } else if (type_name[index] == ']') {
                if (nested_depth == 0) return VjWorkflowInputTypeIdentity{};
                --nested_depth;
            } else if (type_name[index] == ';' && nested_depth == 0) {
                if (separator != end) return VjWorkflowInputTypeIdentity{};
                separator = index;
            }
        }
        if (nested_depth != 0) return VjWorkflowInputTypeIdentity{};

        size_t element_begin = begin + 1;
        size_t element_end = separator == end ? end - 1 : separator;
        vj_workflow_trim_type_slice(type_name, &element_begin, &element_end);
        if (element_begin == element_end) return VjWorkflowInputTypeIdentity{};

        bool fixed = separator != end;
        size_t fixed_size = 0;
        if (fixed) {
            size_t size_begin = separator + 1;
            size_t size_end = end - 1;
            vj_workflow_trim_type_slice(type_name, &size_begin, &size_end);
            if (size_begin == size_end) return VjWorkflowInputTypeIdentity{};
            for (size_t index = size_begin; index < size_end; ++index) {
                const unsigned char digit = static_cast<unsigned char>(type_name[index]);
                if (digit < '0' || digit > '9') return VjWorkflowInputTypeIdentity{};
                const size_t value = static_cast<size_t>(digit - '0');
                if (fixed_size >
                    (std::numeric_limits<size_t>::max() - value) / 10) {
                    return VjWorkflowInputTypeIdentity{};
                }
                fixed_size = fixed_size * 10 + value;
            }
        }

        const VjWorkflowInputTypeIdentity element_identity =
            vj_workflow_parse_input_type_identity(
                type_name + element_begin, element_end - element_begin);
        if (element_identity.leaf == VjWorkflowInputLeafKind::Invalid &&
            (element_identity.named_leaf == nullptr || element_identity.named_leaf_length == 0)) {
            return VjWorkflowInputTypeIdentity{};
        }
        identity = element_identity;
        identity.is_nullable = false;
        identity.inner_type = nullptr;
        identity.inner_type_length = 0;
        ++identity.array_depth;
        identity.is_array = true;
        identity.outer_array_is_fixed = fixed;
        identity.outer_array_size = fixed_size;
        identity.element_type = type_name + element_begin;
        identity.element_type_length = element_end - element_begin;
        return identity;
    }

    const char* leaf = type_name + begin;
    const size_t leaf_length = end - begin;
    const auto is_leaf = [leaf, leaf_length](const char* expected) {
        return std::strlen(expected) == leaf_length &&
               std::memcmp(leaf, expected, leaf_length) == 0;
    };
    if (is_leaf("any")) identity.leaf = VjWorkflowInputLeafKind::Any;
    else if (is_leaf("int")) identity.leaf = VjWorkflowInputLeafKind::Integer;
    else if (is_leaf("float")) identity.leaf = VjWorkflowInputLeafKind::Float;
    else if (is_leaf("bool")) identity.leaf = VjWorkflowInputLeafKind::Boolean;
    else if (is_leaf("string")) identity.leaf = VjWorkflowInputLeafKind::String;
    else if (is_leaf("null")) identity.leaf = VjWorkflowInputLeafKind::Null;
    else if (is_leaf("object")) identity.leaf = VjWorkflowInputLeafKind::Object;
    else {
        identity.named_leaf = leaf;
        identity.named_leaf_length = leaf_length;
    }
    return identity;
}

#endif
