#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t activity_count = 0;
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool name_is(const char* name, size_t length, const char* expected) {
    return name != nullptr && expected != nullptr && length == std::strlen(expected) &&
           std::memcmp(name, expected, length) == 0;
}

bool enumerate_records(void*, const VjWorkflowOperationSpec* operation, uint64_t* count) {
    return operation != nullptr && count != nullptr && name_is(operation->binding,
                                                                operation->binding_length,
                                                                "records") &&
           (*count = 3, true);
}

bool resolve_item(void*, const VjWorkflowOperationSpec*, uint64_t, VjWorkflowArgumentSpec* value) {
    if (value == nullptr) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = 7;
    return true;
}

bool resolve_input(void* raw_context, const char* name, size_t name_length, const char* type,
                   size_t type_length, VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || type == nullptr || type_length != 3 ||
        std::memcmp(type, "int", 3) != 0 || value == nullptr ||
        (!name_is(name, name_length, "position") &&
         !name_is(name, name_length, "historyPosition") &&
         !name_is(name, name_length, "childPosition"))) return false;
    *value = VjWorkflowArgumentSpec{};
    value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    value->integer_value = name_is(name, name_length, "position") ? 1 : 0;
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec*, const VjWorkflowArgumentSpec* arguments,
                      size_t argument_count, VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    const bool is_aggregate_consumer = operation != nullptr &&
        (name_is(operation->binding, operation->binding_length, "consumeFloatValues") ||
         name_is(operation->binding, operation->binding_length, "consumeBoolValues") ||
         name_is(operation->binding, operation->binding_length, "consumeStringValues") ||
         name_is(operation->binding, operation->binding_length, "consumeNullValues") ||
         name_is(operation->binding, operation->binding_length, "consumeObjectValues") ||
         name_is(operation->binding, operation->binding_length, "consumePayloadValues") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeValues") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeValues") ||
         name_is(operation->binding, operation->binding_length, "consumeFloatValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeBoolValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeStringValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeNullValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeObjectValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumePayloadValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeValuesWith") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeDirect") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeDirect") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeDirect") ||
         name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeAliasDirect") ||
         name_is(operation->binding, operation->binding_length, "consumeAliasWith"));
    const bool is_typed_reduce_consumer = operation != nullptr &&
        (name_is(operation->binding, operation->binding_length, "consumeFloat") ||
         name_is(operation->binding, operation->binding_length, "consumeFloatWith") ||
         name_is(operation->binding, operation->binding_length, "consumeBool") ||
         name_is(operation->binding, operation->binding_length, "consumeBoolWith") ||
         name_is(operation->binding, operation->binding_length, "consumeString") ||
         name_is(operation->binding, operation->binding_length, "consumeStringWith") ||
         name_is(operation->binding, operation->binding_length, "consumeNull") ||
         name_is(operation->binding, operation->binding_length, "consumeNullWith") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeValueId") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeValueIdWith") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeHistoryId") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeHistoryIdWith") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeValue") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeValueWith"));
    const bool is_structured_reduce_consumer = operation != nullptr &&
        (name_is(operation->binding, operation->binding_length, "consumeObject") ||
         name_is(operation->binding, operation->binding_length, "consumeObjectWith") ||
         name_is(operation->binding, operation->binding_length, "consumePayload") ||
         name_is(operation->binding, operation->binding_length, "consumePayloadWith") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelope") ||
         name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeTree") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedEnvelope") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedEnvelopeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedTree") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedTreeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedObjectEnvelope") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedObjectEnvelopeWith") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeChild") ||
         name_is(operation->binding, operation->binding_length, "consumeTreeChildWith") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedAlias") ||
         name_is(operation->binding, operation->binding_length, "consumeImportedAliasWith"));
    if (host == nullptr || operation == nullptr || argument_count != 1 ||
        arguments == nullptr || (!is_aggregate_consumer && !is_typed_reduce_consumer &&
        !is_structured_reduce_consumer &&
        (arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER || arguments[0].integer_value != 7))) return false;
    const auto consume_matches = [&](const char* binding, const char* expected) {
        return name_is(operation->binding, operation->binding_length, binding) &&
               result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    const auto imported_consume_matches = [&](const char* expected) {
        return result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    const auto typed_reduce_matches = [&](const char* binding, VjWorkflowArgumentKind kind,
                                          double float_value, bool bool_value,
                                          const char* string_value) {
        if (!name_is(operation->binding, operation->binding_length, binding) || result != nullptr ||
            arguments[0].kind != kind) return false;
        if (kind == VJ_WORKFLOW_ARGUMENT_FLOAT) return arguments[0].float_value == float_value;
        if (kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN) return arguments[0].boolean_value == bool_value;
        if (kind == VJ_WORKFLOW_ARGUMENT_STRING) {
            return string_value != nullptr && arguments[0].string_value != nullptr &&
                   arguments[0].string_length == std::strlen(string_value) &&
                   std::memcmp(arguments[0].string_value, string_value, arguments[0].string_length) == 0;
        }
        return kind == VJ_WORKFLOW_ARGUMENT_NULL;
    };
    const auto integer_matches = [&](const char* binding, int64_t expected) {
        return name_is(operation->binding, operation->binding_length, binding) && result == nullptr &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
               arguments[0].integer_value == expected;
    };
    const auto structured_reduce_matches = [&](const char* binding, const char* expected) {
        return name_is(operation->binding, operation->binding_length, binding) && result == nullptr &&
               arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON && arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    if ((name_is(operation->binding, operation->binding_length, "consumeFloatValues") ||
         name_is(operation->binding, operation->binding_length, "consumeFloatValuesWith")) &&
        (consume_matches("consumeFloatValues", "[1.5,1.5,1.5]") ||
         consume_matches("consumeFloatValuesWith", "[1.5,1.5,1.5]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeBoolValues") ||
                name_is(operation->binding, operation->binding_length, "consumeBoolValuesWith")) &&
               (consume_matches("consumeBoolValues", "[true,true,true]") ||
                consume_matches("consumeBoolValuesWith", "[true,true,true]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeStringValues") ||
                name_is(operation->binding, operation->binding_length, "consumeStringValuesWith")) &&
               (consume_matches("consumeStringValues", "[\"mapped\",\"mapped\",\"mapped\"]") ||
                consume_matches("consumeStringValuesWith", "[\"mapped\",\"mapped\",\"mapped\"]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeNullValues") ||
                name_is(operation->binding, operation->binding_length, "consumeNullValuesWith")) &&
               (consume_matches("consumeNullValues", "[null,null,null]") ||
                consume_matches("consumeNullValuesWith", "[null,null,null]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeObjectValues") ||
                name_is(operation->binding, operation->binding_length, "consumeObjectValuesWith")) &&
               (consume_matches("consumeObjectValues", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
                consume_matches("consumeObjectValuesWith", "[{\"value\":7},{\"value\":7},{\"value\":7}]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumePayloadValues") ||
                name_is(operation->binding, operation->binding_length, "consumePayloadValuesWith")) &&
               (consume_matches("consumePayloadValues", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
                consume_matches("consumePayloadValuesWith", "[{\"value\":7},{\"value\":7},{\"value\":7}]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeEnvelopeValues") ||
                name_is(operation->binding, operation->binding_length, "consumeEnvelopeValuesWith")) &&
               (consume_matches("consumeEnvelopeValues", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
                consume_matches("consumeEnvelopeValuesWith", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeTreeValues") ||
                name_is(operation->binding, operation->binding_length, "consumeTreeValuesWith")) &&
               (consume_matches("consumeTreeValues", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]") ||
                consume_matches("consumeTreeValuesWith", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]"))) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeEnvelopeDirect") ||
                name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
                name_is(operation->binding, operation->binding_length, "consumeAliasDirect") ||
                name_is(operation->binding, operation->binding_length, "consumeAliasWith")) &&
               imported_consume_matches("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]")) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeTreeDirect") ||
                name_is(operation->binding, operation->binding_length, "consumeTreeWith")) &&
               imported_consume_matches("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]")) {
        ++host->activity_count;
        return true;
    } else if ((name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeDirect") ||
                name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith")) &&
               imported_consume_matches("[{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}]")) {
        ++host->activity_count;
        return true;
    } else if (typed_reduce_matches("consumeFloat", VJ_WORKFLOW_ARGUMENT_FLOAT, 1.5, false, nullptr) ||
               typed_reduce_matches("consumeFloatWith", VJ_WORKFLOW_ARGUMENT_FLOAT, 1.5, false, nullptr) ||
               typed_reduce_matches("consumeBool", VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0.0, true, nullptr) ||
               typed_reduce_matches("consumeBoolWith", VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0.0, true, nullptr) ||
               typed_reduce_matches("consumeString", VJ_WORKFLOW_ARGUMENT_STRING, 0.0, false, "mapped") ||
               typed_reduce_matches("consumeStringWith", VJ_WORKFLOW_ARGUMENT_STRING, 0.0, false, "mapped") ||
               typed_reduce_matches("consumeNull", VJ_WORKFLOW_ARGUMENT_NULL, 0.0, false, nullptr) ||
               typed_reduce_matches("consumeNullWith", VJ_WORKFLOW_ARGUMENT_NULL, 0.0, false, nullptr) ||
               integer_matches("consumeEnvelopeValueId", 7) ||
               integer_matches("consumeEnvelopeValueIdWith", 7) ||
               integer_matches("consumeEnvelopeHistoryId", 7) ||
               integer_matches("consumeEnvelopeHistoryIdWith", 7) ||
               integer_matches("consumeTreeValue", 7) ||
               integer_matches("consumeTreeValueWith", 7)) {
        ++host->activity_count;
        return true;
    } else if (structured_reduce_matches("consumeObject", "{\"value\":7}") ||
               structured_reduce_matches("consumeObjectWith", "{\"value\":7}") ||
               structured_reduce_matches("consumePayload", "{\"value\":7}") ||
               structured_reduce_matches("consumePayloadWith", "{\"value\":7}") ||
               structured_reduce_matches("consumeEnvelope", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
               structured_reduce_matches("consumeEnvelopeWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
               structured_reduce_matches("consumeTree", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeTreeWith", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeImportedEnvelope", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
               structured_reduce_matches("consumeImportedEnvelopeWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
               structured_reduce_matches("consumeImportedTree", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeImportedTreeWith", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeImportedObjectEnvelope", "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}") ||
               structured_reduce_matches("consumeImportedObjectEnvelopeWith", "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}") ||
               structured_reduce_matches("consumeTreeChild", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeTreeChildWith", "{\"value\":7,\"children\":[]}") ||
               structured_reduce_matches("consumeImportedAlias", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
               structured_reduce_matches("consumeImportedAliasWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}")) {
        ++host->activity_count;
        return true;
    } else if (name_is(operation->binding, operation->binding_length, "mapFloat")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 1.5};
    } else if (name_is(operation->binding, operation->binding_length, "mapBool")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
    } else if (name_is(operation->binding, operation->binding_length, "mapString")) {
        static constexpr char mapped[] = "mapped";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false,
                                         mapped, sizeof(mapped) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapNull")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL};
    } else if (name_is(operation->binding, operation->binding_length, "mapValue")) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 7};
    } else if (name_is(operation->binding, operation->binding_length, "mapObject") ||
               name_is(operation->binding, operation->binding_length, "mapPayload")) {
        static constexpr char json[] = "{\"value\":7}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapEnvelope")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapEnvelopeProjection") ||
               name_is(operation->binding, operation->binding_length, "mapEnvelopeProjectionActivity") ||
               name_is(operation->binding, operation->binding_length,
                       "mapEnvelopeDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length,
                       "mapEnvelopeMixedDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":{\"id\":7},\"history\":[{\"id\":7},{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapTree")) {
        static constexpr char json[] = "{\"value\":7,\"children\":[]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length,
                       "mapTreeProjectionActivity")) {
        static constexpr char json[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapTreeProjection") ||
               name_is(operation->binding, operation->binding_length,
                       "mapTreeDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length,
                       "mapTreeMixedDynamicProjection")) {
        static constexpr char json[] =
            "{\"value\":7,\"children\":[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapObjectEnvelope")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapAlias")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapImportedEnvelope") ||
               name_is(operation->binding, operation->binding_length, "mapImportedAlias")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapImportedTree")) {
        static constexpr char json[] = "{\"value\":7,\"children\":[]}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else if (name_is(operation->binding, operation->binding_length, "mapImportedObjectEnvelope")) {
        static constexpr char json[] = "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
                                         json, sizeof(json) - 1};
    } else {
        return false;
    }
    ++host->activity_count;
    return true;
}

bool accepts_value(const VjWorkflowArgumentSpec* value) {
    if (value == nullptr) return false;
    if (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER) return value->integer_value == 7;
    if (value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT) return value->float_value == 1.5;
    if (value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN) return value->boolean_value;
    if (value->kind == VJ_WORKFLOW_ARGUMENT_NULL) return true;
    if (value->kind == VJ_WORKFLOW_ARGUMENT_STRING && value->string_value != nullptr &&
        value->string_length == 6 && std::memcmp(value->string_value, "mapped", 6) == 0) {
        return true;
    }
    if (value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) return false;
    static constexpr char scalar_integer[] = "7";
    if (value->string_length == sizeof(scalar_integer) - 1 &&
        std::memcmp(value->string_value, scalar_integer, sizeof(scalar_integer) - 1) == 0) {
        return true;
    }
    static constexpr const char* aggregates[] = {
        "[1.5,1.5,1.5]", "[true,true,true]", "[\"mapped\",\"mapped\",\"mapped\"]",
        "[null,null,null]", "[7,7,7]",
        "[{\"value\":7},{\"value\":7},{\"value\":7}]",
        "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]",
        "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]"};
    for (const char* aggregate : aggregates) {
        if (value->string_length == std::strlen(aggregate) &&
            std::memcmp(value->string_value, aggregate, value->string_length) == 0) return true;
    }
    return false;
}

bool accepts_structured_sink(const char* name, size_t length,
                             const VjWorkflowArgumentSpec* value) {
    if (name_is(name, length, "reducedObject") ||
        name_is(name, length, "publishedReducedObject") ||
        name_is(name, length, "reducedPayload") ||
        name_is(name, length, "publishedReducedPayload")) {
        static constexpr char expected[] = "{\"value\":7}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "reducedEnvelope") ||
        name_is(name, length, "publishedReducedEnvelope")) {
        static constexpr char expected[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "reducedTree") ||
        name_is(name, length, "publishedReducedTree")) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "reducedTreeDynamicValue") ||
        name_is(name, length, "publishedReducedTreeDynamicValue") ||
        name_is(name, length, "packagedReducedTreeDynamicValue")) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "mappedTreeDynamicChild") ||
        name_is(name, length, "publishedMappedTreeDynamicChild") ||
        name_is(name, length, "packagedMappedTreeDynamicChild")) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "mappedTreeMixedChild") ||
        name_is(name, length, "publishedMappedTreeMixedChild") ||
        name_is(name, length, "packagedMappedTreeMixedChild")) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "packagedReducedObject") ||
        name_is(name, length, "packagedReducedPayload")) {
        static constexpr char expected[] = "{\"value\":7}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "packagedReducedEnvelope") ||
        name_is(name, length, "packagedImportedEnvelope") ||
        name_is(name, length, "packagedImportedAlias")) {
        static constexpr char expected[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "packagedReducedTree") ||
        name_is(name, length, "packagedImportedTree")) {
        static constexpr char expected[] = "{\"value\":7,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "packagedImportedObjectEnvelope")) {
        static constexpr char expected[] = "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "publishedAggregateObject") ||
        name_is(name, length, "packagedAggregateObject") ||
        name_is(name, length, "publishedAggregatePayload") ||
        name_is(name, length, "packagedAggregatePayload")) {
        static constexpr char expected[] = "[{\"value\":7},{\"value\":7},{\"value\":7}]";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "publishedAggregateEnvelope") ||
        name_is(name, length, "packagedAggregateEnvelope")) {
        static constexpr char expected[] = "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "publishedAggregateTree") ||
        name_is(name, length, "packagedAggregateTree")) {
        static constexpr char expected[] = "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "publishedImportedObjectEnvelopeAggregate") ||
        name_is(name, length, "packagedImportedObjectEnvelopeAggregate") ||
        name_is(name, length, "mappedImportedObjectEnvelopeAggregate")) {
        static constexpr char expected[] = "[{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}]";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_is(name, length, "publishedImportedAliasAggregate") ||
        name_is(name, length, "packagedImportedAliasAggregate") ||
        name_is(name, length, "mappedImportedAliasAggregate")) {
        static constexpr char expected[] = "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr ||
        (accepts_structured_sink(name, length, value) == false && !accepts_value(value)) ||
        (!name_is(name, length, "dynamicValue") && !name_is(name, length, "firstValue") &&
         !name_is(name, length, "mappedFloat") && !name_is(name, length, "mappedBool") &&
         !name_is(name, length, "mappedString") && !name_is(name, length, "mappedNull") &&
         !name_is(name, length, "mappedObject") && !name_is(name, length, "mappedPayload") &&
         !name_is(name, length, "mappedEnvelope") && !name_is(name, length, "mappedTree") &&
         !name_is(name, length, "mappedImportedObjectEnvelopeAggregate") &&
         !name_is(name, length, "mappedImportedAliasAggregate") &&
         !name_is(name, length, "objectValue") && !name_is(name, length, "payloadValue") &&
         !name_is(name, length, "envelopeValue") && !name_is(name, length, "treeValue") &&
         !name_is(name, length, "reducedPayloadValue") &&
         !name_is(name, length, "reducedEnvelopeId") &&
         !name_is(name, length, "reducedEnvelopeDynamicId") &&
         !name_is(name, length, "reducedTreeDynamicValue") &&
         !name_is(name, length, "mappedEnvelopeDynamicId") &&
         !name_is(name, length, "mappedTreeDynamicChild") &&
         !name_is(name, length, "mappedEnvelopeMixedId") &&
         !name_is(name, length, "mappedTreeMixedChild") &&
         !name_is(name, length, "reducedObject") && !name_is(name, length, "reducedPayload") &&
         !name_is(name, length, "reducedEnvelope") && !name_is(name, length, "reducedTree"))) {
        return false;
    }
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool known = name_is(name, length, "firstValue") ||
        name_is(name, length, "publishedObjectValue") ||
        name_is(name, length, "publishedPayloadValue") ||
        name_is(name, length, "publishedEnvelope") ||
        name_is(name, length, "publishedTree") ||
        name_is(name, length, "publishedEnvelopeValue") ||
        name_is(name, length, "publishedTreeValue") ||
        name_is(name, length, "publishedReducedObject") ||
        name_is(name, length, "publishedReducedPayload") ||
        name_is(name, length, "publishedReducedEnvelope") ||
        name_is(name, length, "publishedReducedTree") ||
        name_is(name, length, "publishedReducedPayloadValue") ||
        name_is(name, length, "publishedReducedEnvelopeId") ||
        name_is(name, length, "publishedReducedEnvelopeDynamicId") ||
        name_is(name, length, "publishedReducedTreeDynamicValue") ||
        name_is(name, length, "publishedMappedEnvelopeDynamicId") ||
        name_is(name, length, "publishedMappedTreeDynamicChild") ||
        name_is(name, length, "publishedMappedEnvelopeMixedId") ||
        name_is(name, length, "publishedMappedTreeMixedChild");
    const bool aggregate_known = name_is(name, length, "publishedAggregateObject") ||
        name_is(name, length, "publishedAggregatePayload") ||
        name_is(name, length, "publishedAggregateEnvelope") ||
        name_is(name, length, "publishedAggregateTree") ||
        name_is(name, length, "publishedImportedObjectEnvelopeAggregate") ||
        name_is(name, length, "publishedImportedAliasAggregate");
    if (host == nullptr || (!known && !aggregate_known) ||
        (!accepts_structured_sink(name, length, value) && !accepts_value(value))) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    const bool known = name_is(name, length, "packaged") ||
        name_is(name, length, "packagedObjectValue") ||
        name_is(name, length, "packagedPayloadValue") ||
        name_is(name, length, "packagedEnvelope") ||
        name_is(name, length, "packagedTree") ||
        name_is(name, length, "packagedEnvelopeValue") ||
        name_is(name, length, "packagedTreeValue") ||
        name_is(name, length, "packagedReducedObject") ||
        name_is(name, length, "packagedReducedPayload") ||
        name_is(name, length, "packagedReducedEnvelope") ||
        name_is(name, length, "packagedReducedTree") ||
        name_is(name, length, "packagedImportedEnvelope") ||
        name_is(name, length, "packagedImportedTree") ||
        name_is(name, length, "packagedImportedObjectEnvelope") ||
        name_is(name, length, "packagedImportedAlias") ||
        name_is(name, length, "packagedAggregateObject") ||
        name_is(name, length, "packagedAggregatePayload") ||
        name_is(name, length, "packagedAggregateEnvelope") ||
        name_is(name, length, "packagedAggregateTree") ||
        name_is(name, length, "packagedImportedObjectEnvelopeAggregate") ||
        name_is(name, length, "packagedImportedAliasAggregate") ||
        name_is(name, length, "packagedReducedPayloadValue") ||
        name_is(name, length, "packagedReducedEnvelopeId") ||
        name_is(name, length, "packagedReducedEnvelopeDynamicId") ||
        name_is(name, length, "packagedReducedTreeDynamicValue") ||
        name_is(name, length, "packagedMappedEnvelopeDynamicId") ||
        name_is(name, length, "packagedMappedTreeDynamicChild") ||
        name_is(name, length, "packagedMappedEnvelopeMixedId") ||
        name_is(name, length, "packagedMappedTreeMixedChild");
    if (host == nullptr || !known ||
        (!accepts_structured_sink(name, length, value) && !accepts_value(value))) {
        return false;
    }
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION);
    size_t map_count = 0;
    size_t sink_count = 0;
    bool scalar_output_fixture = false;
    bool object_output_fixture = false;
    bool schema_output_fixture = false;
    bool local_object_map_reduce_fixture = false;
    bool local_scalar_map_reduce_fixture = false;
    for (size_t index = 0; index < program->operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) {
            ++map_count;
        } else if (name_is(operation.binding, operation.binding_length, "mappedFloat") ||
                   name_is(operation.binding, operation.binding_length, "mappedBool") ||
                   name_is(operation.binding, operation.binding_length, "mappedString") ||
                   name_is(operation.binding, operation.binding_length, "mappedNull")) {
            scalar_output_fixture = true;
        } else if (name_is(operation.binding, operation.binding_length, "mappedObject") ||
                   name_is(operation.binding, operation.binding_length, "mappedPayload")) {
            object_output_fixture = true;
        } else if (name_is(operation.binding, operation.binding_length, "mappedEnvelope") ||
                   name_is(operation.binding, operation.binding_length, "mappedTree")) {
            schema_output_fixture = true;
        } else if (name_is(operation.binding, operation.binding_length, "normalizeObject") ||
                   name_is(operation.binding, operation.binding_length, "mergeObjects")) {
            local_object_map_reduce_fixture = true;
        } else if (name_is(operation.binding, operation.binding_length, "mapFloat") ||
                   name_is(operation.binding, operation.binding_length, "reduceFloat") ||
                   name_is(operation.binding, operation.binding_length, "mapBool") ||
                   name_is(operation.binding, operation.binding_length, "reduceBool") ||
                   name_is(operation.binding, operation.binding_length, "mapString") ||
                   name_is(operation.binding, operation.binding_length, "reduceString") ||
                   name_is(operation.binding, operation.binding_length, "mapNull") ||
                   name_is(operation.binding, operation.binding_length, "reduceNull")) {
            local_scalar_map_reduce_fixture = true;
        } else if (operation.kind == VJ_WORKFLOW_OPERATION_OUTPUT ||
                   operation.kind == VJ_WORKFLOW_OPERATION_PUBLISH ||
                   operation.kind == VJ_WORKFLOW_OPERATION_ARTIFACT) {
            assert(operation.argument_count == 1 && operation.arguments != nullptr &&
                   (operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                    operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT ||
                    operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT));
            ++sink_count;
        }
    }
    assert((map_count == 1 && sink_count == 3) || (map_count == 1 && sink_count == 0) ||
           (map_count == 4 && sink_count == 12) ||
           (map_count == 4 && sink_count == 0) ||
           (map_count == 4 && sink_count == 8) ||
           (map_count == 4 && sink_count == 4) ||
           (map_count == 2 && sink_count == 4) ||
           (map_count == 2 && sink_count == 6) ||
           (map_count == 2 && sink_count == 0) ||
           (map_count == 8 && sink_count == 8) ||
           (map_count == 8 && sink_count == 0));

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, enumerate_records, resolve_item, resolve_input,
        emit_output, emit_publish, emit_artifact, execute_activity};
    VjWorkflowNativeInstance* instance = vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID);
    if (map_count == 1 && sink_count == 3) {
        assert(host.input_count == 2 && host.activity_count == 3 && host.output_count == 1 &&
               host.publish_count == 1 && host.artifact_count == 1);
    } else if (map_count == 4 && sink_count == 0) {
        if (local_scalar_map_reduce_fixture) {
            assert(host.input_count == 0 && host.activity_count == 0 && host.output_count == 0 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        } else if (scalar_output_fixture) {
            assert(host.input_count == 0 && host.activity_count == 12 && host.output_count == 4 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        } else {
            assert(host.input_count == 0 && host.activity_count == 20 && host.output_count == 0 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        }
    } else if (map_count == 4 && sink_count == 8) {
        assert((host.input_count == 0 && host.activity_count == 12 && host.output_count == 4 &&
                host.publish_count == 4 && host.artifact_count == 0) ||
               (host.input_count == 0 && host.activity_count == 12 && host.output_count == 0 &&
                host.publish_count == 4 && host.artifact_count == 4));
    } else if (map_count == 4 && sink_count == 4) {
        if (scalar_output_fixture) {
            assert(host.input_count == 0 && host.activity_count == 12 && host.output_count == 4 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        } else {
            assert(host.input_count == 0 && host.activity_count == 12 && host.output_count == 0 &&
                   host.publish_count == 2 && host.artifact_count == 2);
        }
    } else if (map_count == 2 && sink_count == 4) {
        if (schema_output_fixture) {
            assert(host.input_count == 0 && host.activity_count == 6 && host.output_count == 2 &&
                   host.publish_count == 2 && host.artifact_count == 2);
        } else {
            assert(host.input_count == 0 && host.activity_count == 6 && host.output_count == 0 &&
                   host.publish_count == 2 && host.artifact_count == 2);
        }
    } else if (map_count == 2 && sink_count == 6) {
        assert((host.input_count == 0 || host.input_count == 6 || host.input_count == 12) &&
               host.activity_count == 6 &&
               host.output_count == 2 &&
               host.publish_count == 2 && host.artifact_count == 2);
    } else if (map_count == 1 && sink_count == 0) {
        assert(local_object_map_reduce_fixture && host.input_count == 0 &&
               host.activity_count == 0 && host.output_count == 0 && host.publish_count == 0 &&
               host.artifact_count == 0);
    } else if (map_count == 2 && sink_count == 0) {
        if (local_object_map_reduce_fixture) {
            assert(host.input_count == 0 && host.activity_count == 0 && host.output_count == 0 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        } else if (object_output_fixture || schema_output_fixture) {
            assert(host.input_count == 0 && host.activity_count == 6 && host.output_count == 2 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        } else {
            assert(host.input_count == 12 && host.activity_count == 14 && host.output_count == 0 &&
                   host.publish_count == 0 && host.artifact_count == 0);
        }
    } else if (map_count == 4) {
        assert(host.input_count == 0 && host.activity_count == 12 && host.output_count == 4 &&
               host.publish_count == 4 && host.artifact_count == 4);
    } else if (map_count == 8 && sink_count == 8) {
        assert(host.input_count == 0 && host.activity_count == 24 && host.output_count == 0 &&
               host.publish_count == 0 && host.artifact_count == 8);
    } else {
        assert(host.input_count == 0 && host.activity_count == 32 && host.output_count == 0 &&
               host.publish_count == 0 && host.artifact_count == 0);
    }
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
