#include "vj/workflow_runtime.hpp"
#include "workflow/runtime/workflow_argument_validation.hpp"

#include <cassert>
#include <cstring>
#include <string>

namespace {

bool resolve_input(void*, const char* name, size_t name_length, const char* type_name,
                  size_t type_name_length, VjWorkflowArgumentSpec* out_value) {
    if (out_value == nullptr) return false;
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        static const char payload[] = "{\"items\":[7]}";
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value = payload;
        out_value->string_length = sizeof(payload) - 1;
        return true;
    }
    if (name_length == 5 && std::memcmp(name, "index", 5) == 0 &&
        type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
        return true;
    }
    if (name_length == 14 && std::memcmp(name, "containerField", 14) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "items";
        out_value->string_length = 5;
        return true;
    }
    return false;
}

} // namespace

int main() {
    VjWorkflowHostCallbacks callbacks{};
    callbacks.resolve_input = resolve_input;

    VjWorkflowArgumentSpec source{};
    source.kind = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
    source.string_value = "payload";
    source.string_length = 7;
    source.input_type_name = "object";
    source.input_type_name_length = 6;
    source.member_path = "items";
    source.member_path_length = 5;
    source.member_type_name = "any";
    source.member_type_name_length = 3;
    std::string storage;
    VjWorkflowArgumentSpec output{};

    VjWorkflowDynamicSelectorSpec selector{
        VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "index", 5, nullptr, 0};
    source.dynamic_input_selectors = &selector;
    source.dynamic_input_selector_count = 1;
    assert(vj_workflow_materialize_dynamic_member_input(
        &callbacks, source, &output, &storage));
    assert(output.kind == VJ_WORKFLOW_ARGUMENT_JSON && storage == "7");

    VjWorkflowArgumentSpec mixed_source{};
    mixed_source.kind = VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT;
    mixed_source.string_value = "payload";
    mixed_source.string_length = 7;
    mixed_source.input_type_name = "object";
    mixed_source.input_type_name_length = 6;
    mixed_source.member_type_name = "any";
    mixed_source.member_type_name_length = 3;
    VjWorkflowDynamicSelectorSpec mixed_selectors[] = {
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "containerField", 14, nullptr, 0},
        {VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "index", 5, nullptr, 0},
    };
    mixed_source.dynamic_input_selectors = mixed_selectors;
    mixed_source.dynamic_input_selector_count = 2;
    storage.clear();
    output = VjWorkflowArgumentSpec{};
    assert(vj_workflow_materialize_dynamic_member_input(
        &callbacks, mixed_source, &output, &storage));
    assert(output.kind == VJ_WORKFLOW_ARGUMENT_JSON && storage == "7");
    return 0;
}
