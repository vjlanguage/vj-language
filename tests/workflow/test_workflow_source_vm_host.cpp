#include "../parser/llstar_test_helpers.h"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wmissing-field-initializers"
#endif

#include <cassert>
#include <cmath>
#include <cstring>

namespace {

ASTProgram* parse(Arena* arena, const char* source) {
    LLStarParser* parser = llstar_parser_create(source, arena);
    assert(parser != nullptr);
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    assert(program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return program;
}

struct Host {
    uint64_t item_count = 3;
    uint64_t resolved_count = 0;
    uint64_t input_count = 0;
    bool incompatible_string_input = false;
    bool incompatible_array_input = false;
    bool wrong_array_shape = false;
    uint32_t invalid_int_array_mode = 0;
    uint32_t invalid_fixed_int_array_mode = 0;
    uint32_t invalid_fixed_nested_int_array_mode = 0;
    uint32_t invalid_float_array_mode = 0;
    uint32_t invalid_bool_array_mode = 0;
    uint32_t invalid_string_array_mode = 0;
    uint32_t invalid_object_array_mode = 0;
    uint32_t invalid_nested_int_array_mode = 0;
    uint32_t invalid_nested_float_array_mode = 0;
    uint32_t named_schema_input_mode = 0;
    uint32_t named_schema_array_input_mode = 0;
    uint64_t activity_count = 0;
    uint64_t output_count = 0;
    bool expect_scalar_dynamic_result = false;
    int64_t expected_consume_value = 42;
    double expected_consume_float = 23.5;
    bool expected_consume_boolean = true;
    bool reject_activity = false;
    bool wrong_activity_result = false;
};

static bool check_dynamic_object_member_sink(const char* name, size_t name_length,
                                             const VjWorkflowArgumentSpec* value) {
    if (name == nullptr || value == nullptr || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != 1) return false;
    if (name_length == 5 && std::memcmp(name, "value", 5) == 0) {
        return value->string_value[0] == '7';
    }
    if (name_length == 4 && std::memcmp(name, "item", 4) == 0) {
        return value->string_value[0] == '8';
    }
    if (name_length == 8 && std::memcmp(name, "packaged", 8) == 0) {
        return value->string_value[0] == '7';
    }
    return false;
}

struct ParallelFailureHost {
    uint64_t sibling_activity_count = 0;
};

bool execute_parallel_failure_activity(
    void* raw_context, const VjWorkflowOperationSpec* operation,
    const VjWorkflowActivitySpec* activity,
    const VjWorkflowArgumentSpec* /*arguments*/, size_t argument_count,
    VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<ParallelFailureHost*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        argument_count != 0 || out_result != nullptr || !activity->host_bound ||
        activity->effect_length != std::strlen("external") ||
        std::memcmp(activity->effect, "external", activity->effect_length) != 0) {
        return false;
    }
    if (operation->binding_length == std::strlen("failFirst") &&
        std::memcmp(operation->binding, "failFirst", operation->binding_length) == 0) {
        return false;
    }
    if (operation->binding_length == std::strlen("parallelSibling") &&
        std::memcmp(operation->binding, "parallelSibling", operation->binding_length) == 0) {
        ++host->sibling_activity_count;
        return true;
    }
    return false;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments == nullptr || argument_count != 1 || host->reject_activity ||
        activity->effect_length != std::strlen("external") ||
        std::memcmp(activity->effect, "external", activity->effect_length) != 0 ||
        !activity->host_bound || activity->parameter_count != 1) return false;
    if (operation->binding_length == std::strlen("consumeObject") &&
        std::memcmp(operation->binding, "consumeObject", operation->binding_length) == 0) {
        const char* expected = "{\"value\":41}";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexed") &&
        std::memcmp(operation->binding, "consumeIndexed", operation->binding_length) == 0) {
        const char* expected = "42";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexedTriple") &&
        std::memcmp(operation->binding, "consumeIndexedTriple", operation->binding_length) == 0) {
        const char* expected = "47";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexedKeyFirst") &&
        std::memcmp(operation->binding, "consumeIndexedKeyFirst",
                    operation->binding_length) == 0) {
        const char* expected = "{\"value\":43}";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexedKeyFirstNested") &&
        std::memcmp(operation->binding, "consumeIndexedKeyFirstNested",
                    operation->binding_length) == 0) {
        const char* expected = "44";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexedKeyFirstContainer") &&
        std::memcmp(operation->binding, "consumeIndexedKeyFirstContainer",
                    operation->binding_length) == 0) {
        const char* expected = "45";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeIndexedKeyFirstContainerNested") &&
        std::memcmp(operation->binding, "consumeIndexedKeyFirstContainerNested",
                    operation->binding_length) == 0) {
        const char* expected = "46";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("normalizeCustomer") &&
        std::memcmp(operation->binding, "normalizeCustomer",
                    operation->binding_length) == 0) {
        const char* customer =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(customer) ||
            std::memcmp(arguments[0].string_value, customer,
                        arguments[0].string_length) != 0 || out_result == nullptr) {
            return false;
        }
        ++host->activity_count;
        if (host->wrong_activity_result) {
            const char* wrong =
                "{\"id\":41,\"active\":true,\"address\":{\"city\":7},"
                "\"tags\":[\"priority\"]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, wrong, std::strlen(wrong)};
        } else {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, customer,
                std::strlen(customer)};
        }
        return true;
    }
    if (operation->binding_length == std::strlen("normalizeCustomers") &&
        std::memcmp(operation->binding, "normalizeCustomers",
                    operation->binding_length) == 0) {
        const char* customers =
            "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}]";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(customers) ||
            std::memcmp(arguments[0].string_value, customers,
                        arguments[0].string_length) != 0 || out_result == nullptr) {
            return false;
        }
        ++host->activity_count;
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, customers,
            std::strlen(customers)};
        return true;
    }
    if (operation->binding_length == std::strlen("normalizeEnvelope") &&
        std::memcmp(operation->binding, "normalizeEnvelope",
                    operation->binding_length) == 0) {
        const char* envelope = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(envelope) ||
            std::memcmp(arguments[0].string_value, envelope,
                        arguments[0].string_length) != 0 || out_result == nullptr) {
            return false;
        }
        ++host->activity_count;
        if (host->wrong_activity_result) {
            const char* wrong = "{\"value\":{\"id\":\"bad\"},\"history\":[]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, wrong, std::strlen(wrong)};
        } else {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, envelope,
                std::strlen(envelope)};
        }
        return true;
    }
    if (operation->binding_length == std::strlen("normalizeTree") &&
        std::memcmp(operation->binding, "normalizeTree",
                    operation->binding_length) == 0) {
        const char* tree =
            "{\"value\":41,\"children\":[{\"value\":40,\"children\":[]}]}";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(tree) ||
            std::memcmp(arguments[0].string_value, tree,
                        arguments[0].string_length) != 0 || out_result == nullptr) {
            return false;
        }
        ++host->activity_count;
        const char* result = host->wrong_activity_result
            ? "{\"value\":41,\"children\":[{\"value\":\"bad\",\"children\":[]}]}"
            : tree;
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, result, std::strlen(result)};
        return true;
    }
    if (operation->binding_length == std::strlen("normalizeFixedShape") &&
        std::memcmp(operation->binding, "normalizeFixedShape",
                    operation->binding_length) == 0) {
        const char* shape =
            "{\"points\":[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4}],"
            "\"rows\":[[1,2],[3,4]]}";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(shape) ||
            std::memcmp(arguments[0].string_value, shape,
                        arguments[0].string_length) != 0 || out_result == nullptr) {
            return false;
        }
        ++host->activity_count;
        const char* result = host->wrong_activity_result
            ? "{\"points\":[{\"x\":1,\"y\":2}],\"rows\":[[1,2],[3,4]]}"
            : shape;
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, result, std::strlen(result)};
        return true;
    }
    if (operation->binding_length == std::strlen("produceFloat") &&
        std::memcmp(operation->binding, "produceFloat", operation->binding_length) == 0) {
        if (out_result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[0].integer_value != 2) return false;
        ++host->activity_count;
        *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 2.5};
        return true;
    }
    if (operation->binding_length == std::strlen("produceBool") &&
        std::memcmp(operation->binding, "produceBool", operation->binding_length) == 0) {
        if (out_result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
            arguments[0].integer_value != 2) return false;
        ++host->activity_count;
        *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        return true;
    }
    if (operation->binding_length == std::strlen("consume") &&
        std::memcmp(operation->binding, "consume", operation->binding_length) == 0 &&
        activity->parameter_type_name_lengths[0] == std::strlen("any") &&
        std::memcmp(activity->parameter_type_names[0], "any",
                    activity->parameter_type_name_lengths[0]) == 0) {
        const char* expected = "{\"value\":41}";
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (activity->parameter_type_name_lengths[0] == std::strlen("float") &&
        std::memcmp(activity->parameter_type_names[0], "float",
                    activity->parameter_type_name_lengths[0]) == 0) {
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(arguments[0].float_value - host->expected_consume_float) < 1e-9;
    }
    if (activity->parameter_type_name_lengths[0] == std::strlen("bool") &&
        std::memcmp(activity->parameter_type_names[0], "bool",
                    activity->parameter_type_name_lengths[0]) == 0) {
        ++host->activity_count;
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
               arguments[0].boolean_value == host->expected_consume_boolean;
    }
    if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    ++host->activity_count;
    if ((operation->binding_length == std::strlen("consume") &&
         std::memcmp(operation->binding, "consume", operation->binding_length) == 0) ||
        (operation->binding_length == std::strlen("consumeInt") &&
         std::memcmp(operation->binding, "consumeInt", operation->binding_length) == 0)) {
        return out_result == nullptr &&
               arguments[0].integer_value == host->expected_consume_value;
    }
    if (operation->binding_length == std::strlen("erp.orders.notify") &&
        std::memcmp(operation->binding, "erp.orders.notify",
                    operation->binding_length) == 0) {
        return out_result == nullptr &&
               (arguments[0].integer_value == 7 || arguments[0].integer_value == 42);
    }
    if (out_result == nullptr ||
        operation->binding_length != std::strlen("erp.orders.normalize") ||
        std::memcmp(operation->binding, "erp.orders.normalize",
                    operation->binding_length) != 0) return false;
    if (host->wrong_activity_result) {
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
    } else {
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_INTEGER, arguments[0].integer_value + 40};
    }
    return true;
}

bool emit_dynamic_result_output(void* raw_context, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const char* expected = host != nullptr && host->expect_scalar_dynamic_result
        ? "42" : "{\"value\":42,\"label\":\"ready\"}";
    if (host == nullptr || name == nullptr || value == nullptr || name_length != 8 ||
        std::memcmp(name, "selected", 8) != 0 || value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
        value->string_value == nullptr || value->string_length != std::strlen(expected) ||
        std::memcmp(value->string_value, expected, value->string_length) != 0) {
        return false;
    }
    ++host->output_count;
    return true;
}

bool emit_activity_result_sink(void* raw_context, const char* name, size_t name_length,
                               const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr) return false;
    if (name_length == std::strlen("floatValue") &&
        std::memcmp(name, "floatValue", name_length) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT || value->float_value != 4.0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("boolValue") &&
        std::memcmp(name, "boolValue", name_length) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localResult") &&
        std::memcmp(name, "localResult", name_length) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER || value->integer_value != 7) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localPublished") &&
        std::memcmp(name, "localPublished", name_length) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_FLOAT || value->float_value != 2.5) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localPackaged") &&
        std::memcmp(name, "localPackaged", name_length) == 0) {
        if (value->kind != VJ_WORKFLOW_ARGUMENT_BOOLEAN || !value->boolean_value) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localObject") &&
        std::memcmp(name, "localObject", name_length) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localArray") &&
        std::memcmp(name, "localArray", name_length) == 0) {
        constexpr const char expected[] = "[7,8]";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localTuple") &&
        std::memcmp(name, "localTuple", name_length) == 0) {
        constexpr const char expected[] = "[true,\"ready\"]";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("localAggregate") &&
        std::memcmp(name, "localAggregate", name_length) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("inputObject") &&
        std::memcmp(name, "inputObject", name_length) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("inputPublished") &&
        std::memcmp(name, "inputPublished", name_length) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("inputPackaged") &&
        std::memcmp(name, "inputPackaged", name_length) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            value->string_length != sizeof(expected) - 1 ||
            std::memcmp(value->string_value, expected, sizeof(expected) - 1) != 0) return false;
        ++host->output_count;
        return true;
    }
    if (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
        (value->integer_value != 42 && value->integer_value != 43)) return false;
    if (name_length == std::strlen("produced") &&
        std::memcmp(name, "produced", name_length) == 0) {
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("published") &&
        std::memcmp(name, "published", name_length) == 0) {
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("packaged") &&
        std::memcmp(name, "packaged", name_length) == 0) {
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("producedPlus") &&
        std::memcmp(name, "producedPlus", name_length) == 0) {
        if (value->integer_value != 43) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("publishedPlus") &&
        std::memcmp(name, "publishedPlus", name_length) == 0) {
        if (value->integer_value != 43) return false;
        ++host->output_count;
        return true;
    }
    if (name_length == std::strlen("packagedPlus") &&
        std::memcmp(name, "packagedPlus", name_length) == 0) {
        if (value->integer_value != 43) return false;
        ++host->output_count;
        return true;
    }
    return false;
}

bool emit_dynamic_object_member_sink(void* raw_context, const char* name, size_t name_length,
                                     const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (!check_dynamic_object_member_sink(name, name_length, value)) return false;
    ++host->output_count;
    return true;
}

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    const auto* host = static_cast<const Host*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           operation->kind == VJ_WORKFLOW_OPERATION_MAP &&
           operation->binding_length == std::strlen("records") &&
           std::memcmp(operation->binding, "records", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        iteration_index >= host->item_count) {
        return false;
    }
    *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                       static_cast<int64_t>(iteration_index + 2), 0.0, false,
                                       nullptr, 0};
    ++host->resolved_count;
    return true;
}

bool resolve_local_input_payload(void* raw_context, const char* input_name,
                                 size_t input_name_length, const char* type_name,
                                 size_t type_name_length, VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    static constexpr const char input[] = "payload";
    static constexpr const char type[] = "object";
    static constexpr const char value[] = "{\"value\":7,\"label\":\"ready\"}";
    if (host == nullptr || out_value == nullptr || input_name == nullptr || type_name == nullptr ||
        input_name_length != sizeof(input) - 1 || std::memcmp(input_name, input, sizeof(input) - 1) != 0 ||
        type_name_length != sizeof(type) - 1 || std::memcmp(type_name, type, sizeof(type) - 1) != 0) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{
        VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, sizeof(value) - 1};
    ++host->input_count;
    return true;
}

bool resolve_input(void* raw_context, const char* input_name, size_t input_name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || input_name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    if (input_name_length == std::strlen("indexedPayload") &&
        std::memcmp(input_name, "indexedPayload", input_name_length) == 0 &&
        type_name_length == std::strlen("object") &&
        std::memcmp(type_name, "object", type_name_length) == 0) {
        const char* value =
            "{\"history\":[{\"payload\":{\"customer\":{\"value\":42}}}],"
            "\"deepHistory\":[{\"items\":[{\"rows\":[{\"payload\":{\"customer\":{\"value\":47}}}]}]}],"
            "\"customer\":[{\"value\":43}],"
            "\"cube\":[[[{\"value\":44}]]],"
            "\"nested\":{\"items\":[{\"value\":45}]},"
            "\"deepNested\":{\"items\":[[[{\"value\":46}]]]}}";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("indexPosition") &&
        std::memcmp(input_name, "indexPosition", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("indexField") &&
        std::memcmp(input_name, "indexField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "customer", 8};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("resultPosition") &&
        std::memcmp(input_name, "resultPosition", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("resultField") &&
        std::memcmp(input_name, "resultField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "items", 5};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("mixedResultField") &&
        std::memcmp(input_name, "mixedResultField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "customer", 8};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("keyIndexField") &&
        std::memcmp(input_name, "keyIndexField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "items", 5};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("keyKeyFirst") &&
        std::memcmp(input_name, "keyKeyFirst", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "groups", 6};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("keyKeySecond") &&
        std::memcmp(input_name, "keyKeySecond", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "ready", 5};
        ++host->input_count;
        return true;
    }
    if ((input_name_length == std::strlen("keyIndexPosition") &&
         std::memcmp(input_name, "keyIndexPosition", input_name_length) == 0) ||
        (input_name_length == std::strlen("keyIndexOther") &&
         std::memcmp(input_name, "keyIndexOther", input_name_length) == 0)) {
        if (type_name_length != std::strlen("int") ||
            std::memcmp(type_name, "int", type_name_length) != 0) return false;
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("resultOther") &&
        std::memcmp(input_name, "resultOther", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("resultTail") &&
        std::memcmp(input_name, "resultTail", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "value", 5};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("nestedField") &&
        std::memcmp(input_name, "nestedField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "cube", 4};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("containerField") &&
        std::memcmp(input_name, "containerField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "nested", 6};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("deepContainerField") &&
        std::memcmp(input_name, "deepContainerField", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "deepNested", 10};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("indexLayer") &&
        std::memcmp(input_name, "indexLayer", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("indexColumn") &&
        std::memcmp(input_name, "indexColumn", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("customer") &&
        std::memcmp(input_name, "customer", input_name_length) == 0 &&
        type_name_length == std::strlen("Customer") &&
        std::memcmp(type_name, "Customer", type_name_length) == 0) {
        const char* value =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}";
        if (host->named_schema_input_mode == 1) {
            value = "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"}}";
        } else if (host->named_schema_input_mode == 2) {
            value =
                "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
                "\"tags\":[\"priority\"],\"extra\":1}";
        } else if (host->named_schema_input_mode == 3) {
            value =
                "{\"id\":41,\"active\":true,\"address\":{\"city\":7},"
                "\"tags\":[\"priority\"]}";
        } else if (host->named_schema_input_mode == 4) {
            value =
                "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
                "\"tags\":[\"priority\",7]}";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("customers") &&
        std::memcmp(input_name, "customers", input_name_length) == 0 &&
        type_name_length == std::strlen("[Customer]") &&
        std::memcmp(type_name, "[Customer]", type_name_length) == 0) {
        const char* value =
            "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}]";
        if (host->named_schema_array_input_mode == 1) {
            value =
                "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"}}]";
        } else if (host->named_schema_array_input_mode == 2) {
            value =
                "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
                "\"tags\":[\"priority\"],\"extra\":1}]";
        } else if (host->named_schema_array_input_mode == 3) {
            value = "{\"id\":41}";
        } else if (host->named_schema_array_input_mode == 4) {
            value = "[7]";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        ((type_name_length == std::strlen("Envelope<Order>") &&
          std::memcmp(type_name, "Envelope<Order>", type_name_length) == 0) ||
         (type_name_length == std::strlen("EnvelopeAlias<Order>") &&
          std::memcmp(type_name, "EnvelopeAlias<Order>", type_name_length) == 0))) {
        const char* value = "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
        if (host->named_schema_input_mode == 1) {
            value = "{\"value\":{\"id\":41}}";
        } else if (host->named_schema_input_mode == 2) {
            value = "{\"value\":{\"id\":41},\"history\":[],\"extra\":1}";
        } else if (host->named_schema_input_mode == 3) {
            value = "{\"value\":{\"id\":\"bad\"},\"history\":[]}";
        } else if (host->named_schema_input_mode == 4) {
            value = "{\"value\":{\"id\":41},\"history\":[7]}";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        type_name_length == std::strlen("Tree") &&
        std::memcmp(type_name, "Tree", type_name_length) == 0) {
        if (host->named_schema_input_mode == 6) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            ++host->input_count;
            return true;
        }
        const char* value =
            "{\"value\":41,\"children\":[{\"value\":40,\"children\":[]}]}";
        if (host->named_schema_input_mode == 1) {
            value = "{\"value\":41}";
        } else if (host->named_schema_input_mode == 2) {
            value = "{\"value\":41,\"children\":[],\"extra\":1}";
        } else if (host->named_schema_input_mode == 3) {
            value = "{\"value\":\"bad\",\"children\":[]}";
        } else if (host->named_schema_input_mode == 4) {
            value = "{\"value\":41,\"children\":[7]}";
        } else if (host->named_schema_input_mode == 5) {
            value = "{\"value\":41,\"children\":[";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        type_name_length == std::strlen("FixedShape") &&
        std::memcmp(type_name, "FixedShape", type_name_length) == 0) {
        const char* value =
            "{\"points\":[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4}],"
            "\"rows\":[[1,2],[3,4]]}";
        if (host->named_schema_input_mode == 1) {
            value = "{\"points\":[{\"x\":1,\"y\":2}],\"rows\":[[1,2],[3,4]]}";
        } else if (host->named_schema_input_mode == 2) {
            value =
                "{\"points\":[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4},"
                "{\"x\":5,\"y\":6}],\"rows\":[[1,2],[3,4]]}";
        } else if (host->named_schema_input_mode == 3) {
            value =
                "{\"points\":[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4}],"
                "\"rows\":[[1],[3,4]]}";
        } else if (host->named_schema_input_mode == 4) {
            value =
                "{\"points\":[{\"x\":1,\"y\":2},7],"
                "\"rows\":[[1,2],[3,4]]}";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        type_name_length == std::strlen("object") &&
        std::memcmp(type_name, "object", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
            "{\"orderId\":41,\"tags\":[true,null]}",
            std::strlen("{\"orderId\":41,\"tags\":[true,null]}"), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("enabled") &&
        std::memcmp(input_name, "enabled", input_name_length) == 0 &&
        type_name_length == std::strlen("bool") &&
        std::memcmp(type_name, "bool", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("orderId") &&
        std::memcmp(input_name, "orderId", input_name_length) == 0 &&
        type_name_length == std::strlen("int") &&
        std::memcmp(type_name, "int", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("ratio") &&
        std::memcmp(input_name, "ratio", input_name_length) == 0 &&
        type_name_length == std::strlen("float") &&
        std::memcmp(type_name, "float", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 2.5};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("message") &&
        std::memcmp(input_name, "message", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        if (host->incompatible_string_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            ++host->input_count;
            return true;
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "ready", std::strlen("ready"), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("items") &&
        std::memcmp(input_name, "items", input_name_length) == 0 &&
        type_name_length == std::strlen("[any]") &&
        std::memcmp(type_name, "[any]", type_name_length) == 0) {
        if (host->incompatible_array_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            ++host->input_count;
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            ++host->input_count;
            return true;
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "[1,true]", std::strlen("[1,true]"), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("numbers") &&
        std::memcmp(input_name, "numbers", input_name_length) == 0 &&
        type_name_length == std::strlen("[int]") &&
        std::memcmp(type_name, "[int]", type_name_length) == 0) {
        const char* value = "[-140737488355328,140737488355327]";
        if (host->invalid_int_array_mode == 1) value = "[1,2.5]";
        if (host->invalid_int_array_mode == 2) value = "[140737488355328]";
        if (host->invalid_int_array_mode == 3) value = "[-140737488355329]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("fixedNumbers") &&
        std::memcmp(input_name, "fixedNumbers", input_name_length) == 0 &&
        type_name_length == std::strlen("[int;3]") &&
        std::memcmp(type_name, "[int;3]", type_name_length) == 0) {
        const char* value = "[41,42,43]";
        if (host->invalid_fixed_int_array_mode == 1) value = "[41,42]";
        if (host->invalid_fixed_int_array_mode == 2) value = "[41,42,43,44]";
        if (host->invalid_fixed_int_array_mode == 3) value = "[41,2.5,43]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("fixedMatrices") &&
        std::memcmp(input_name, "fixedMatrices", input_name_length) == 0 &&
        type_name_length == std::strlen("[[int;2];2]") &&
        std::memcmp(type_name, "[[int;2];2]", type_name_length) == 0) {
        const char* value = "[[41,42],[43,44]]";
        if (host->invalid_fixed_nested_int_array_mode == 1) value = "[[41,42]]";
        if (host->invalid_fixed_nested_int_array_mode == 2) value = "[[41],[43,44]]";
        if (host->invalid_fixed_nested_int_array_mode == 3) {
            value = "[[41,42],[43,2.5]]";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("measurements") &&
        std::memcmp(input_name, "measurements", input_name_length) == 0 &&
        type_name_length == std::strlen("[float]") &&
        std::memcmp(type_name, "[float]", type_name_length) == 0) {
        const char* value = "[1,2.5]";
        if (host->invalid_float_array_mode == 1) value = "[1,true]";
        if (host->invalid_float_array_mode == 2) value = "[\"1\"]";
        if (host->invalid_float_array_mode == 3) value = "[1e999]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("flags") &&
        std::memcmp(input_name, "flags", input_name_length) == 0 &&
        type_name_length == std::strlen("[bool]") &&
        std::memcmp(type_name, "[bool]", type_name_length) == 0) {
        const char* value = "[true,false]";
        if (host->invalid_bool_array_mode == 1) value = "[1,false]";
        if (host->invalid_bool_array_mode == 2) value = "[\"true\"]";
        if (host->invalid_bool_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("labels") &&
        std::memcmp(input_name, "labels", input_name_length) == 0 &&
        type_name_length == std::strlen("[string]") &&
        std::memcmp(type_name, "[string]", type_name_length) == 0) {
        const char* value = "[\"ready\",\"queued\"]";
        if (host->invalid_string_array_mode == 1) value = "[1]";
        if (host->invalid_string_array_mode == 2) value = "[true]";
        if (host->invalid_string_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("objects") &&
        std::memcmp(input_name, "objects", input_name_length) == 0 &&
        type_name_length == std::strlen("[object]") &&
        std::memcmp(type_name, "[object]", type_name_length) == 0) {
        const char* value = "[{\"value\":1},{\"value\":2}]";
        if (host->invalid_object_array_mode == 1) value = "[{\"value\":1},2]";
        if (host->invalid_object_array_mode == 2) value = "[[1]]";
        if (host->invalid_object_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("matrices") &&
        std::memcmp(input_name, "matrices", input_name_length) == 0 &&
        type_name_length == std::strlen("[[int]]") &&
        std::memcmp(type_name, "[[int]]", type_name_length) == 0) {
        const char* value = "[[41,42],[43]]";
        if (host->invalid_nested_int_array_mode == 1) value = "[41]";
        if (host->invalid_nested_int_array_mode == 2) value = "[[1,2.5]]";
        if (host->invalid_nested_int_array_mode == 3) value = "[[140737488355328]]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length == std::strlen("nestedMeasurements") &&
        std::memcmp(input_name, "nestedMeasurements", input_name_length) == 0 &&
        type_name_length == std::strlen("[[float]]") &&
        std::memcmp(type_name, "[[float]]", type_name_length) == 0) {
        const char* value = "[[1,2.5],[3]]";
        if (host->invalid_nested_float_array_mode == 1) value = "[1]";
        if (host->invalid_nested_float_array_mode == 2) value = "[[1,true]]";
        if (host->invalid_nested_float_array_mode == 3) value = "[[1e999]]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        ++host->input_count;
        return true;
    }
    if (input_name_length != std::strlen("orderId") ||
        std::memcmp(input_name, "orderId", input_name_length) != 0 ||
        (type_name_length != std::strlen("int") && type_name_length != std::strlen("float") &&
         type_name_length != std::strlen("bool")) ||
        (type_name_length == std::strlen("int") &&
         std::memcmp(type_name, "int", type_name_length) != 0) ||
        (type_name_length == std::strlen("float") &&
         std::memcmp(type_name, "float", type_name_length) != 0) ||
        (type_name_length == std::strlen("bool") &&
         std::memcmp(type_name, "bool", type_name_length) != 0)) {
        return false;
    }
    if (type_name_length == std::strlen("float")) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 41.0};
    } else if (type_name_length == std::strlen("bool")) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
    } else {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
    }
    ++host->input_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "activity normalize(value: any, extra: bool) -> int effect local { return 1 }\n"
        "activity normalizeString(value: any, extra: string) -> string effect local { return extra }\n"
        "activity normalizeInput(value: any, extra: string) -> string effect local { return extra }\n"
        "activity normalizeArray(value: any, extra: [any]) -> string effect local { return \"ready\" }\n"
        "activity normalizeInts(value: any, extra: [int]) -> int effect local { return extra[0] }\n"
        "activity normalizeFixedInts(value: any, extra: [int; 3]) -> int effect local { return extra[0] }\n"
        "activity normalizeFixedMatrices(value: any, extra: [[int; 2]; 2]) -> int effect local { return extra[0][0] }\n"
        "activity normalizeFloats(value: any, extra: [float]) -> float effect local { return extra[0] }\n"
        "activity normalizeBools(value: any, extra: [bool]) -> bool effect local { return extra[0] }\n"
        "activity normalizeStrings(value: any, extra: [string]) -> string effect local { return extra[0] }\n"
        "activity normalizeObjects(value: any, extra: [object]) -> object effect local { return extra[0] }\n"
        "activity normalizeNestedInts(value: any, extra: [[int]]) -> int effect local { return extra[0][0] }\n"
        "activity normalizeNestedFloats(value: any, extra: [[float]]) -> float effect local { return extra[0][0] }\n"
        "activity mergeValues(left: int, right: int) -> int effect local { return left }\n"
        "activity normalizeObject(value: any) -> object effect local { return {value: 1} }\n"
        "activity mergeObjects(left: object, right: object) -> object effect local { return left }\n"
        "activity consume(value: int) effect local {}\n"
        "activity consumeObject(value: object) effect local {}\n"
        "activity consumeAny(value: any) effect local {}\n"
        "activity chooseApproved() effect local {}\n"
        "activity chooseFallback() effect local {}\n"
        "func release() {\n"
        "  input orderId: int\n"
        "  input payload: object\n"
        "  input message: string\n"
        "  consume(orderId)\n"
        "  consumeObject(payload)\n"
        "  consumeAny(payload)\n"
        "  consumeObject({orderId: 41, tags: [true, null]})\n"
        "  map item in records as normalized:\n"
        "    normalize(item) with true\n"
        "  reduce normalized with mergeValues as merged\n"
        "  map objectItem in records as objectNormalized:\n"
        "    normalizeObject(objectItem)\n"
        "  reduce objectNormalized with mergeObjects as objectMerged\n"
        "  map stringItem in records as stringNormalized:\n"
        "    normalizeString(stringItem) with \"ready\"\n"
        "  map inputItem in records as inputNormalized:\n"
        "    normalizeInput(inputItem, message)\n"
        "  input items: [any]\n"
        "  map arrayItem in records as arrayNormalized:\n"
        "    normalizeArray(arrayItem, items)\n"
        "  input numbers: [int]\n"
        "  map intArrayItem in records as intArrayNormalized:\n"
        "    normalizeInts(intArrayItem, numbers)\n"
        "  input fixedNumbers: [int; 3]\n"
        "  map fixedIntArrayItem in records as fixedIntArrayNormalized:\n"
        "    normalizeFixedInts(fixedIntArrayItem, fixedNumbers)\n"
        "  input fixedMatrices: [[int; 2]; 2]\n"
        "  map fixedMatrixItem in records as fixedMatrixNormalized:\n"
        "    normalizeFixedMatrices(fixedMatrixItem, fixedMatrices)\n"
        "  input measurements: [float]\n"
        "  map floatArrayItem in records as floatArrayNormalized:\n"
        "    normalizeFloats(floatArrayItem, measurements)\n"
        "  input flags: [bool]\n"
        "  map boolArrayItem in records as boolArrayNormalized:\n"
        "    normalizeBools(boolArrayItem, flags)\n"
        "  input labels: [string]\n"
        "  map stringArrayItem in records as stringArrayNormalized:\n"
        "    normalizeStrings(stringArrayItem, labels)\n"
        "  input objects: [object]\n"
        "  map objectArrayItem in records as objectArrayNormalized:\n"
        "    normalizeObjects(objectArrayItem, objects)\n"
        "  input matrices: [[int]]\n"
        "  map nestedIntArrayItem in records as nestedIntArrayNormalized:\n"
        "    normalizeNestedInts(nestedIntArrayItem, matrices)\n"
        "  input nestedMeasurements: [[float]]\n"
        "  map nestedFloatArrayItem in records as nestedFloatArrayNormalized:\n"
        "    normalizeNestedFloats(nestedFloatArrayItem, nestedMeasurements)\n"
        "  choose:\n"
        "    when 1 < 2 && !false:\n"
        "      chooseApproved\n"
        "    else:\n"
        "      chooseFallback\n"
        "}\n";

    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);

    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);

    IRBuilder* builder = ir_builder_create("workflow-vm-source");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);

    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow =
        vj_workflow_compile_program(program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);

    Host host;
    const VjWorkflowHostCallbacks callbacks{nullptr, nullptr, &host, enumerate, resolve_item,
                                            resolve_input};
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(result.vm_result == VJ_RESULT_OK || result.vm_result == VJ_RESULT_HALTED);
    assert(host.resolved_count == host.item_count * 14);
    assert(host.input_count == 36);
    const size_t root_operation_count = vj_workflow_ir_block_operation_count(workflow, 1);
    assert(root_operation_count >= 4);
    const VjWorkflowOperationId vm_choose_id =
        vj_workflow_ir_block_operation_at(workflow, 1, root_operation_count - 1);
    VjWorkflowOperationSpec vm_choose{};
    assert(vj_workflow_ir_get_operation_spec(workflow, vm_choose_id, &vm_choose) ==
           VJ_WORKFLOW_IR_OK);
    assert(vm_choose.kind == VJ_WORKFLOW_OPERATION_CHOOSE);
    VjWorkflowChoiceArm vm_expression_arm{};
    assert(vj_workflow_ir_choice_arm_at(workflow, vm_choose_id, 0, &vm_expression_arm) ==
           VJ_WORKFLOW_IR_OK);
    assert(vm_expression_arm.condition_operation_id != 0 &&
           vm_expression_arm.binding == nullptr);

    const VjWorkflowOperationId map_id = vj_workflow_ir_block_operation_at(workflow, 1, 4);
    const VjWorkflowOperationId reduce_id = vj_workflow_ir_block_operation_at(workflow, 1, 5);
    const VjWorkflowOperationId object_map_id = vj_workflow_ir_block_operation_at(workflow, 1, 6);
    const VjWorkflowOperationId object_reduce_id = vj_workflow_ir_block_operation_at(workflow, 1, 7);
    const VjWorkflowOperationId string_map_id = vj_workflow_ir_block_operation_at(workflow, 1, 8);
    const VjWorkflowOperationId input_map_id = vj_workflow_ir_block_operation_at(workflow, 1, 9);
    const VjWorkflowOperationId array_map_id = vj_workflow_ir_block_operation_at(workflow, 1, 10);
    const VjWorkflowOperationId int_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 11);
    const VjWorkflowOperationId fixed_int_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 12);
    const VjWorkflowOperationId fixed_nested_int_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 13);
    const VjWorkflowOperationId float_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 14);
    const VjWorkflowOperationId bool_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 15);
    const VjWorkflowOperationId string_array_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 16);
    const VjWorkflowOperationId object_array_input_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 17);
    const VjWorkflowOperationId nested_int_array_input_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 18);
    const VjWorkflowOperationId nested_float_array_input_map_id =
        vj_workflow_ir_block_operation_at(workflow, 1, 19);
    assert(vj_workflow_vm_instance_map_result_count(instance, map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 1);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, float_array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, float_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value.float_value == 1.0);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, bool_array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, bool_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && value.boolean_value);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, string_array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, string_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
        assert(value.string_length == std::strlen("ready") &&
               std::memcmp(value.string_value, "ready", value.string_length) == 0);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, object_array_input_map_id) ==
           host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(
            instance, object_array_input_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON && value.string_value != nullptr);
        assert(value.string_length == std::strlen("{\"value\":1}") &&
               std::memcmp(value.string_value, "{\"value\":1}", value.string_length) == 0);
    }
    assert(vj_workflow_vm_instance_map_result_count(instance, nested_int_array_input_map_id) ==
           host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(
            instance, nested_int_array_input_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 41);
    }
    assert(vj_workflow_vm_instance_map_result_count(instance, nested_float_array_input_map_id) ==
           host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(
            instance, nested_float_array_input_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value.float_value == 1.0);
    }
    VjWorkflowArgumentSpec reduced{};
    assert(vj_workflow_vm_instance_reduce_result(instance, reduce_id, &reduced));
    assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 1);

    assert(vj_workflow_vm_instance_map_result_count(instance, object_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, object_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON && value.string_value != nullptr);
        assert(value.string_length == std::strlen("{\"value\":1}") &&
               std::memcmp(value.string_value, "{\"value\":1}", value.string_length) == 0);
    }
    VjWorkflowArgumentSpec object_reduced{};
    assert(vj_workflow_vm_instance_reduce_result(instance, object_reduce_id, &object_reduced));
    assert(object_reduced.kind == VJ_WORKFLOW_ARGUMENT_JSON && object_reduced.string_value != nullptr);
    assert(object_reduced.string_length == std::strlen("{\"value\":1}") &&
           std::memcmp(object_reduced.string_value, "{\"value\":1}", object_reduced.string_length) == 0);

    assert(vj_workflow_vm_instance_map_result_count(instance, string_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, string_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
        assert(value.string_length == std::strlen("ready") &&
               std::memcmp(value.string_value, "ready", value.string_length) == 0);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
        assert(value.string_length == std::strlen("ready") &&
               std::memcmp(value.string_value, "ready", value.string_length) == 0);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, input_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, input_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
        assert(value.string_length == std::strlen("ready") &&
               std::memcmp(value.string_value, "ready", value.string_length) == 0);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, int_array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(instance, int_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               value.integer_value == -140737488355328LL);
    }

    assert(vj_workflow_vm_instance_map_result_count(instance, fixed_int_array_map_id) ==
           host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(
            instance, fixed_int_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 41);
    }
    assert(vj_workflow_vm_instance_map_result_count(
               instance, fixed_nested_int_array_map_id) == host.item_count);
    for (size_t index = 0; index < host.item_count; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(
            instance, fixed_nested_int_array_map_id, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 41);
    }

    vj_workflow_vm_instance_destroy(instance);
    VjWorkflowHostCallbacks missing_input_callbacks = callbacks;
    missing_input_callbacks.resolve_input = nullptr;
    VjWorkflowVmInstance* missing_input_instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &missing_input_callbacks);
    assert(missing_input_instance != nullptr);
    const VjWorkflowVmExecutionResult missing_input_result =
        vj_workflow_vm_instance_start(missing_input_instance);
    assert(missing_input_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    vj_workflow_vm_instance_destroy(missing_input_instance);
    host.incompatible_string_input = true;
    VjWorkflowVmInstance* incompatible_input_instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
    assert(incompatible_input_instance != nullptr);
    const VjWorkflowVmExecutionResult incompatible_input_result =
        vj_workflow_vm_instance_start(incompatible_input_instance);
    assert(incompatible_input_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(incompatible_input_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(incompatible_input_instance);
    host.incompatible_string_input = false;
    host.incompatible_array_input = true;
    VjWorkflowVmInstance* incompatible_array_input_instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
    assert(incompatible_array_input_instance != nullptr);
    const VjWorkflowVmExecutionResult incompatible_array_input_result =
        vj_workflow_vm_instance_start(incompatible_array_input_instance);
    assert(incompatible_array_input_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(incompatible_array_input_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(incompatible_array_input_instance);
    host.incompatible_array_input = false;
    host.wrong_array_shape = true;
    VjWorkflowVmInstance* wrong_array_shape_instance =
        vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
    assert(wrong_array_shape_instance != nullptr);
    const VjWorkflowVmExecutionResult wrong_array_shape_result =
        vj_workflow_vm_instance_start(wrong_array_shape_instance);
    assert(wrong_array_shape_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
    assert(wrong_array_shape_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
    vj_workflow_vm_instance_destroy(wrong_array_shape_instance);
    host.wrong_array_shape = false;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_int_array_mode = mode;
        VjWorkflowVmInstance* invalid_int_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_int_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_int_array_result =
            vj_workflow_vm_instance_start(invalid_int_array_instance);
        assert(invalid_int_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_int_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_int_array_instance);
    }
    host.invalid_int_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_fixed_int_array_mode = mode;
        VjWorkflowVmInstance* invalid_fixed_int_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_fixed_int_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_fixed_int_array_result =
            vj_workflow_vm_instance_start(invalid_fixed_int_array_instance);
        assert(invalid_fixed_int_array_result.workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_fixed_int_array_result.failed_operation_id !=
               VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_fixed_int_array_instance);
    }
    host.invalid_fixed_int_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_fixed_nested_int_array_mode = mode;
        VjWorkflowVmInstance* invalid_fixed_nested_int_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_fixed_nested_int_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_fixed_nested_int_array_result =
            vj_workflow_vm_instance_start(invalid_fixed_nested_int_array_instance);
        assert(invalid_fixed_nested_int_array_result.workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_fixed_nested_int_array_result.failed_operation_id !=
               VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_fixed_nested_int_array_instance);
    }
    host.invalid_fixed_nested_int_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_float_array_mode = mode;
        VjWorkflowVmInstance* invalid_float_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_float_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_float_array_result =
            vj_workflow_vm_instance_start(invalid_float_array_instance);
        assert(invalid_float_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_float_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_float_array_instance);
    }
    host.invalid_float_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_bool_array_mode = mode;
        VjWorkflowVmInstance* invalid_bool_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_bool_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_bool_array_result =
            vj_workflow_vm_instance_start(invalid_bool_array_instance);
        assert(invalid_bool_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_bool_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_bool_array_instance);
    }
    host.invalid_bool_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_string_array_mode = mode;
        VjWorkflowVmInstance* invalid_string_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_string_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_string_array_result =
            vj_workflow_vm_instance_start(invalid_string_array_instance);
        assert(invalid_string_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_string_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_string_array_instance);
    }
    host.invalid_string_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_object_array_mode = mode;
        VjWorkflowVmInstance* invalid_object_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_object_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_object_array_result =
            vj_workflow_vm_instance_start(invalid_object_array_instance);
        assert(invalid_object_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_object_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_object_array_instance);
    }
    host.invalid_object_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_nested_int_array_mode = mode;
        VjWorkflowVmInstance* invalid_nested_int_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_nested_int_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_nested_int_array_result =
            vj_workflow_vm_instance_start(invalid_nested_int_array_instance);
        assert(invalid_nested_int_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_nested_int_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_nested_int_array_instance);
    }
    host.invalid_nested_int_array_mode = 0;
    for (uint32_t mode = 1; mode <= 3; ++mode) {
        host.invalid_nested_float_array_mode = mode;
        VjWorkflowVmInstance* invalid_nested_float_array_instance =
            vj_workflow_vm_instance_create(vm, workflow, 2, &callbacks);
        assert(invalid_nested_float_array_instance != nullptr);
        const VjWorkflowVmExecutionResult invalid_nested_float_array_result =
            vj_workflow_vm_instance_start(invalid_nested_float_array_instance);
        assert(invalid_nested_float_array_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(invalid_nested_float_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(invalid_nested_float_array_instance);
    }

    {
        Arena* activity_arena = arena_create(64 * 1024);
        assert(activity_arena != nullptr);
        ASTProgram* activity_program = parse(activity_arena,
            "activity erp.orders.normalize(value: any) -> int effect external;\n"
            "activity produceFloat(value: int) -> float effect external;\n"
        "activity produceBool(value: int) -> bool effect external;\n"
            "activity produceObject() -> object effect external;\n"
            "activity produceArray() -> [int] effect external;\n"
            "activity erp.orders.notify(value: int) effect external;\n"
            "func release() {\n"
            "  erp.orders.notify() with 7\n"
            "  erp.orders.notify(erp.orders.normalize(2))\n"
            "  output produced from erp.orders.normalize(2)\n"
            "  publish erp.orders.normalize(2) as published\n"
            "  artifact packaged from erp.orders.normalize(2)\n"
            "  output producedPlus from erp.orders.normalize(2) + 1\n"
            "  publish erp.orders.normalize(2) + 1 as publishedPlus\n"
            "  artifact packagedPlus from erp.orders.normalize(2) + 1\n"
            "  output floatValue from produceFloat(2) + 1.5\n"
            "  publish produceBool(2) && true as boolValue\n"
            "  map item in records as normalized:\n"
            "    erp.orders.normalize(item)\n"
            "}\n");
        TypeContext* activity_types = static_cast<TypeContext*>(
            arena_alloc(activity_arena, sizeof(TypeContext)));
        assert(activity_types != nullptr && type_context_init(activity_types, activity_arena));
        SemanticAnalyzer* activity_analyzer = semantic_analyzer_create(
            nullptr, activity_types, activity_arena);
        assert(activity_analyzer != nullptr && semantic_register_builtins(activity_analyzer));
        assert(semantic_analyze(activity_analyzer, activity_program) &&
               !activity_analyzer->has_errors);
        IRBuilder* activity_builder = ir_builder_create("workflow-vm-host-activity");
        assert(activity_builder != nullptr);
        ir_builder_set_excluded_function(activity_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(activity_builder, activity_program,
                                        activity_analyzer->symbol_table, nullptr));
        BCModule* activity_bytecode = bc_emit_module(ir_builder_get_module(activity_builder));
        assert(activity_bytecode != nullptr);
        VjWorkflowCompileResult activity_compile_result{};
        VjWorkflowIr* activity_workflow = vj_workflow_compile_program(
            activity_program, "release", std::strlen("release"),
            &activity_compile_result);
        assert(activity_workflow != nullptr &&
               activity_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* activity_vm = vj_vm_create();
        assert(activity_vm != nullptr &&
               vj_vm_load_module(activity_vm, activity_bytecode) == VJ_RESULT_OK);

        Host activity_host;
        VjWorkflowHostCallbacks activity_callbacks{
            nullptr, nullptr, &activity_host, enumerate, resolve_item, nullptr,
            emit_activity_result_sink, emit_activity_result_sink, emit_activity_result_sink};
        activity_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* activity_instance = vj_workflow_vm_instance_create(
            activity_vm, activity_workflow, 1, &activity_callbacks);
        assert(activity_instance != nullptr);
        const VjWorkflowVmExecutionResult activity_result =
            vj_workflow_vm_instance_start(activity_instance);
        assert(activity_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               activity_host.activity_count == activity_host.item_count + 11 &&
               activity_host.output_count == 8);
        const VjWorkflowOperationId activity_map_id =
            vj_workflow_ir_block_operation_at(activity_workflow, 1, 24);
        for (size_t index = 0; index < activity_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_vm_instance_map_result_at(
                activity_instance, activity_map_id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                   value.integer_value == static_cast<int64_t>(index + 42));
        }
        vj_workflow_vm_instance_destroy(activity_instance);

        VjWorkflowHostCallbacks missing_activity_callbacks = activity_callbacks;
        missing_activity_callbacks.execute_activity = nullptr;
        VjWorkflowVmInstance* missing_activity_instance = vj_workflow_vm_instance_create(
            activity_vm, activity_workflow, 1, &missing_activity_callbacks);
        assert(missing_activity_instance != nullptr);
        assert(vj_workflow_vm_instance_start(missing_activity_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(missing_activity_instance);

        activity_host.wrong_activity_result = true;
        VjWorkflowVmInstance* wrong_result_instance = vj_workflow_vm_instance_create(
            activity_vm, activity_workflow, 1, &activity_callbacks);
        assert(wrong_result_instance != nullptr);
        assert(vj_workflow_vm_instance_start(wrong_result_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(wrong_result_instance);
        activity_host.wrong_activity_result = false;
        activity_host.reject_activity = true;
        VjWorkflowVmInstance* rejected_instance = vj_workflow_vm_instance_create(
            activity_vm, activity_workflow, 1, &activity_callbacks);
        assert(rejected_instance != nullptr);
        assert(vj_workflow_vm_instance_start(rejected_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(rejected_instance);

        vj_vm_destroy(activity_vm);
        vj_workflow_ir_destroy(activity_workflow);
        bc_module_destroy(activity_bytecode);
        ir_builder_destroy(activity_builder);
        semantic_analyzer_destroy(activity_analyzer);
        arena_destroy(activity_arena);
    }
    {
        Arena* schema_arena = arena_create(64 * 1024);
        assert(schema_arena != nullptr);
        ASTProgram* schema_program = parse(schema_arena,
            "struct Address { city: string; }\n"
            "struct Customer { id: int; active: bool; address: Address; tags: [string]; }\n"
            "activity normalizeCustomer(value: Customer) -> Customer effect external;\n"
            "activity normalizeCustomers(value: [Customer]) -> [Customer] effect external;\n"
            "func release() {\n"
            "  input customer: Customer\n"
            "  input customers: [Customer]\n"
            "  map item in records as normalized:\n"
            "    normalizeCustomer(customer)\n"
            "  map group in records as normalizedGroups:\n"
            "    normalizeCustomers(customers)\n"
            "}\n");
        TypeContext* schema_types = static_cast<TypeContext*>(
            arena_alloc(schema_arena, sizeof(TypeContext)));
        assert(schema_types != nullptr && type_context_init(schema_types, schema_arena));
        SemanticAnalyzer* schema_analyzer = semantic_analyzer_create(
            nullptr, schema_types, schema_arena);
        assert(schema_analyzer != nullptr && semantic_register_builtins(schema_analyzer));
        assert(semantic_analyze(schema_analyzer, schema_program) &&
               !schema_analyzer->has_errors);
        IRBuilder* schema_builder = ir_builder_create("workflow-vm-named-schema");
        assert(schema_builder != nullptr);
        ir_builder_set_excluded_function(schema_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(schema_builder, schema_program,
                                        schema_analyzer->symbol_table, nullptr));
        BCModule* schema_bytecode = bc_emit_module(ir_builder_get_module(schema_builder));
        assert(schema_bytecode != nullptr);
        VjWorkflowCompileResult schema_compile_result{};
        VjWorkflowIr* schema_workflow = vj_workflow_compile_program(
            schema_program, "release", std::strlen("release"), &schema_compile_result);
        assert(schema_workflow != nullptr &&
               schema_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
               vj_workflow_ir_schema_count(schema_workflow) == 2);
        VjWorkflowSchemaSpec customer_schema{};
        assert(vj_workflow_ir_find_schema(schema_workflow, "Customer", 8,
                                          &customer_schema) == VJ_WORKFLOW_IR_OK &&
               customer_schema.field_count == 4);
        VjVM* schema_vm = vj_vm_create();
        assert(schema_vm != nullptr &&
               vj_vm_load_module(schema_vm, schema_bytecode) == VJ_RESULT_OK);

        Host schema_host;
        VjWorkflowHostCallbacks schema_callbacks{
            nullptr, nullptr, &schema_host, enumerate, resolve_item, resolve_input};
        schema_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* schema_instance = vj_workflow_vm_instance_create(
            schema_vm, schema_workflow, 1, &schema_callbacks);
        assert(schema_instance != nullptr);
        const VjWorkflowVmExecutionResult schema_result =
            vj_workflow_vm_instance_start(schema_instance);
        assert(schema_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               schema_host.activity_count == schema_host.item_count * 2 &&
               schema_host.input_count == schema_host.item_count * 2);
        const VjWorkflowOperationId schema_map_id =
            vj_workflow_ir_block_operation_at(schema_workflow, 1, 0);
        const VjWorkflowOperationId schema_array_map_id =
            vj_workflow_ir_block_operation_at(schema_workflow, 1, 1);
        const char* customer =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}";
        for (size_t index = 0; index < schema_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_vm_instance_map_result_at(
                schema_instance, schema_map_id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                   value.string_length == std::strlen(customer) &&
                   std::memcmp(value.string_value, customer, value.string_length) == 0);
        }
        const char* customers =
            "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}]";
        for (size_t index = 0; index < schema_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_vm_instance_map_result_at(
                schema_instance, schema_array_map_id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                   value.string_length == std::strlen(customers) &&
                   std::memcmp(value.string_value, customers, value.string_length) == 0);
        }
        vj_workflow_vm_instance_destroy(schema_instance);

        for (uint32_t mode = 1; mode <= 4; ++mode) {
            schema_host.named_schema_input_mode = mode;
            VjWorkflowVmInstance* invalid_instance = vj_workflow_vm_instance_create(
                schema_vm, schema_workflow, 1, &schema_callbacks);
            assert(invalid_instance != nullptr);
            const VjWorkflowVmExecutionResult invalid_result =
                vj_workflow_vm_instance_start(invalid_instance);
            assert(invalid_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
                   invalid_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
            vj_workflow_vm_instance_destroy(invalid_instance);
        }
        schema_host.named_schema_input_mode = 0;
        for (uint32_t mode = 1; mode <= 4; ++mode) {
            schema_host.named_schema_array_input_mode = mode;
            VjWorkflowVmInstance* invalid_instance = vj_workflow_vm_instance_create(
                schema_vm, schema_workflow, 1, &schema_callbacks);
            assert(invalid_instance != nullptr);
            const VjWorkflowVmExecutionResult invalid_result =
                vj_workflow_vm_instance_start(invalid_instance);
            assert(invalid_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
                   invalid_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
            vj_workflow_vm_instance_destroy(invalid_instance);
        }
        schema_host.named_schema_array_input_mode = 0;
        schema_host.wrong_activity_result = true;
        VjWorkflowVmInstance* wrong_schema_result_instance =
            vj_workflow_vm_instance_create(schema_vm, schema_workflow, 1,
                                           &schema_callbacks);
        assert(wrong_schema_result_instance != nullptr);
        assert(vj_workflow_vm_instance_start(wrong_schema_result_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(wrong_schema_result_instance);

        vj_vm_destroy(schema_vm);
        vj_workflow_ir_destroy(schema_workflow);
        bc_module_destroy(schema_bytecode);
        ir_builder_destroy(schema_builder);
        semantic_analyzer_destroy(schema_analyzer);
        arena_destroy(schema_arena);
    }
    {
        Arena* imported_arena = arena_create(64 * 1024);
        assert(imported_arena != nullptr);
        ASTProgram* imported_program = parse(imported_arena,
            "import { ImportedCustomer as Customer } from \"./importedCustomerSchema\";\n"
            "struct Address { city: int; }\n"
            "activity normalizeCustomer(customer: Customer) -> Customer effect external;\n"
            "func release() {\n"
            "  input customer: Customer\n"
            "  input localAddress: Address\n"
            "  map item in records as normalized:\n"
            "    normalizeCustomer(customer)\n"
            "}\n");
        TypeContext* imported_types = static_cast<TypeContext*>(
            arena_alloc(imported_arena, sizeof(TypeContext)));
        assert(imported_types != nullptr && type_context_init(imported_types, imported_arena));
        SemanticAnalyzer* imported_analyzer = semantic_analyzer_create(
            nullptr, imported_types, imported_arena);
        assert(imported_analyzer != nullptr && semantic_register_builtins(imported_analyzer));
        imported_analyzer->source_path =
            "tests/workflow/workflowImportedSchemaActivity.vj";
        assert(semantic_analyze(imported_analyzer, imported_program) &&
               !imported_analyzer->has_errors);
        IRBuilder* imported_builder = ir_builder_create("workflow-vm-imported-schema");
        assert(imported_builder != nullptr);
        ir_builder_set_excluded_function(imported_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(imported_builder, imported_program,
                                        imported_analyzer->symbol_table,
                                        imported_analyzer->module_loader));
        BCModule* imported_bytecode = bc_emit_module(ir_builder_get_module(imported_builder));
        assert(imported_bytecode != nullptr);
        const VjWorkflowCompileContext imported_context{
            static_cast<VJModuleLoader*>(imported_analyzer->module_loader),
            imported_analyzer->source_path};
        VjWorkflowCompileResult imported_compile_result{};
        VjWorkflowIr* imported_workflow = vj_workflow_compile_program_with_context(
            imported_program, "release", std::strlen("release"), &imported_context,
            &imported_compile_result);
        assert(imported_workflow != nullptr &&
               imported_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
               vj_workflow_ir_schema_count(imported_workflow) == 3);
        VjWorkflowSchemaSpec imported_address{};
        assert(vj_workflow_ir_find_schema(imported_workflow, "Customer::Address",
                                          std::strlen("Customer::Address"),
                                          &imported_address) == VJ_WORKFLOW_IR_OK &&
               imported_address.field_count == 1 &&
               imported_address.fields[0].type_name_length == std::strlen("string"));
        VjVM* imported_vm = vj_vm_create();
        assert(imported_vm != nullptr &&
               vj_vm_load_module(imported_vm, imported_bytecode) == VJ_RESULT_OK);
        Host imported_host;
        VjWorkflowHostCallbacks imported_callbacks{
            nullptr, nullptr, &imported_host, enumerate, resolve_item, resolve_input};
        imported_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* imported_instance = vj_workflow_vm_instance_create(
            imported_vm, imported_workflow, 1, &imported_callbacks);
        assert(imported_instance != nullptr);
        const VjWorkflowVmExecutionResult imported_result =
            vj_workflow_vm_instance_start(imported_instance);
        assert(imported_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               imported_host.activity_count == imported_host.item_count &&
               imported_host.input_count == imported_host.item_count);
        const VjWorkflowOperationId imported_map_id =
            vj_workflow_ir_block_operation_at(imported_workflow, 1, 0);
        const char* imported_customer =
            "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
            "\"tags\":[\"priority\",\"retail\"]}";
        for (size_t index = 0; index < imported_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_vm_instance_map_result_at(
                imported_instance, imported_map_id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                   value.string_length == std::strlen(imported_customer) &&
                   std::memcmp(value.string_value, imported_customer,
                               value.string_length) == 0);
        }
        vj_workflow_vm_instance_destroy(imported_instance);
        vj_vm_destroy(imported_vm);
        vj_workflow_ir_destroy(imported_workflow);
        bc_module_destroy(imported_bytecode);
        ir_builder_destroy(imported_builder);
        semantic_analyzer_destroy(imported_analyzer);
        arena_destroy(imported_arena);
    }
    {
        struct GenericSchemaCase {
            const char* source;
            const char* source_path;
            const char* schema_name;
        };
        const GenericSchemaCase generic_cases[] = {
            {
                "import { ImportedEnvelope as Envelope } "
                "from \"./importedGenericSchema\";\n"
                "struct Order { id: int; }\n"
                "activity normalizeEnvelope(value: Envelope<Order>) -> Envelope<Order> "
                "effect external;\n"
                "func release() {\n"
                "  input payload: Envelope<Order>\n"
                "  map item in records as normalized:\n"
                "    normalizeEnvelope(payload)\n"
                "}\n",
                "tests/workflow/workflowImportedGenericSchemaActivity.vj",
                "ImportedEnvelope<Order>",
            },
            {
                "import { ImportedEnvelopeAlias as EnvelopeAlias } "
                "from \"./importedGenericAliasSchema\";\n"
                "struct Order { id: int; }\n"
                "activity normalizeEnvelope(value: EnvelopeAlias<Order>) "
                "-> EnvelopeAlias<Order> effect external;\n"
                "func release() {\n"
                "  input payload: EnvelopeAlias<Order>\n"
                "  map item in records as normalized:\n"
                "    normalizeEnvelope(payload)\n"
                "}\n",
                "tests/workflow/workflowImportedGenericAliasSchemaActivity.vj",
                "ImportedEnvelope<Order>",
            },
        };
        for (const GenericSchemaCase& generic_case : generic_cases) {
            Arena* generic_arena = arena_create(64 * 1024);
            assert(generic_arena != nullptr);
            ASTProgram* generic_program = parse(generic_arena, generic_case.source);
            TypeContext* generic_types = static_cast<TypeContext*>(
                arena_alloc(generic_arena, sizeof(TypeContext)));
            assert(generic_types != nullptr &&
                   type_context_init(generic_types, generic_arena));
            SemanticAnalyzer* generic_analyzer = semantic_analyzer_create(
                nullptr, generic_types, generic_arena);
            assert(generic_analyzer != nullptr &&
                   semantic_register_builtins(generic_analyzer));
            generic_analyzer->source_path = generic_case.source_path;
            assert(semantic_analyze(generic_analyzer, generic_program) &&
                   !generic_analyzer->has_errors);
            IRBuilder* generic_builder = ir_builder_create("workflow-vm-generic-schema");
            assert(generic_builder != nullptr);
            ir_builder_set_excluded_function(generic_builder, "release",
                                             std::strlen("release"));
            assert(ir_builder_build_program(generic_builder, generic_program,
                                            generic_analyzer->symbol_table,
                                            generic_analyzer->module_loader));
            BCModule* generic_bytecode = bc_emit_module(
                ir_builder_get_module(generic_builder));
            assert(generic_bytecode != nullptr);
            const VjWorkflowCompileContext generic_context{
                static_cast<VJModuleLoader*>(generic_analyzer->module_loader),
                generic_analyzer->source_path};
            VjWorkflowCompileResult generic_compile_result{};
            VjWorkflowIr* generic_workflow = vj_workflow_compile_program_with_context(
                generic_program, "release", std::strlen("release"),
                &generic_context, &generic_compile_result);
            assert(generic_workflow != nullptr &&
                   generic_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
                   vj_workflow_ir_schema_count(generic_workflow) == 2);
            VjWorkflowSchemaSpec envelope_schema{};
            assert(vj_workflow_ir_find_schema(
                       generic_workflow, generic_case.schema_name,
                       std::strlen(generic_case.schema_name),
                       &envelope_schema) == VJ_WORKFLOW_IR_OK &&
                   envelope_schema.field_count == 2);
            VjVM* generic_vm = vj_vm_create();
            assert(generic_vm != nullptr &&
                   vj_vm_load_module(generic_vm, generic_bytecode) == VJ_RESULT_OK);
            Host generic_host;
            VjWorkflowHostCallbacks generic_callbacks{
                nullptr, nullptr, &generic_host, enumerate, resolve_item, resolve_input};
            generic_callbacks.execute_activity = execute_activity;
            VjWorkflowVmInstance* generic_instance = vj_workflow_vm_instance_create(
                generic_vm, generic_workflow, 1, &generic_callbacks);
            assert(generic_instance != nullptr);
            const VjWorkflowVmExecutionResult generic_result =
                vj_workflow_vm_instance_start(generic_instance);
            assert(generic_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
                   generic_host.activity_count == generic_host.item_count &&
                   generic_host.input_count == generic_host.item_count);
            const VjWorkflowOperationId generic_map_id =
                vj_workflow_ir_block_operation_at(generic_workflow, 1, 0);
            const char* envelope =
                "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}";
            for (size_t index = 0; index < generic_host.item_count; ++index) {
                VjWorkflowArgumentSpec value{};
                assert(vj_workflow_vm_instance_map_result_at(
                    generic_instance, generic_map_id, index, &value));
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                       value.string_length == std::strlen(envelope) &&
                       std::memcmp(value.string_value, envelope,
                                   value.string_length) == 0);
            }
            vj_workflow_vm_instance_destroy(generic_instance);
            for (uint32_t mode = 1; mode <= 4; ++mode) {
                generic_host.named_schema_input_mode = mode;
                VjWorkflowVmInstance* invalid_instance =
                    vj_workflow_vm_instance_create(
                        generic_vm, generic_workflow, 1, &generic_callbacks);
                assert(invalid_instance != nullptr);
                const VjWorkflowVmExecutionResult invalid_result =
                    vj_workflow_vm_instance_start(invalid_instance);
                assert(invalid_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
                       invalid_result.failed_operation_id !=
                           VJ_WORKFLOW_INVALID_ID);
                vj_workflow_vm_instance_destroy(invalid_instance);
            }
            generic_host.named_schema_input_mode = 0;
            generic_host.wrong_activity_result = true;
            VjWorkflowVmInstance* wrong_result_instance =
                vj_workflow_vm_instance_create(
                    generic_vm, generic_workflow, 1, &generic_callbacks);
            assert(wrong_result_instance != nullptr);
            assert(vj_workflow_vm_instance_start(wrong_result_instance).workflow_status ==
                   VJ_WORKFLOW_RUNTIME_FAILED);
            vj_workflow_vm_instance_destroy(wrong_result_instance);
            vj_vm_destroy(generic_vm);
            vj_workflow_ir_destroy(generic_workflow);
            bc_module_destroy(generic_bytecode);
            ir_builder_destroy(generic_builder);
            semantic_analyzer_destroy(generic_analyzer);
            arena_destroy(generic_arena);
        }
    }
    {
        Arena* recursive_arena = arena_create(64 * 1024);
        assert(recursive_arena != nullptr);
        ASTProgram* recursive_program = parse(recursive_arena,
            "struct Tree { value: int, children: [Tree] }\n"
            "activity normalizeTree(value: Tree) -> Tree effect external;\n"
            "func release() {\n"
            "  input payload: Tree\n"
            "  map item in records as normalized:\n"
            "    normalizeTree(payload)\n"
            "}\n");
        TypeContext* recursive_types = static_cast<TypeContext*>(
            arena_alloc(recursive_arena, sizeof(TypeContext)));
        assert(recursive_types != nullptr &&
               type_context_init(recursive_types, recursive_arena));
        SemanticAnalyzer* recursive_analyzer = semantic_analyzer_create(
            nullptr, recursive_types, recursive_arena);
        assert(recursive_analyzer != nullptr &&
               semantic_register_builtins(recursive_analyzer));
        assert(semantic_analyze(recursive_analyzer, recursive_program) &&
               !recursive_analyzer->has_errors);
        IRBuilder* recursive_builder = ir_builder_create("workflow-vm-recursive-schema");
        assert(recursive_builder != nullptr);
        ir_builder_set_excluded_function(recursive_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(recursive_builder, recursive_program,
                                        recursive_analyzer->symbol_table, nullptr));
        BCModule* recursive_bytecode = bc_emit_module(
            ir_builder_get_module(recursive_builder));
        assert(recursive_bytecode != nullptr);
        VjWorkflowCompileResult recursive_compile_result{};
        VjWorkflowIr* recursive_workflow = vj_workflow_compile_program(
            recursive_program, "release", std::strlen("release"),
            &recursive_compile_result);
        assert(recursive_workflow != nullptr &&
               recursive_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
               vj_workflow_ir_schema_count(recursive_workflow) == 1);
        VjVM* recursive_vm = vj_vm_create();
        assert(recursive_vm != nullptr &&
               vj_vm_load_module(recursive_vm, recursive_bytecode) == VJ_RESULT_OK);
        Host recursive_host;
        VjWorkflowHostCallbacks recursive_callbacks{
            nullptr, nullptr, &recursive_host, enumerate, resolve_item, resolve_input};
        recursive_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* recursive_instance = vj_workflow_vm_instance_create(
            recursive_vm, recursive_workflow, 1, &recursive_callbacks);
        assert(recursive_instance != nullptr);
        const VjWorkflowVmExecutionResult recursive_result =
            vj_workflow_vm_instance_start(recursive_instance);
        assert(recursive_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               recursive_host.activity_count == recursive_host.item_count &&
               recursive_host.input_count == recursive_host.item_count);
        const VjWorkflowOperationId recursive_map_id =
            vj_workflow_ir_block_operation_at(recursive_workflow, 1, 0);
        const char* tree =
            "{\"value\":41,\"children\":[{\"value\":40,\"children\":[]}]}";
        for (size_t index = 0; index < recursive_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_vm_instance_map_result_at(
                recursive_instance, recursive_map_id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                   value.string_length == std::strlen(tree) &&
                   std::memcmp(value.string_value, tree, value.string_length) == 0);
        }
        vj_workflow_vm_instance_destroy(recursive_instance);
        for (uint32_t mode = 1; mode <= 6; ++mode) {
            recursive_host.named_schema_input_mode = mode;
            VjWorkflowVmInstance* invalid_instance = vj_workflow_vm_instance_create(
                recursive_vm, recursive_workflow, 1, &recursive_callbacks);
            assert(invalid_instance != nullptr);
            const VjWorkflowVmExecutionResult invalid_result =
                vj_workflow_vm_instance_start(invalid_instance);
            assert(invalid_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
                   invalid_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
            vj_workflow_vm_instance_destroy(invalid_instance);
        }
        recursive_host.named_schema_input_mode = 0;
        recursive_host.wrong_activity_result = true;
        VjWorkflowVmInstance* wrong_result_instance =
            vj_workflow_vm_instance_create(recursive_vm, recursive_workflow, 1,
                                           &recursive_callbacks);
        assert(wrong_result_instance != nullptr);
        assert(vj_workflow_vm_instance_start(wrong_result_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(wrong_result_instance);
        vj_vm_destroy(recursive_vm);
        vj_workflow_ir_destroy(recursive_workflow);
        bc_module_destroy(recursive_bytecode);
        ir_builder_destroy(recursive_builder);
        semantic_analyzer_destroy(recursive_analyzer);
        arena_destroy(recursive_arena);
    }
    {
        Arena* runtime_expression_arena = arena_create(64 * 1024);
        assert(runtime_expression_arena != nullptr);
        ASTProgram* runtime_expression_program = parse(runtime_expression_arena,
            "func increment(value: int) -> int { return value + 1 }\n"
            "func doubleValue(value: int) -> int { return value * 2 }\n"
            "activity consume(value: int) effect external;\n"
            "func release() { input orderId: int "
            "let next = increment(orderId) "
            "consume(doubleValue(next)) }\n");
        TypeContext* runtime_expression_types = static_cast<TypeContext*>(
            arena_alloc(runtime_expression_arena, sizeof(TypeContext)));
        assert(runtime_expression_types != nullptr &&
               type_context_init(runtime_expression_types, runtime_expression_arena));
        SemanticAnalyzer* runtime_expression_analyzer = semantic_analyzer_create(
            nullptr, runtime_expression_types, runtime_expression_arena);
        assert(runtime_expression_analyzer != nullptr &&
               semantic_register_builtins(runtime_expression_analyzer));
        assert(semantic_analyze(runtime_expression_analyzer,
                                runtime_expression_program) &&
               !runtime_expression_analyzer->has_errors);
        IRBuilder* runtime_expression_builder = ir_builder_create(
            "workflow-vm-runtime-expression");
        assert(runtime_expression_builder != nullptr);
        ir_builder_set_excluded_function(runtime_expression_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(runtime_expression_builder,
                                        runtime_expression_program,
                                        runtime_expression_analyzer->symbol_table, nullptr));
        BCModule* runtime_expression_bytecode = bc_emit_module(
            ir_builder_get_module(runtime_expression_builder));
        assert(runtime_expression_bytecode != nullptr);
        VjWorkflowCompileResult runtime_expression_compile_result{};
        VjWorkflowIr* runtime_expression_workflow = vj_workflow_compile_program(
            runtime_expression_program, "release", std::strlen("release"),
            &runtime_expression_compile_result);
        assert(runtime_expression_workflow != nullptr &&
               runtime_expression_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* runtime_expression_vm = vj_vm_create();
        assert(runtime_expression_vm != nullptr &&
               vj_vm_load_module(runtime_expression_vm,
                                 runtime_expression_bytecode) == VJ_RESULT_OK);
        Host runtime_expression_host;
        runtime_expression_host.expected_consume_value = 84;
        VjWorkflowHostCallbacks runtime_expression_callbacks{
            nullptr, nullptr, &runtime_expression_host, enumerate, resolve_item,
            resolve_input};
        runtime_expression_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* runtime_expression_instance =
            vj_workflow_vm_instance_create(runtime_expression_vm,
                                           runtime_expression_workflow, 1,
                                           &runtime_expression_callbacks);
        assert(runtime_expression_instance != nullptr);
        const VjWorkflowVmExecutionResult runtime_expression_result =
            vj_workflow_vm_instance_start(runtime_expression_instance);
        assert(runtime_expression_result.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               runtime_expression_host.activity_count == 1 &&
               runtime_expression_host.input_count == 1);
        vj_workflow_vm_instance_destroy(runtime_expression_instance);
        VjWorkflowHostCallbacks missing_runtime_expression_input =
            runtime_expression_callbacks;
        missing_runtime_expression_input.resolve_input = nullptr;
        VjWorkflowVmInstance* missing_runtime_expression_input_instance =
            vj_workflow_vm_instance_create(runtime_expression_vm,
                                           runtime_expression_workflow, 1,
                                           &missing_runtime_expression_input);
        assert(missing_runtime_expression_input_instance != nullptr);
        const VjWorkflowVmExecutionResult missing_runtime_expression_input_result =
            vj_workflow_vm_instance_start(
                missing_runtime_expression_input_instance);
        assert(missing_runtime_expression_input_result.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_FAILED &&
               missing_runtime_expression_input_result.failed_operation_id !=
                   VJ_WORKFLOW_INVALID_ID);
        vj_workflow_vm_instance_destroy(
            missing_runtime_expression_input_instance);
        vj_vm_destroy(runtime_expression_vm);
        vj_workflow_ir_destroy(runtime_expression_workflow);
        bc_module_destroy(runtime_expression_bytecode);
        ir_builder_destroy(runtime_expression_builder);
        semantic_analyzer_destroy(runtime_expression_analyzer);
        arena_destroy(runtime_expression_arena);
    }
    {
        Arena* local_binding_sink_arena = arena_create(64 * 1024);
        assert(local_binding_sink_arena != nullptr);
        ASTProgram* local_binding_sink_program = parse(local_binding_sink_arena,
            "func makeInt() -> int { return 7 }\n"
            "func makeFloat() -> float { return 2.5 }\n"
            "func makeBool() -> bool { return true }\n"
            "func release() {\n"
            "  let intValue = makeInt()\n"
            "  output localResult from intValue\n"
            "  let floatValue = makeFloat()\n"
            "  publish floatValue as localPublished\n"
            "  let boolValue = makeBool()\n"
            "  artifact localPackaged from boolValue\n"
            "}\n");
        TypeContext* local_binding_sink_types = static_cast<TypeContext*>(
            arena_alloc(local_binding_sink_arena, sizeof(TypeContext)));
        assert(local_binding_sink_types != nullptr &&
               type_context_init(local_binding_sink_types, local_binding_sink_arena));
        SemanticAnalyzer* local_binding_sink_analyzer = semantic_analyzer_create(
            nullptr, local_binding_sink_types, local_binding_sink_arena);
        assert(local_binding_sink_analyzer != nullptr &&
               semantic_register_builtins(local_binding_sink_analyzer) &&
               semantic_analyze(local_binding_sink_analyzer, local_binding_sink_program) &&
               !local_binding_sink_analyzer->has_errors);
        IRBuilder* local_binding_sink_builder = ir_builder_create(
            "workflow-vm-local-binding-sinks");
        assert(local_binding_sink_builder != nullptr);
        ir_builder_set_excluded_function(local_binding_sink_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(local_binding_sink_builder, local_binding_sink_program,
                                        local_binding_sink_analyzer->symbol_table, nullptr));
        BCModule* local_binding_sink_bytecode = bc_emit_module(
            ir_builder_get_module(local_binding_sink_builder));
        assert(local_binding_sink_bytecode != nullptr);
        VjWorkflowCompileResult local_binding_sink_compile{};
        VjWorkflowIr* local_binding_sink_workflow = vj_workflow_compile_program(
            local_binding_sink_program, "release", std::strlen("release"),
            &local_binding_sink_compile);
        assert(local_binding_sink_workflow != nullptr &&
               local_binding_sink_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* local_binding_sink_vm = vj_vm_create();
        assert(local_binding_sink_vm != nullptr &&
               vj_vm_load_module(local_binding_sink_vm, local_binding_sink_bytecode) ==
                   VJ_RESULT_OK);
        Host local_binding_sink_host;
        VjWorkflowHostCallbacks local_binding_sink_callbacks{
            nullptr, nullptr, &local_binding_sink_host, enumerate, resolve_item, resolve_input};
        local_binding_sink_callbacks.emit_output = emit_activity_result_sink;
        local_binding_sink_callbacks.emit_publish = emit_activity_result_sink;
        local_binding_sink_callbacks.emit_artifact = emit_activity_result_sink;
        VjWorkflowVmInstance* local_binding_sink_instance = vj_workflow_vm_instance_create(
            local_binding_sink_vm, local_binding_sink_workflow, 1,
            &local_binding_sink_callbacks);
        assert(local_binding_sink_instance != nullptr);
        const VjWorkflowVmExecutionResult local_binding_sink_result =
            vj_workflow_vm_instance_start(local_binding_sink_instance);
        assert(local_binding_sink_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               local_binding_sink_host.output_count == 3);
        vj_workflow_vm_instance_destroy(local_binding_sink_instance);
        vj_vm_destroy(local_binding_sink_vm);
        vj_workflow_ir_destroy(local_binding_sink_workflow);
        bc_module_destroy(local_binding_sink_bytecode);
        ir_builder_destroy(local_binding_sink_builder);
        semantic_analyzer_destroy(local_binding_sink_analyzer);
        arena_destroy(local_binding_sink_arena);
    }
    {
        Arena* local_object_member_arena = arena_create(64 * 1024);
        assert(local_object_member_arena != nullptr);
        ASTProgram* local_object_member_program = parse(local_object_member_arena,
            "func makeObject() -> object {\n"
            "  return {value: 7, items: [7, 8]}\n"
            "}\n"
            "func release() {\n"
            "  output value from makeObject().value\n"
            "  publish makeObject().items[1] as item\n"
            "  artifact packaged from makeObject().value\n"
            "}\n");
        TypeContext* local_object_member_types = static_cast<TypeContext*>(
            arena_alloc(local_object_member_arena, sizeof(TypeContext)));
        assert(local_object_member_types != nullptr &&
               type_context_init(local_object_member_types, local_object_member_arena));
        SemanticAnalyzer* local_object_member_analyzer = semantic_analyzer_create(
            nullptr, local_object_member_types, local_object_member_arena);
        assert(local_object_member_analyzer != nullptr &&
               semantic_register_builtins(local_object_member_analyzer) &&
               semantic_analyze(local_object_member_analyzer, local_object_member_program) &&
               !local_object_member_analyzer->has_errors);
        IRBuilder* local_object_member_builder = ir_builder_create(
            "workflow-vm-local-object-member");
        assert(local_object_member_builder != nullptr);
        ir_builder_set_excluded_function(local_object_member_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(local_object_member_builder,
                                        local_object_member_program,
                                        local_object_member_analyzer->symbol_table, nullptr));
        BCModule* local_object_member_bytecode = bc_emit_module(
            ir_builder_get_module(local_object_member_builder));
        assert(local_object_member_bytecode != nullptr);
        VjWorkflowCompileResult local_object_member_compile{};
        VjWorkflowIr* local_object_member_workflow = vj_workflow_compile_program(
            local_object_member_program, "release", std::strlen("release"),
            &local_object_member_compile);
        assert(local_object_member_workflow != nullptr &&
               local_object_member_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* local_object_member_vm = vj_vm_create();
        assert(local_object_member_vm != nullptr &&
               vj_vm_load_module(local_object_member_vm, local_object_member_bytecode) ==
                   VJ_RESULT_OK);
        Host local_object_member_host;
        VjWorkflowHostCallbacks local_object_member_callbacks{
            nullptr, nullptr, &local_object_member_host, enumerate, resolve_item, resolve_input};
        local_object_member_callbacks.emit_output = emit_dynamic_object_member_sink;
        local_object_member_callbacks.emit_publish = emit_dynamic_object_member_sink;
        local_object_member_callbacks.emit_artifact = emit_dynamic_object_member_sink;
        VjWorkflowVmInstance* local_object_member_instance = vj_workflow_vm_instance_create(
            local_object_member_vm, local_object_member_workflow, 1,
            &local_object_member_callbacks);
        assert(local_object_member_instance != nullptr);
        const VjWorkflowVmExecutionResult local_object_member_result =
            vj_workflow_vm_instance_start(local_object_member_instance);
        assert(local_object_member_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               local_object_member_host.output_count == 3);
        vj_workflow_vm_instance_destroy(local_object_member_instance);
        vj_vm_destroy(local_object_member_vm);
        vj_workflow_ir_destroy(local_object_member_workflow);
        bc_module_destroy(local_object_member_bytecode);
        ir_builder_destroy(local_object_member_builder);
        semantic_analyzer_destroy(local_object_member_analyzer);
        arena_destroy(local_object_member_arena);
    }
    {
        Arena* local_literal_arena = arena_create(64 * 1024);
        assert(local_literal_arena != nullptr);
        ASTProgram* local_literal_program = parse(local_literal_arena,
            "func release() {\n"
            "  let objectValue = {value: 7, label: \"ready\"}\n"
            "  output localObject from objectValue\n"
            "  let arrayValue = [7, 8]\n"
            "  publish arrayValue as localArray\n"
            "  let tupleValue = (true, \"ready\")\n"
            "  artifact localTuple from tupleValue\n"
            "}\n");
        TypeContext* local_literal_types = static_cast<TypeContext*>(
            arena_alloc(local_literal_arena, sizeof(TypeContext)));
        assert(local_literal_types != nullptr &&
               type_context_init(local_literal_types, local_literal_arena));
        SemanticAnalyzer* local_literal_analyzer = semantic_analyzer_create(
            nullptr, local_literal_types, local_literal_arena);
        assert(local_literal_analyzer != nullptr &&
               semantic_register_builtins(local_literal_analyzer) &&
               semantic_analyze(local_literal_analyzer, local_literal_program) &&
               !local_literal_analyzer->has_errors);
        IRBuilder* local_literal_builder = ir_builder_create("workflow-vm-local-literals");
        assert(local_literal_builder != nullptr);
        ir_builder_set_excluded_function(local_literal_builder, "release", 7);
        assert(ir_builder_build_program(local_literal_builder, local_literal_program,
                                        local_literal_analyzer->symbol_table, nullptr));
        BCModule* local_literal_bytecode = bc_emit_module(
            ir_builder_get_module(local_literal_builder));
        assert(local_literal_bytecode != nullptr);
        VjWorkflowCompileResult local_literal_compile{};
        VjWorkflowIr* local_literal_workflow = vj_workflow_compile_program(
            local_literal_program, "release", 7, &local_literal_compile);
        assert(local_literal_workflow != nullptr &&
               local_literal_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* local_literal_vm = vj_vm_create();
        assert(local_literal_vm != nullptr &&
               vj_vm_load_module(local_literal_vm, local_literal_bytecode) == VJ_RESULT_OK);
        Host local_literal_host;
        VjWorkflowHostCallbacks local_literal_callbacks{
            nullptr, nullptr, &local_literal_host, enumerate, resolve_item, resolve_input};
        local_literal_callbacks.emit_output = emit_activity_result_sink;
        local_literal_callbacks.emit_publish = emit_activity_result_sink;
        local_literal_callbacks.emit_artifact = emit_activity_result_sink;
        VjWorkflowVmInstance* local_literal_instance = vj_workflow_vm_instance_create(
            local_literal_vm, local_literal_workflow, 1, &local_literal_callbacks);
        assert(local_literal_instance != nullptr);
        const VjWorkflowVmExecutionResult local_literal_result =
            vj_workflow_vm_instance_start(local_literal_instance);
        assert(local_literal_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               local_literal_host.output_count == 3);
        vj_workflow_vm_instance_destroy(local_literal_instance);
        vj_vm_destroy(local_literal_vm);
        vj_workflow_ir_destroy(local_literal_workflow);
        bc_module_destroy(local_literal_bytecode);
        ir_builder_destroy(local_literal_builder);
        semantic_analyzer_destroy(local_literal_analyzer);
        arena_destroy(local_literal_arena);
    }
    {
        Arena* local_input_arena = arena_create(64 * 1024);
        assert(local_input_arena != nullptr);
        ASTProgram* local_input_program = parse(local_input_arena,
            "func release() {\n"
            "  input payload: object\n"
            "  let localPayload = payload\n"
            "  output inputObject from localPayload\n"
            "  publish localPayload as inputPublished\n"
            "  artifact inputPackaged from localPayload\n"
            "}\n");
        TypeContext* local_input_types = static_cast<TypeContext*>(
            arena_alloc(local_input_arena, sizeof(TypeContext)));
        assert(local_input_types != nullptr && type_context_init(local_input_types, local_input_arena));
        SemanticAnalyzer* local_input_analyzer = semantic_analyzer_create(
            nullptr, local_input_types, local_input_arena);
        assert(local_input_analyzer != nullptr && semantic_register_builtins(local_input_analyzer) &&
               semantic_analyze(local_input_analyzer, local_input_program) &&
               !local_input_analyzer->has_errors);
        IRBuilder* local_input_builder = ir_builder_create("workflow-vm-local-input-binding");
        assert(local_input_builder != nullptr);
        ir_builder_set_excluded_function(local_input_builder, "release", 7);
        assert(ir_builder_build_program(local_input_builder, local_input_program,
                                        local_input_analyzer->symbol_table, nullptr));
        BCModule* local_input_bytecode = bc_emit_module(ir_builder_get_module(local_input_builder));
        assert(local_input_bytecode != nullptr);
        VjWorkflowCompileResult local_input_compile{};
        VjWorkflowIr* local_input_workflow = vj_workflow_compile_program(
            local_input_program, "release", 7, &local_input_compile);
        assert(local_input_workflow != nullptr && local_input_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* local_input_vm = vj_vm_create();
        assert(local_input_vm != nullptr &&
               vj_vm_load_module(local_input_vm, local_input_bytecode) == VJ_RESULT_OK);
        Host local_input_host;
        VjWorkflowHostCallbacks local_input_callbacks{
            nullptr, nullptr, &local_input_host, nullptr, nullptr, resolve_local_input_payload};
        local_input_callbacks.emit_output = emit_activity_result_sink;
        local_input_callbacks.emit_publish = emit_activity_result_sink;
        local_input_callbacks.emit_artifact = emit_activity_result_sink;
        VjWorkflowVmInstance* local_input_instance = vj_workflow_vm_instance_create(
            local_input_vm, local_input_workflow, 1, &local_input_callbacks);
        assert(local_input_instance != nullptr);
        VjWorkflowOperationSpec local_input_operation{};
        assert(vj_workflow_ir_get_operation_spec(
                   local_input_workflow,
                   vj_workflow_ir_block_operation_at(local_input_workflow, 1, 0),
                   &local_input_operation) == VJ_WORKFLOW_IR_OK);
        assert(local_input_operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT);
        assert(local_input_operation.argument_count == 1 &&
               local_input_operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT);
        const VjWorkflowVmExecutionResult local_input_result =
            vj_workflow_vm_instance_start(local_input_instance);
        assert(local_input_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
        assert(local_input_host.input_count == 3);
        assert(local_input_host.output_count == 3);
        vj_workflow_vm_instance_destroy(local_input_instance);
        vj_vm_destroy(local_input_vm);
        vj_workflow_ir_destroy(local_input_workflow);
        bc_module_destroy(local_input_bytecode);
        ir_builder_destroy(local_input_builder);
        semantic_analyzer_destroy(local_input_analyzer);
        arena_destroy(local_input_arena);
    }
    {
        Arena* fixed_schema_arena = arena_create(64 * 1024);
        assert(fixed_schema_arena != nullptr);
        ASTProgram* fixed_schema_program = parse(fixed_schema_arena,
            "struct Point { x: int, y: int }\n"
            "struct FixedShape { points: [Point; 2], rows: [[int; 2]; 2] }\n"
            "activity normalizeFixedShape(value: FixedShape) -> FixedShape "
            "effect external;\n"
            "func release() {\n"
            "  input payload: FixedShape\n"
            "  map item in records as normalized:\n"
            "    normalizeFixedShape(payload)\n"
            "}\n");
        TypeContext* fixed_schema_types = static_cast<TypeContext*>(
            arena_alloc(fixed_schema_arena, sizeof(TypeContext)));
        assert(fixed_schema_types != nullptr &&
               type_context_init(fixed_schema_types, fixed_schema_arena));
        SemanticAnalyzer* fixed_schema_analyzer = semantic_analyzer_create(
            nullptr, fixed_schema_types, fixed_schema_arena);
        assert(fixed_schema_analyzer != nullptr &&
               semantic_register_builtins(fixed_schema_analyzer));
        assert(semantic_analyze(fixed_schema_analyzer, fixed_schema_program) &&
               !fixed_schema_analyzer->has_errors);
        IRBuilder* fixed_schema_builder = ir_builder_create("workflow-vm-fixed-schema");
        assert(fixed_schema_builder != nullptr);
        ir_builder_set_excluded_function(fixed_schema_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(fixed_schema_builder, fixed_schema_program,
                                        fixed_schema_analyzer->symbol_table, nullptr));
        BCModule* fixed_schema_bytecode = bc_emit_module(
            ir_builder_get_module(fixed_schema_builder));
        assert(fixed_schema_bytecode != nullptr);
        VjWorkflowCompileResult fixed_schema_compile_result{};
        VjWorkflowIr* fixed_schema_workflow = vj_workflow_compile_program(
            fixed_schema_program, "release", std::strlen("release"),
            &fixed_schema_compile_result);
        assert(fixed_schema_workflow != nullptr &&
               fixed_schema_compile_result.error == VJ_WORKFLOW_COMPILE_OK &&
               vj_workflow_ir_schema_count(fixed_schema_workflow) == 2);
        VjWorkflowSchemaSpec fixed_shape_schema{};
        assert(vj_workflow_ir_find_schema(fixed_schema_workflow, "FixedShape", 10,
                                          &fixed_shape_schema) == VJ_WORKFLOW_IR_OK &&
               fixed_shape_schema.field_count == 2 &&
               fixed_shape_schema.fields[0].type_name_length ==
                   std::strlen("[Point;2]") &&
               std::memcmp(fixed_shape_schema.fields[0].type_name, "[Point;2]",
                           fixed_shape_schema.fields[0].type_name_length) == 0 &&
               fixed_shape_schema.fields[1].type_name_length ==
                   std::strlen("[[int;2];2]") &&
               std::memcmp(fixed_shape_schema.fields[1].type_name, "[[int;2];2]",
                           fixed_shape_schema.fields[1].type_name_length) == 0);
        VjVM* fixed_schema_vm = vj_vm_create();
        assert(fixed_schema_vm != nullptr &&
               vj_vm_load_module(fixed_schema_vm, fixed_schema_bytecode) == VJ_RESULT_OK);
        Host fixed_schema_host;
        VjWorkflowHostCallbacks fixed_schema_callbacks{
            nullptr, nullptr, &fixed_schema_host, enumerate, resolve_item, resolve_input};
        fixed_schema_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* fixed_schema_instance = vj_workflow_vm_instance_create(
            fixed_schema_vm, fixed_schema_workflow, 1, &fixed_schema_callbacks);
        assert(fixed_schema_instance != nullptr);
        const VjWorkflowVmExecutionResult fixed_schema_result =
            vj_workflow_vm_instance_start(fixed_schema_instance);
        assert(fixed_schema_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               fixed_schema_host.activity_count == fixed_schema_host.item_count &&
               fixed_schema_host.input_count == fixed_schema_host.item_count);
        vj_workflow_vm_instance_destroy(fixed_schema_instance);
        for (uint32_t mode = 1; mode <= 4; ++mode) {
            fixed_schema_host.named_schema_input_mode = mode;
            VjWorkflowVmInstance* invalid_instance = vj_workflow_vm_instance_create(
                fixed_schema_vm, fixed_schema_workflow, 1, &fixed_schema_callbacks);
            assert(invalid_instance != nullptr);
            const VjWorkflowVmExecutionResult invalid_result =
                vj_workflow_vm_instance_start(invalid_instance);
            assert(invalid_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
                   invalid_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
            vj_workflow_vm_instance_destroy(invalid_instance);
        }
        fixed_schema_host.named_schema_input_mode = 0;
        fixed_schema_host.wrong_activity_result = true;
        VjWorkflowVmInstance* wrong_result_instance = vj_workflow_vm_instance_create(
            fixed_schema_vm, fixed_schema_workflow, 1, &fixed_schema_callbacks);
        assert(wrong_result_instance != nullptr);
        assert(vj_workflow_vm_instance_start(wrong_result_instance).workflow_status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_vm_instance_destroy(wrong_result_instance);
        vj_vm_destroy(fixed_schema_vm);
        vj_workflow_ir_destroy(fixed_schema_workflow);
        bc_module_destroy(fixed_schema_bytecode);
        ir_builder_destroy(fixed_schema_builder);
        semantic_analyzer_destroy(fixed_schema_analyzer);
        arena_destroy(fixed_schema_arena);
    }

    {
        const char* binary_source =
            "activity consume(value: int) effect external;\n"
            "func release() {\n"
            "  input orderId: int\n"
            "  consume(orderId / 2 + 1 * 2 + 5 % 2)\n"
            "}\n";
        Arena* binary_arena = arena_create(64 * 1024);
        assert(binary_arena != nullptr);
        ASTProgram* binary_program = parse(binary_arena, binary_source);
        TypeContext* binary_types = static_cast<TypeContext*>(
            arena_alloc(binary_arena, sizeof(TypeContext)));
        assert(binary_types != nullptr && type_context_init(binary_types, binary_arena));
        SemanticAnalyzer* binary_analyzer = semantic_analyzer_create(
            nullptr, binary_types, binary_arena);
        assert(binary_analyzer != nullptr && semantic_register_builtins(binary_analyzer));
        assert(semantic_analyze(binary_analyzer, binary_program) &&
               !binary_analyzer->has_errors);
        IRBuilder* binary_builder = ir_builder_create("workflow-vm-binary-expression");
        assert(binary_builder != nullptr);
        ir_builder_set_excluded_function(binary_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(binary_builder, binary_program,
                                        binary_analyzer->symbol_table, nullptr));
        BCModule* binary_bytecode = bc_emit_module(ir_builder_get_module(binary_builder));
        assert(binary_bytecode != nullptr);
        VjWorkflowCompileResult binary_compile_result{};
        VjWorkflowIr* binary_workflow = vj_workflow_compile_program(
            binary_program, "release", std::strlen("release"), &binary_compile_result);
        assert(binary_workflow != nullptr &&
               binary_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* binary_vm = vj_vm_create();
        assert(binary_vm != nullptr &&
               vj_vm_load_module(binary_vm, binary_bytecode) == VJ_RESULT_OK);
        Host binary_host;
        binary_host.expected_consume_value = 23;
        VjWorkflowHostCallbacks binary_callbacks{
            nullptr, nullptr, &binary_host, enumerate, resolve_item, resolve_input};
        binary_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* binary_instance = vj_workflow_vm_instance_create(
            binary_vm, binary_workflow, 1, &binary_callbacks);
        assert(binary_instance != nullptr);
        const VjWorkflowVmExecutionResult binary_result =
            vj_workflow_vm_instance_start(binary_instance);
        assert(binary_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               binary_host.input_count == 1 && binary_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(binary_instance);
        vj_vm_destroy(binary_vm);
        vj_workflow_ir_destroy(binary_workflow);
        bc_module_destroy(binary_bytecode);
        ir_builder_destroy(binary_builder);
        semantic_analyzer_destroy(binary_analyzer);
        arena_destroy(binary_arena);
    }
    {
        const char* division_by_zero_source =
            "activity consume(value: int) effect external;\n"
            "func release() {\n"
            "  input orderId: int\n"
            "  consume(orderId / 0)\n"
            "}\n";
        Arena* division_by_zero_arena = arena_create(64 * 1024);
        assert(division_by_zero_arena != nullptr);
        ASTProgram* division_by_zero_program = parse(
            division_by_zero_arena, division_by_zero_source);
        TypeContext* division_by_zero_types = static_cast<TypeContext*>(
            arena_alloc(division_by_zero_arena, sizeof(TypeContext)));
        assert(division_by_zero_types != nullptr &&
               type_context_init(division_by_zero_types, division_by_zero_arena));
        SemanticAnalyzer* division_by_zero_analyzer = semantic_analyzer_create(
            nullptr, division_by_zero_types, division_by_zero_arena);
        assert(division_by_zero_analyzer != nullptr &&
               semantic_register_builtins(division_by_zero_analyzer));
        assert(semantic_analyze(division_by_zero_analyzer, division_by_zero_program) &&
               !division_by_zero_analyzer->has_errors);
        IRBuilder* division_by_zero_builder = ir_builder_create(
            "workflow-vm-binary-division-by-zero");
        assert(division_by_zero_builder != nullptr);
        ir_builder_set_excluded_function(
            division_by_zero_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(
            division_by_zero_builder, division_by_zero_program,
            division_by_zero_analyzer->symbol_table, nullptr));
        BCModule* division_by_zero_bytecode = bc_emit_module(
            ir_builder_get_module(division_by_zero_builder));
        assert(division_by_zero_bytecode != nullptr);
        VjWorkflowCompileResult division_by_zero_compile_result{};
        VjWorkflowIr* division_by_zero_workflow = vj_workflow_compile_program(
            division_by_zero_program, "release", std::strlen("release"),
            &division_by_zero_compile_result);
        assert(division_by_zero_workflow != nullptr &&
               division_by_zero_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* division_by_zero_vm = vj_vm_create();
        assert(division_by_zero_vm != nullptr &&
               vj_vm_load_module(division_by_zero_vm, division_by_zero_bytecode) ==
                   VJ_RESULT_OK);
        Host division_by_zero_host;
        VjWorkflowHostCallbacks division_by_zero_callbacks{
            nullptr, nullptr, &division_by_zero_host, enumerate, resolve_item, resolve_input};
        division_by_zero_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* division_by_zero_instance =
            vj_workflow_vm_instance_create(
                division_by_zero_vm, division_by_zero_workflow, 1,
                &division_by_zero_callbacks);
        assert(division_by_zero_instance != nullptr);
        const VjWorkflowVmExecutionResult division_by_zero_result =
            vj_workflow_vm_instance_start(division_by_zero_instance);
        assert(division_by_zero_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
               division_by_zero_result.vm_result == VJ_RESULT_DIVIDE_BY_ZERO &&
               division_by_zero_host.activity_count == 0);
        vj_workflow_vm_instance_destroy(division_by_zero_instance);
        vj_vm_destroy(division_by_zero_vm);
        vj_workflow_ir_destroy(division_by_zero_workflow);
        bc_module_destroy(division_by_zero_bytecode);
        ir_builder_destroy(division_by_zero_builder);
        semantic_analyzer_destroy(division_by_zero_analyzer);
        arena_destroy(division_by_zero_arena);
    }
    {
        const char* float_source =
            "activity consume(value: float) effect external;\n"
            "func release() {\n"
            "  input orderId: float\n"
            "  consume(orderId / 2 + 1.5 * 2.0 + 5 % 2.0)\n"
            "}\n";
        Arena* float_arena = arena_create(64 * 1024);
        assert(float_arena != nullptr);
        ASTProgram* float_program = parse(float_arena, float_source);
        TypeContext* float_types = static_cast<TypeContext*>(
            arena_alloc(float_arena, sizeof(TypeContext)));
        assert(float_types != nullptr && type_context_init(float_types, float_arena));
        SemanticAnalyzer* float_analyzer = semantic_analyzer_create(
            nullptr, float_types, float_arena);
        assert(float_analyzer != nullptr && semantic_register_builtins(float_analyzer));
        assert(semantic_analyze(float_analyzer, float_program) &&
               !float_analyzer->has_errors);
        IRBuilder* float_builder = ir_builder_create("workflow-vm-float-binary");
        assert(float_builder != nullptr);
        ir_builder_set_excluded_function(float_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(float_builder, float_program,
                                        float_analyzer->symbol_table, nullptr));
        BCModule* float_bytecode = bc_emit_module(ir_builder_get_module(float_builder));
        assert(float_bytecode != nullptr);
        VjWorkflowCompileResult float_compile_result{};
        VjWorkflowIr* float_workflow = vj_workflow_compile_program(
            float_program, "release", 7, &float_compile_result);
        assert(float_workflow != nullptr &&
               float_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* float_vm = vj_vm_create();
        assert(float_vm != nullptr &&
               vj_vm_load_module(float_vm, float_bytecode) == VJ_RESULT_OK);
        Host float_host;
        float_host.expected_consume_float = 24.5;
        VjWorkflowHostCallbacks float_callbacks{
            nullptr, nullptr, &float_host, enumerate, resolve_item, resolve_input};
        float_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* float_instance = vj_workflow_vm_instance_create(
            float_vm, float_workflow, 1, &float_callbacks);
        assert(float_instance != nullptr);
        const VjWorkflowVmExecutionResult float_result =
            vj_workflow_vm_instance_start(float_instance);
        assert(float_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               float_host.input_count == 1 && float_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(float_instance);
        vj_vm_destroy(float_vm);
        vj_workflow_ir_destroy(float_workflow);
        bc_module_destroy(float_bytecode);
        ir_builder_destroy(float_builder);
        semantic_analyzer_destroy(float_analyzer);
        arena_destroy(float_arena);
    }
    {
        const char* numeric_unary_source =
            "activity consumeInt(value: int) effect external;\n"
            "activity consumeFloat(value: float) effect external;\n"
            "func release() {\n"
            "  input orderId: int\n"
            "  input ratio: float\n"
            "  consumeInt(-orderId)\n"
            "  consumeFloat(-ratio)\n"
            "}\n";
        Arena* numeric_unary_arena = arena_create(64 * 1024);
        assert(numeric_unary_arena != nullptr);
        ASTProgram* numeric_unary_program = parse(numeric_unary_arena, numeric_unary_source);
        TypeContext* numeric_unary_types = static_cast<TypeContext*>(
            arena_alloc(numeric_unary_arena, sizeof(TypeContext)));
        assert(numeric_unary_types != nullptr &&
               type_context_init(numeric_unary_types, numeric_unary_arena));
        SemanticAnalyzer* numeric_unary_analyzer = semantic_analyzer_create(
            nullptr, numeric_unary_types, numeric_unary_arena);
        assert(numeric_unary_analyzer != nullptr &&
               semantic_register_builtins(numeric_unary_analyzer));
        assert(semantic_analyze(numeric_unary_analyzer, numeric_unary_program) &&
               !numeric_unary_analyzer->has_errors);
        IRBuilder* numeric_unary_builder = ir_builder_create("workflow-vm-numeric-unary");
        assert(numeric_unary_builder != nullptr);
        ir_builder_set_excluded_function(numeric_unary_builder, "release", 7);
        assert(ir_builder_build_program(numeric_unary_builder, numeric_unary_program,
                                        numeric_unary_analyzer->symbol_table, nullptr));
        BCModule* numeric_unary_bytecode = bc_emit_module(
            ir_builder_get_module(numeric_unary_builder));
        assert(numeric_unary_bytecode != nullptr);
        VjWorkflowCompileResult numeric_unary_compile_result{};
        VjWorkflowIr* numeric_unary_workflow = vj_workflow_compile_program(
            numeric_unary_program, "release", 7, &numeric_unary_compile_result);
        assert(numeric_unary_workflow != nullptr &&
               numeric_unary_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* numeric_unary_vm = vj_vm_create();
        assert(numeric_unary_vm != nullptr &&
               vj_vm_load_module(numeric_unary_vm, numeric_unary_bytecode) == VJ_RESULT_OK);
        Host numeric_unary_host;
        numeric_unary_host.expected_consume_value = -41;
        numeric_unary_host.expected_consume_float = -2.5;
        VjWorkflowHostCallbacks numeric_unary_callbacks{
            nullptr, nullptr, &numeric_unary_host, enumerate, resolve_item, resolve_input};
        numeric_unary_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* numeric_unary_instance = vj_workflow_vm_instance_create(
            numeric_unary_vm, numeric_unary_workflow, 1, &numeric_unary_callbacks);
        assert(numeric_unary_instance != nullptr);
        const VjWorkflowVmExecutionResult numeric_unary_vm_result =
            vj_workflow_vm_instance_start(numeric_unary_instance);
        assert(numeric_unary_vm_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               numeric_unary_host.input_count == 2 &&
               numeric_unary_host.activity_count == 2);
        vj_workflow_vm_instance_destroy(numeric_unary_instance);
        vj_vm_destroy(numeric_unary_vm);
        vj_workflow_ir_destroy(numeric_unary_workflow);
        bc_module_destroy(numeric_unary_bytecode);
        ir_builder_destroy(numeric_unary_builder);
        semantic_analyzer_destroy(numeric_unary_analyzer);
        arena_destroy(numeric_unary_arena);
    }
    {
        const char* ternary_source =
            "activity consume(value: float) effect external;\n"
            "func release() {\n"
            "  input enabled: bool\n"
            "  consume(enabled ? 41 : 7.5)\n"
            "}\n";
        Arena* ternary_arena = arena_create(64 * 1024);
        assert(ternary_arena != nullptr);
        ASTProgram* ternary_program = parse(ternary_arena, ternary_source);
        TypeContext* ternary_types = static_cast<TypeContext*>(
            arena_alloc(ternary_arena, sizeof(TypeContext)));
        assert(ternary_types != nullptr && type_context_init(ternary_types, ternary_arena));
        SemanticAnalyzer* ternary_analyzer = semantic_analyzer_create(
            nullptr, ternary_types, ternary_arena);
        assert(ternary_analyzer != nullptr && semantic_register_builtins(ternary_analyzer));
        assert(semantic_analyze(ternary_analyzer, ternary_program) &&
               !ternary_analyzer->has_errors);
        IRBuilder* ternary_builder = ir_builder_create("workflow-vm-ternary");
        assert(ternary_builder != nullptr);
        ir_builder_set_excluded_function(ternary_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(ternary_builder, ternary_program,
                                        ternary_analyzer->symbol_table, nullptr));
        BCModule* ternary_bytecode = bc_emit_module(ir_builder_get_module(ternary_builder));
        assert(ternary_bytecode != nullptr);
        VjWorkflowCompileResult ternary_compile_result{};
        VjWorkflowIr* ternary_workflow = vj_workflow_compile_program(
            ternary_program, "release", 7, &ternary_compile_result);
        assert(ternary_workflow != nullptr &&
               ternary_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* ternary_vm = vj_vm_create();
        assert(ternary_vm != nullptr &&
               vj_vm_load_module(ternary_vm, ternary_bytecode) == VJ_RESULT_OK);
        Host ternary_host;
        ternary_host.expected_consume_float = 41.0;
        VjWorkflowHostCallbacks ternary_callbacks{
            nullptr, nullptr, &ternary_host, enumerate, resolve_item, resolve_input};
        ternary_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* ternary_instance = vj_workflow_vm_instance_create(
            ternary_vm, ternary_workflow, 1, &ternary_callbacks);
        assert(ternary_instance != nullptr);
        const VjWorkflowVmExecutionResult ternary_result =
            vj_workflow_vm_instance_start(ternary_instance);
        assert(ternary_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               ternary_host.input_count == 1 && ternary_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(ternary_instance);
        vj_vm_destroy(ternary_vm);
        vj_workflow_ir_destroy(ternary_workflow);
        bc_module_destroy(ternary_bytecode);
        ir_builder_destroy(ternary_builder);
        semantic_analyzer_destroy(ternary_analyzer);
        arena_destroy(ternary_arena);
    }
    {
        const char* float_division_by_zero_source =
            "activity consume(value: float) effect external;\n"
            "func release() {\n"
            "  input orderId: float\n"
            "  consume(orderId / 0.0)\n"
            "}\n";
        Arena* float_zero_arena = arena_create(64 * 1024);
        assert(float_zero_arena != nullptr);
        ASTProgram* float_zero_program = parse(float_zero_arena,
                                                float_division_by_zero_source);
        TypeContext* float_zero_types = static_cast<TypeContext*>(
            arena_alloc(float_zero_arena, sizeof(TypeContext)));
        assert(float_zero_types != nullptr &&
               type_context_init(float_zero_types, float_zero_arena));
        SemanticAnalyzer* float_zero_analyzer = semantic_analyzer_create(
            nullptr, float_zero_types, float_zero_arena);
        assert(float_zero_analyzer != nullptr &&
               semantic_register_builtins(float_zero_analyzer));
        assert(semantic_analyze(float_zero_analyzer, float_zero_program) &&
               !float_zero_analyzer->has_errors);
        IRBuilder* float_zero_builder = ir_builder_create(
            "workflow-vm-float-division-by-zero");
        assert(float_zero_builder != nullptr);
        ir_builder_set_excluded_function(float_zero_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(float_zero_builder, float_zero_program,
                                        float_zero_analyzer->symbol_table, nullptr));
        BCModule* float_zero_bytecode = bc_emit_module(
            ir_builder_get_module(float_zero_builder));
        assert(float_zero_bytecode != nullptr);
        VjWorkflowCompileResult float_zero_compile_result{};
        VjWorkflowIr* float_zero_workflow = vj_workflow_compile_program(
            float_zero_program, "release", 7, &float_zero_compile_result);
        assert(float_zero_workflow != nullptr &&
               float_zero_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* float_zero_vm = vj_vm_create();
        assert(float_zero_vm != nullptr &&
               vj_vm_load_module(float_zero_vm, float_zero_bytecode) == VJ_RESULT_OK);
        Host float_zero_host;
        VjWorkflowHostCallbacks float_zero_callbacks{
            nullptr, nullptr, &float_zero_host, enumerate, resolve_item, resolve_input};
        float_zero_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* float_zero_instance = vj_workflow_vm_instance_create(
            float_zero_vm, float_zero_workflow, 1, &float_zero_callbacks);
        assert(float_zero_instance != nullptr);
        const VjWorkflowVmExecutionResult float_zero_result =
            vj_workflow_vm_instance_start(float_zero_instance);
        assert(float_zero_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
               float_zero_result.vm_result == VJ_RESULT_DIVIDE_BY_ZERO &&
               float_zero_host.activity_count == 0);
        vj_workflow_vm_instance_destroy(float_zero_instance);
        vj_vm_destroy(float_zero_vm);
        vj_workflow_ir_destroy(float_zero_workflow);
        bc_module_destroy(float_zero_bytecode);
        ir_builder_destroy(float_zero_builder);
        semantic_analyzer_destroy(float_zero_analyzer);
        arena_destroy(float_zero_arena);
    }
    {
        const char* float_modulo_by_zero_source =
            "activity consume(value: float) effect external;\n"
            "func release() {\n"
            "  input orderId: float\n"
            "  consume(orderId % 0.0)\n"
            "}\n";
        Arena* float_modulo_zero_arena = arena_create(64 * 1024);
        assert(float_modulo_zero_arena != nullptr);
        ASTProgram* float_modulo_zero_program = parse(
            float_modulo_zero_arena, float_modulo_by_zero_source);
        TypeContext* float_modulo_zero_types = static_cast<TypeContext*>(
            arena_alloc(float_modulo_zero_arena, sizeof(TypeContext)));
        assert(float_modulo_zero_types != nullptr &&
               type_context_init(float_modulo_zero_types, float_modulo_zero_arena));
        SemanticAnalyzer* float_modulo_zero_analyzer = semantic_analyzer_create(
            nullptr, float_modulo_zero_types, float_modulo_zero_arena);
        assert(float_modulo_zero_analyzer != nullptr &&
               semantic_register_builtins(float_modulo_zero_analyzer));
        assert(semantic_analyze(float_modulo_zero_analyzer, float_modulo_zero_program) &&
               !float_modulo_zero_analyzer->has_errors);
        IRBuilder* float_modulo_zero_builder = ir_builder_create(
            "workflow-vm-float-modulo-by-zero");
        assert(float_modulo_zero_builder != nullptr);
        ir_builder_set_excluded_function(float_modulo_zero_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            float_modulo_zero_builder, float_modulo_zero_program,
            float_modulo_zero_analyzer->symbol_table, nullptr));
        BCModule* float_modulo_zero_bytecode = bc_emit_module(
            ir_builder_get_module(float_modulo_zero_builder));
        assert(float_modulo_zero_bytecode != nullptr);
        VjWorkflowCompileResult float_modulo_zero_compile_result{};
        VjWorkflowIr* float_modulo_zero_workflow = vj_workflow_compile_program(
            float_modulo_zero_program, "release", 7,
            &float_modulo_zero_compile_result);
        assert(float_modulo_zero_workflow != nullptr &&
               float_modulo_zero_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* float_modulo_zero_vm = vj_vm_create();
        assert(float_modulo_zero_vm != nullptr &&
               vj_vm_load_module(float_modulo_zero_vm, float_modulo_zero_bytecode) ==
                   VJ_RESULT_OK);
        Host float_modulo_zero_host;
        VjWorkflowHostCallbacks float_modulo_zero_callbacks{
            nullptr, nullptr, &float_modulo_zero_host, enumerate, resolve_item,
            resolve_input};
        float_modulo_zero_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* float_modulo_zero_instance =
            vj_workflow_vm_instance_create(
                float_modulo_zero_vm, float_modulo_zero_workflow, 1,
                &float_modulo_zero_callbacks);
        assert(float_modulo_zero_instance != nullptr);
        const VjWorkflowVmExecutionResult float_modulo_zero_result =
            vj_workflow_vm_instance_start(float_modulo_zero_instance);
        assert(float_modulo_zero_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED &&
               float_modulo_zero_result.vm_result == VJ_RESULT_DIVIDE_BY_ZERO &&
               float_modulo_zero_host.activity_count == 0);
        vj_workflow_vm_instance_destroy(float_modulo_zero_instance);
        vj_vm_destroy(float_modulo_zero_vm);
        vj_workflow_ir_destroy(float_modulo_zero_workflow);
        bc_module_destroy(float_modulo_zero_bytecode);
        ir_builder_destroy(float_modulo_zero_builder);
        semantic_analyzer_destroy(float_modulo_zero_analyzer);
        arena_destroy(float_modulo_zero_arena);
    }
    {
        const char* boolean_source =
            "activity consume(value: bool) effect external;\n"
            "func release() {\n"
            "  input orderId: bool\n"
            "  consume(!(orderId && false))\n"
            "}\n";
        Arena* boolean_arena = arena_create(64 * 1024);
        assert(boolean_arena != nullptr);
        ASTProgram* boolean_program = parse(boolean_arena, boolean_source);
        TypeContext* boolean_types = static_cast<TypeContext*>(
            arena_alloc(boolean_arena, sizeof(TypeContext)));
        assert(boolean_types != nullptr && type_context_init(boolean_types, boolean_arena));
        SemanticAnalyzer* boolean_analyzer = semantic_analyzer_create(
            nullptr, boolean_types, boolean_arena);
        assert(boolean_analyzer != nullptr && semantic_register_builtins(boolean_analyzer));
        assert(semantic_analyze(boolean_analyzer, boolean_program) &&
               !boolean_analyzer->has_errors);
        IRBuilder* boolean_builder = ir_builder_create("workflow-vm-boolean-binary");
        assert(boolean_builder != nullptr);
        ir_builder_set_excluded_function(boolean_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(boolean_builder, boolean_program,
                                        boolean_analyzer->symbol_table, nullptr));
        BCModule* boolean_bytecode = bc_emit_module(ir_builder_get_module(boolean_builder));
        assert(boolean_bytecode != nullptr);
        VjWorkflowCompileResult boolean_compile_result{};
        VjWorkflowIr* boolean_workflow = vj_workflow_compile_program(
            boolean_program, "release", 7, &boolean_compile_result);
        assert(boolean_workflow != nullptr &&
               boolean_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* boolean_vm = vj_vm_create();
        assert(boolean_vm != nullptr &&
               vj_vm_load_module(boolean_vm, boolean_bytecode) == VJ_RESULT_OK);
        Host boolean_host;
        VjWorkflowHostCallbacks boolean_callbacks{
            nullptr, nullptr, &boolean_host, enumerate, resolve_item, resolve_input};
        boolean_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* boolean_instance = vj_workflow_vm_instance_create(
            boolean_vm, boolean_workflow, 1, &boolean_callbacks);
        assert(boolean_instance != nullptr);
        const VjWorkflowVmExecutionResult boolean_result =
            vj_workflow_vm_instance_start(boolean_instance);
        assert(boolean_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               boolean_host.input_count == 1 && boolean_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(boolean_instance);
        vj_vm_destroy(boolean_vm);
        vj_workflow_ir_destroy(boolean_workflow);
        bc_module_destroy(boolean_bytecode);
        ir_builder_destroy(boolean_builder);
        semantic_analyzer_destroy(boolean_analyzer);
        arena_destroy(boolean_arena);
    }
    {
        const char* member_source =
            "struct Address { city: string; }\n"
            "struct Customer { id: int; active: bool; address: Address; tags: [string]; }\n"
            "activity consume(value: int) effect external;\n"
            "func release() {\n"
            "  input customer: Customer\n"
            "  consume(customer.id)\n"
            "}\n";
        Arena* member_arena = arena_create(64 * 1024);
        assert(member_arena != nullptr);
        ASTProgram* member_program = parse(member_arena, member_source);
        TypeContext* member_types = static_cast<TypeContext*>(
            arena_alloc(member_arena, sizeof(TypeContext)));
        assert(member_types != nullptr && type_context_init(member_types, member_arena));
        SemanticAnalyzer* member_analyzer = semantic_analyzer_create(
            nullptr, member_types, member_arena);
        assert(member_analyzer != nullptr && semantic_register_builtins(member_analyzer));
        assert(semantic_analyze(member_analyzer, member_program) &&
               !member_analyzer->has_errors);
        IRBuilder* member_builder = ir_builder_create("workflow-vm-member-input");
        assert(member_builder != nullptr);
        ir_builder_set_excluded_function(member_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(member_builder, member_program,
                                        member_analyzer->symbol_table, nullptr));
        BCModule* member_bytecode = bc_emit_module(ir_builder_get_module(member_builder));
        assert(member_bytecode != nullptr);
        VjWorkflowCompileResult member_compile_result{};
        VjWorkflowIr* member_workflow = vj_workflow_compile_program(
            member_program, "release", std::strlen("release"), &member_compile_result);
        assert(member_workflow != nullptr &&
               member_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* member_vm = vj_vm_create();
        assert(member_vm != nullptr &&
               vj_vm_load_module(member_vm, member_bytecode) == VJ_RESULT_OK);
        Host member_host;
        member_host.expected_consume_value = 41;
        VjWorkflowHostCallbacks member_callbacks{
            nullptr, nullptr, &member_host, enumerate, resolve_item, resolve_input};
        member_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* member_instance = vj_workflow_vm_instance_create(
            member_vm, member_workflow, 1, &member_callbacks);
        assert(member_instance != nullptr);
        const VjWorkflowVmExecutionResult member_result =
            vj_workflow_vm_instance_start(member_instance);
        assert(member_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               member_host.input_count == 1 && member_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(member_instance);
        vj_vm_destroy(member_vm);
        vj_workflow_ir_destroy(member_workflow);
        bc_module_destroy(member_bytecode);
        ir_builder_destroy(member_builder);
        semantic_analyzer_destroy(member_analyzer);
        arena_destroy(member_arena);
    }

    {
        const char* local_runtime_aggregate_source =
            "func makeObject() -> object { return {value: 7, label: \"ready\"} }\n"
            "func makeArray() -> [int] { return [7, 8] }\n"
            "func release() {\n"
            "  let objectValue = makeObject()\n"
            "  output localObject from objectValue\n"
            "  let arrayValue = makeArray()\n"
            "  publish arrayValue as localArray\n"
            "  artifact localAggregate from makeObject()\n"
            "}\n";
        Arena* local_runtime_aggregate_arena = arena_create(64 * 1024);
        assert(local_runtime_aggregate_arena != nullptr);
        ASTProgram* local_runtime_aggregate_program = parse(
            local_runtime_aggregate_arena, local_runtime_aggregate_source);
        TypeContext* local_runtime_aggregate_types = static_cast<TypeContext*>(
            arena_alloc(local_runtime_aggregate_arena, sizeof(TypeContext)));
        assert(local_runtime_aggregate_types != nullptr &&
               type_context_init(local_runtime_aggregate_types, local_runtime_aggregate_arena));
        SemanticAnalyzer* local_runtime_aggregate_analyzer = semantic_analyzer_create(
            nullptr, local_runtime_aggregate_types, local_runtime_aggregate_arena);
        assert(local_runtime_aggregate_analyzer != nullptr &&
               semantic_register_builtins(local_runtime_aggregate_analyzer) &&
               semantic_analyze(local_runtime_aggregate_analyzer,
                                local_runtime_aggregate_program) &&
               !local_runtime_aggregate_analyzer->has_errors);
        IRBuilder* local_runtime_aggregate_builder = ir_builder_create(
            "workflow-vm-local-runtime-aggregate-sinks");
        assert(local_runtime_aggregate_builder != nullptr);
        ir_builder_set_excluded_function(local_runtime_aggregate_builder, "release", 7);
        assert(ir_builder_build_program(
            local_runtime_aggregate_builder, local_runtime_aggregate_program,
            local_runtime_aggregate_analyzer->symbol_table, nullptr));
        BCModule* local_runtime_aggregate_bytecode = bc_emit_module(
            ir_builder_get_module(local_runtime_aggregate_builder));
        assert(local_runtime_aggregate_bytecode != nullptr);
        VjWorkflowCompileResult local_runtime_aggregate_compile{};
        VjWorkflowIr* local_runtime_aggregate_workflow = vj_workflow_compile_program(
            local_runtime_aggregate_program, "release", 7,
            &local_runtime_aggregate_compile);
        assert(local_runtime_aggregate_workflow != nullptr &&
               local_runtime_aggregate_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* local_runtime_aggregate_vm = vj_vm_create();
        assert(local_runtime_aggregate_vm != nullptr &&
               vj_vm_load_module(local_runtime_aggregate_vm,
                                 local_runtime_aggregate_bytecode) == VJ_RESULT_OK);
        Host local_runtime_aggregate_host;
        VjWorkflowHostCallbacks local_runtime_aggregate_callbacks{
            nullptr, nullptr, &local_runtime_aggregate_host, enumerate, resolve_item,
            resolve_input};
        local_runtime_aggregate_callbacks.emit_output = emit_activity_result_sink;
        local_runtime_aggregate_callbacks.emit_publish = emit_activity_result_sink;
        local_runtime_aggregate_callbacks.emit_artifact = emit_activity_result_sink;
        VjWorkflowVmInstance* local_runtime_aggregate_instance = vj_workflow_vm_instance_create(
            local_runtime_aggregate_vm, local_runtime_aggregate_workflow, 1,
            &local_runtime_aggregate_callbacks);
        assert(local_runtime_aggregate_instance != nullptr);
        const VjWorkflowVmExecutionResult local_runtime_aggregate_result =
            vj_workflow_vm_instance_start(local_runtime_aggregate_instance);
        assert(local_runtime_aggregate_result.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               local_runtime_aggregate_host.output_count == 3);
        vj_workflow_vm_instance_destroy(local_runtime_aggregate_instance);
        vj_vm_destroy(local_runtime_aggregate_vm);
        vj_workflow_ir_destroy(local_runtime_aggregate_workflow);
        bc_module_destroy(local_runtime_aggregate_bytecode);
        ir_builder_destroy(local_runtime_aggregate_builder);
        semantic_analyzer_destroy(local_runtime_aggregate_analyzer);
        arena_destroy(local_runtime_aggregate_arena);
    }
    {
        const char* aggregate_helper_source =
            "func makeObject() -> object { return {value: 41} }\n"
            "activity consumeObject(value: object) effect external;\n"
            "func release() { consumeObject(makeObject()) }\n";
        Arena* aggregate_helper_arena = arena_create(64 * 1024);
        assert(aggregate_helper_arena != nullptr);
        ASTProgram* aggregate_helper_program =
            parse(aggregate_helper_arena, aggregate_helper_source);
        TypeContext* aggregate_helper_types = static_cast<TypeContext*>(
            arena_alloc(aggregate_helper_arena, sizeof(TypeContext)));
        assert(aggregate_helper_types != nullptr &&
               type_context_init(aggregate_helper_types, aggregate_helper_arena));
        SemanticAnalyzer* aggregate_helper_analyzer = semantic_analyzer_create(
            nullptr, aggregate_helper_types, aggregate_helper_arena);
        assert(aggregate_helper_analyzer != nullptr &&
               semantic_register_builtins(aggregate_helper_analyzer));
        assert(semantic_analyze(aggregate_helper_analyzer, aggregate_helper_program) &&
               !aggregate_helper_analyzer->has_errors);
        IRBuilder* aggregate_helper_builder =
            ir_builder_create("workflow-vm-aggregate-helper-expression");
        assert(aggregate_helper_builder != nullptr);
        ir_builder_set_excluded_function(aggregate_helper_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(aggregate_helper_builder,
                                        aggregate_helper_program,
                                        aggregate_helper_analyzer->symbol_table, nullptr));
        BCModule* aggregate_helper_bytecode =
            bc_emit_module(ir_builder_get_module(aggregate_helper_builder));
        assert(aggregate_helper_bytecode != nullptr);
        VjWorkflowCompileResult aggregate_helper_compile_result{};
        VjWorkflowIr* aggregate_helper_workflow = vj_workflow_compile_program(
            aggregate_helper_program, "release", std::strlen("release"),
            &aggregate_helper_compile_result);
        assert(aggregate_helper_workflow != nullptr &&
               aggregate_helper_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* aggregate_helper_vm = vj_vm_create();
        assert(aggregate_helper_vm != nullptr &&
               vj_vm_load_module(aggregate_helper_vm, aggregate_helper_bytecode) ==
                   VJ_RESULT_OK);
        Host aggregate_helper_host;
        VjWorkflowHostCallbacks aggregate_helper_callbacks{
            nullptr, nullptr, &aggregate_helper_host, enumerate, resolve_item, resolve_input};
        aggregate_helper_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* aggregate_helper_instance = vj_workflow_vm_instance_create(
            aggregate_helper_vm, aggregate_helper_workflow, 1,
            &aggregate_helper_callbacks);
        assert(aggregate_helper_instance != nullptr);
        const VjWorkflowVmExecutionResult aggregate_helper_result =
            vj_workflow_vm_instance_start(aggregate_helper_instance);
        assert(aggregate_helper_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               aggregate_helper_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(aggregate_helper_instance);
        vj_vm_destroy(aggregate_helper_vm);
        vj_workflow_ir_destroy(aggregate_helper_workflow);
        bc_module_destroy(aggregate_helper_bytecode);
        ir_builder_destroy(aggregate_helper_builder);
        semantic_analyzer_destroy(aggregate_helper_analyzer);
        arena_destroy(aggregate_helper_arena);
    }

    {
        const char* dynamic_aggregate_return_source =
            "struct Entry { payload: object }\n"
            "struct Envelope { history: [Entry] }\n"
            "func makeFirst() -> Envelope {\n"
            "  return Envelope {history: [Entry {payload: {customer: {value: 41}}}]}\n"
            "}\n"
            "func makeSecond() -> Envelope {\n"
            "  return Envelope {history: [Entry {payload: {customer: {value: 42}}}]}\n"
            "}\n"
            "activity consume(value: any) effect external;\n"
            "func release() {\n"
            "  input enabled: bool\n"
            "  input indexPosition: int\n"
            "  input indexField: string\n"
            "  consume(enabled ? (makeFirst().history[indexPosition].payload[indexField] as any) : "
            "(makeSecond().history[indexPosition].payload[indexField] as any))\n"
            "}\n";
        Arena* dynamic_aggregate_return_arena = arena_create(64 * 1024);
        assert(dynamic_aggregate_return_arena != nullptr);
        ASTProgram* dynamic_aggregate_return_program =
            parse(dynamic_aggregate_return_arena, dynamic_aggregate_return_source);
        TypeContext* dynamic_aggregate_return_types = static_cast<TypeContext*>(
            arena_alloc(dynamic_aggregate_return_arena, sizeof(TypeContext)));
        assert(dynamic_aggregate_return_types != nullptr &&
               type_context_init(dynamic_aggregate_return_types, dynamic_aggregate_return_arena));
        SemanticAnalyzer* dynamic_aggregate_return_analyzer = semantic_analyzer_create(
            nullptr, dynamic_aggregate_return_types, dynamic_aggregate_return_arena);
        assert(dynamic_aggregate_return_analyzer != nullptr &&
               semantic_register_builtins(dynamic_aggregate_return_analyzer));
        assert(semantic_analyze(dynamic_aggregate_return_analyzer,
                                dynamic_aggregate_return_program) &&
               !dynamic_aggregate_return_analyzer->has_errors);
        IRBuilder* dynamic_aggregate_return_builder =
            ir_builder_create("workflow-vm-dynamic-aggregate-return");
        assert(dynamic_aggregate_return_builder != nullptr);
        ir_builder_set_excluded_function(dynamic_aggregate_return_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(dynamic_aggregate_return_builder,
                                        dynamic_aggregate_return_program,
                                        dynamic_aggregate_return_analyzer->symbol_table, nullptr));
        BCModule* dynamic_aggregate_return_bytecode =
            bc_emit_module(ir_builder_get_module(dynamic_aggregate_return_builder));
        assert(dynamic_aggregate_return_bytecode != nullptr);
        VjWorkflowCompileResult dynamic_aggregate_return_compile_result{};
        VjWorkflowIr* dynamic_aggregate_return_workflow = vj_workflow_compile_program(
            dynamic_aggregate_return_program, "release", std::strlen("release"),
            &dynamic_aggregate_return_compile_result);
        assert(dynamic_aggregate_return_workflow != nullptr &&
               dynamic_aggregate_return_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* dynamic_aggregate_return_vm = vj_vm_create();
        assert(dynamic_aggregate_return_vm != nullptr &&
               vj_vm_load_module(dynamic_aggregate_return_vm,
                                 dynamic_aggregate_return_bytecode) == VJ_RESULT_OK);
        Host dynamic_aggregate_return_host;
        VjWorkflowHostCallbacks dynamic_aggregate_return_callbacks{
            nullptr, nullptr, &dynamic_aggregate_return_host, enumerate, resolve_item, resolve_input};
        dynamic_aggregate_return_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* dynamic_aggregate_return_instance = vj_workflow_vm_instance_create(
            dynamic_aggregate_return_vm, dynamic_aggregate_return_workflow, 1,
            &dynamic_aggregate_return_callbacks);
        assert(dynamic_aggregate_return_instance != nullptr);
        const VjWorkflowVmExecutionResult dynamic_aggregate_return_result =
            vj_workflow_vm_instance_start(dynamic_aggregate_return_instance);
        assert(dynamic_aggregate_return_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               dynamic_aggregate_return_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(dynamic_aggregate_return_instance);
        vj_vm_destroy(dynamic_aggregate_return_vm);
        vj_workflow_ir_destroy(dynamic_aggregate_return_workflow);
        bc_module_destroy(dynamic_aggregate_return_bytecode);
        ir_builder_destroy(dynamic_aggregate_return_builder);
        semantic_analyzer_destroy(dynamic_aggregate_return_analyzer);
        arena_destroy(dynamic_aggregate_return_arena);
    }

    {
        const char* imported_helper_source =
            "import { makeObject } from \"./importedWorkflowHelper\"\n"
            "activity consumeObject(value: object) effect external;\n"
            "func release() { consumeObject(makeObject()) }\n";
        Arena* imported_helper_arena = arena_create(64 * 1024);
        assert(imported_helper_arena != nullptr);
        ASTProgram* imported_helper_program =
            parse(imported_helper_arena, imported_helper_source);
        TypeContext* imported_helper_types = static_cast<TypeContext*>(
            arena_alloc(imported_helper_arena, sizeof(TypeContext)));
        assert(imported_helper_types != nullptr &&
               type_context_init(imported_helper_types, imported_helper_arena));
        SemanticAnalyzer* imported_helper_analyzer = semantic_analyzer_create(
            nullptr, imported_helper_types, imported_helper_arena);
        assert(imported_helper_analyzer != nullptr &&
               semantic_register_builtins(imported_helper_analyzer));
        imported_helper_analyzer->source_path =
            "tests/workflow/workflowImportedHelperExpression.vj";
        assert(semantic_analyze(imported_helper_analyzer, imported_helper_program) &&
               !imported_helper_analyzer->has_errors);
        IRBuilder* imported_helper_builder =
            ir_builder_create("workflow-vm-imported-helper-expression");
        assert(imported_helper_builder != nullptr);
        ir_builder_set_excluded_function(imported_helper_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            imported_helper_builder, imported_helper_program,
            imported_helper_analyzer->symbol_table,
            imported_helper_analyzer->module_loader));
        BCModule* imported_helper_bytecode =
            bc_emit_module(ir_builder_get_module(imported_helper_builder));
        assert(imported_helper_bytecode != nullptr);
        const VjWorkflowCompileContext imported_helper_context{
            static_cast<VJModuleLoader*>(imported_helper_analyzer->module_loader),
            imported_helper_analyzer->source_path};
        VjWorkflowCompileResult imported_helper_compile_result{};
        VjWorkflowIr* imported_helper_workflow =
            vj_workflow_compile_program_with_context(
                imported_helper_program, "release", std::strlen("release"),
                &imported_helper_context, &imported_helper_compile_result);
        assert(imported_helper_workflow != nullptr &&
               imported_helper_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* imported_helper_vm = vj_vm_create();
        assert(imported_helper_vm != nullptr &&
               vj_vm_load_module(imported_helper_vm, imported_helper_bytecode) ==
                   VJ_RESULT_OK);
        Host imported_helper_host;
        VjWorkflowHostCallbacks imported_helper_callbacks{
            nullptr, nullptr, &imported_helper_host, enumerate, resolve_item, resolve_input};
        imported_helper_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* imported_helper_instance =
            vj_workflow_vm_instance_create(imported_helper_vm,
                                           imported_helper_workflow, 1,
                                           &imported_helper_callbacks);
        assert(imported_helper_instance != nullptr);
        const VjWorkflowVmExecutionResult imported_helper_result =
            vj_workflow_vm_instance_start(imported_helper_instance);
        assert(imported_helper_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               imported_helper_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(imported_helper_instance);
        vj_vm_destroy(imported_helper_vm);
        vj_workflow_ir_destroy(imported_helper_workflow);
        bc_module_destroy(imported_helper_bytecode);
        ir_builder_destroy(imported_helper_builder);
        semantic_analyzer_destroy(imported_helper_analyzer);
        arena_destroy(imported_helper_arena);
    }

    {
        const char* imported_schema_result_source =
            "import { makeImportedEnvelope } from \"./importedSchemaResultHelper\"\n"
            "activity consume(value: int) effect external;\n"
            "func release() { consume(makeImportedEnvelope().value) }\n";
        Arena* imported_schema_result_arena = arena_create(64 * 1024);
        assert(imported_schema_result_arena != nullptr);
        ASTProgram* imported_schema_result_program =
            parse(imported_schema_result_arena, imported_schema_result_source);
        TypeContext* imported_schema_result_types = static_cast<TypeContext*>(
            arena_alloc(imported_schema_result_arena, sizeof(TypeContext)));
        assert(imported_schema_result_types != nullptr &&
               type_context_init(imported_schema_result_types, imported_schema_result_arena));
        SemanticAnalyzer* imported_schema_result_analyzer = semantic_analyzer_create(
            nullptr, imported_schema_result_types, imported_schema_result_arena);
        assert(imported_schema_result_analyzer != nullptr &&
               semantic_register_builtins(imported_schema_result_analyzer));
        imported_schema_result_analyzer->source_path =
            "tests/workflow/workflowImportedSchemaResultMember.vj";
        assert(semantic_analyze(imported_schema_result_analyzer,
                                 imported_schema_result_program) &&
               !imported_schema_result_analyzer->has_errors);
        IRBuilder* imported_schema_result_builder =
            ir_builder_create("workflow-vm-imported-schema-result-member");
        assert(imported_schema_result_builder != nullptr);
        ir_builder_set_excluded_function(imported_schema_result_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            imported_schema_result_builder, imported_schema_result_program,
            imported_schema_result_analyzer->symbol_table,
            imported_schema_result_analyzer->module_loader));
        BCModule* imported_schema_result_bytecode =
            bc_emit_module(ir_builder_get_module(imported_schema_result_builder));
        assert(imported_schema_result_bytecode != nullptr);
        const VjWorkflowCompileContext imported_schema_result_context{
            static_cast<VJModuleLoader*>(imported_schema_result_analyzer->module_loader),
            imported_schema_result_analyzer->source_path};
        VjWorkflowCompileResult imported_schema_result_compile{};
        VjWorkflowIr* imported_schema_result_workflow =
            vj_workflow_compile_program_with_context(
                imported_schema_result_program, "release", std::strlen("release"),
                &imported_schema_result_context, &imported_schema_result_compile);
        assert(imported_schema_result_workflow != nullptr &&
               imported_schema_result_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* imported_schema_result_vm = vj_vm_create();
        assert(imported_schema_result_vm != nullptr &&
               vj_vm_load_module(imported_schema_result_vm,
                                 imported_schema_result_bytecode) == VJ_RESULT_OK);
        Host imported_schema_result_host;
        imported_schema_result_host.expected_consume_value = 41;
        VjWorkflowHostCallbacks imported_schema_result_callbacks{
            nullptr, nullptr, &imported_schema_result_host, enumerate, resolve_item,
            resolve_input};
        imported_schema_result_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* imported_schema_result_instance =
            vj_workflow_vm_instance_create(
                imported_schema_result_vm, imported_schema_result_workflow, 1,
                &imported_schema_result_callbacks);
        assert(imported_schema_result_instance != nullptr);
        const VjWorkflowVmExecutionResult imported_schema_result_execution =
            vj_workflow_vm_instance_start(imported_schema_result_instance);
        assert(imported_schema_result_execution.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               imported_schema_result_host.activity_count == 1);
        vj_workflow_vm_instance_destroy(imported_schema_result_instance);
        vj_vm_destroy(imported_schema_result_vm);
        vj_workflow_ir_destroy(imported_schema_result_workflow);
        bc_module_destroy(imported_schema_result_bytecode);
        ir_builder_destroy(imported_schema_result_builder);
        semantic_analyzer_destroy(imported_schema_result_analyzer);
        arena_destroy(imported_schema_result_arena);
    }

    {
        const char* failure_source =
            "activity failFirst() effect external;\n"
            "activity parallelSibling() effect external;\n"
            "func release() {\n"
            "  parallel:\n"
            "    failFirst\n"
            "    parallelSibling\n"
            "}\n";
        Arena* failure_arena = arena_create(64 * 1024);
        assert(failure_arena != nullptr);
        ASTProgram* failure_program = parse(failure_arena, failure_source);
        TypeContext* failure_types = static_cast<TypeContext*>(
            arena_alloc(failure_arena, sizeof(TypeContext)));
        assert(failure_types != nullptr && type_context_init(failure_types, failure_arena));
        SemanticAnalyzer* failure_analyzer = semantic_analyzer_create(
            nullptr, failure_types, failure_arena);
        assert(failure_analyzer != nullptr && semantic_register_builtins(failure_analyzer));
        assert(semantic_analyze(failure_analyzer, failure_program) &&
               !failure_analyzer->has_errors);
        IRBuilder* failure_builder = ir_builder_create("workflow-vm-parallel-failure");
        assert(failure_builder != nullptr);
        ir_builder_set_excluded_function(failure_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(failure_builder, failure_program,
                                        failure_analyzer->symbol_table, nullptr));
        BCModule* failure_bytecode = bc_emit_module(ir_builder_get_module(failure_builder));
        assert(failure_bytecode != nullptr);
        VjWorkflowCompileResult failure_compile_result{};
        VjWorkflowIr* failure_workflow = vj_workflow_compile_program(
            failure_program, "release", std::strlen("release"), &failure_compile_result);
        assert(failure_workflow != nullptr &&
               failure_compile_result.error == VJ_WORKFLOW_COMPILE_OK);
        const VjWorkflowOperationId failure_parallel_id =
            vj_workflow_ir_block_operation_at(failure_workflow, 1, 0);
        VjWorkflowChildBlock failure_branch{};
        assert(vj_workflow_ir_operation_child_at(
                   failure_workflow, failure_parallel_id, 0, &failure_branch) ==
               VJ_WORKFLOW_IR_OK);
        const VjWorkflowOperationId expected_failure_id =
            vj_workflow_ir_block_operation_at(failure_workflow, failure_branch.block_id, 0);
        VjVM* failure_vm = vj_vm_create();
        assert(failure_vm != nullptr &&
               vj_vm_load_module(failure_vm, failure_bytecode) == VJ_RESULT_OK);
        ParallelFailureHost failure_host;
        VjWorkflowHostCallbacks failure_callbacks{};
        failure_callbacks.context = &failure_host;
        failure_callbacks.execute_activity = execute_parallel_failure_activity;
        VjWorkflowVmInstance* failure_instance = vj_workflow_vm_instance_create(
            failure_vm, failure_workflow, 2, &failure_callbacks);
        assert(failure_instance != nullptr);
        const VjWorkflowVmExecutionResult failure_result =
            vj_workflow_vm_instance_start(failure_instance);
        assert(failure_result.workflow_status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(failure_result.failed_operation_id == expected_failure_id);
        assert(failure_host.sibling_activity_count == 1);
        vj_workflow_vm_instance_destroy(failure_instance);
        vj_vm_destroy(failure_vm);
        vj_workflow_ir_destroy(failure_workflow);
        bc_module_destroy(failure_bytecode);
        ir_builder_destroy(failure_builder);
        semantic_analyzer_destroy(failure_analyzer);
        arena_destroy(failure_arena);
    }

    {
        const char* indexed_object_source =
            "activity consumeIndexed(value: any) effect external;\n"
            "activity consumeIndexedTriple(value: any) effect external;\n"
            "activity consumeIndexedKeyFirst(value: any) effect external;\n"
            "activity consumeIndexedKeyFirstNested(value: any) effect external;\n"
            "activity consumeIndexedKeyFirstContainer(value: any) effect external;\n"
            "activity consumeIndexedKeyFirstContainerNested(value: any) effect external;\n"
            "func release() {\n"
            "  input indexedPayload: object\n"
            "  input indexPosition: int\n"
            "  input indexField: string\n"
            "  input nestedField: string\n"
            "  input containerField: string\n"
            "  input deepContainerField: string\n"
            "  input indexLayer: int\n"
            "  input indexColumn: int\n"
            "  consumeIndexed(indexedPayload.history[indexPosition].payload[indexField].value)\n"
            "  consumeIndexedTriple(indexedPayload.deepHistory[indexPosition].items[indexLayer].rows[indexColumn].payload[indexField].value)\n"
            "  consumeIndexedKeyFirst(indexedPayload[indexField][indexPosition])\n"
            "  consumeIndexedKeyFirstNested(indexedPayload[nestedField][indexPosition][indexLayer][indexColumn].value)\n"
            "  consumeIndexedKeyFirstContainer(indexedPayload[containerField].items[indexPosition].value)\n"
            "  consumeIndexedKeyFirstContainerNested(indexedPayload[deepContainerField].items[indexPosition][indexLayer][indexColumn].value)\n"
            "}\n";
        Arena* indexed_object_arena = arena_create(64 * 1024);
        assert(indexed_object_arena != nullptr);
        ASTProgram* indexed_object_program =
            parse(indexed_object_arena, indexed_object_source);
        TypeContext* indexed_object_types = static_cast<TypeContext*>(
            arena_alloc(indexed_object_arena, sizeof(TypeContext)));
        assert(indexed_object_types != nullptr &&
               type_context_init(indexed_object_types, indexed_object_arena));
        SemanticAnalyzer* indexed_object_analyzer = semantic_analyzer_create(
            nullptr, indexed_object_types, indexed_object_arena);
        assert(indexed_object_analyzer != nullptr &&
               semantic_register_builtins(indexed_object_analyzer) &&
               semantic_analyze(indexed_object_analyzer, indexed_object_program) &&
               !indexed_object_analyzer->has_errors);
        IRBuilder* indexed_object_builder =
            ir_builder_create("workflow-vm-dynamic-object-index-key");
        assert(indexed_object_builder != nullptr);
        ir_builder_set_excluded_function(indexed_object_builder, "release",
                                          std::strlen("release"));
        assert(ir_builder_build_program(
            indexed_object_builder, indexed_object_program,
            indexed_object_analyzer->symbol_table, indexed_object_analyzer->module_loader));
        BCModule* indexed_object_bytecode =
            bc_emit_module(ir_builder_get_module(indexed_object_builder));
        assert(indexed_object_bytecode != nullptr);
        VjWorkflowCompileResult indexed_object_compile{};
        VjWorkflowIr* indexed_object_workflow = vj_workflow_compile_program(
            indexed_object_program, "release", std::strlen("release"),
            &indexed_object_compile);
        assert(indexed_object_workflow != nullptr &&
               indexed_object_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* indexed_object_vm = vj_vm_create();
        assert(indexed_object_vm != nullptr &&
               vj_vm_load_module(indexed_object_vm, indexed_object_bytecode) == VJ_RESULT_OK);
        Host indexed_object_host;
        VjWorkflowHostCallbacks indexed_object_callbacks{
            nullptr, nullptr, &indexed_object_host, enumerate, resolve_item, resolve_input};
        indexed_object_callbacks.execute_activity = execute_activity;
        VjWorkflowVmInstance* indexed_object_instance = vj_workflow_vm_instance_create(
            indexed_object_vm, indexed_object_workflow, 1, &indexed_object_callbacks);
        assert(indexed_object_instance != nullptr);
        const VjWorkflowVmExecutionResult indexed_object_result =
            vj_workflow_vm_instance_start(indexed_object_instance);
        assert(indexed_object_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               indexed_object_host.input_count == 24 &&
               indexed_object_host.activity_count == 6);
        vj_workflow_vm_instance_destroy(indexed_object_instance);
        vj_vm_destroy(indexed_object_vm);
        vj_workflow_ir_destroy(indexed_object_workflow);
        bc_module_destroy(indexed_object_bytecode);
        ir_builder_destroy(indexed_object_builder);
        semantic_analyzer_destroy(indexed_object_analyzer);
        arena_destroy(indexed_object_arena);
    }

    {
        const char* dynamic_result_source =
            "struct Envelope { payload: object }\n"
            "func makeEnvelope() -> Envelope {\n"
            "  return Envelope {payload: {items: [{value: 42, label: \"ready\"}]}}\n"
            "}\n"
            "func release() {\n"
            "  input resultField: string\n"
            "  input resultPosition: int\n"
            "  output selected from makeEnvelope().payload[resultField][resultPosition]\n"
            "}\n";
        Arena* dynamic_result_arena = arena_create(64 * 1024);
        assert(dynamic_result_arena != nullptr);
        ASTProgram* dynamic_result_program = parse(dynamic_result_arena, dynamic_result_source);
        TypeContext* dynamic_result_types = static_cast<TypeContext*>(
            arena_alloc(dynamic_result_arena, sizeof(TypeContext)));
        assert(dynamic_result_types != nullptr && type_context_init(dynamic_result_types,
                                                                     dynamic_result_arena));
        SemanticAnalyzer* dynamic_result_analyzer = semantic_analyzer_create(
            nullptr, dynamic_result_types, dynamic_result_arena);
        assert(dynamic_result_analyzer != nullptr &&
               semantic_register_builtins(dynamic_result_analyzer) &&
               semantic_analyze(dynamic_result_analyzer, dynamic_result_program) &&
               !dynamic_result_analyzer->has_errors);
        IRBuilder* dynamic_result_builder = ir_builder_create("workflow-vm-dynamic-result-key-index");
        assert(dynamic_result_builder != nullptr);
        ir_builder_set_excluded_function(dynamic_result_builder, "release", std::strlen("release"));
        assert(ir_builder_build_program(dynamic_result_builder, dynamic_result_program,
                                        dynamic_result_analyzer->symbol_table,
                                        dynamic_result_analyzer->module_loader));
        BCModule* dynamic_result_bytecode = bc_emit_module(
            ir_builder_get_module(dynamic_result_builder));
        assert(dynamic_result_bytecode != nullptr);
        VjWorkflowCompileResult dynamic_result_compile{};
        VjWorkflowIr* dynamic_result_workflow = vj_workflow_compile_program(
            dynamic_result_program, "release", std::strlen("release"), &dynamic_result_compile);
        assert(dynamic_result_workflow != nullptr &&
               dynamic_result_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* dynamic_result_vm = vj_vm_create();
        assert(dynamic_result_vm != nullptr &&
               vj_vm_load_module(dynamic_result_vm, dynamic_result_bytecode) == VJ_RESULT_OK);
        Host dynamic_result_host;
        VjWorkflowHostCallbacks dynamic_result_callbacks{
            nullptr, nullptr, &dynamic_result_host, enumerate, resolve_item, resolve_input};
        dynamic_result_callbacks.emit_output = emit_dynamic_result_output;
        VjWorkflowVmInstance* dynamic_result_instance = vj_workflow_vm_instance_create(
            dynamic_result_vm, dynamic_result_workflow, 1, &dynamic_result_callbacks);
        assert(dynamic_result_instance != nullptr);
        const VjWorkflowVmExecutionResult dynamic_result_execution =
            vj_workflow_vm_instance_start(dynamic_result_instance);
        assert(dynamic_result_execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               dynamic_result_host.input_count == 2 && dynamic_result_host.output_count == 1);
        vj_workflow_vm_instance_destroy(dynamic_result_instance);
        vj_vm_destroy(dynamic_result_vm);
        vj_workflow_ir_destroy(dynamic_result_workflow);
        bc_module_destroy(dynamic_result_bytecode);
        ir_builder_destroy(dynamic_result_builder);
        semantic_analyzer_destroy(dynamic_result_analyzer);
        arena_destroy(dynamic_result_arena);
    }

    {
        const char* mixed_dynamic_result_source =
            "struct Entry { payload: object }\n"
            "struct Envelope { history: [Entry] }\n"
            "func makeEnvelope() -> Envelope {\n"
            "  return Envelope {history: [Entry {payload: {customer: [{value: 42, label: \"ready\"}]}}]}\n"
            "}\n"
            "func release() {\n"
            "  input resultPosition: int\n"
            "  input mixedResultField: string\n"
            "  input resultOther: int\n"
            "  input resultTail: string\n"
            "  output selected from makeEnvelope().history[resultPosition].payload[mixedResultField][resultOther][resultTail]\n"
            "}\n";
        Arena* mixed_dynamic_result_arena = arena_create(64 * 1024);
        assert(mixed_dynamic_result_arena != nullptr);
        ASTProgram* mixed_dynamic_result_program = parse(
            mixed_dynamic_result_arena, mixed_dynamic_result_source);
        TypeContext* mixed_dynamic_result_types = static_cast<TypeContext*>(
            arena_alloc(mixed_dynamic_result_arena, sizeof(TypeContext)));
        assert(mixed_dynamic_result_types != nullptr &&
               type_context_init(mixed_dynamic_result_types, mixed_dynamic_result_arena));
        SemanticAnalyzer* mixed_dynamic_result_analyzer = semantic_analyzer_create(
            nullptr, mixed_dynamic_result_types, mixed_dynamic_result_arena);
        assert(mixed_dynamic_result_analyzer != nullptr &&
               semantic_register_builtins(mixed_dynamic_result_analyzer) &&
               semantic_analyze(mixed_dynamic_result_analyzer, mixed_dynamic_result_program) &&
               !mixed_dynamic_result_analyzer->has_errors);
        IRBuilder* mixed_dynamic_result_builder = ir_builder_create(
            "workflow-vm-dynamic-result-index-key-index");
        assert(mixed_dynamic_result_builder != nullptr);
        ir_builder_set_excluded_function(mixed_dynamic_result_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            mixed_dynamic_result_builder, mixed_dynamic_result_program,
            mixed_dynamic_result_analyzer->symbol_table,
            mixed_dynamic_result_analyzer->module_loader));
        BCModule* mixed_dynamic_result_bytecode = bc_emit_module(
            ir_builder_get_module(mixed_dynamic_result_builder));
        assert(mixed_dynamic_result_bytecode != nullptr);
        VjWorkflowCompileResult mixed_dynamic_result_compile{};
        VjWorkflowIr* mixed_dynamic_result_workflow = vj_workflow_compile_program(
            mixed_dynamic_result_program, "release", std::strlen("release"),
            &mixed_dynamic_result_compile);
        assert(mixed_dynamic_result_workflow != nullptr &&
               mixed_dynamic_result_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjWorkflowOperationSpec mixed_dynamic_result_output_spec{};
        assert(vj_workflow_ir_get_operation_spec(
                   mixed_dynamic_result_workflow,
                   vj_workflow_ir_block_operation_at(mixed_dynamic_result_workflow, 1, 1),
                   &mixed_dynamic_result_output_spec) == VJ_WORKFLOW_IR_OK);
        VjVM* mixed_dynamic_result_vm = vj_vm_create();
        assert(mixed_dynamic_result_vm != nullptr &&
               vj_vm_load_module(mixed_dynamic_result_vm, mixed_dynamic_result_bytecode) ==
                   VJ_RESULT_OK);
        Host mixed_dynamic_result_host;
        mixed_dynamic_result_host.expect_scalar_dynamic_result = true;
        VjWorkflowHostCallbacks mixed_dynamic_result_callbacks{
            nullptr, nullptr, &mixed_dynamic_result_host, enumerate, resolve_item, resolve_input};
        mixed_dynamic_result_callbacks.emit_output = emit_dynamic_result_output;
        VjWorkflowVmInstance* mixed_dynamic_result_instance = vj_workflow_vm_instance_create(
            mixed_dynamic_result_vm, mixed_dynamic_result_workflow, 1,
            &mixed_dynamic_result_callbacks);
        assert(mixed_dynamic_result_instance != nullptr);
        const VjWorkflowVmExecutionResult mixed_dynamic_result_execution =
            vj_workflow_vm_instance_start(mixed_dynamic_result_instance);
        assert(mixed_dynamic_result_execution.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               mixed_dynamic_result_host.input_count == 4 &&
               mixed_dynamic_result_host.output_count == 1);
        vj_workflow_vm_instance_destroy(mixed_dynamic_result_instance);
        vj_vm_destroy(mixed_dynamic_result_vm);
        vj_workflow_ir_destroy(mixed_dynamic_result_workflow);
        bc_module_destroy(mixed_dynamic_result_bytecode);
        ir_builder_destroy(mixed_dynamic_result_builder);
        semantic_analyzer_destroy(mixed_dynamic_result_analyzer);
        arena_destroy(mixed_dynamic_result_arena);
    }

    {
        const char* key_index_dynamic_result_source =
            "struct Envelope { payload: object }\n"
            "func makeEnvelope() -> Envelope {\n"
            "  return Envelope {payload: {items: [[{value: 42, label: \"ready\"}]]}}\n"
            "}\n"
            "func release() {\n"
            "  input keyIndexField: string\n"
            "  input keyIndexPosition: int\n"
            "  input keyIndexOther: int\n"
            "  output selected from makeEnvelope().payload[keyIndexField][keyIndexPosition][keyIndexOther]\n"
            "}\n";
        Arena* key_index_dynamic_result_arena = arena_create(64 * 1024);
        assert(key_index_dynamic_result_arena != nullptr);
        ASTProgram* key_index_dynamic_result_program = parse(
            key_index_dynamic_result_arena, key_index_dynamic_result_source);
        TypeContext* key_index_dynamic_result_types = static_cast<TypeContext*>(
            arena_alloc(key_index_dynamic_result_arena, sizeof(TypeContext)));
        assert(key_index_dynamic_result_types != nullptr &&
               type_context_init(key_index_dynamic_result_types, key_index_dynamic_result_arena));
        SemanticAnalyzer* key_index_dynamic_result_analyzer = semantic_analyzer_create(
            nullptr, key_index_dynamic_result_types, key_index_dynamic_result_arena);
        assert(key_index_dynamic_result_analyzer != nullptr &&
               semantic_register_builtins(key_index_dynamic_result_analyzer) &&
               semantic_analyze(key_index_dynamic_result_analyzer,
                                key_index_dynamic_result_program) &&
               !key_index_dynamic_result_analyzer->has_errors);
        IRBuilder* key_index_dynamic_result_builder = ir_builder_create(
            "workflow-vm-dynamic-result-key-index-index");
        assert(key_index_dynamic_result_builder != nullptr);
        ir_builder_set_excluded_function(key_index_dynamic_result_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            key_index_dynamic_result_builder, key_index_dynamic_result_program,
            key_index_dynamic_result_analyzer->symbol_table,
            key_index_dynamic_result_analyzer->module_loader));
        BCModule* key_index_dynamic_result_bytecode = bc_emit_module(
            ir_builder_get_module(key_index_dynamic_result_builder));
        assert(key_index_dynamic_result_bytecode != nullptr);
        VjWorkflowCompileResult key_index_dynamic_result_compile{};
        VjWorkflowIr* key_index_dynamic_result_workflow = vj_workflow_compile_program(
            key_index_dynamic_result_program, "release", std::strlen("release"),
            &key_index_dynamic_result_compile);
        assert(key_index_dynamic_result_workflow != nullptr &&
               key_index_dynamic_result_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* key_index_dynamic_result_vm = vj_vm_create();
        assert(key_index_dynamic_result_vm != nullptr &&
               vj_vm_load_module(key_index_dynamic_result_vm,
                                 key_index_dynamic_result_bytecode) == VJ_RESULT_OK);
        Host key_index_dynamic_result_host;
        VjWorkflowHostCallbacks key_index_dynamic_result_callbacks{
            nullptr, nullptr, &key_index_dynamic_result_host, enumerate, resolve_item,
            resolve_input};
        key_index_dynamic_result_callbacks.emit_output = emit_dynamic_result_output;
        VjWorkflowVmInstance* key_index_dynamic_result_instance =
            vj_workflow_vm_instance_create(
                key_index_dynamic_result_vm, key_index_dynamic_result_workflow, 1,
                &key_index_dynamic_result_callbacks);
        assert(key_index_dynamic_result_instance != nullptr);
        const VjWorkflowVmExecutionResult key_index_dynamic_result_execution =
            vj_workflow_vm_instance_start(key_index_dynamic_result_instance);
        assert(key_index_dynamic_result_execution.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               key_index_dynamic_result_host.input_count == 3 &&
               key_index_dynamic_result_host.output_count == 1);
        vj_workflow_vm_instance_destroy(key_index_dynamic_result_instance);
        vj_vm_destroy(key_index_dynamic_result_vm);
        vj_workflow_ir_destroy(key_index_dynamic_result_workflow);
        bc_module_destroy(key_index_dynamic_result_bytecode);
        ir_builder_destroy(key_index_dynamic_result_builder);
        semantic_analyzer_destroy(key_index_dynamic_result_analyzer);
        arena_destroy(key_index_dynamic_result_arena);
    }

    {
        const char* key_key_dynamic_result_source =
            "struct Envelope { payload: object }\n"
            "func makeEnvelope() -> Envelope {\n"
            "  return Envelope {payload: {groups: {ready: {value: 42, label: \"ready\"}}}}\n"
            "}\n"
            "func release() {\n"
            "  input keyKeyFirst: string\n"
            "  input keyKeySecond: string\n"
            "  output selected from makeEnvelope().payload[keyKeyFirst][keyKeySecond]\n"
            "}\n";
        Arena* key_key_dynamic_result_arena = arena_create(64 * 1024);
        assert(key_key_dynamic_result_arena != nullptr);
        ASTProgram* key_key_dynamic_result_program = parse(
            key_key_dynamic_result_arena, key_key_dynamic_result_source);
        TypeContext* key_key_dynamic_result_types = static_cast<TypeContext*>(
            arena_alloc(key_key_dynamic_result_arena, sizeof(TypeContext)));
        assert(key_key_dynamic_result_types != nullptr &&
               type_context_init(key_key_dynamic_result_types, key_key_dynamic_result_arena));
        SemanticAnalyzer* key_key_dynamic_result_analyzer = semantic_analyzer_create(
            nullptr, key_key_dynamic_result_types, key_key_dynamic_result_arena);
        assert(key_key_dynamic_result_analyzer != nullptr &&
               semantic_register_builtins(key_key_dynamic_result_analyzer) &&
               semantic_analyze(key_key_dynamic_result_analyzer,
                                key_key_dynamic_result_program) &&
               !key_key_dynamic_result_analyzer->has_errors);
        IRBuilder* key_key_dynamic_result_builder = ir_builder_create(
            "workflow-vm-dynamic-result-key-key");
        assert(key_key_dynamic_result_builder != nullptr);
        ir_builder_set_excluded_function(key_key_dynamic_result_builder, "release",
                                         std::strlen("release"));
        assert(ir_builder_build_program(
            key_key_dynamic_result_builder, key_key_dynamic_result_program,
            key_key_dynamic_result_analyzer->symbol_table,
            key_key_dynamic_result_analyzer->module_loader));
        BCModule* key_key_dynamic_result_bytecode = bc_emit_module(
            ir_builder_get_module(key_key_dynamic_result_builder));
        assert(key_key_dynamic_result_bytecode != nullptr);
        VjWorkflowCompileResult key_key_dynamic_result_compile{};
        VjWorkflowIr* key_key_dynamic_result_workflow = vj_workflow_compile_program(
            key_key_dynamic_result_program, "release", std::strlen("release"),
            &key_key_dynamic_result_compile);
        assert(key_key_dynamic_result_workflow != nullptr &&
               key_key_dynamic_result_compile.error == VJ_WORKFLOW_COMPILE_OK);
        VjVM* key_key_dynamic_result_vm = vj_vm_create();
        assert(key_key_dynamic_result_vm != nullptr &&
               vj_vm_load_module(key_key_dynamic_result_vm,
                                 key_key_dynamic_result_bytecode) == VJ_RESULT_OK);
        Host key_key_dynamic_result_host;
        VjWorkflowHostCallbacks key_key_dynamic_result_callbacks{
            nullptr, nullptr, &key_key_dynamic_result_host, enumerate, resolve_item,
            resolve_input};
        key_key_dynamic_result_callbacks.emit_output = emit_dynamic_result_output;
        VjWorkflowVmInstance* key_key_dynamic_result_instance =
            vj_workflow_vm_instance_create(
                key_key_dynamic_result_vm, key_key_dynamic_result_workflow, 1,
                &key_key_dynamic_result_callbacks);
        assert(key_key_dynamic_result_instance != nullptr);
        const VjWorkflowVmExecutionResult key_key_dynamic_result_execution =
            vj_workflow_vm_instance_start(key_key_dynamic_result_instance);
        assert(key_key_dynamic_result_execution.workflow_status ==
                   VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
               key_key_dynamic_result_host.input_count == 2 &&
               key_key_dynamic_result_host.output_count == 1);
        vj_workflow_vm_instance_destroy(key_key_dynamic_result_instance);
        vj_vm_destroy(key_key_dynamic_result_vm);
        vj_workflow_ir_destroy(key_key_dynamic_result_workflow);
        bc_module_destroy(key_key_dynamic_result_bytecode);
        ir_builder_destroy(key_key_dynamic_result_builder);
        semantic_analyzer_destroy(key_key_dynamic_result_analyzer);
        arena_destroy(key_key_dynamic_result_arena);
    }

    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
