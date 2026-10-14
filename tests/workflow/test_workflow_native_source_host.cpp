#include "vj/workflow_native.hpp"
#include "vj/workflow_state_store.hpp"

#include <atomic>
#include <cassert>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <limits>
#include <mutex>
#include <thread>
#include <vector>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    uint64_t item_count = 3;
    std::atomic<uint64_t> resolved_count{0};
    std::atomic<uint64_t> input_count{0};
    std::atomic<uint64_t> output_count{0};
    std::atomic<uint64_t> publish_count{0};
    std::atomic<uint64_t> artifact_count{0};
    std::atomic<uint64_t> wait_count{0};
    uint64_t fail_index = std::numeric_limits<uint64_t>::max();
    bool malformed_input = false;
    bool incompatible_input = false;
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
    std::atomic<uint64_t> activity_count{0};
    int64_t expected_consume_value = 42;
    double expected_consume_float = 23.5;
    bool expected_consume_boolean = true;
    bool reject_activity = false;
    bool wrong_activity_result = false;
    bool checkpoint_activity = false;
    bool named_schema_activity = false;
    std::string named_schema_result;
    std::string named_schema_type;
    std::mutex checkpoint_mutex;
    std::condition_variable checkpoint_condition;
    bool checkpoint_activity_started = false;
    bool checkpoint_release = false;
};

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
    if (operation->binding_length == std::strlen("mapValue") &&
        std::memcmp(operation->binding, "mapValue", operation->binding_length) == 0) {
        if (out_result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
        if (host->checkpoint_activity) {
            std::unique_lock<std::mutex> lock(host->checkpoint_mutex);
            host->checkpoint_activity_started = true;
            host->checkpoint_condition.notify_all();
            host->checkpoint_condition.wait(lock, [host]() { return host->checkpoint_release; });
        }
        if (host->named_schema_activity) {
            if (host->named_schema_type == "Payload") {
                host->named_schema_result = "{\"value\":7}";
            } else if (host->named_schema_type == "Envelope<Order>") {
                host->named_schema_result =
                    "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
            } else if (host->named_schema_type == "Tree<int>") {
                host->named_schema_result = "{\"value\":7,\"children\":[]}";
            } else if (host->named_schema_type == "ImportedEnvelope<Order>") {
                host->named_schema_result =
                    "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
            } else if (host->named_schema_type == "ImportedTree<int>") {
                host->named_schema_result = "{\"value\":7,\"children\":[]}";
            } else {
                return false;
            }
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                host->named_schema_result.c_str(), host->named_schema_result.size()};
        } else if (host->wrong_activity_result) {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
        } else {
            *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 7};
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (out_result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
        ((operation->binding_length == std::strlen("mapObject") &&
          std::memcmp(operation->binding, "mapObject", operation->binding_length) == 0) ||
         (operation->binding_length == std::strlen("mapPayload") &&
          std::memcmp(operation->binding, "mapPayload", operation->binding_length) == 0))) {
        if (host->wrong_activity_result) {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
        } else {
            static const char object_json[] = "{\"value\":7}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                object_json, sizeof(object_json) - 1};
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (out_result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
        ((operation->binding_length == std::strlen("mapEnvelope") &&
          std::memcmp(operation->binding, "mapEnvelope", operation->binding_length) == 0) ||
         (operation->binding_length == std::strlen("mapTree") &&
          std::memcmp(operation->binding, "mapTree", operation->binding_length) == 0))) {
        if (host->wrong_activity_result) {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
        } else if (operation->binding_length == std::strlen("mapEnvelope")) {
            static const char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, json, sizeof(json) - 1};
        } else {
            static const char tree[] = "{\"value\":7,\"children\":[]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, tree, sizeof(tree) - 1};
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (out_result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
        ((operation->binding_length == std::strlen("mapImportedEnvelope") &&
          std::memcmp(operation->binding, "mapImportedEnvelope", operation->binding_length) == 0) ||
         (operation->binding_length == std::strlen("mapImportedTree") &&
          std::memcmp(operation->binding, "mapImportedTree", operation->binding_length) == 0))) {
        if (host->wrong_activity_result) {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
        } else if (operation->binding_length == std::strlen("mapImportedEnvelope")) {
            static const char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, json, sizeof(json) - 1};
        } else {
            static const char tree[] = "{\"value\":7,\"children\":[]}";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, tree, sizeof(tree) - 1};
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (out_result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
        if (host->wrong_activity_result) {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
            host->activity_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (operation->binding_length == std::strlen("mapFloat") &&
            std::memcmp(operation->binding, "mapFloat", operation->binding_length) == 0) {
            *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 1.5};
        } else if (operation->binding_length == std::strlen("mapBool") &&
                   std::memcmp(operation->binding, "mapBool", operation->binding_length) == 0) {
            *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        } else if (operation->binding_length == std::strlen("mapString") &&
                   std::memcmp(operation->binding, "mapString", operation->binding_length) == 0) {
            static const char mapped[] = "mapped";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, mapped, sizeof(mapped) - 1};
        } else if (operation->binding_length == std::strlen("mapNull") &&
                   std::memcmp(operation->binding, "mapNull", operation->binding_length) == 0) {
            *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL};
        } else {
            return false;
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (operation->binding_length == std::strlen("consumeObject") &&
        std::memcmp(operation->binding, "consumeObject", operation->binding_length) == 0) {
        const char* expected = "{\"value\":41}";
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected,
                           arguments[0].string_length) == 0;
    }
    if (operation->binding_length == std::strlen("consumeNullable") &&
        std::memcmp(operation->binding, "consumeNullable", operation->binding_length) == 0) {
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_NULL;
    }
    if (operation->binding_length == std::strlen("consumeAny") &&
        std::memcmp(operation->binding, "consumeAny", operation->binding_length) == 0) {
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               arguments[0].integer_value == 41;
    }
    if (operation->binding_length == std::strlen("consume") &&
        std::memcmp(operation->binding, "consume", operation->binding_length) == 0 &&
        (arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER ||
         arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON)) {
        const char* aggregate = "[7,7,7]";
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr &&
               ((arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                 arguments[0].integer_value == 7) ||
                (arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                 arguments[0].string_value != nullptr &&
                 arguments[0].string_length == std::strlen(aggregate) &&
                 std::memcmp(arguments[0].string_value, aggregate,
                             arguments[0].string_length) == 0));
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
            std::fprintf(stderr, "normalizeCustomer argument kind=%d value=%.*s\n",
                         static_cast<int>(arguments[0].kind),
                         static_cast<int>(arguments[0].string_length),
                         arguments[0].string_value != nullptr
                             ? arguments[0].string_value : "");
            return false;
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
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
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        if (host->wrong_activity_result) {
            const char* wrong = "[7]";
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, wrong, std::strlen(wrong)};
        } else {
            *out_result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, customers,
                std::strlen(customers)};
        }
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
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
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
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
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
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        const char* result = host->wrong_activity_result
            ? "{\"points\":[{\"x\":1,\"y\":2}],\"rows\":[[1,2],[3,4]]}"
            : shape;
        *out_result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, result, std::strlen(result)};
        return true;
    }
    if (activity->parameter_type_name_lengths[0] == std::strlen("float") &&
        std::memcmp(activity->parameter_type_names[0], "float",
                    activity->parameter_type_name_lengths[0]) == 0) {
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
               std::fabs(arguments[0].float_value - host->expected_consume_float) < 1e-9;
    }
    if (activity->parameter_type_name_lengths[0] == std::strlen("bool") &&
        std::memcmp(activity->parameter_type_names[0], "bool",
                    activity->parameter_type_name_lengths[0]) == 0) {
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        return out_result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN &&
               arguments[0].boolean_value == host->expected_consume_boolean;
    }
    if (activity->parameter_type_name_lengths[0] == std::strlen("[null]") &&
        std::memcmp(activity->parameter_type_names[0], "[null]",
                    activity->parameter_type_name_lengths[0]) == 0) {
        const char* expected = "[null,null]";
        if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON ||
            arguments[0].string_length != std::strlen(expected) ||
            std::memcmp(arguments[0].string_value, expected,
                        arguments[0].string_length) != 0) {
            return false;
        }
        host->activity_count.fetch_add(1, std::memory_order_relaxed);
        if (out_result != nullptr) {
            if (host->wrong_activity_result) {
                *out_result = VjWorkflowArgumentSpec{
                    VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
            } else {
                *out_result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 1};
            }
        }
        return true;
    }
    if (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    host->activity_count.fetch_add(1, std::memory_order_relaxed);
    if (operation->binding_length == std::strlen("consume") &&
        std::memcmp(operation->binding, "consume", operation->binding_length) == 0) {
        return out_result == nullptr &&
               arguments[0].integer_value == host->expected_consume_value;
    }
    if (operation->binding_length == std::strlen("erp.orders.notify") &&
        std::memcmp(operation->binding, "erp.orders.notify",
                    operation->binding_length) == 0) {
        return out_result == nullptr && arguments[0].integer_value == 7;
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

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    const auto* host = static_cast<const Host*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           (operation->kind == VJ_WORKFLOW_OPERATION_MAP ||
            operation->kind == VJ_WORKFLOW_OPERATION_FOR_EACH) &&
           operation->binding_length == std::strlen("records") &&
           std::memcmp(operation->binding, "records", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext* /*unused*/) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->wait_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        iteration_index >= host->item_count || iteration_index == host->fail_index) {
        return false;
    }
    *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                       static_cast<int64_t>(iteration_index + 2), 0.0, false,
                                       nullptr, 0};
    host->resolved_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool resolve_input(void* raw_context, const char* input_name, size_t input_name_length,
                   const char* type_name, size_t type_name_length,
                   VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host != nullptr && out_value != nullptr && host->malformed_input) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"orderId\":",
            std::strlen("{\"orderId\":"), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("customer") &&
        std::memcmp(input_name, "customer", input_name_length) == 0 &&
        type_name_length == std::strlen("Customer") &&
        std::memcmp(type_name, "Customer", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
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
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("customers") &&
        std::memcmp(input_name, "customers", input_name_length) == 0 &&
        type_name_length == std::strlen("[Customer]") &&
        std::memcmp(type_name, "[Customer]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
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
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        ((type_name_length == std::strlen("Envelope<Order>") &&
          std::memcmp(type_name, "Envelope<Order>", type_name_length) == 0) ||
         (type_name_length == std::strlen("EnvelopeAlias<Order>") &&
          std::memcmp(type_name, "EnvelopeAlias<Order>", type_name_length) == 0))) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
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
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        type_name_length == std::strlen("FixedShape") &&
        std::memcmp(type_name, "FixedShape", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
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
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("payload") &&
        std::memcmp(input_name, "payload", input_name_length) == 0 &&
        type_name_length == std::strlen("Tree") &&
        std::memcmp(type_name, "Tree", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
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
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value)};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("enabled") &&
        std::memcmp(input_name, "enabled", input_name_length) == 0 &&
        type_name_length == std::strlen("bool") &&
        std::memcmp(type_name, "bool", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("message") &&
        std::memcmp(input_name, "message", input_name_length) == 0 &&
        type_name_length == std::strlen("string") &&
        std::memcmp(type_name, "string", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "ready", std::strlen("ready"), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("value") &&
        std::memcmp(input_name, "value", input_name_length) == 0 &&
        type_name_length == std::strlen("any") &&
        std::memcmp(type_name, "any", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("value") &&
        std::memcmp(input_name, "value", input_name_length) == 0 &&
        type_name_length == std::strlen("int?") &&
        std::memcmp(type_name, "int?", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("measurements") &&
        std::memcmp(input_name, "measurements", input_name_length) == 0 &&
        type_name_length == std::strlen("[float]") &&
        std::memcmp(type_name, "[float]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[1,2.5]";
        if (host->invalid_float_array_mode == 1) value = "[1,true]";
        if (host->invalid_float_array_mode == 2) value = "[\"1\"]";
        if (host->invalid_float_array_mode == 3) value = "[1e999]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("flags") &&
        std::memcmp(input_name, "flags", input_name_length) == 0 &&
        type_name_length == std::strlen("[bool]") &&
        std::memcmp(type_name, "[bool]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":true}",
                std::strlen("{\"value\":true}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[true,false]";
        if (host->invalid_bool_array_mode == 1) value = "[1,false]";
        if (host->invalid_bool_array_mode == 2) value = "[\"true\"]";
        if (host->invalid_bool_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("labels") &&
        std::memcmp(input_name, "labels", input_name_length) == 0 &&
        type_name_length == std::strlen("[string]") &&
        std::memcmp(type_name, "[string]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "ready", std::strlen("ready"),
                nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":\"ready\"}",
                std::strlen("{\"value\":\"ready\"}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[\"ready\",\"queued\"]";
        if (host->invalid_string_array_mode == 1) value = "[1]";
        if (host->invalid_string_array_mode == 2) value = "[true]";
        if (host->invalid_string_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("objects") &&
        std::memcmp(input_name, "objects", input_name_length) == 0 &&
        type_name_length == std::strlen("[object]") &&
        std::memcmp(type_name, "[object]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[{\"value\":1},{\"value\":2}]";
        if (host->invalid_object_array_mode == 1) value = "[{\"value\":1},2]";
        if (host->invalid_object_array_mode == 2) value = "[[1]]";
        if (host->invalid_object_array_mode == 3) value = "[null]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("items") &&
        std::memcmp(input_name, "items", input_name_length) == 0 &&
        type_name_length == std::strlen("[any]") &&
        std::memcmp(type_name, "[any]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "[1,true]", std::strlen("[1,true]"), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("values") &&
        std::memcmp(input_name, "values", input_name_length) == 0 &&
        type_name_length == std::strlen("[null]") &&
        std::memcmp(type_name, "[null]", type_name_length) == 0) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "[null,null]", 11, nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("matrices") &&
        std::memcmp(input_name, "matrices", input_name_length) == 0 &&
        type_name_length == std::strlen("[[int]]") &&
        std::memcmp(type_name, "[[int]]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[[41,42],[43]]";
        if (host->invalid_nested_int_array_mode == 1) value = "[41]";
        if (host->invalid_nested_int_array_mode == 2) value = "[[1,2.5]]";
        if (host->invalid_nested_int_array_mode == 3) value = "[[140737488355328]]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("measurements") &&
        std::memcmp(input_name, "measurements", input_name_length) == 0 &&
        type_name_length == std::strlen("[[float]]") &&
        std::memcmp(type_name, "[[float]]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 1.0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[[1,2.5],[3]]";
        if (host->invalid_nested_float_array_mode == 1) value = "[1]";
        if (host->invalid_nested_float_array_mode == 2) value = "[[1,true]]";
        if (host->invalid_nested_float_array_mode == 3) value = "[[1e999]]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr && type_name != nullptr &&
        input_name_length == std::strlen("numbers") &&
        std::memcmp(input_name, "numbers", input_name_length) == 0 &&
        type_name_length == std::strlen("[int]") &&
        std::memcmp(type_name, "[int]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[-140737488355328,140737488355327]";
        if (host->invalid_int_array_mode == 1) value = "[1,2.5]";
        if (host->invalid_int_array_mode == 2) value = "[140737488355328]";
        if (host->invalid_int_array_mode == 3) value = "[-140737488355329]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("fixedNumbers") &&
        std::memcmp(input_name, "fixedNumbers", input_name_length) == 0 &&
        type_name_length == std::strlen("[int;3]") &&
        std::memcmp(type_name, "[int;3]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[41,42,43]";
        if (host->invalid_fixed_int_array_mode == 1) value = "[41,42]";
        if (host->invalid_fixed_int_array_mode == 2) value = "[41,42,43,44]";
        if (host->invalid_fixed_int_array_mode == 3) value = "[41,2.5,43]";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host != nullptr && out_value != nullptr && input_name != nullptr &&
        type_name != nullptr && input_name_length == std::strlen("fixedMatrices") &&
        std::memcmp(input_name, "fixedMatrices", input_name_length) == 0 &&
        type_name_length == std::strlen("[[int;2];2]") &&
        std::memcmp(type_name, "[[int;2];2]", type_name_length) == 0) {
        if (host->incompatible_input) {
            *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        if (host->wrong_array_shape) {
            *out_value = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, "{\"value\":1}",
                std::strlen("{\"value\":1}"), nullptr, 0};
            host->input_count.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        const char* value = "[[41,42],[43,44]]";
        if (host->invalid_fixed_nested_int_array_mode == 1) value = "[[41,42]]";
        if (host->invalid_fixed_nested_int_array_mode == 2) value = "[[41],[43,44]]";
        if (host->invalid_fixed_nested_int_array_mode == 3) {
            value = "[[41,42],[43,2.5]]";
        }
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, value, std::strlen(value), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host == nullptr || input_name == nullptr || type_name == nullptr || out_value == nullptr ||
        input_name_length != std::strlen("orderId") ||
        std::memcmp(input_name, "orderId", input_name_length) != 0 ||
        (type_name_length != std::strlen("int") && type_name_length != std::strlen("float") &&
         type_name_length != std::strlen("bool")) ||
        (type_name_length == std::strlen("int") &&
         std::memcmp(type_name, "int", type_name_length) != 0) ||
        (type_name_length == std::strlen("float") &&
         std::memcmp(type_name, "float", type_name_length) != 0) ||
        (type_name_length == std::strlen("bool") &&
         std::memcmp(type_name, "bool", type_name_length) != 0)) {
        if (input_name_length != std::strlen("payload") ||
            std::memcmp(input_name, "payload", input_name_length) != 0 ||
            (type_name_length != std::strlen("json") && type_name_length != std::strlen("object")) ||
            (type_name_length == std::strlen("json")
                 ? std::memcmp(type_name, "json", type_name_length) != 0
                 : std::memcmp(type_name, "object", type_name_length) != 0)) return false;
        const char* payload = host->malformed_input
            ? "{\"orderId\":"
            : "{\"orderId\":41,\"tags\":[true,null]}";
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, payload, std::strlen(payload), nullptr, 0};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (host->incompatible_input) {
        *out_value = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, "wrong", 5};
        host->input_count.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    if (type_name_length == std::strlen("float")) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 41.0};
    } else if (type_name_length == std::strlen("bool")) {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
    } else {
        *out_value = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 41};
    }
    host->input_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool emit_output(void* raw_context, const char* output_name, size_t output_name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const auto name_is = [output_name, output_name_length](const char* expected) {
        return output_name != nullptr && output_name_length == std::strlen(expected) &&
               std::memcmp(output_name, expected, output_name_length) == 0;
    };
    const auto value_is_json = [value](const char* expected) {
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == std::strlen(expected) &&
               std::memcmp(value->string_value, expected, value->string_length) == 0;
    };
    const bool valid_map = value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr && value->string_length == std::strlen("[7,7,7]") &&
        std::memcmp(value->string_value, "[7,7,7]", value->string_length) == 0;
    const bool valid_json = value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr &&
        value->string_length == std::strlen("{\"orderId\":41,\"tags\":[true,null]}") &&
        std::memcmp(value->string_value, "{\"orderId\":41,\"tags\":[true,null]}",
                    value->string_length) == 0;
    const bool valid_scalar_map =
        (name_is("mappedFloat") && value_is_json("[1.5,1.5,1.5]")) ||
        (name_is("mappedBool") && value_is_json("[true,true,true]")) ||
        (name_is("mappedString") && value_is_json("[\"mapped\",\"mapped\",\"mapped\"]")) ||
        (name_is("mappedNull") && value_is_json("[null,null,null]")) ||
        (name_is("mappedObject") &&
         value_is_json("[{\"value\":7},{\"value\":7},{\"value\":7}]")) ||
        (name_is("mappedPayload") &&
         value_is_json("[{\"value\":7},{\"value\":7},{\"value\":7}]")) ||
        (name_is("mappedEnvelope") &&
         value_is_json("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                        "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                        "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]")) ||
        (name_is("mappedTree") &&
         value_is_json("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},"
                        "{\"value\":7,\"children\":[]}]"));
    if (host == nullptr ||
        (!name_is("result") && !name_is("mapped") && !name_is("mappedFloat") &&
         !name_is("mappedBool") && !name_is("mappedString") && !name_is("mappedNull") &&
         !name_is("mappedObject") && !name_is("mappedPayload") &&
         !name_is("mappedEnvelope") && !name_is("mappedTree")) ||
        (!valid_json && !valid_map && !valid_scalar_map &&
         (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
          (value->integer_value != 7 && value->integer_value != 41)))) return false;
    host->output_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const auto name_is = [name, name_length](const char* expected) {
        return name != nullptr && name_length == std::strlen(expected) &&
               std::memcmp(name, expected, name_length) == 0;
    };
    const auto value_is_json = [value](const char* expected) {
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == std::strlen(expected) &&
               std::memcmp(value->string_value, expected, value->string_length) == 0;
    };
    const bool valid_map = value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr && value->string_length == std::strlen("[7,7,7]") &&
        std::memcmp(value->string_value, "[7,7,7]", value->string_length) == 0;
    const bool valid_json = value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr &&
        value->string_length == std::strlen("{\"orderId\":41,\"tags\":[true,null]}") &&
        std::memcmp(value->string_value, "{\"orderId\":41,\"tags\":[true,null]}",
                    value->string_length) == 0;
    const bool valid_imported_envelope =
        value_is_json("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]");
    const bool valid_imported_tree =
        value_is_json("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},"
                      "{\"value\":7,\"children\":[]}]" );
    if (host == nullptr ||
        (!name_is("published") && !name_is("publishedEnvelope") && !name_is("publishedTree")) ||
        (!valid_json && !valid_map && !valid_imported_envelope && !valid_imported_tree &&
         (value->kind != VJ_WORKFLOW_ARGUMENT_INTEGER ||
          (value->integer_value != 7 && value->integer_value != 41)))) return false;
    host->publish_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const auto name_is = [name, name_length](const char* expected) {
        return name != nullptr && name_length == std::strlen(expected) &&
               std::memcmp(name, expected, name_length) == 0;
    };
    const auto value_is_json = [value](const char* expected) {
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == std::strlen(expected) &&
               std::memcmp(value->string_value, expected, value->string_length) == 0;
    };
    const bool valid_map = value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
        value->string_value != nullptr && value->string_length == std::strlen("[7,7,7]") &&
        std::memcmp(value->string_value, "[7,7,7]", value->string_length) == 0;
    const bool valid_imported_envelope =
        value_is_json("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]");
    const bool valid_imported_tree =
        value_is_json("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},"
                      "{\"value\":7,\"children\":[]}]" );
    const bool valid_order_json = value_is_json("{\"orderId\":41,\"tags\":[true,null]}");
    if (host == nullptr ||
        (!name_is("packaged") && !name_is("packagedEnvelope") && !name_is("packagedTree")) ||
        !(valid_map || valid_imported_envelope || valid_imported_tree || valid_order_json ||
          (value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 7))) return false;
    host->artifact_count.fetch_add(1, std::memory_order_relaxed);
    return true;
}
const VjWorkflowNativeOperation* find_operation(const VjWorkflowNativeProgram* program,
                                                VjWorkflowOperationKind kind) {
    for (size_t index = 0; index < program->operation_count; ++index) {
        if (program->operations[index].kind == kind) {
            return &program->operations[index];
        }
    }
    return nullptr;
}

const VjWorkflowNativeOperation* find_operation(const VjWorkflowNativeProgram* program,
                                                VjWorkflowOperationId id) {
    if (program == nullptr) return nullptr;
    for (size_t index = 0; index < program->operation_count; ++index) {
        if (program->operations[index].id == id) return &program->operations[index];
    }
    return nullptr;
}

const VjWorkflowSchemaSpec* find_schema(const VjWorkflowNativeProgram* program,
                                        const char* name) {
    if (program == nullptr || name == nullptr) return nullptr;
    const size_t name_length = std::strlen(name);
    for (size_t index = 0; index < program->schema_count; ++index) {
        const VjWorkflowSchemaSpec& schema = program->schemas[index];
        if (schema.name_length == name_length &&
            std::memcmp(schema.name, name, name_length) == 0) {
            return &schema;
        }
    }
    return nullptr;
}

const VjWorkflowSchemaFieldSpec* find_schema_field(
    const VjWorkflowSchemaSpec* schema, const char* name) {
    if (schema == nullptr || name == nullptr) return nullptr;
    const size_t name_length = std::strlen(name);
    for (size_t index = 0; index < schema->field_count; ++index) {
        const VjWorkflowSchemaFieldSpec& field = schema->fields[index];
        if (field.name_length == name_length &&
            std::memcmp(field.name, name, name_length) == 0) return &field;
    }
    return nullptr;
}

bool operation_is_map_body(const VjWorkflowNativeProgram* program,
                           VjWorkflowOperationId operation_id) {
    if (program == nullptr) return false;
    for (size_t child_index = 0; child_index < program->child_block_count; ++child_index) {
        const VjWorkflowNativeChildBlock& child = program->child_blocks[child_index];
        const VjWorkflowNativeOperation* parent = nullptr;
        for (size_t operation_index = 0; operation_index < program->operation_count;
             ++operation_index) {
            if (program->operations[operation_index].id == child.operation_id) {
                parent = &program->operations[operation_index];
                break;
            }
        }
        if (parent == nullptr || parent->kind != VJ_WORKFLOW_OPERATION_MAP ||
            child.role != VJ_WORKFLOW_CHILD_BODY) continue;
        for (size_t block_index = 0; block_index < program->block_count; ++block_index) {
            const VjWorkflowNativeBlock& block = program->blocks[block_index];
            if (block.id != child.block_id) continue;
            for (size_t index = 0; index < block.operation_count; ++index) {
                if (block.operation_ids[index] == operation_id) return true;
            }
        }
    }
    return false;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr);
    assert(program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    bool has_minimal_member_schema = false;
    const bool has_named_schema = program->schema_count != 0;
    const char* generic_schema_name =
        find_schema(program, "Envelope<Order>") != nullptr
            ? "Envelope<Order>"
            : (find_schema(program, "EnvelopeAlias<Order>") != nullptr
                ? "EnvelopeAlias<Order>" : nullptr);
    const bool has_generic_schema = generic_schema_name != nullptr;
    const char* imported_generic_schema_name =
        find_schema(program, "ImportedEnvelope<Order>") != nullptr
            ? "ImportedEnvelope<Order>" : nullptr;
    const bool has_imported_generic_schema = imported_generic_schema_name != nullptr;
    const char* recursive_schema_name = find_schema(program, "Tree") != nullptr
        ? "Tree" : (find_schema(program, "Tree<int>") != nullptr ? "Tree<int>" : nullptr);
    const bool has_recursive_schema = recursive_schema_name != nullptr;
    const char* imported_recursive_schema_name =
        find_schema(program, "ImportedTree<int>") != nullptr
            ? "ImportedTree<int>" : nullptr;
    const bool has_imported_recursive_schema = imported_recursive_schema_name != nullptr;
    const bool has_fixed_schema = find_schema(program, "FixedShape") != nullptr;
    const bool has_payload_schema = find_schema(program, "Payload") != nullptr;
    if (has_named_schema) {
        assert((program->schema_count == 1 || program->schema_count == 2 ||
                program->schema_count == 3) &&
               program->schemas != nullptr);
        if (has_fixed_schema) {
            const VjWorkflowSchemaSpec* shape = find_schema(program, "FixedShape");
            const VjWorkflowSchemaFieldSpec* points = find_schema_field(shape, "points");
            const VjWorkflowSchemaFieldSpec* rows = find_schema_field(shape, "rows");
            assert(shape != nullptr && shape->field_count == 2 && points != nullptr &&
                   rows != nullptr &&
                   points->type_name_length == std::strlen("[Point;2]") &&
                   std::memcmp(points->type_name, "[Point;2]",
                               points->type_name_length) == 0 &&
                   rows->type_name_length == std::strlen("[[int;2];2]") &&
                   std::memcmp(rows->type_name, "[[int;2];2]",
                               rows->type_name_length) == 0);
        } else if (has_payload_schema) {
            const VjWorkflowSchemaSpec* payload = find_schema(program, "Payload");
            const VjWorkflowSchemaFieldSpec* value = find_schema_field(payload, "value");
            assert(payload != nullptr && payload->field_count == 1 && value != nullptr &&
                   value->type_name_length == std::strlen("int") &&
                   std::memcmp(value->type_name, "int", value->type_name_length) == 0);
        } else if (has_imported_recursive_schema) {
            const VjWorkflowSchemaSpec* tree =
                find_schema(program, imported_recursive_schema_name);
            const VjWorkflowSchemaFieldSpec* value = find_schema_field(tree, "value");
            const VjWorkflowSchemaFieldSpec* children = find_schema_field(tree, "children");
            assert(tree != nullptr && tree->field_count == 2 && value != nullptr &&
                   children != nullptr &&
                   value->type_name_length == std::strlen("int?") &&
                   std::memcmp(value->type_name, "int?", value->type_name_length) == 0 &&
                   children->type_name_length == std::strlen("[ImportedTree<int>?]?") &&
                   std::memcmp(children->type_name, "[ImportedTree<int>?]?",
                               children->type_name_length) == 0);
        } else if (has_recursive_schema) {
            const VjWorkflowSchemaSpec* tree = find_schema(program, recursive_schema_name);
            const VjWorkflowSchemaFieldSpec* value = find_schema_field(tree, "value");
            const VjWorkflowSchemaFieldSpec* children =
                find_schema_field(tree, "children");
            assert(tree != nullptr && tree->field_count == 2 && value != nullptr &&
                   children != nullptr &&
                   value->type_name_length == std::strlen("int") &&
                   std::memcmp(value->type_name, "int", value->type_name_length) == 0);
            const char* expected_children_type = recursive_schema_name[4] == '<'
                ? "[Tree<int>]" : "[Tree]";
            assert(children->type_name_length == std::strlen(expected_children_type) &&
                   std::memcmp(children->type_name, expected_children_type,
                               children->type_name_length) == 0);
        } else if (has_imported_generic_schema) {
            const VjWorkflowSchemaSpec* order = find_schema(program, "Order");
            const VjWorkflowSchemaSpec* envelope =
                find_schema(program, imported_generic_schema_name);
            const VjWorkflowSchemaFieldSpec* value = find_schema_field(envelope, "value");
            const VjWorkflowSchemaFieldSpec* history = find_schema_field(envelope, "history");
            assert(order != nullptr && order->field_count == 1 && envelope != nullptr &&
                   envelope->field_count == 2 && value != nullptr && history != nullptr &&
                   value->type_name_length == std::strlen("Order") &&
                   std::memcmp(value->type_name, "Order", value->type_name_length) == 0 &&
                   history->type_name_length == std::strlen("[Order]") &&
                   std::memcmp(history->type_name, "[Order]", history->type_name_length) == 0);
        } else if (has_generic_schema) {
            const VjWorkflowSchemaSpec* order = find_schema(program, "Order");
            const VjWorkflowSchemaSpec* envelope = find_schema(program, generic_schema_name);
            const VjWorkflowSchemaFieldSpec* value = find_schema_field(envelope, "value");
            const VjWorkflowSchemaFieldSpec* history = find_schema_field(envelope, "history");
            assert(order != nullptr && order->field_count == 1 && envelope != nullptr &&
                   envelope->field_count == 2 && value != nullptr && history != nullptr &&
                   value->type_name_length == std::strlen("Order") &&
                   std::memcmp(value->type_name, "Order", value->type_name_length) == 0 &&
                   history->type_name_length == std::strlen("[Order]") &&
                   std::memcmp(history->type_name, "[Order]",
                               history->type_name_length) == 0);
        } else {
            const VjWorkflowSchemaSpec* address = find_schema(program, "Address");
            const VjWorkflowSchemaSpec* customer = find_schema(program, "Customer");
            assert(address != nullptr && customer != nullptr &&
                   (customer->field_count == 2 || customer->field_count == 4));
            const VjWorkflowSchemaFieldSpec* local_city = find_schema_field(address, "city");
            const VjWorkflowSchemaFieldSpec* customer_address =
                find_schema_field(customer, "address");
            const VjWorkflowSchemaFieldSpec* customer_tags =
                find_schema_field(customer, "tags");
            assert(local_city != nullptr && customer_address != nullptr);
            if (customer->field_count == 2) {
                has_minimal_member_schema = true;
            } else {
                assert(customer_tags != nullptr &&
                       customer_tags->type_name_length == std::strlen("[string]") &&
                       std::memcmp(customer_tags->type_name, "[string]",
                                   customer_tags->type_name_length) == 0);
            }
            if (program->schema_count == 2) {
                assert(local_city->type_name_length == std::strlen("string") &&
                       std::memcmp(local_city->type_name, "string",
                                   local_city->type_name_length) == 0 &&
                       customer_address->type_name_length == std::strlen("Address") &&
                       std::memcmp(customer_address->type_name, "Address",
                                   customer_address->type_name_length) == 0);
            } else {
                const VjWorkflowSchemaSpec* imported_address =
                    find_schema(program, "Customer::Address");
                const VjWorkflowSchemaFieldSpec* imported_city =
                    find_schema_field(imported_address, "city");
                assert(local_city->type_name_length == std::strlen("int") &&
                       std::memcmp(local_city->type_name, "int",
                                   local_city->type_name_length) == 0 &&
                       customer_address->type_name_length ==
                           std::strlen("Customer::Address") &&
                       std::memcmp(customer_address->type_name, "Customer::Address",
                                   customer_address->type_name_length) == 0 &&
                       imported_city != nullptr &&
                       imported_city->type_name_length == std::strlen("string") &&
                       std::memcmp(imported_city->type_name, "string",
                                   imported_city->type_name_length) == 0);
            }
        }
    }

    Host host;
    if (has_minimal_member_schema) {
        host.expected_consume_value = 41;
    }
    bool has_integer_division_or_modulo = false;
    bool expects_integer_division_failure = false;
    bool expects_float_division_failure = false;
    bool expects_float_modulo_failure = false;
    bool has_float_modulo = false;
    bool has_boolean_binary = false;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            operation.binding_length == std::strlen("doubleValue") &&
            std::memcmp(operation.binding, "doubleValue",
                        operation.binding_length) == 0) {
            host.expected_consume_value = 84;
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            operation.binding_length == std::strlen("__vj.workflow.binary.int.add") &&
            std::memcmp(operation.binding, "__vj.workflow.binary.int.add",
                        operation.binding_length) == 0) {
            host.expected_consume_value = has_integer_division_or_modulo ? 23 : 43;
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            ((operation.binding_length == std::strlen("__vj.workflow.binary.int.div") &&
              std::memcmp(operation.binding, "__vj.workflow.binary.int.div",
                          operation.binding_length) == 0) ||
             (operation.binding_length == std::strlen("__vj.workflow.binary.int.mod") &&
              std::memcmp(operation.binding, "__vj.workflow.binary.int.mod",
                          operation.binding_length) == 0))) {
            has_integer_division_or_modulo = true;
            host.expected_consume_value = 23;
            if (operation.argument_count == 2 && operation.arguments != nullptr &&
                operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                operation.arguments[1].integer_value == 0) {
                expects_integer_division_failure = true;
            }
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            operation.binding_length >= std::strlen("__vj.workflow.binary.float.") &&
            std::memcmp(operation.binding, "__vj.workflow.binary.float.",
                        std::strlen("__vj.workflow.binary.float.")) == 0) {
            host.expected_consume_float = 23.5;
            if (operation.binding_length == std::strlen("__vj.workflow.binary.float.mod") &&
                std::memcmp(operation.binding, "__vj.workflow.binary.float.mod",
                            operation.binding_length) == 0) {
                has_float_modulo = true;
                if (operation.arguments != nullptr && operation.argument_count == 2 &&
                    operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
                    operation.arguments[1].float_value == 0.0) {
                    expects_float_modulo_failure = true;
                }
            }
            if (operation.binding_length == std::strlen("__vj.workflow.binary.float.div") &&
                operation.arguments != nullptr && operation.argument_count == 2 &&
                operation.arguments[1].kind == VJ_WORKFLOW_ARGUMENT_FLOAT &&
                operation.arguments[1].float_value == 0.0) {
                expects_float_division_failure = true;
            }
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            operation.binding_length == std::strlen("__vj.workflow.ternary.float") &&
            std::memcmp(operation.binding, "__vj.workflow.ternary.float",
                        operation.binding_length) == 0) {
            host.expected_consume_float = 41.0;
        }
        if (operation.kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
            operation.binding_length >= std::strlen("__vj.workflow.binary.bool.") &&
            std::memcmp(operation.binding, "__vj.workflow.binary.bool.",
                        std::strlen("__vj.workflow.binary.bool.")) == 0) {
            has_boolean_binary = true;
        }
    }
    if (has_float_modulo) host.expected_consume_float = 24.5;
    if (has_boolean_binary) host.expected_consume_boolean = true;
    const bool race_snapshot_case =
        find_operation(program, VJ_WORKFLOW_OPERATION_RACE) != nullptr &&
        find_operation(program, VJ_WORKFLOW_OPERATION_WAIT) != nullptr;
    const bool choice_snapshot_case =
        find_operation(program, VJ_WORKFLOW_OPERATION_CHOOSE) != nullptr &&
        find_operation(program, VJ_WORKFLOW_OPERATION_WAIT) != nullptr;
    const bool snapshot_case = find_operation(program, VJ_WORKFLOW_OPERATION_WAIT) != nullptr &&
        find_operation(program, VJ_WORKFLOW_OPERATION_MAP) != nullptr &&
        find_operation(program, VJ_WORKFLOW_OPERATION_REDUCE) != nullptr;
    bool generated_mid_map_case = false;
    bool generated_named_schema_snapshot_case = false;
    for (size_t activity_index = 0; activity_index < program->activity_spec_count;
         ++activity_index) {
        const VjWorkflowNativeActivitySpec& activity = program->activity_specs[activity_index];
        const VjWorkflowNativeOperation* operation = find_operation(program, activity.operation_id);
        if (activity.host_bound && operation != nullptr &&
            operation->binding_length == std::strlen("mapValue") &&
            std::memcmp(operation->binding, "mapValue", operation->binding_length) == 0) {
            const char* canonical_result_type = activity.canonical_result_type_name != nullptr
                ? activity.canonical_result_type_name : activity.result_type_name;
            const bool result_is_named_schema =
                find_schema(program, canonical_result_type) != nullptr;
            if (snapshot_case && result_is_named_schema) {
                generated_named_schema_snapshot_case = true;
                const size_t canonical_result_type_length =
                    activity.canonical_result_type_name != nullptr
                        ? activity.canonical_result_type_name_length
                        : activity.result_type_name_length;
                host.named_schema_type.assign(canonical_result_type,
                                              canonical_result_type_length);
            } else if (snapshot_case) {
                generated_mid_map_case = true;
            }
            break;
        }
    }
    host.named_schema_activity = generated_named_schema_snapshot_case;
    if (generated_mid_map_case) host.checkpoint_activity = true;
    const VjWorkflowHostCallbacks callbacks{
        (snapshot_case || race_snapshot_case || choice_snapshot_case) ? register_wait : nullptr,
        nullptr, &host, enumerate, resolve_item, resolve_input,
        emit_output, emit_publish, emit_artifact, execute_activity};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(
            program, (generated_mid_map_case || generated_named_schema_snapshot_case ||
                      race_snapshot_case || choice_snapshot_case) ? 1 : 2,
            &callbacks);
    assert(instance != nullptr);
    if (generated_mid_map_case) {
        VjWorkflowNativeExecutionResult threaded_result{};
        std::thread runner([&]() {
            threaded_result = vj_workflow_native_instance_start(instance);
        });
        {
            std::unique_lock<std::mutex> lock(host.checkpoint_mutex);
            host.checkpoint_condition.wait(lock, [&host]() {
                return host.checkpoint_activity_started;
            });
        }
        assert(vj_workflow_native_instance_request_map_checkpoint(instance));
        {
            std::lock_guard<std::mutex> lock(host.checkpoint_mutex);
            host.checkpoint_release = true;
        }
        host.checkpoint_condition.notify_all();
        runner.join();
        assert(threaded_result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        VjWorkflowMapReduceSnapshot* snapshot =
            vj_workflow_native_instance_snapshot_map_reduce(instance);
        assert(snapshot != nullptr);
        const size_t snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
        assert(snapshot_size > 0);
        std::vector<uint8_t> bytes(snapshot_size);
        assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
        const char* mid_map_store_path = "/tmp/vj-workflow-native-mid-map.sqlite";
        std::remove(mid_map_store_path);
        VjWorkflowStateStore* mid_map_store = vj_workflow_state_store_open(mid_map_store_path);
        assert(mid_map_store != nullptr);
        assert(vj_workflow_state_store_save_map_reduce_snapshot(
            mid_map_store, "native-mid-map", 29, snapshot));
        vj_workflow_map_reduce_snapshot_destroy(snapshot);
        vj_workflow_native_instance_destroy(instance);

        vj_workflow_state_store_close(mid_map_store);
        mid_map_store = vj_workflow_state_store_open(mid_map_store_path);
        assert(mid_map_store != nullptr);
        uint64_t mid_map_generation = 0;
        snapshot = vj_workflow_state_store_load_map_reduce_snapshot(
            mid_map_store, "native-mid-map", &mid_map_generation);
        assert(snapshot != nullptr);
        assert(mid_map_generation == 29);
        Host recovered_host;
        const VjWorkflowHostCallbacks recovered_callbacks{
            register_wait, nullptr, &recovered_host, enumerate, resolve_item, resolve_input,
            emit_output, emit_publish, emit_artifact, execute_activity};
        VjWorkflowNativeInstance* recovered = vj_workflow_native_instance_create(
            program, 1, &recovered_callbacks);
        assert(recovered != nullptr);
        assert(vj_workflow_native_instance_restore_map_reduce(recovered, snapshot));
        vj_workflow_map_reduce_snapshot_destroy(snapshot);
        assert(vj_workflow_native_instance_start(recovered).status ==
               VJ_WORKFLOW_RUNTIME_SUSPENDED);
        const VjWorkflowNativeOperation* map = find_operation(program, VJ_WORKFLOW_OPERATION_MAP);
        const VjWorkflowNativeOperation* reduce = find_operation(program, VJ_WORKFLOW_OPERATION_REDUCE);
        assert(map != nullptr && reduce != nullptr);
        assert(vj_workflow_native_instance_map_result_count(recovered, map->id) ==
               recovered_host.item_count);
        for (size_t index = 0; index < recovered_host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_native_instance_map_result_at(recovered, map->id, index, &value));
            assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 7);
        }
        VjWorkflowArgumentSpec reduced{};
        assert(vj_workflow_native_instance_reduce_result(recovered, reduce->id, &reduced));
        assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 21);
        VjWorkflowPendingSuspension pending{};
        assert(vj_workflow_native_instance_pending_suspension(recovered, &pending));
        assert(vj_workflow_native_instance_resume_suspension(recovered, pending.suspension_id).status ==
               VJ_WORKFLOW_RUNTIME_SUCCEEDED);
        assert(recovered_host.wait_count == 1);
        vj_workflow_native_instance_destroy(recovered);
        vj_workflow_state_store_close(mid_map_store);
        std::remove(mid_map_store_path);
        return 0;
    }
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    if (race_snapshot_case) {
        assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        VjWorkflowPendingSuspension pending{};
        assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
        VjWorkflowRaceSnapshot* snapshot =
            vj_workflow_native_instance_snapshot_race(instance);
        assert(snapshot != nullptr);
        const size_t snapshot_size = vj_workflow_race_snapshot_serialized_size(snapshot);
        assert(snapshot_size > 0);
        std::vector<uint8_t> bytes(snapshot_size);
        assert(vj_workflow_race_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
        vj_workflow_race_snapshot_destroy(snapshot);
        vj_workflow_native_instance_destroy(instance);

        snapshot = vj_workflow_race_snapshot_deserialize(bytes.data(), bytes.size());
        assert(snapshot != nullptr);
        Host recovered_host;
        const VjWorkflowHostCallbacks recovered_callbacks{
            register_wait, nullptr, &recovered_host, enumerate, resolve_item, resolve_input,
            emit_output, emit_publish, emit_artifact, execute_activity};
        VjWorkflowNativeInstance* recovered =
            vj_workflow_native_instance_create(program, 1, &recovered_callbacks);
        assert(recovered != nullptr);
        assert(vj_workflow_native_instance_restore_race(recovered, snapshot));
        vj_workflow_race_snapshot_destroy(snapshot);
        assert(vj_workflow_native_instance_resume_suspension(
                   recovered, pending.suspension_id).status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
        assert(recovered_host.wait_count == 0);
        vj_workflow_native_instance_destroy(recovered);
        return 0;
    }
    if (choice_snapshot_case) {
        assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        VjWorkflowPendingSuspension pending{};
        assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
        VjWorkflowChoiceSnapshot* snapshot =
            vj_workflow_native_instance_snapshot_choice(instance);
        assert(snapshot != nullptr);
        const size_t snapshot_size =
            vj_workflow_choice_snapshot_serialized_size(snapshot);
        assert(snapshot_size > 0);
        std::vector<uint8_t> bytes(snapshot_size);
        assert(vj_workflow_choice_snapshot_serialize(
            snapshot, bytes.data(), bytes.size()));
        vj_workflow_choice_snapshot_destroy(snapshot);
        vj_workflow_native_instance_destroy(instance);

        snapshot = vj_workflow_choice_snapshot_deserialize(bytes.data(), bytes.size());
        assert(snapshot != nullptr);
        Host recovered_host;
        const VjWorkflowHostCallbacks recovered_callbacks{
            register_wait, nullptr, &recovered_host, enumerate, resolve_item, resolve_input,
            emit_output, emit_publish, emit_artifact, execute_activity};
        VjWorkflowNativeInstance* recovered =
            vj_workflow_native_instance_create(program, 1, &recovered_callbacks);
        assert(recovered != nullptr);
        assert(vj_workflow_native_instance_restore_choice(recovered, snapshot));
        vj_workflow_choice_snapshot_destroy(snapshot);
        assert(vj_workflow_native_instance_resume_suspension(
                   recovered, pending.suspension_id).status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
        assert(recovered_host.wait_count == 0);
        vj_workflow_native_instance_destroy(recovered);
        return 0;
    }
    if (snapshot_case) {
        assert(result.status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        VjWorkflowPendingSuspension pending{};
        assert(vj_workflow_native_instance_pending_suspension(instance, &pending));
        VjWorkflowMapReduceSnapshot* snapshot =
            vj_workflow_native_instance_snapshot_map_reduce(instance);
        assert(snapshot != nullptr);
        const size_t snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
        assert(snapshot_size > 0);
        std::vector<uint8_t> bytes(snapshot_size);
        assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
        vj_workflow_map_reduce_snapshot_destroy(snapshot);
        vj_workflow_native_instance_destroy(instance);

        snapshot = vj_workflow_map_reduce_snapshot_deserialize(bytes.data(), bytes.size());
        assert(snapshot != nullptr);
        Host recovered_host;
        const VjWorkflowHostCallbacks recovered_callbacks{
            register_wait, nullptr, &recovered_host, enumerate, resolve_item, resolve_input,
            emit_output, emit_publish, emit_artifact, execute_activity};
        VjWorkflowNativeInstance* recovered =
            vj_workflow_native_instance_create(program, 2, &recovered_callbacks);
        assert(recovered != nullptr);
        assert(vj_workflow_native_instance_restore_map_reduce(recovered, snapshot));
        vj_workflow_map_reduce_snapshot_destroy(snapshot);
        const VjWorkflowNativeOperation* snapshot_map =
            find_operation(program, VJ_WORKFLOW_OPERATION_MAP);
        const VjWorkflowNativeOperation* snapshot_reduce =
            find_operation(program, VJ_WORKFLOW_OPERATION_REDUCE);
        assert(snapshot_map != nullptr && snapshot_reduce != nullptr);
        assert(vj_workflow_native_instance_map_result_count(recovered, snapshot_map->id) ==
               host.item_count);
        for (size_t index = 0; index < host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_native_instance_map_result_at(
                recovered, snapshot_map->id, index, &value));
            if (generated_named_schema_snapshot_case) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                       value.string_length == host.named_schema_result.size() &&
                       std::memcmp(value.string_value, host.named_schema_result.data(),
                                   value.string_length) == 0 &&
                       value.canonical_input_type_name != nullptr &&
                       value.canonical_input_type_name_length == host.named_schema_type.size() &&
                       std::memcmp(value.canonical_input_type_name, host.named_schema_type.data(),
                                   value.canonical_input_type_name_length) == 0);
            } else {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 7);
            }
        }
        VjWorkflowArgumentSpec reduced{};
        assert(vj_workflow_native_instance_reduce_result(
            recovered, snapshot_reduce->id, &reduced));
        if (generated_named_schema_snapshot_case) {
            assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                   reduced.string_length == host.named_schema_result.size() &&
                   std::memcmp(reduced.string_value, host.named_schema_result.data(),
                               reduced.string_length) == 0 &&
                   reduced.canonical_input_type_name != nullptr &&
                   reduced.canonical_input_type_name_length == host.named_schema_type.size() &&
                   std::memcmp(reduced.canonical_input_type_name, host.named_schema_type.data(),
                               reduced.canonical_input_type_name_length) == 0);
        } else {
            assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 21);
        }
        assert(vj_workflow_native_instance_resume_suspension(recovered, pending.suspension_id).status ==
               VJ_WORKFLOW_RUNTIME_SUCCEEDED);
        assert(recovered_host.wait_count == 0);
        vj_workflow_native_instance_destroy(recovered);
        return 0;
    }
    if (result.status != VJ_WORKFLOW_RUNTIME_SUCCEEDED) {
        std::fprintf(stderr,
                     "workflow failed at operation %llu (inputs=%llu activities=%llu)\n",
                     static_cast<unsigned long long>(result.failed_operation_id),
                     static_cast<unsigned long long>(host.input_count.load()),
                     static_cast<unsigned long long>(host.activity_count.load()));
        for (size_t index = 0; index < program->operation_count; ++index) {
            const VjWorkflowNativeOperation& operation = program->operations[index];
            if (operation.id == result.failed_operation_id) {
                std::fprintf(stderr, "failed operation kind=%d binding=%.*s\n",
                             static_cast<int>(operation.kind),
                             static_cast<int>(operation.binding_length),
                             operation.binding != nullptr ? operation.binding : "");
            }
        }
    }
    if (expects_integer_division_failure || expects_float_division_failure ||
        expects_float_modulo_failure) {
        assert(result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
               result.failed_operation_id != VJ_WORKFLOW_INVALID_ID &&
               host.activity_count == 0);
        vj_workflow_native_instance_destroy(instance);
        return 0;
    }
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    const VjWorkflowNativeOperation* output =
        find_operation(program, VJ_WORKFLOW_OPERATION_OUTPUT);
    const VjWorkflowNativeOperation* publish =
        find_operation(program, VJ_WORKFLOW_OPERATION_PUBLISH);
    const VjWorkflowNativeOperation* artifact =
        find_operation(program, VJ_WORKFLOW_OPERATION_ARTIFACT);
    const VjWorkflowNativeOperation* data_operation =
        output != nullptr ? output : (publish != nullptr ? publish : artifact);
    const VjWorkflowNativeOperation* task =
        find_operation(program, VJ_WORKFLOW_OPERATION_TASK);
    const VjWorkflowNativeOperation* map =
        find_operation(program, VJ_WORKFLOW_OPERATION_MAP);
    const VjWorkflowNativeOperation* reduce =
        find_operation(program, VJ_WORKFLOW_OPERATION_REDUCE);
    bool has_any_array_input = false;
    bool has_int_array_input = false;
    bool has_fixed_int_array_input = false;
    bool has_fixed_nested_int_array_input = false;
    bool has_float_array_input = false;
    bool has_bool_array_input = false;
    bool has_string_array_input = false;
    bool has_object_array_input = false;
    bool has_nested_int_array_input = false;
    bool has_nested_float_array_input = false;
    bool has_host_activity = false;
    bool has_host_result_activity = false;
    bool has_named_schema_array = false;
    uint64_t expected_activity_count = 0;
    for (size_t index = 0; index < program->activity_spec_count; ++index) {
        const VjWorkflowNativeActivitySpec& activity = program->activity_specs[index];
        if (!activity.host_bound) continue;
        assert(activity.effect_length == std::strlen("external") &&
               std::memcmp(activity.effect, "external", activity.effect_length) == 0 &&
               activity.parameter_count == 1);
        const bool valid_result =
            (activity.result_type_name_length == std::strlen("int") &&
             std::memcmp(activity.result_type_name, "int",
                         activity.result_type_name_length) == 0) ||
            (activity.result_type_name_length == std::strlen("float") &&
             std::memcmp(activity.result_type_name, "float",
                         activity.result_type_name_length) == 0) ||
            (activity.result_type_name_length == std::strlen("bool") &&
             std::memcmp(activity.result_type_name, "bool",
                         activity.result_type_name_length) == 0) ||
            (activity.result_type_name_length == std::strlen("string") &&
             std::memcmp(activity.result_type_name, "string",
                         activity.result_type_name_length) == 0) ||
            (activity.result_type_name_length == std::strlen("null") &&
             std::memcmp(activity.result_type_name, "null",
                         activity.result_type_name_length) == 0) ||
            (activity.result_type_name_length == std::strlen("object") &&
             std::memcmp(activity.result_type_name, "object",
                         activity.result_type_name_length) == 0) ||
            (find_schema(program,
                         activity.canonical_result_type_name != nullptr
                             ? activity.canonical_result_type_name
                             : activity.result_type_name) != nullptr) ||
            (activity.result_type_name_length == std::strlen("void") &&
             std::memcmp(activity.result_type_name, "void",
                         activity.result_type_name_length) == 0) ||
            (has_named_schema &&
             activity.result_type_name_length == std::strlen("Customer") &&
             std::memcmp(activity.result_type_name, "Customer",
                         activity.result_type_name_length) == 0) ||
            (has_named_schema &&
             activity.result_type_name_length == std::strlen("[Customer]") &&
             std::memcmp(activity.result_type_name, "[Customer]",
                         activity.result_type_name_length) == 0) ||
            (has_generic_schema &&
             activity.result_type_name_length == std::strlen(generic_schema_name) &&
             std::memcmp(activity.result_type_name, generic_schema_name,
                         activity.result_type_name_length) == 0) ||
            (has_imported_generic_schema &&
             activity.result_type_name_length == std::strlen("Envelope<Order>") &&
             std::memcmp(activity.result_type_name, "Envelope<Order>",
                         activity.result_type_name_length) == 0) ||
            (has_recursive_schema &&
             activity.result_type_name_length == std::strlen("Tree") &&
             std::memcmp(activity.result_type_name, "Tree",
                         activity.result_type_name_length) == 0) ||
            (has_imported_recursive_schema &&
             activity.result_type_name_length == std::strlen("Tree<int>") &&
             std::memcmp(activity.result_type_name, "Tree<int>",
                         activity.result_type_name_length) == 0) ||
            (has_fixed_schema &&
             activity.result_type_name_length == std::strlen("FixedShape") &&
             std::memcmp(activity.result_type_name, "FixedShape",
                         activity.result_type_name_length) == 0);
        assert(valid_result);
        has_named_schema_array = has_named_schema_array ||
            (activity.result_type_name_length == std::strlen("[Customer]") &&
             std::memcmp(activity.result_type_name, "[Customer]",
                         activity.result_type_name_length) == 0);
        has_host_activity = true;
        has_host_result_activity = has_host_result_activity ||
            !(activity.result_type_name_length == std::strlen("void") &&
              std::memcmp(activity.result_type_name, "void",
                          activity.result_type_name_length) == 0);
        expected_activity_count += operation_is_map_body(program, activity.operation_id)
            ? host.item_count : 1;
    }
    for (size_t operation_index = 0; operation_index < program->operation_count;
         ++operation_index) {
        const VjWorkflowNativeOperation& candidate = program->operations[operation_index];
        for (size_t argument_index = 0; argument_index < candidate.argument_count;
             ++argument_index) {
            const VjWorkflowArgumentSpec& argument = candidate.arguments[argument_index];
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[any]") &&
                std::memcmp(argument.input_type_name, "[any]",
                            argument.input_type_name_length) == 0) {
                has_any_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[int]") &&
                std::memcmp(argument.input_type_name, "[int]",
                            argument.input_type_name_length) == 0) {
                has_int_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[int;3]") &&
                std::memcmp(argument.input_type_name, "[int;3]",
                            argument.input_type_name_length) == 0) {
                has_fixed_int_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[[int;2];2]") &&
                std::memcmp(argument.input_type_name, "[[int;2];2]",
                            argument.input_type_name_length) == 0) {
                has_fixed_nested_int_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[float]") &&
                std::memcmp(argument.input_type_name, "[float]",
                            argument.input_type_name_length) == 0) {
                has_float_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[bool]") &&
                std::memcmp(argument.input_type_name, "[bool]",
                            argument.input_type_name_length) == 0) {
                has_bool_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[string]") &&
                std::memcmp(argument.input_type_name, "[string]",
                            argument.input_type_name_length) == 0) {
                has_string_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[object]") &&
                std::memcmp(argument.input_type_name, "[object]",
                            argument.input_type_name_length) == 0) {
                has_object_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[[int]]") &&
                std::memcmp(argument.input_type_name, "[[int]]",
                            argument.input_type_name_length) == 0) {
                has_nested_int_array_input = true;
            }
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT &&
                argument.input_type_name_length == std::strlen("[[float]]") &&
                std::memcmp(argument.input_type_name, "[[float]]",
                            argument.input_type_name_length) == 0) {
                has_nested_float_array_input = true;
            }
        }
    }
    uint64_t expected_input_count = 0;
    if (task != nullptr) {
        for (size_t index = 0; index < program->operation_count; ++index) {
            const VjWorkflowNativeOperation& candidate = program->operations[index];
            if ((candidate.kind != VJ_WORKFLOW_OPERATION_TASK &&
                 candidate.kind != VJ_WORKFLOW_OPERATION_EVALUATE) ||
                candidate.arguments == nullptr) continue;
            for (size_t argument_index = 0; argument_index < candidate.argument_count;
                 ++argument_index) {
                if (candidate.arguments[argument_index].kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
                    candidate.arguments[argument_index].kind ==
                        VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
                    expected_input_count += operation_is_map_body(program, candidate.id)
                        ? host.item_count : 1;
                }
            }
        }
    } else {
        for (size_t index = 0; index < program->operation_count; ++index) {
            const VjWorkflowNativeOperation& candidate = program->operations[index];
            if (candidate.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
                candidate.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
                candidate.kind != VJ_WORKFLOW_OPERATION_ARTIFACT) continue;
            for (size_t argument_index = 0; argument_index < candidate.argument_count;
                 ++argument_index) {
                if (candidate.arguments[argument_index].kind == VJ_WORKFLOW_ARGUMENT_INPUT ||
                    candidate.arguments[argument_index].kind ==
                        VJ_WORKFLOW_ARGUMENT_MEMBER_INPUT) {
                    ++expected_input_count;
                }
            }
        }
    }
    assert(host.input_count.load(std::memory_order_relaxed) == expected_input_count);

    if (output != nullptr) {
        uint64_t expected_output_count = 0;
        uint64_t expected_publish_count = 0;
        uint64_t expected_artifact_count = 0;
        for (size_t index = 0; index < program->operation_count; ++index) {
            expected_output_count +=
                program->operations[index].kind == VJ_WORKFLOW_OPERATION_OUTPUT ? 1 : 0;
            expected_publish_count +=
                program->operations[index].kind == VJ_WORKFLOW_OPERATION_PUBLISH ? 1 : 0;
            expected_artifact_count +=
                program->operations[index].kind == VJ_WORKFLOW_OPERATION_ARTIFACT ? 1 : 0;
        }
        assert(host.output_count.load(std::memory_order_relaxed) == expected_output_count);
        if (publish != nullptr) {
            assert(host.publish_count.load(std::memory_order_relaxed) == expected_publish_count);
        }
        if (artifact != nullptr) {
            assert(host.artifact_count.load(std::memory_order_relaxed) == expected_artifact_count);
        }
    } else if (publish != nullptr) {
        assert(host.publish_count.load(std::memory_order_relaxed) == 1);
    } else if (artifact != nullptr) {
        assert(host.artifact_count.load(std::memory_order_relaxed) == 1);
    } else if (map != nullptr && reduce != nullptr) {
        assert(vj_workflow_native_instance_map_result_count(instance, map->id) == host.item_count);
        for (size_t index = 0; index < host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_native_instance_map_result_at(instance, map->id, index, &value));
            if (value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
                assert(value.integer_value == 1);
            } else {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON && value.string_value != nullptr);
                assert(value.string_length == std::strlen("{\"value\":1}") &&
                       std::memcmp(value.string_value, "{\"value\":1}", value.string_length) == 0);
            }
        }

        VjWorkflowArgumentSpec reduced{};
        assert(vj_workflow_native_instance_reduce_result(instance, reduce->id, &reduced));
        if (reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
            assert(reduced.integer_value == 1);
        } else {
            assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_JSON && reduced.string_value != nullptr);
            assert(reduced.string_length == std::strlen("{\"value\":1}") &&
                   std::memcmp(reduced.string_value, "{\"value\":1}", reduced.string_length) == 0);
        }
    } else if (map != nullptr) {
        assert(vj_workflow_native_instance_map_result_count(instance, map->id) == host.item_count);
        for (size_t index = 0; index < host.item_count; ++index) {
            VjWorkflowArgumentSpec value{};
            assert(vj_workflow_native_instance_map_result_at(instance, map->id, index, &value));
            if (has_named_schema) {
                const char* customer = has_fixed_schema
                    ? "{\"points\":[{\"x\":1,\"y\":2},{\"x\":3,\"y\":4}],"
                      "\"rows\":[[1,2],[3,4]]}"
                    : (has_recursive_schema
                    ? "{\"value\":41,\"children\":[{\"value\":40,\"children\":[]}]}"
                    : (has_generic_schema
                    ? "{\"value\":{\"id\":41},\"history\":[{\"id\":40}]}"
                    : (has_named_schema_array
                        ? "[{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
                          "\"tags\":[\"priority\",\"retail\"]}]"
                        : "{\"id\":41,\"active\":true,\"address\":{\"city\":\"Singapore\"},"
                          "\"tags\":[\"priority\",\"retail\"]}")));
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
                       value.string_length == std::strlen(customer) &&
                       std::memcmp(value.string_value, customer, value.string_length) == 0);
            } else if (has_host_activity) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                       value.integer_value == static_cast<int64_t>(index + 42));
            } else if (has_fixed_int_array_input || has_fixed_nested_int_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                       value.integer_value == 41);
            } else if (has_int_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                       value.integer_value == -140737488355328LL);
            } else if (has_float_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value.float_value == 1.0);
            } else if (has_bool_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && value.boolean_value);
            } else if (has_string_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
                assert(value.string_length == std::strlen("ready") &&
                       std::memcmp(value.string_value, "ready", value.string_length) == 0);
            } else if (has_object_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON && value.string_value != nullptr);
                assert(value.string_length == std::strlen("{\"value\":1}") &&
                       std::memcmp(value.string_value, "{\"value\":1}", value.string_length) == 0);
            } else if (has_nested_int_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value.integer_value == 41);
            } else if (has_nested_float_array_input) {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value.float_value == 1.0);
            } else {
                assert(value.kind == VJ_WORKFLOW_ARGUMENT_STRING && value.string_value != nullptr);
                assert(value.string_length == std::strlen("ready") &&
                       std::memcmp(value.string_value, "ready", value.string_length) == 0);
            }
        }
    } else if (task != nullptr) {
        assert(host.input_count.load(std::memory_order_relaxed) == expected_input_count);
    } else {
        size_t for_each_count = 0;
        for (size_t index = 0; index < program->operation_count; ++index) {
            if (program->operations[index].kind == VJ_WORKFLOW_OPERATION_FOR_EACH) {
                ++for_each_count;
            }
        }
        assert(for_each_count == 2);
        assert(host.resolved_count.load(std::memory_order_relaxed) == host.item_count * 2);
    }
    vj_workflow_native_instance_destroy(instance);

    if (has_host_activity) {
        assert(host.activity_count.load(std::memory_order_relaxed) == expected_activity_count);
        VjWorkflowHostCallbacks missing_activity_callbacks = callbacks;
        missing_activity_callbacks.execute_activity = nullptr;
        VjWorkflowNativeInstance* missing_activity_instance =
            vj_workflow_native_instance_create(program, 2, &missing_activity_callbacks);
        assert(missing_activity_instance != nullptr);
        const VjWorkflowNativeExecutionResult missing_activity_result =
            vj_workflow_native_instance_start(missing_activity_instance);
        assert(missing_activity_result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
               missing_activity_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_native_instance_destroy(missing_activity_instance);

        if (has_host_result_activity) {
            host.wrong_activity_result = true;
            VjWorkflowNativeInstance* wrong_result_instance =
                vj_workflow_native_instance_create(program, 2, &callbacks);
            assert(wrong_result_instance != nullptr);
            assert(vj_workflow_native_instance_start(wrong_result_instance).status ==
                   VJ_WORKFLOW_RUNTIME_FAILED);
            vj_workflow_native_instance_destroy(wrong_result_instance);
            host.wrong_activity_result = false;
        }
        host.reject_activity = true;
        VjWorkflowNativeInstance* rejected_instance =
            vj_workflow_native_instance_create(program, 2, &callbacks);
        assert(rejected_instance != nullptr);
        assert(vj_workflow_native_instance_start(rejected_instance).status ==
               VJ_WORKFLOW_RUNTIME_FAILED);
        vj_workflow_native_instance_destroy(rejected_instance);
        host.reject_activity = false;
    }

    if (data_operation == nullptr && task == nullptr) {
        VjWorkflowHostCallbacks missing_input_callbacks = callbacks;
        missing_input_callbacks.resolve_input = nullptr;
        VjWorkflowNativeInstance* missing_input_instance =
            vj_workflow_native_instance_create(program, 2, &missing_input_callbacks);
        assert(missing_input_instance != nullptr);
        const VjWorkflowNativeExecutionResult missing_input_result =
            vj_workflow_native_instance_start(missing_input_instance);
        assert(missing_input_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(missing_input_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_native_instance_destroy(missing_input_instance);

        host.fail_index = 1;
        VjWorkflowNativeInstance* failed_instance =
            vj_workflow_native_instance_create(program, 2, &callbacks);
        assert(failed_instance != nullptr);
        const VjWorkflowNativeExecutionResult failed_result =
            vj_workflow_native_instance_start(failed_instance);
        assert(failed_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(failed_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_native_instance_destroy(failed_instance);
    } else if (expected_input_count != 0) {
        VjWorkflowHostCallbacks missing_input_callbacks = callbacks;
        missing_input_callbacks.resolve_input = nullptr;
        VjWorkflowNativeInstance* missing_input_instance =
            vj_workflow_native_instance_create(program, 2, &missing_input_callbacks);
        assert(missing_input_instance != nullptr);
        const VjWorkflowNativeExecutionResult missing_input_result =
            vj_workflow_native_instance_start(missing_input_instance);
        assert(missing_input_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(missing_input_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_native_instance_destroy(missing_input_instance);
    }
    if (map != nullptr && expected_input_count != 0) {
        host.malformed_input = false;
        host.incompatible_input = true;
        VjWorkflowNativeInstance* incompatible_instance =
            vj_workflow_native_instance_create(program, 2, &callbacks);
        assert(incompatible_instance != nullptr);
        const VjWorkflowNativeExecutionResult incompatible_result =
            vj_workflow_native_instance_start(incompatible_instance);
        assert(incompatible_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
        assert(incompatible_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
        vj_workflow_native_instance_destroy(incompatible_instance);
        if (has_any_array_input || has_int_array_input || has_fixed_int_array_input ||
            has_fixed_nested_int_array_input ||
            has_float_array_input ||
            has_bool_array_input || has_string_array_input || has_object_array_input ||
            has_nested_int_array_input || has_nested_float_array_input) {
            host.incompatible_input = false;
            host.wrong_array_shape = true;
            VjWorkflowNativeInstance* wrong_array_shape_instance =
                vj_workflow_native_instance_create(program, 2, &callbacks);
            assert(wrong_array_shape_instance != nullptr);
            const VjWorkflowNativeExecutionResult wrong_array_shape_result =
                vj_workflow_native_instance_start(wrong_array_shape_instance);
            assert(wrong_array_shape_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
            assert(wrong_array_shape_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
            vj_workflow_native_instance_destroy(wrong_array_shape_instance);
        }
        if (has_int_array_input) {
            host.wrong_array_shape = false;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_int_array_mode = mode;
                VjWorkflowNativeInstance* invalid_int_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_int_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_int_array_result =
                    vj_workflow_native_instance_start(invalid_int_array_instance);
                assert(invalid_int_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_int_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_int_array_instance);
            }
        }
        if (has_fixed_int_array_input) {
            host.wrong_array_shape = false;
            host.invalid_int_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_fixed_int_array_mode = mode;
                VjWorkflowNativeInstance* invalid_fixed_int_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_fixed_int_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_fixed_int_array_result =
                    vj_workflow_native_instance_start(invalid_fixed_int_array_instance);
                assert(invalid_fixed_int_array_result.status ==
                       VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_fixed_int_array_result.failed_operation_id !=
                       VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_fixed_int_array_instance);
            }
        }
        if (has_fixed_nested_int_array_input) {
            host.wrong_array_shape = false;
            host.invalid_fixed_int_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_fixed_nested_int_array_mode = mode;
                VjWorkflowNativeInstance* invalid_fixed_nested_int_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_fixed_nested_int_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_fixed_nested_int_array_result =
                    vj_workflow_native_instance_start(
                        invalid_fixed_nested_int_array_instance);
                assert(invalid_fixed_nested_int_array_result.status ==
                       VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_fixed_nested_int_array_result.failed_operation_id !=
                       VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(
                    invalid_fixed_nested_int_array_instance);
            }
        }
        if (has_float_array_input) {
            host.wrong_array_shape = false;
            host.invalid_int_array_mode = 0;
            host.invalid_fixed_int_array_mode = 0;
            host.invalid_fixed_nested_int_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_float_array_mode = mode;
                VjWorkflowNativeInstance* invalid_float_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_float_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_float_array_result =
                    vj_workflow_native_instance_start(invalid_float_array_instance);
                assert(invalid_float_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_float_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_float_array_instance);
            }
        }
        if (has_bool_array_input) {
            host.wrong_array_shape = false;
            host.invalid_float_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_bool_array_mode = mode;
                VjWorkflowNativeInstance* invalid_bool_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_bool_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_bool_array_result =
                    vj_workflow_native_instance_start(invalid_bool_array_instance);
                assert(invalid_bool_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_bool_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_bool_array_instance);
            }
        }
        if (has_string_array_input) {
            host.wrong_array_shape = false;
            host.invalid_bool_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_string_array_mode = mode;
                VjWorkflowNativeInstance* invalid_string_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_string_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_string_array_result =
                    vj_workflow_native_instance_start(invalid_string_array_instance);
                assert(invalid_string_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_string_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_string_array_instance);
            }
        }
        if (has_object_array_input) {
            host.wrong_array_shape = false;
            host.invalid_string_array_mode = 0;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_object_array_mode = mode;
                VjWorkflowNativeInstance* invalid_object_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_object_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_object_array_result =
                    vj_workflow_native_instance_start(invalid_object_array_instance);
                assert(invalid_object_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_object_array_result.failed_operation_id != VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_object_array_instance);
            }
        }
        if (has_nested_int_array_input) {
            host.wrong_array_shape = false;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_nested_int_array_mode = mode;
                VjWorkflowNativeInstance* invalid_nested_int_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_nested_int_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_nested_int_array_result =
                    vj_workflow_native_instance_start(invalid_nested_int_array_instance);
                assert(invalid_nested_int_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_nested_int_array_result.failed_operation_id !=
                       VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_nested_int_array_instance);
            }
        }
        if (has_nested_float_array_input) {
            host.wrong_array_shape = false;
            for (uint32_t mode = 1; mode <= 3; ++mode) {
                host.invalid_nested_float_array_mode = mode;
                VjWorkflowNativeInstance* invalid_nested_float_array_instance =
                    vj_workflow_native_instance_create(program, 2, &callbacks);
                assert(invalid_nested_float_array_instance != nullptr);
                const VjWorkflowNativeExecutionResult invalid_nested_float_array_result =
                    vj_workflow_native_instance_start(invalid_nested_float_array_instance);
                assert(invalid_nested_float_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED);
                assert(invalid_nested_float_array_result.failed_operation_id !=
                       VJ_WORKFLOW_INVALID_ID);
                vj_workflow_native_instance_destroy(invalid_nested_float_array_instance);
            }
        }
        if (has_named_schema) {
            host.incompatible_input = false;
            host.wrong_array_shape = false;
            if (!has_named_schema_array) {
                for (uint32_t mode = 1; mode <= 4; ++mode) {
                    host.named_schema_input_mode = mode;
                    VjWorkflowNativeInstance* invalid_schema_instance =
                        vj_workflow_native_instance_create(program, 2, &callbacks);
                    assert(invalid_schema_instance != nullptr);
                    const VjWorkflowNativeExecutionResult invalid_schema_result =
                        vj_workflow_native_instance_start(invalid_schema_instance);
                    assert(invalid_schema_result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
                           invalid_schema_result.failed_operation_id !=
                               VJ_WORKFLOW_INVALID_ID);
                    vj_workflow_native_instance_destroy(invalid_schema_instance);
                }
            }
            if (has_named_schema_array) {
                host.named_schema_input_mode = 0;
                for (uint32_t mode = 1; mode <= 4; ++mode) {
                    host.named_schema_array_input_mode = mode;
                    VjWorkflowNativeInstance* invalid_schema_array_instance =
                        vj_workflow_native_instance_create(program, 2, &callbacks);
                    assert(invalid_schema_array_instance != nullptr);
                    const VjWorkflowNativeExecutionResult invalid_schema_array_result =
                        vj_workflow_native_instance_start(invalid_schema_array_instance);
                    assert(invalid_schema_array_result.status == VJ_WORKFLOW_RUNTIME_FAILED &&
                           invalid_schema_array_result.failed_operation_id !=
                               VJ_WORKFLOW_INVALID_ID);
                    vj_workflow_native_instance_destroy(invalid_schema_array_instance);
                }
            }
        }
    }
    return 0;
}
