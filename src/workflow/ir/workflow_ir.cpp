#include "vj/workflow.hpp"
#include "../workflow_input_type.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <new>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace {

struct Operation {
    VjWorkflowOperationSpec spec{};
    std::string binding;
    std::vector<VjWorkflowArgumentSpec> arguments;
    std::vector<std::string> argument_strings;
    std::vector<std::string> argument_type_names;
    std::vector<std::string> argument_canonical_type_names;
    std::vector<std::string> argument_member_paths;
    std::vector<std::string> argument_dynamic_member_suffix_paths;
    std::vector<std::string> argument_member_type_names;
    std::vector<std::vector<std::string>> argument_dynamic_selector_input_names;
    std::vector<std::vector<std::string>> argument_dynamic_selector_member_paths;
    std::vector<std::vector<VjWorkflowDynamicSelectorSpec>> argument_dynamic_selectors;
    std::vector<std::vector<std::string>> argument_dynamic_result_selector_input_names;
    std::vector<std::vector<std::string>> argument_dynamic_result_selector_member_paths;
    std::vector<std::vector<VjWorkflowDynamicSelectorSpec>> argument_dynamic_result_selectors;
    std::vector<VjWorkflowChildBlock> children;
    std::vector<std::string> catch_type_names;
    std::vector<VjWorkflowChoiceArm> choice_arms;
    std::vector<std::string> choice_arm_bindings;
    std::string map_result_binding;
    std::string reduce_reducer_binding;
    std::string reduce_result_binding;
    bool has_activity_spec = false;
    bool activity_host_bound = false;
    std::string activity_effect;
    std::string activity_result_type;
    std::vector<std::string> activity_parameter_types;
    std::string activity_canonical_result_type;
    std::vector<std::string> activity_canonical_parameter_types;
    std::vector<const char*> activity_parameter_type_names;
    std::vector<size_t> activity_parameter_type_lengths;
    std::vector<const char*> activity_canonical_parameter_type_names;
    std::vector<size_t> activity_canonical_parameter_type_lengths;
    VjWorkflowBlockId owner = VJ_WORKFLOW_INVALID_ID;
};

struct Block {
    VjWorkflowBlockId id = VJ_WORKFLOW_INVALID_ID;
    std::vector<VjWorkflowOperationId> operations;
};

struct Schema {
    std::string name;
    std::vector<std::string> field_names;
    std::vector<std::string> field_types;
    std::vector<VjWorkflowSchemaFieldSpec> fields;
};

VjWorkflowValidationResult result(VjWorkflowIrError error,
                                  VjWorkflowBlockId block = VJ_WORKFLOW_INVALID_ID,
                                  VjWorkflowOperationId operation = VJ_WORKFLOW_INVALID_ID) {
    return VjWorkflowValidationResult{error, block, operation};
}

bool valid_kind(VjWorkflowOperationKind kind) {
    return kind >= VJ_WORKFLOW_OPERATION_TASK && kind <= VJ_WORKFLOW_OPERATION_TIMER;
}

bool valid_role(VjWorkflowChildBlockRole role) {
    return role >= VJ_WORKFLOW_CHILD_THEN && role <= VJ_WORKFLOW_CHILD_COMPENSATION;
}

size_t role_count(const Operation& operation, VjWorkflowChildBlockRole role) {
    return static_cast<size_t>(std::count_if(operation.children.begin(), operation.children.end(),
        [role](const VjWorkflowChildBlock& child) { return child.role == role; }));
}

bool has_binding(const Operation& operation) {
    return !operation.binding.empty();
}

bool valid_argument(const VjWorkflowArgumentSpec& argument) {
    if (argument.kind < VJ_WORKFLOW_ARGUMENT_INTEGER ||
        argument.kind > VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
        return false;
    }
    if ((argument.dynamic_input_selectors == nullptr) !=
            (argument.dynamic_input_selector_count == 0) ||
        (argument.dynamic_result_selectors == nullptr) !=
            (argument.dynamic_result_selector_count == 0)) {
        return false;
    }
    const auto valid_selectors = [](const VjWorkflowDynamicSelectorSpec* selectors,
                                    size_t count) {
        for (size_t index = 0; index < count; ++index) {
            const VjWorkflowDynamicSelectorSpec& selector = selectors[index];
            if ((selector.kind != VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER &&
                 selector.kind != VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY) ||
                selector.input_name == nullptr || selector.input_name_length == 0 ||
                (selector.member_path == nullptr) != (selector.member_path_length == 0)) {
                return false;
            }
        }
        return true;
    };
    if (!valid_selectors(argument.dynamic_input_selectors,
                         argument.dynamic_input_selector_count) ||
        !valid_selectors(argument.dynamic_result_selectors,
                         argument.dynamic_result_selector_count)) {
        return false;
    }
    const bool dynamic_projection_metadata_valid =
        (argument.dynamic_member_suffix_path == nullptr) ==
            (argument.dynamic_member_suffix_path_length == 0);
    if (!dynamic_projection_metadata_valid) return false;
    const bool input_canonical_metadata_valid =
        (argument.canonical_input_type_name == nullptr) ==
            (argument.canonical_input_type_name_length == 0);
    if (!input_canonical_metadata_valid) return false;

    if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
        argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
        return argument.dynamic_input_selector_count == 0 &&
               argument.dynamic_result_selector_count == 0 &&
               (argument.string_value == nullptr) == (argument.string_length == 0);
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
        return argument.dynamic_input_selector_count == 0 &&
               argument.dynamic_result_selector_count == 0 &&
               argument.string_value != nullptr && argument.string_length != 0 &&
               argument.input_type_name != nullptr && argument.input_type_name_length != 0;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
        return argument.dynamic_input_selector_count == 0 &&
               argument.dynamic_result_selector_count == 0 &&
               argument.string_value != nullptr && argument.string_length != 0 &&
               argument.input_type_name != nullptr && argument.input_type_name_length != 0 &&
               argument.member_path != nullptr && argument.member_path_length != 0 &&
               argument.member_type_name != nullptr && argument.member_type_name_length != 0;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
        return argument.dynamic_result_selector_count == 0 &&
               argument.string_value != nullptr && argument.string_length != 0 &&
               argument.input_type_name != nullptr && argument.input_type_name_length != 0 &&
               argument.member_type_name != nullptr && argument.member_type_name_length != 0 &&
               (argument.member_path == nullptr) == (argument.member_path_length == 0) &&
               (argument.dynamic_input_selector_count != 0 ||
                argument.member_path_length != 0);
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT) {
        return argument.integer_value > 0 &&
               argument.dynamic_input_selector_count == 0 &&
               argument.dynamic_result_selector_count == 0 &&
               argument.string_value == nullptr && argument.string_length == 0;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
        return argument.integer_value > 0 &&
               argument.dynamic_input_selector_count == 0 &&
               argument.dynamic_result_selector_count == 0 &&
               argument.member_path != nullptr && argument.member_path_length != 0 &&
               argument.member_type_name != nullptr && argument.member_type_name_length != 0;
    }
    if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
        return argument.integer_value > 0 &&
               argument.dynamic_input_selector_count == 0 &&
               argument.member_type_name != nullptr && argument.member_type_name_length != 0;
    }
    return argument.dynamic_input_selector_count == 0 &&
           argument.dynamic_result_selector_count == 0 &&
           argument.string_value == nullptr && argument.string_length == 0 &&
           argument.input_type_name == nullptr && argument.input_type_name_length == 0 &&
           argument.member_path == nullptr && argument.member_path_length == 0 &&
           argument.member_type_name == nullptr && argument.member_type_name_length == 0;
}

void rebind_operation_argument_storage(Operation& stored) {
    size_t string_index = 0;
    size_t input_index = 0;
    size_t member_index = 0;
    size_t dynamic_member_suffix_index = 0;
    size_t dynamic_input_selector_index = 0;
    size_t dynamic_result_selector_index = 0;
    for (VjWorkflowArgumentSpec& argument : stored.arguments) {
        if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            ++string_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name =
                stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length =
                stored.argument_canonical_type_names[input_index].size();
            ++string_index;
            ++input_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name =
                stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length =
                stored.argument_canonical_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name =
                stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length =
                stored.argument_canonical_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].empty()
                ? nullptr : stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            argument.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].empty()
                    ? nullptr
                    : stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].c_str();
            argument.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].size();
            argument.dynamic_input_selectors =
                stored.argument_dynamic_selectors[dynamic_input_selector_index].empty()
                    ? nullptr : stored.argument_dynamic_selectors[dynamic_input_selector_index].data();
            argument.dynamic_input_selector_count =
                stored.argument_dynamic_selectors[dynamic_input_selector_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
            ++dynamic_member_suffix_index;
            ++dynamic_input_selector_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            ++member_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
            argument.string_value = stored.argument_strings[string_index].empty()
                ? nullptr : stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].empty()
                ? nullptr : stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].empty()
                    ? nullptr
                    : stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].c_str();
            argument.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            argument.dynamic_result_selectors =
                stored.argument_dynamic_result_selectors[dynamic_result_selector_index].empty()
                    ? nullptr
                    : stored.argument_dynamic_result_selectors[dynamic_result_selector_index].data();
            argument.dynamic_result_selector_count =
                stored.argument_dynamic_result_selectors[dynamic_result_selector_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
            ++dynamic_member_suffix_index;
            ++dynamic_result_selector_index;
        }
    }
    stored.spec.binding = stored.binding.empty() ? nullptr : stored.binding.c_str();
    stored.spec.binding_length = stored.binding.size();
    stored.spec.arguments = stored.arguments.empty() ? nullptr : stored.arguments.data();
    stored.spec.argument_count = stored.arguments.size();
    size_t catch_index = 0;
    for (VjWorkflowChildBlock& child : stored.children) {
        if (child.role != VJ_WORKFLOW_CHILD_CATCH) continue;
        if (catch_index >= stored.catch_type_names.size()) {
            stored.catch_type_names.resize(catch_index + 1);
        }
        child.catch_type_name = stored.catch_type_names[catch_index].empty()
            ? nullptr : stored.catch_type_names[catch_index].c_str();
        child.catch_type_name_length = stored.catch_type_names[catch_index].size();
        ++catch_index;
    }
}
VjWorkflowValidationResult validate_operation_shape(const Operation& operation) {
    const size_t then_count = role_count(operation, VJ_WORKFLOW_CHILD_THEN);
    const size_t else_count = role_count(operation, VJ_WORKFLOW_CHILD_ELSE);
    const size_t body_count = role_count(operation, VJ_WORKFLOW_CHILD_BODY);
    const size_t branch_count = role_count(operation, VJ_WORKFLOW_CHILD_BRANCH);
    const size_t catch_count = role_count(operation, VJ_WORKFLOW_CHILD_CATCH);
    const size_t finally_count = role_count(operation, VJ_WORKFLOW_CHILD_FINALLY);
    const size_t timeout_count = role_count(operation, VJ_WORKFLOW_CHILD_TIMEOUT);
    const size_t compensation_count = role_count(operation, VJ_WORKFLOW_CHILD_COMPENSATION);

    switch (operation.spec.kind) {
        case VJ_WORKFLOW_OPERATION_TASK:
            return has_binding(operation) && compensation_count <= 1 &&
                           operation.children.size() == compensation_count
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_WAIT:
        case VJ_WORKFLOW_OPERATION_AWAIT_EVENT:
        case VJ_WORKFLOW_OPERATION_CANCEL:
            return has_binding(operation) && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_DELAY:
        case VJ_WORKFLOW_OPERATION_TIMER:
            return !has_binding(operation) && operation.spec.numeric_value > 0 &&
                           operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_IF:
            return has_binding(operation) && then_count == 1 && else_count == 1 &&
                           operation.children.size() == 2
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_FOR_EACH:
            return has_binding(operation) && operation.spec.numeric_value > 0 && body_count == 1 &&
                           operation.children.size() == 1
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_PARALLEL:
            return branch_count >= 2 && branch_count == operation.children.size()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_JOIN:
            return (operation.spec.numeric_value == VJ_WORKFLOW_JOIN_MODE_ALL ||
                    operation.spec.numeric_value == VJ_WORKFLOW_JOIN_MODE_ANY) &&
                           branch_count >= 2 && branch_count == operation.children.size()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_TIMEOUT:
            return operation.spec.numeric_value > 0 && body_count == 1 && timeout_count == 1 &&
                           operation.children.size() == 2
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_RETRY:
            return operation.spec.numeric_value > 0 && body_count == 1 && operation.children.size() == 1
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_ONCE:
            return has_binding(operation) && body_count == 1 && operation.children.size() == 1
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_TRY:
            return body_count == 1 && finally_count <= 1 && (catch_count > 0 || finally_count == 1) &&
                           operation.children.size() == body_count + catch_count + finally_count
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_CHOOSE: {
            if (!operation.children.empty() || operation.choice_arms.empty()) {
                return result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                              VJ_WORKFLOW_INVALID_ID, operation.spec.id);
            }
            for (size_t index = 0; index < operation.choice_arms.size(); ++index) {
                const VjWorkflowChoiceArm& arm = operation.choice_arms[index];
                if (arm.arm_index != index || arm.block_id == VJ_WORKFLOW_INVALID_ID ||
                    (arm.is_else
                         ? (arm.binding != nullptr || arm.binding_length != 0 ||
                            arm.condition_operation_id != 0 ||
                            index + 1 != operation.choice_arms.size())
                         : (((arm.binding == nullptr || arm.binding_length == 0) &&
                             arm.condition_operation_id == 0) ||
                            (arm.binding_length != 0 && arm.condition_operation_id != 0)))) {
                    return result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                  VJ_WORKFLOW_INVALID_ID, operation.spec.id);
                }
            }
            return result(VJ_WORKFLOW_IR_OK);
        }
        case VJ_WORKFLOW_OPERATION_RACE:
            return operation.spec.numeric_value == VJ_WORKFLOW_RACE_MODE_FIRST_SUCCESS &&
                           branch_count >= 2 && branch_count == operation.children.size()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_MAP:
            return has_binding(operation) && !operation.map_result_binding.empty() && body_count == 1 &&
                           operation.children.size() == 1
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_REDUCE:
            return has_binding(operation) && !operation.reduce_reducer_binding.empty() &&
                           !operation.reduce_result_binding.empty() && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_OUTPUT:
            return has_binding(operation) && operation.spec.argument_count == 1 &&
                           operation.spec.arguments != nullptr &&
                           valid_argument(operation.spec.arguments[0]) && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_PUBLISH:
            return has_binding(operation) && operation.spec.argument_count == 1 &&
                           operation.spec.arguments != nullptr &&
                           valid_argument(operation.spec.arguments[0]) && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_ARTIFACT:
            return has_binding(operation) && operation.spec.argument_count == 1 &&
                           operation.spec.arguments != nullptr &&
                           valid_argument(operation.spec.arguments[0]) && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        case VJ_WORKFLOW_OPERATION_EVALUATE:
            return has_binding(operation) && operation.children.empty()
                       ? result(VJ_WORKFLOW_IR_OK)
                       : result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                                VJ_WORKFLOW_INVALID_ID, operation.spec.id);
    default:
        break;
    }
    return result(VJ_WORKFLOW_IR_INVALID_OPERATION_KIND, VJ_WORKFLOW_INVALID_ID, operation.spec.id);
}

} // namespace

struct VjWorkflowIr {
    std::unordered_map<VjWorkflowBlockId, Block> blocks;
    std::unordered_map<VjWorkflowOperationId, Operation> operations;
    VjWorkflowBlockId root_block = VJ_WORKFLOW_INVALID_ID;
    std::deque<Schema> schemas;
};

namespace {

bool find_schema_index(const VjWorkflowIr* workflow, const char* name,
                       size_t name_length, size_t* out_index) {
    if (workflow == nullptr || name == nullptr || name_length == 0 || out_index == nullptr) {
        return false;
    }
    for (size_t index = 0; index < workflow->schemas.size(); ++index) {
        const Schema& schema = workflow->schemas[index];
        if (schema.name.size() == name_length &&
            std::memcmp(schema.name.data(), name, name_length) == 0) {
            *out_index = index;
            return true;
        }
    }
    return false;
}

bool workflow_type_registered(const VjWorkflowIr* workflow, const char* type_name,
                              size_t type_name_length, size_t* out_schema_index = nullptr) {
    const VjWorkflowInputTypeIdentity identity =
        vj_workflow_parse_input_type_identity(type_name, type_name_length);
    if (identity.leaf != VjWorkflowInputLeafKind::Invalid) return true;
    size_t schema_index = 0;
    if (identity.named_leaf == nullptr || identity.named_leaf_length == 0 ||
        !find_schema_index(workflow, identity.named_leaf, identity.named_leaf_length,
                           &schema_index)) {
        return false;
    }
    if (out_schema_index != nullptr) *out_schema_index = schema_index;
    return true;
}

bool validate_schema(const VjWorkflowIr* workflow, size_t schema_index,
                     std::vector<uint8_t>* states,
                     std::vector<size_t>* stack,
                     std::vector<bool>* incoming_array_boundaries,
                     bool incoming_array_boundary) {
    if (workflow == nullptr || states == nullptr || stack == nullptr ||
        incoming_array_boundaries == nullptr ||
        schema_index >= workflow->schemas.size()) {
        return false;
    }
    if ((*states)[schema_index] == 2) return true;
    if ((*states)[schema_index] == 1) return false;
    (*states)[schema_index] = 1;
    stack->push_back(schema_index);
    incoming_array_boundaries->push_back(incoming_array_boundary);
    const Schema& schema = workflow->schemas[schema_index];
    for (const VjWorkflowSchemaFieldSpec& field : schema.fields) {
        size_t dependency = 0;
        if (!workflow_type_registered(workflow, field.type_name, field.type_name_length,
                                      &dependency)) {
            return false;
        }
        const VjWorkflowInputTypeIdentity identity =
            vj_workflow_parse_input_type_identity(field.type_name, field.type_name_length);
        if (identity.leaf == VjWorkflowInputLeafKind::Invalid) {
            if ((*states)[dependency] == 1) {
                size_t cycle_start = stack->size();
                for (size_t index = 0; index < stack->size(); ++index) {
                    if ((*stack)[index] == dependency) {
                        cycle_start = index;
                        break;
                    }
                }
                bool productive = identity.array_depth != 0;
                for (size_t index = cycle_start + 1;
                     index < incoming_array_boundaries->size(); ++index) {
                    productive = productive || (*incoming_array_boundaries)[index];
                }
                if (cycle_start == stack->size() || !productive) return false;
                continue;
            }
            const bool valid = validate_schema(
                workflow, dependency, states, stack, incoming_array_boundaries,
                identity.array_depth != 0);
            if (!valid) return false;
        }
    }
    stack->pop_back();
    incoming_array_boundaries->pop_back();
    (*states)[schema_index] = 2;
    return true;
}

bool validate_schemas_and_uses(const VjWorkflowIr* workflow) {
    std::vector<uint8_t> states(workflow->schemas.size(), 0);
    std::vector<size_t> stack;
    std::vector<bool> incoming_array_boundaries;
    for (size_t index = 0; index < workflow->schemas.size(); ++index) {
        if (!validate_schema(workflow, index, &states, &stack,
                             &incoming_array_boundaries, false)) {
            return false;
        }
    }
    for (const auto& entry : workflow->operations) {
        const Operation& operation = entry.second;
        for (const VjWorkflowArgumentSpec& argument : operation.arguments) {
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
                argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT ||
                argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
                const char* canonical_name = argument.canonical_input_type_name != nullptr
                    ? argument.canonical_input_type_name : argument.input_type_name;
                const size_t canonical_length = argument.canonical_input_type_name != nullptr
                    ? argument.canonical_input_type_name_length : argument.input_type_name_length;
                if (!workflow_type_registered(workflow, canonical_name, canonical_length)) {
                    return false;
                }
            }
            if ((argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT ||
                 argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT ||
                 argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                 argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) &&
                !workflow_type_registered(workflow, argument.member_type_name,
                                          argument.member_type_name_length)) {
                return false;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
                argument.dynamic_result_selector_count == 0 &&
                !workflow_type_registered(workflow, argument.input_type_name,
                                          argument.input_type_name_length)) {
                return false;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT ||
                argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
                const auto evaluator = workflow->operations.find(
                    static_cast<VjWorkflowOperationId>(argument.integer_value));
                if (evaluator == workflow->operations.end() ||
                    (evaluator->second.spec.kind != VJ_WORKFLOW_OPERATION_EVALUATE &&
                     evaluator->second.spec.kind != VJ_WORKFLOW_OPERATION_TASK &&
                     evaluator->second.spec.kind != VJ_WORKFLOW_OPERATION_MAP &&
                     evaluator->second.spec.kind != VJ_WORKFLOW_OPERATION_REDUCE &&
                     evaluator->second.spec.kind != VJ_WORKFLOW_OPERATION_CHOOSE)) {
                    return false;
                }
            }
        }
        if (!operation.has_activity_spec || !operation.activity_host_bound) continue;
        for (size_t index = 0; index < operation.activity_canonical_parameter_types.size(); ++index) {
            const std::string& type = operation.activity_canonical_parameter_types[index];
            if (!workflow_type_registered(workflow, type.data(), type.size())) return false;
        }
        if (operation.activity_canonical_result_type != "void" &&
            !workflow_type_registered(workflow, operation.activity_canonical_result_type.data(),
                                      operation.activity_canonical_result_type.size())) {
            return false;
        }
    }
    // Operation results are sequential within a block, but a structured child
    // may consume an evaluator produced by its enclosing block before the
    // structured operation.  Carry that inherited set into child blocks while
    // keeping sibling branches isolated.
    std::unordered_set<VjWorkflowBlockId> dataflow_visiting;
    const auto produces_result = [](const Operation& operation) {
        return operation.spec.kind == VJ_WORKFLOW_OPERATION_EVALUATE ||
               operation.spec.kind == VJ_WORKFLOW_OPERATION_REDUCE ||
               operation.spec.kind == VJ_WORKFLOW_OPERATION_MAP ||
               (operation.spec.kind == VJ_WORKFLOW_OPERATION_CHOOSE &&
                has_binding(operation)) ||
               (operation.spec.kind == VJ_WORKFLOW_OPERATION_TASK &&
                operation.has_activity_spec &&
                operation.activity_canonical_result_type != "void");
    };
    std::function<bool(VjWorkflowBlockId,
                       const std::unordered_set<VjWorkflowOperationId>&,
                       std::unordered_set<VjWorkflowOperationId>*)> visit;
    visit = [&](VjWorkflowBlockId block_id,
                const std::unordered_set<VjWorkflowOperationId>& inherited,
                std::unordered_set<VjWorkflowOperationId>* out_available) -> bool {
        const auto block = workflow->blocks.find(block_id);
        if (block == workflow->blocks.end() || out_available == nullptr ||
            !dataflow_visiting.insert(block_id).second) {
            return false;
        }
        std::unordered_set<VjWorkflowOperationId> available = inherited;
        for (VjWorkflowOperationId operation_id : block->second.operations) {
            const auto operation = workflow->operations.find(operation_id);
            if (operation == workflow->operations.end()) return false;
            for (const VjWorkflowArgumentSpec& argument : operation->second.arguments) {
                if (argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                    !available.contains(
                        static_cast<VjWorkflowOperationId>(argument.integer_value))) {
                    return false;
                }
            }
            if (produces_result(operation->second)) available.insert(operation_id);
            for (const VjWorkflowChildBlock& child : operation->second.children) {
                std::unordered_set<VjWorkflowOperationId> child_available;
                if (!visit(child.block_id, available, &child_available)) return false;
                // RETRY and ONCE are sequential containers: when their body
                // completes successfully, its latest operation results are
                // visible to the following operation in the enclosing block.
                // Parallel/race/join children intentionally remain isolated.
                if (operation->second.spec.kind == VJ_WORKFLOW_OPERATION_RETRY ||
                    operation->second.spec.kind == VJ_WORKFLOW_OPERATION_ONCE) {
                    available.insert(child_available.begin(), child_available.end());
                }
            }
            for (const VjWorkflowChoiceArm& arm : operation->second.choice_arms) {
                std::unordered_set<VjWorkflowOperationId> arm_available;
                if (!visit(arm.block_id, available, &arm_available)) return false;
            }
        }
        *out_available = std::move(available);
        dataflow_visiting.erase(block_id);
        return true;
    };
    std::unordered_set<VjWorkflowOperationId> root_available;
    return visit(workflow->root_block, {}, &root_available);
}

VjWorkflowValidationResult validate_block(const VjWorkflowIr* workflow,
                                          VjWorkflowBlockId block_id,
                                          bool compensation_allowed,
                                          std::unordered_set<VjWorkflowBlockId>* visiting,
                                          std::unordered_set<VjWorkflowBlockId>* visited,
                                          std::unordered_set<VjWorkflowOperationId>* visited_operations) {
    const auto block_it = workflow->blocks.find(block_id);
    if (block_it == workflow->blocks.end()) {
        return result(VJ_WORKFLOW_IR_UNKNOWN_BLOCK, block_id);
    }
    if (visited->contains(block_id)) {
        return result(VJ_WORKFLOW_IR_OK);
    }
    if (!visiting->insert(block_id).second) {
        return result(VJ_WORKFLOW_IR_CYCLIC_BLOCK_REFERENCE, block_id);
    }

    for (VjWorkflowOperationId const operation_id : block_it->second.operations) {
        const auto operation_it = workflow->operations.find(operation_id);
        if (operation_it == workflow->operations.end()) {
            return result(VJ_WORKFLOW_IR_UNKNOWN_OPERATION, block_id, operation_id);
        }
        const Operation& operation = operation_it->second;
        const VjWorkflowValidationResult shape = validate_operation_shape(operation);
        if (shape.error != VJ_WORKFLOW_IR_OK) {
            return shape;
        }
        if (!compensation_allowed &&
            role_count(operation, VJ_WORKFLOW_CHILD_COMPENSATION) != 0) {
            return result(VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE,
                          VJ_WORKFLOW_INVALID_ID, operation.spec.id);
        }
        visited_operations->insert(operation_id);
        for (const VjWorkflowChildBlock& child : operation.children) {
            const bool child_compensation_allowed = compensation_allowed &&
                child.role != VJ_WORKFLOW_CHILD_COMPENSATION;
            const VjWorkflowValidationResult child_result =
                validate_block(workflow, child.block_id, child_compensation_allowed,
                               visiting, visited, visited_operations);
            if (child_result.error != VJ_WORKFLOW_IR_OK) {
                return child_result;
            }
        }
        for (const VjWorkflowChoiceArm& arm : operation.choice_arms) {
            const VjWorkflowValidationResult arm_result =
                validate_block(workflow, arm.block_id, compensation_allowed,
                               visiting, visited, visited_operations);
            if (arm_result.error != VJ_WORKFLOW_IR_OK) {
                return arm_result;
            }
        }
    }

    visiting->erase(block_id);
    visited->insert(block_id);
    return result(VJ_WORKFLOW_IR_OK);
}

} // namespace

uint32_t vj_workflow_ir_abi_version(void) {
    return VJ_WORKFLOW_IR_ABI_VERSION;
}

VjWorkflowIr* vj_workflow_ir_create(uint32_t abi_version) {
    return abi_version == VJ_WORKFLOW_IR_ABI_VERSION ? new (std::nothrow) VjWorkflowIr() : nullptr;
}

void vj_workflow_ir_destroy(VjWorkflowIr* workflow) {
    delete workflow;
}

VjWorkflowIrError vj_workflow_ir_add_block(VjWorkflowIr* workflow, VjWorkflowBlockId block_id) {
    if (workflow == nullptr || block_id == VJ_WORKFLOW_INVALID_ID) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    if (workflow->blocks.contains(block_id)) {
        return VJ_WORKFLOW_IR_DUPLICATE_BLOCK_ID;
    }
    workflow->blocks.emplace(block_id, Block{block_id, {}});
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_set_root_block(VjWorkflowIr* workflow, VjWorkflowBlockId block_id) {
    if (workflow == nullptr || !workflow->blocks.contains(block_id)) {
        return VJ_WORKFLOW_IR_UNKNOWN_BLOCK;
    }
    workflow->root_block = block_id;
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_add_operation(VjWorkflowIr* workflow,
                                               const VjWorkflowOperationSpec* operation) {
    if (workflow == nullptr || operation == nullptr || operation->id == VJ_WORKFLOW_INVALID_ID) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    if (!valid_kind(operation->kind)) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_KIND;
    }
    if ((operation->binding == nullptr) != (operation->binding_length == 0)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    if ((operation->arguments == nullptr) != (operation->argument_count == 0)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    if (workflow->operations.contains(operation->id)) {
        return VJ_WORKFLOW_IR_DUPLICATE_OPERATION_ID;
    }
    Operation stored;
    stored.spec = *operation;
    if (operation->binding != nullptr) {
        stored.binding.assign(operation->binding, operation->binding_length);
    }
    stored.arguments.reserve(operation->argument_count);
    stored.argument_strings.reserve(operation->argument_count);
    stored.argument_type_names.reserve(operation->argument_count);
    stored.argument_member_paths.reserve(operation->argument_count);
    stored.argument_dynamic_member_suffix_paths.reserve(operation->argument_count);
    stored.argument_member_type_names.reserve(operation->argument_count);
    stored.argument_dynamic_selector_input_names.reserve(operation->argument_count);
    stored.argument_dynamic_selector_member_paths.reserve(operation->argument_count);
    stored.argument_dynamic_selectors.reserve(operation->argument_count);
    stored.argument_dynamic_result_selector_input_names.reserve(operation->argument_count);
    stored.argument_dynamic_result_selector_member_paths.reserve(operation->argument_count);
    stored.argument_dynamic_result_selectors.reserve(operation->argument_count);
    for (size_t index = 0; index < operation->argument_count; ++index) {
        const VjWorkflowArgumentSpec& argument = operation->arguments[index];
        if (!valid_argument(argument)) {
            return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
        VjWorkflowArgumentSpec copied = argument;
        if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            stored.argument_strings.emplace_back(argument.string_value, argument.string_length);
            copied.string_value = stored.argument_strings.back().c_str();
            copied.string_length = stored.argument_strings.back().size();
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
            stored.argument_strings.emplace_back(argument.string_value, argument.string_length);
            copied.string_value = stored.argument_strings.back().c_str();
            copied.string_length = stored.argument_strings.back().size();
            stored.argument_type_names.emplace_back(argument.input_type_name,
                                                    argument.input_type_name_length);
            copied.input_type_name = stored.argument_type_names.back().c_str();
            copied.input_type_name_length = stored.argument_type_names.back().size();
            stored.argument_canonical_type_names.emplace_back(
                argument.canonical_input_type_name == nullptr ? argument.input_type_name :
                    argument.canonical_input_type_name,
                argument.canonical_input_type_name == nullptr ? argument.input_type_name_length :
                    argument.canonical_input_type_name_length);
            copied.canonical_input_type_name = stored.argument_canonical_type_names.back().c_str();
            copied.canonical_input_type_name_length = stored.argument_canonical_type_names.back().size();
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
            stored.argument_strings.emplace_back(argument.string_value, argument.string_length);
            copied.string_value = stored.argument_strings.back().c_str();
            copied.string_length = stored.argument_strings.back().size();
            stored.argument_type_names.emplace_back(argument.input_type_name,
                                                    argument.input_type_name_length);
            copied.input_type_name = stored.argument_type_names.back().c_str();
            copied.input_type_name_length = stored.argument_type_names.back().size();
            stored.argument_canonical_type_names.emplace_back(
                argument.canonical_input_type_name == nullptr ? argument.input_type_name :
                    argument.canonical_input_type_name,
                argument.canonical_input_type_name == nullptr ? argument.input_type_name_length :
                    argument.canonical_input_type_name_length);
            copied.canonical_input_type_name = stored.argument_canonical_type_names.back().c_str();
            copied.canonical_input_type_name_length = stored.argument_canonical_type_names.back().size();
            stored.argument_member_paths.emplace_back(argument.member_path,
                                                      argument.member_path_length);
            copied.member_path = stored.argument_member_paths.back().c_str();
            copied.member_path_length = stored.argument_member_paths.back().size();
            stored.argument_member_type_names.emplace_back(argument.member_type_name,
                                                           argument.member_type_name_length);
            copied.member_type_name = stored.argument_member_type_names.back().c_str();
            copied.member_type_name_length = stored.argument_member_type_names.back().size();
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
            stored.argument_strings.emplace_back(argument.string_value, argument.string_length);
            copied.string_value = stored.argument_strings.back().c_str();
            copied.string_length = stored.argument_strings.back().size();
            stored.argument_type_names.emplace_back(argument.input_type_name,
                                                    argument.input_type_name_length);
            copied.input_type_name = stored.argument_type_names.back().c_str();
            copied.input_type_name_length = stored.argument_type_names.back().size();
            stored.argument_canonical_type_names.emplace_back(
                argument.canonical_input_type_name == nullptr ? argument.input_type_name :
                    argument.canonical_input_type_name,
                argument.canonical_input_type_name == nullptr ? argument.input_type_name_length :
                    argument.canonical_input_type_name_length);
            copied.canonical_input_type_name = stored.argument_canonical_type_names.back().c_str();
            copied.canonical_input_type_name_length = stored.argument_canonical_type_names.back().size();
            stored.argument_member_paths.emplace_back(argument.member_path == nullptr ? "" :
                                                          argument.member_path,
                                                      argument.member_path_length);
            copied.member_path = stored.argument_member_paths.back().empty()
                ? nullptr : stored.argument_member_paths.back().c_str();
            copied.member_path_length = stored.argument_member_paths.back().size();
            stored.argument_member_type_names.emplace_back(argument.member_type_name,
                                                           argument.member_type_name_length);
            copied.member_type_name = stored.argument_member_type_names.back().c_str();
            copied.member_type_name_length = stored.argument_member_type_names.back().size();
            stored.argument_dynamic_selector_input_names.emplace_back();
            stored.argument_dynamic_selector_member_paths.emplace_back();
            stored.argument_dynamic_selectors.emplace_back();
            auto& selector_names = stored.argument_dynamic_selector_input_names.back();
            auto& selector_paths = stored.argument_dynamic_selector_member_paths.back();
            auto& selectors = stored.argument_dynamic_selectors.back();
            selector_names.reserve(argument.dynamic_input_selector_count);
            selector_paths.reserve(argument.dynamic_input_selector_count);
            selectors.reserve(argument.dynamic_input_selector_count);
            for (size_t selector_index = 0;
                 selector_index < argument.dynamic_input_selector_count;
                 ++selector_index) {
                const VjWorkflowDynamicSelectorSpec& selector =
                    argument.dynamic_input_selectors[selector_index];
                selector_names.emplace_back(selector.input_name == nullptr ? "" :
                                                selector.input_name,
                                            selector.input_name_length);
                selector_paths.emplace_back(selector.member_path == nullptr ? "" :
                                                selector.member_path,
                                            selector.member_path_length);
            }
            for (size_t selector_index = 0; selector_index < selector_names.size();
                 ++selector_index) {
                const VjWorkflowDynamicSelectorSpec& source_selector =
                    argument.dynamic_input_selectors[selector_index];
                selectors.push_back(VjWorkflowDynamicSelectorSpec{
                    source_selector.kind,
                    selector_names[selector_index].empty()
                        ? nullptr : selector_names[selector_index].c_str(),
                    selector_names[selector_index].size(),
                    selector_paths[selector_index].empty()
                        ? nullptr : selector_paths[selector_index].c_str(),
                    selector_paths[selector_index].size()});
            }
            copied.dynamic_input_selectors = selectors.empty() ? nullptr : selectors.data();
            copied.dynamic_input_selector_count = selectors.size();
            stored.argument_dynamic_member_suffix_paths.emplace_back(
                argument.dynamic_member_suffix_path == nullptr ? "" :
                    argument.dynamic_member_suffix_path,
                argument.dynamic_member_suffix_path_length);
            copied.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths.back().empty()
                    ? nullptr : stored.argument_dynamic_member_suffix_paths.back().c_str();
            copied.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths.back().size();
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
            stored.argument_member_paths.emplace_back(argument.member_path,
                                                      argument.member_path_length);
            copied.member_path = stored.argument_member_paths.back().c_str();
            copied.member_path_length = stored.argument_member_paths.back().size();
            stored.argument_member_type_names.emplace_back(argument.member_type_name,
                                                           argument.member_type_name_length);
            copied.member_type_name = stored.argument_member_type_names.back().c_str();
            copied.member_type_name_length = stored.argument_member_type_names.back().size();
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
            stored.argument_strings.emplace_back(
                argument.string_value == nullptr ? "" : argument.string_value,
                argument.string_length);
            copied.string_value = stored.argument_strings.back().empty()
                ? nullptr : stored.argument_strings.back().c_str();
            copied.string_length = stored.argument_strings.back().size();
            stored.argument_type_names.emplace_back(
                argument.input_type_name == nullptr ? "" : argument.input_type_name,
                argument.input_type_name_length);
            copied.input_type_name = stored.argument_type_names.back().empty()
                ? nullptr : stored.argument_type_names.back().c_str();
            copied.input_type_name_length = stored.argument_type_names.back().size();
            stored.argument_member_paths.emplace_back(argument.member_path,
                                                      argument.member_path_length);
            copied.member_path = stored.argument_member_paths.back().c_str();
            copied.member_path_length = stored.argument_member_paths.back().size();
            stored.argument_dynamic_member_suffix_paths.emplace_back(
                argument.dynamic_member_suffix_path == nullptr ? "" :
                    argument.dynamic_member_suffix_path,
                argument.dynamic_member_suffix_path_length);
            copied.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths.back().empty()
                    ? nullptr : stored.argument_dynamic_member_suffix_paths.back().c_str();
            copied.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths.back().size();
            stored.argument_member_type_names.emplace_back(argument.member_type_name,
                                                           argument.member_type_name_length);
            copied.member_type_name = stored.argument_member_type_names.back().c_str();
            copied.member_type_name_length = stored.argument_member_type_names.back().size();
            stored.argument_dynamic_result_selector_input_names.emplace_back();
            stored.argument_dynamic_result_selector_member_paths.emplace_back();
            stored.argument_dynamic_result_selectors.emplace_back();
            auto& result_selector_names =
                stored.argument_dynamic_result_selector_input_names.back();
            auto& result_selector_paths =
                stored.argument_dynamic_result_selector_member_paths.back();
            auto& result_selectors = stored.argument_dynamic_result_selectors.back();
            result_selector_names.reserve(argument.dynamic_result_selector_count);
            result_selector_paths.reserve(argument.dynamic_result_selector_count);
            result_selectors.reserve(argument.dynamic_result_selector_count);
            for (size_t selector_index = 0;
                 selector_index < argument.dynamic_result_selector_count;
                 ++selector_index) {
                const VjWorkflowDynamicSelectorSpec& selector =
                    argument.dynamic_result_selectors[selector_index];
                result_selector_names.emplace_back(
                    selector.input_name == nullptr ? "" : selector.input_name,
                    selector.input_name_length);
                result_selector_paths.emplace_back(
                    selector.member_path == nullptr ? "" : selector.member_path,
                    selector.member_path_length);
                result_selectors.push_back(VjWorkflowDynamicSelectorSpec{
                    selector.kind,
                    result_selector_names.back().empty()
                        ? nullptr : result_selector_names.back().c_str(),
                    result_selector_names.back().size(),
                    result_selector_paths.back().empty()
                        ? nullptr : result_selector_paths.back().c_str(),
                    result_selector_paths.back().size()});
            }
            copied.dynamic_result_selectors = result_selectors.empty()
                ? nullptr : result_selectors.data();
            copied.dynamic_result_selector_count = result_selectors.size();
        }
        stored.arguments.push_back(copied);
    }
    size_t string_index = 0;
    size_t input_index = 0;
    size_t member_index = 0;
    size_t dynamic_member_suffix_index = 0;
    size_t dynamic_result_selector_index = 0;
    for (VjWorkflowArgumentSpec& argument : stored.arguments) {
        if (argument.kind == VJ_WORKFLOW_ARGUMENT_STRING ||
            argument.kind == VJ_WORKFLOW_ARGUMENT_JSON) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            ++string_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name = stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length = stored.argument_canonical_type_names[input_index].size();
            ++string_index;
            ++input_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name = stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length = stored.argument_canonical_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT) {
            argument.string_value = stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.canonical_input_type_name = stored.argument_canonical_type_names[input_index].c_str();
            argument.canonical_input_type_name_length = stored.argument_canonical_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].empty()
                ? nullptr : stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            argument.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].empty()
                    ? nullptr : stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].c_str();
            argument.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
            ++dynamic_member_suffix_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            ++member_index;
        } else if (argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
            argument.string_value = stored.argument_strings[string_index].empty()
                ? nullptr : stored.argument_strings[string_index].c_str();
            argument.string_length = stored.argument_strings[string_index].size();
            argument.input_type_name = stored.argument_type_names[input_index].empty()
                ? nullptr : stored.argument_type_names[input_index].c_str();
            argument.input_type_name_length = stored.argument_type_names[input_index].size();
            argument.member_path = stored.argument_member_paths[member_index].c_str();
            argument.member_path_length = stored.argument_member_paths[member_index].size();
            argument.dynamic_member_suffix_path =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].empty()
                    ? nullptr
                    : stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].c_str();
            argument.dynamic_member_suffix_path_length =
                stored.argument_dynamic_member_suffix_paths[dynamic_member_suffix_index].size();
            argument.member_type_name = stored.argument_member_type_names[member_index].c_str();
            argument.member_type_name_length =
                stored.argument_member_type_names[member_index].size();
            argument.dynamic_result_selectors =
                stored.argument_dynamic_result_selectors[dynamic_result_selector_index].empty()
                    ? nullptr
                    : stored.argument_dynamic_result_selectors[dynamic_result_selector_index].data();
            argument.dynamic_result_selector_count =
                stored.argument_dynamic_result_selectors[dynamic_result_selector_index].size();
            ++string_index;
            ++input_index;
            ++member_index;
            ++dynamic_member_suffix_index;
            ++dynamic_result_selector_index;
        }
    }
    stored.spec.binding = stored.binding.empty() ? nullptr : stored.binding.c_str();
    stored.spec.binding_length = stored.binding.size();
    stored.spec.arguments = stored.arguments.empty() ? nullptr : stored.arguments.data();
    stored.spec.argument_count = stored.arguments.size();
    auto [stored_it, inserted] = workflow->operations.emplace(operation->id, std::move(stored));
    if (!inserted) return VJ_WORKFLOW_IR_DUPLICATE_OPERATION_ID;
    for (auto& [operation_id, operation_storage] : workflow->operations) {
        (void)operation_id;
        rebind_operation_argument_storage(operation_storage);
    }
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_append_operation(VjWorkflowIr* workflow,
                                                  VjWorkflowBlockId block_id,
                                                  VjWorkflowOperationId operation_id) {
    if (workflow == nullptr) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto block_it = workflow->blocks.find(block_id);
    if (block_it == workflow->blocks.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_BLOCK;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    if (operation_it->second.owner != VJ_WORKFLOW_INVALID_ID) {
        return VJ_WORKFLOW_IR_OPERATION_ALREADY_OWNED;
    }
    operation_it->second.owner = block_id;
    block_it->second.operations.push_back(operation_id);
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_add_child_block(VjWorkflowIr* workflow,
                                                 VjWorkflowOperationId operation_id,
                                                 VjWorkflowChildBlockRole role,
                                                 VjWorkflowBlockId block_id) {
    if (workflow == nullptr || !valid_role(role)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    if (!workflow->blocks.contains(block_id)) {
        return VJ_WORKFLOW_IR_UNKNOWN_BLOCK;
    }
    operation_it->second.children.push_back(VjWorkflowChildBlock{
        role, block_id, nullptr, 0});
    if (role == VJ_WORKFLOW_CHILD_CATCH) {
        operation_it->second.catch_type_names.emplace_back();
    }
    rebind_operation_argument_storage(operation_it->second);
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_set_catch_type(
    VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    size_t catch_index, const char* type_name, size_t type_name_length) {
    if (workflow == nullptr || (type_name == nullptr) != (type_name_length == 0)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end() ||
        operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_TRY) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    size_t current_index = 0;
    size_t child_index = 0;
    for (; child_index < operation_it->second.children.size(); ++child_index) {
        if (operation_it->second.children[child_index].role != VJ_WORKFLOW_CHILD_CATCH) continue;
        if (current_index == catch_index) break;
        ++current_index;
    }
    if (child_index == operation_it->second.children.size()) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    if (operation_it->second.catch_type_names.size() <= catch_index) {
        operation_it->second.catch_type_names.resize(catch_index + 1);
    }
    operation_it->second.catch_type_names[catch_index].assign(
        type_name == nullptr ? "" : type_name, type_name_length);
    rebind_operation_argument_storage(operation_it->second);
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_add_choice_arm(VjWorkflowIr* workflow,
                                                VjWorkflowOperationId operation_id,
                                                const VjWorkflowChoiceArm* arm) {
    if (workflow == nullptr || arm == nullptr || arm->block_id == VJ_WORKFLOW_INVALID_ID ||
        ((arm->binding == nullptr) != (arm->binding_length == 0)) ||
        (!arm->is_else && arm->binding_length == 0 && arm->condition_operation_id == 0) ||
        (!arm->is_else && arm->binding_length != 0 && arm->condition_operation_id != 0) ||
        (arm->is_else && (arm->binding_length != 0 || arm->condition_operation_id != 0))) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    if (operation_it->second.spec.kind != VJ_WORKFLOW_OPERATION_CHOOSE) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    if (!workflow->blocks.contains(arm->block_id)) {
        return VJ_WORKFLOW_IR_UNKNOWN_BLOCK;
    }
    Operation& operation = operation_it->second;
    if (arm->arm_index != operation.choice_arms.size()) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    operation.choice_arm_bindings.emplace_back(arm->binding == nullptr ? "" : arm->binding,
                                               arm->binding_length);
    VjWorkflowChoiceArm stored = *arm;
    stored.binding = nullptr;
    stored.binding_length = arm->is_else ? 0 : arm->binding_length;
    operation.choice_arms.push_back(stored);
    for (size_t index = 0; index < operation.choice_arms.size(); ++index) {
        VjWorkflowChoiceArm& current = operation.choice_arms[index];
        current.binding = current.is_else || current.condition_operation_id != 0
                              ? nullptr
                              : operation.choice_arm_bindings[index].c_str();
        current.binding_length = current.is_else || current.condition_operation_id != 0
                                    ? 0
                                    : operation.choice_arm_bindings[index].size();
    }
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_set_map_spec(VjWorkflowIr* workflow,
                                               VjWorkflowOperationId operation_id,
                                               const VjWorkflowMapSpec* spec) {
    if (workflow == nullptr || spec == nullptr ||
        (spec->result_binding == nullptr) != (spec->result_binding_length == 0)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    if (operation->second.spec.kind != VJ_WORKFLOW_OPERATION_MAP) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    operation->second.map_result_binding.assign(spec->result_binding, spec->result_binding_length);
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_get_map_spec(const VjWorkflowIr* workflow,
                                               VjWorkflowOperationId operation_id,
                                               VjWorkflowMapSpec* out_spec) {
    if (workflow == nullptr || out_spec == nullptr) return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    if (operation->second.spec.kind != VJ_WORKFLOW_OPERATION_MAP ||
        operation->second.map_result_binding.empty()) return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    out_spec->result_binding = operation->second.map_result_binding.c_str();
    out_spec->result_binding_length = operation->second.map_result_binding.size();
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_set_reduce_spec(VjWorkflowIr* workflow,
                                                  VjWorkflowOperationId operation_id,
                                                  const VjWorkflowReduceSpec* spec) {
    if (workflow == nullptr || spec == nullptr ||
        (spec->reducer_binding == nullptr) != (spec->reducer_binding_length == 0) ||
        (spec->result_binding == nullptr) != (spec->result_binding_length == 0)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    if (operation->second.spec.kind != VJ_WORKFLOW_OPERATION_REDUCE) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    operation->second.reduce_reducer_binding.assign(spec->reducer_binding, spec->reducer_binding_length);
    operation->second.reduce_result_binding.assign(spec->result_binding, spec->result_binding_length);
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_get_reduce_spec(const VjWorkflowIr* workflow,
                                                  VjWorkflowOperationId operation_id,
                                                  VjWorkflowReduceSpec* out_spec) {
    if (workflow == nullptr || out_spec == nullptr) return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    if (operation->second.spec.kind != VJ_WORKFLOW_OPERATION_REDUCE ||
        operation->second.reduce_reducer_binding.empty() ||
        operation->second.reduce_result_binding.empty()) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    out_spec->reducer_binding = operation->second.reduce_reducer_binding.c_str();
    out_spec->reducer_binding_length = operation->second.reduce_reducer_binding.size();
    out_spec->result_binding = operation->second.reduce_result_binding.c_str();
    out_spec->result_binding_length = operation->second.reduce_result_binding.size();
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_set_activity_spec(
    VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    const VjWorkflowActivitySpec* spec) {
    if (workflow == nullptr || spec == nullptr ||
        (spec->effect == nullptr) != (spec->effect_length == 0) ||
        spec->result_type_name == nullptr || spec->result_type_name_length == 0 ||
        (spec->parameter_count == 0) != (spec->parameter_type_names == nullptr) ||
        (spec->parameter_count == 0) != (spec->parameter_type_name_lengths == nullptr)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    if (operation->second.spec.kind != VJ_WORKFLOW_OPERATION_TASK) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    for (size_t index = 0; index < spec->parameter_count; ++index) {
        if (spec->parameter_type_names[index] == nullptr ||
            spec->parameter_type_name_lengths[index] == 0) {
            return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
    }
    Operation& stored = operation->second;
    stored.activity_effect.assign(spec->effect == nullptr ? "" : spec->effect,
                                  spec->effect_length);
    stored.activity_result_type.assign(spec->result_type_name,
                                       spec->result_type_name_length);
    const bool canonical_result_present = spec->canonical_result_type_name != nullptr;
    if (!canonical_result_present && spec->canonical_result_type_name_length != 0) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const char* canonical_result = canonical_result_present
        ? spec->canonical_result_type_name : spec->result_type_name;
    const size_t canonical_result_length = canonical_result_present
        ? spec->canonical_result_type_name_length : spec->result_type_name_length;
    const bool canonical_parameters_present =
        spec->canonical_parameter_type_names != nullptr ||
        spec->canonical_parameter_type_name_lengths != nullptr;
    if (canonical_parameters_present &&
        (spec->canonical_parameter_type_names == nullptr ||
         spec->canonical_parameter_type_name_lengths == nullptr)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const char* const* canonical_parameter_names = canonical_parameters_present
        ? spec->canonical_parameter_type_names : spec->parameter_type_names;
    const size_t* canonical_parameter_lengths = canonical_parameters_present
        ? spec->canonical_parameter_type_name_lengths : spec->parameter_type_name_lengths;
    if (canonical_result == nullptr || canonical_result_length == 0 ||
        (spec->parameter_count == 0) != (canonical_parameter_names == nullptr) ||
        (spec->parameter_count == 0) != (canonical_parameter_lengths == nullptr)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    stored.activity_canonical_result_type.assign(canonical_result, canonical_result_length);
    stored.activity_parameter_types.clear();
    stored.activity_parameter_types.reserve(spec->parameter_count);
    stored.activity_canonical_parameter_types.clear();
    stored.activity_canonical_parameter_types.reserve(spec->parameter_count);
    for (size_t index = 0; index < spec->parameter_count; ++index) {
        const char* canonical_parameter = canonical_parameter_names[index];
        const size_t canonical_parameter_length = canonical_parameter_lengths[index];
        if (canonical_parameter == nullptr || canonical_parameter_length == 0) {
            return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
        stored.activity_parameter_types.emplace_back(spec->parameter_type_names[index],
                                                     spec->parameter_type_name_lengths[index]);
        stored.activity_canonical_parameter_types.emplace_back(
            canonical_parameter, canonical_parameter_length);
    }
    stored.activity_parameter_type_names.clear();
    stored.activity_parameter_type_lengths.clear();
    stored.activity_parameter_type_names.reserve(spec->parameter_count);
    stored.activity_parameter_type_lengths.reserve(spec->parameter_count);
    for (const std::string& type : stored.activity_parameter_types) {
        stored.activity_parameter_type_names.push_back(type.c_str());
        stored.activity_parameter_type_lengths.push_back(type.size());
    }
    stored.activity_canonical_parameter_type_names.clear();
    stored.activity_canonical_parameter_type_lengths.clear();
    for (const std::string& type : stored.activity_canonical_parameter_types) {
        stored.activity_canonical_parameter_type_names.push_back(type.c_str());
        stored.activity_canonical_parameter_type_lengths.push_back(type.size());
    }
    stored.activity_host_bound = spec->host_bound;
    stored.has_activity_spec = true;
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_get_activity_spec(
    const VjWorkflowIr* workflow, VjWorkflowOperationId operation_id,
    VjWorkflowActivitySpec* out_spec) {
    if (workflow == nullptr || out_spec == nullptr) return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    const auto operation = workflow->operations.find(operation_id);
    if (operation == workflow->operations.end()) return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    const Operation& stored = operation->second;
    if (stored.spec.kind != VJ_WORKFLOW_OPERATION_TASK || !stored.has_activity_spec) {
        return VJ_WORKFLOW_IR_INVALID_OPERATION_SHAPE;
    }
    out_spec->effect = stored.activity_effect.empty() ? nullptr : stored.activity_effect.c_str();
    out_spec->effect_length = stored.activity_effect.size();
    out_spec->result_type_name = stored.activity_result_type.c_str();
    out_spec->result_type_name_length = stored.activity_result_type.size();
    out_spec->parameter_type_names = stored.activity_parameter_type_names.empty()
        ? nullptr : stored.activity_parameter_type_names.data();
    out_spec->parameter_type_name_lengths = stored.activity_parameter_type_lengths.empty()
        ? nullptr : stored.activity_parameter_type_lengths.data();
    out_spec->parameter_count = stored.activity_parameter_types.size();
    out_spec->host_bound = stored.activity_host_bound;
    out_spec->canonical_result_type_name = stored.activity_canonical_result_type.c_str();
    out_spec->canonical_result_type_name_length = stored.activity_canonical_result_type.size();
    out_spec->canonical_parameter_type_names =
        stored.activity_canonical_parameter_type_names.empty()
            ? nullptr : stored.activity_canonical_parameter_type_names.data();
    out_spec->canonical_parameter_type_name_lengths =
        stored.activity_canonical_parameter_type_lengths.empty()
            ? nullptr : stored.activity_canonical_parameter_type_lengths.data();
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_add_schema(
    VjWorkflowIr* workflow, const VjWorkflowSchemaSpec* schema) {
    if (workflow == nullptr || schema == nullptr || schema->name == nullptr ||
        schema->name_length == 0 ||
        (schema->field_count == 0) != (schema->fields == nullptr)) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    for (const Schema& existing : workflow->schemas) {
        if (existing.name.size() == schema->name_length &&
            std::memcmp(existing.name.data(), schema->name, schema->name_length) == 0) {
            return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
    }
    for (size_t index = 0; index < schema->field_count; ++index) {
        const VjWorkflowSchemaFieldSpec& field = schema->fields[index];
        if (field.name == nullptr || field.name_length == 0 || field.type_name == nullptr ||
            field.type_name_length == 0) {
            return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
        }
        for (size_t prior = 0; prior < index; ++prior) {
            if (schema->fields[prior].name_length == field.name_length &&
                std::memcmp(schema->fields[prior].name, field.name, field.name_length) == 0) {
                return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
            }
        }
    }

    workflow->schemas.emplace_back();
    Schema& stored = workflow->schemas.back();
    stored.name.assign(schema->name, schema->name_length);
    stored.field_names.reserve(schema->field_count);
    stored.field_types.reserve(schema->field_count);
    for (size_t index = 0; index < schema->field_count; ++index) {
        stored.field_names.emplace_back(schema->fields[index].name,
                                        schema->fields[index].name_length);
        stored.field_types.emplace_back(schema->fields[index].type_name,
                                        schema->fields[index].type_name_length);
    }
    stored.fields.reserve(schema->field_count);
    for (size_t index = 0; index < schema->field_count; ++index) {
        stored.fields.push_back(VjWorkflowSchemaFieldSpec{
            stored.field_names[index].c_str(), stored.field_names[index].size(),
            stored.field_types[index].c_str(), stored.field_types[index].size()});
    }
    return VJ_WORKFLOW_IR_OK;
}

size_t vj_workflow_ir_schema_count(const VjWorkflowIr* workflow) {
    return workflow == nullptr ? 0 : workflow->schemas.size();
}

VjWorkflowIrError vj_workflow_ir_schema_at(
    const VjWorkflowIr* workflow, size_t index, VjWorkflowSchemaSpec* out_schema) {
    if (workflow == nullptr || out_schema == nullptr) return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    if (index >= workflow->schemas.size()) return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    const Schema& stored = workflow->schemas[index];
    *out_schema = VjWorkflowSchemaSpec{
        stored.name.c_str(), stored.name.size(),
        stored.fields.empty() ? nullptr : stored.fields.data(), stored.fields.size()};
    return VJ_WORKFLOW_IR_OK;
}

VjWorkflowIrError vj_workflow_ir_find_schema(
    const VjWorkflowIr* workflow, const char* name, size_t name_length,
    VjWorkflowSchemaSpec* out_schema) {
    if (workflow == nullptr || name == nullptr || name_length == 0 || out_schema == nullptr) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    for (size_t index = 0; index < workflow->schemas.size(); ++index) {
        const Schema& stored = workflow->schemas[index];
        if (stored.name.size() == name_length &&
            std::memcmp(stored.name.data(), name, name_length) == 0) {
            return vj_workflow_ir_schema_at(workflow, index, out_schema);
        }
    }
    return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
}

VjWorkflowValidationResult vj_workflow_ir_validate(const VjWorkflowIr* workflow) {
    if (workflow == nullptr) {
        return result(VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    }
    if (workflow->root_block == VJ_WORKFLOW_INVALID_ID) {
        return result(VJ_WORKFLOW_IR_ROOT_NOT_SET);
    }
    if (!validate_schemas_and_uses(workflow)) {
        return result(VJ_WORKFLOW_IR_INVALID_ARGUMENT);
    }
    std::unordered_set<VjWorkflowBlockId> visiting;
    std::unordered_set<VjWorkflowBlockId> visited;
    std::unordered_set<VjWorkflowOperationId> visited_operations;
    const VjWorkflowValidationResult traversal =
        validate_block(workflow, workflow->root_block, true,
                       &visiting, &visited, &visited_operations);
    if (traversal.error != VJ_WORKFLOW_IR_OK) {
        return traversal;
    }
    if (visited.size() != workflow->blocks.size()) {
        for (const auto& entry : workflow->blocks) {
            if (!visited.contains(entry.first)) {
                return result(VJ_WORKFLOW_IR_UNREACHABLE_BLOCK, entry.first);
            }
        }
    }
    if (visited_operations.size() != workflow->operations.size()) {
        for (const auto& entry : workflow->operations) {
            if (!visited_operations.contains(entry.first)) {
                return result(VJ_WORKFLOW_IR_UNREACHABLE_OPERATION,
                              VJ_WORKFLOW_INVALID_ID, entry.first);
            }
        }
    }
    return result(VJ_WORKFLOW_IR_OK);
}

VjWorkflowBlockId vj_workflow_ir_root_block(const VjWorkflowIr* workflow) {
    return workflow == nullptr ? VJ_WORKFLOW_INVALID_ID : workflow->root_block;
}

size_t vj_workflow_ir_block_operation_count(const VjWorkflowIr* workflow,
                                            VjWorkflowBlockId block_id) {
    if (workflow == nullptr) {
        return 0;
    }
    const auto block_it = workflow->blocks.find(block_id);
    return block_it == workflow->blocks.end() ? 0 : block_it->second.operations.size();
}

VjWorkflowOperationId vj_workflow_ir_block_operation_at(const VjWorkflowIr* workflow,
                                                        VjWorkflowBlockId block_id,
                                                        size_t index) {
    if (workflow == nullptr) {
        return VJ_WORKFLOW_INVALID_ID;
    }
    const auto block_it = workflow->blocks.find(block_id);
    if (block_it == workflow->blocks.end() || index >= block_it->second.operations.size()) {
        return VJ_WORKFLOW_INVALID_ID;
    }
    return block_it->second.operations[index];
}

VjWorkflowIrError vj_workflow_ir_get_operation_spec(const VjWorkflowIr* workflow,
                                                    VjWorkflowOperationId operation_id,
                                                    VjWorkflowOperationSpec* out_spec) {
    if (workflow == nullptr || out_spec == nullptr) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    *out_spec = operation_it->second.spec;
    out_spec->binding = operation_it->second.binding.empty() ? nullptr : operation_it->second.binding.c_str();
    out_spec->binding_length = operation_it->second.binding.size();
    out_spec->arguments = operation_it->second.arguments.empty()
        ? nullptr : operation_it->second.arguments.data();
    out_spec->argument_count = operation_it->second.arguments.size();
    return VJ_WORKFLOW_IR_OK;
}

size_t vj_workflow_ir_operation_child_count(const VjWorkflowIr* workflow,
                                            VjWorkflowOperationId operation_id) {
    if (workflow == nullptr) {
        return 0;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    return operation_it == workflow->operations.end() ? 0 : operation_it->second.children.size();
}

VjWorkflowIrError vj_workflow_ir_operation_child_at(const VjWorkflowIr* workflow,
                                                    VjWorkflowOperationId operation_id,
                                                    size_t index,
                                                    VjWorkflowChildBlock* out_child) {
    if (workflow == nullptr || out_child == nullptr) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    if (index >= operation_it->second.children.size()) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    *out_child = operation_it->second.children[index];
    return VJ_WORKFLOW_IR_OK;
}

size_t vj_workflow_ir_choice_arm_count(const VjWorkflowIr* workflow,
                                       VjWorkflowOperationId operation_id) {
    if (workflow == nullptr) {
        return 0;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    return operation_it == workflow->operations.end() ? 0 : operation_it->second.choice_arms.size();
}

VjWorkflowIrError vj_workflow_ir_choice_arm_at(const VjWorkflowIr* workflow,
                                                VjWorkflowOperationId operation_id,
                                                size_t index,
                                                VjWorkflowChoiceArm* out_arm) {
    if (workflow == nullptr || out_arm == nullptr) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    const auto operation_it = workflow->operations.find(operation_id);
    if (operation_it == workflow->operations.end()) {
        return VJ_WORKFLOW_IR_UNKNOWN_OPERATION;
    }
    if (index >= operation_it->second.choice_arms.size()) {
        return VJ_WORKFLOW_IR_INVALID_ARGUMENT;
    }
    *out_arm = operation_it->second.choice_arms[index];
    return VJ_WORKFLOW_IR_OK;
}
