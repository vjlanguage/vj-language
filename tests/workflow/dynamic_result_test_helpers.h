#ifndef VJ_DYNAMIC_RESULT_TEST_HELPERS_H
#define VJ_DYNAMIC_RESULT_TEST_HELPERS_H

#include "vj/workflow.hpp"

#include <cassert>
#include <cstring>

inline void assert_dynamic_result_selector(const VjWorkflowArgumentSpec& argument, size_t index,
                                           VjWorkflowDynamicSelectorKind kind,
                                           const char* input_name,
                                           const char* member_path = nullptr) {
    assert(argument.dynamic_result_selectors != nullptr &&
           index < argument.dynamic_result_selector_count);
    const VjWorkflowDynamicSelectorSpec& selector = argument.dynamic_result_selectors[index];
    assert(selector.kind == kind && selector.input_name != nullptr &&
           selector.input_name_length == std::strlen(input_name) &&
           std::memcmp(selector.input_name, input_name, selector.input_name_length) == 0);
    if (member_path == nullptr) {
        assert(selector.member_path == nullptr && selector.member_path_length == 0);
    } else {
        assert(selector.member_path != nullptr &&
               selector.member_path_length == std::strlen(member_path) &&
               std::memcmp(selector.member_path, member_path, selector.member_path_length) == 0);
    }
}

#endif
