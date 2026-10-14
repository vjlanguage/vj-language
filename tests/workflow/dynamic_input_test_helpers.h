#ifndef VJ_DYNAMIC_INPUT_TEST_HELPERS_H
#define VJ_DYNAMIC_INPUT_TEST_HELPERS_H

#include "vj/workflow.hpp"

#include <cassert>
#include <cstring>

static inline void assert_dynamic_input_selector(
    const VjWorkflowArgumentSpec& argument, size_t index,
    VjWorkflowDynamicSelectorKind kind, const char* name, const char* path) {
    assert(argument.dynamic_input_selectors != nullptr &&
           index < argument.dynamic_input_selector_count);
    const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_input_selectors[index];
    assert(selector.kind == kind && selector.input_name != nullptr &&
           selector.input_name_length == std::strlen(name) &&
           std::memcmp(selector.input_name, name, selector.input_name_length) == 0);
    assert((selector.member_path == nullptr) == (path == nullptr));
    if (path != nullptr) {
        assert(selector.member_path_length == std::strlen(path) &&
               std::memcmp(selector.member_path, path, selector.member_path_length) == 0);
    }
}

static inline void assert_dynamic_input_shape(
    const VjWorkflowArgumentSpec& argument, size_t selector_count,
    const char* member_path = nullptr, const char* suffix_path = nullptr) {
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT &&
           argument.dynamic_input_selector_count == selector_count);
    assert((argument.member_path == nullptr) == (member_path == nullptr));
    if (member_path != nullptr) {
        assert(argument.member_path_length == std::strlen(member_path) &&
               std::memcmp(argument.member_path, member_path, argument.member_path_length) == 0);
    }
    assert((argument.dynamic_member_suffix_path == nullptr) == (suffix_path == nullptr));
    if (suffix_path != nullptr) {
        assert(argument.dynamic_member_suffix_path_length == std::strlen(suffix_path) &&
               std::memcmp(argument.dynamic_member_suffix_path, suffix_path,
                           argument.dynamic_member_suffix_path_length) == 0);
    }
}

#endif
