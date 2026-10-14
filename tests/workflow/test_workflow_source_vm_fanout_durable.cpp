#include "../parser/llstar_test_helpers.h"
#include "vj/arena.hpp"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_state_store.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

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
    bool mixed_projection = false;
    uint64_t item_count = 3;
    uint64_t resolved_count = 0;
    uint64_t activity_count = 0;
    uint64_t output_count = 0;
    uint64_t publish_count = 0;
    uint64_t artifact_count = 0;
    std::vector<VjWorkflowOperationId> waits;
    std::vector<int64_t> processed;
};

struct BlockingExternalHost {
    uint64_t item_count = 3;
    std::vector<VjWorkflowOperationId> waits;
    std::mutex mutex;
    std::condition_variable condition;
    bool started = false;
    bool release = false;
};

bool projection_name_is(const char* name, size_t name_length, const char* expected);

bool accepts_projection_value(const VjWorkflowArgumentSpec* value) {
    return value != nullptr &&
           ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
            (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
             value->string_length == 1 && value->string_value[0] == '7'));
}

bool accepts_mixed_projection_value(const char* name, size_t name_length,
                                    const VjWorkflowArgumentSpec* value) {
    if (projection_name_is(name, name_length, "mixedEnvelopeValue") ||
        projection_name_is(name, name_length, "publishedMixedEnvelopeValue") ||
        projection_name_is(name, name_length, "packagedMixedEnvelopeValue")) {
        return value != nullptr &&
               ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
                (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                 value->string_length == 1 && value->string_value[0] == '7'));
    }
    if (projection_name_is(name, name_length, "mixedTreeValue") ||
        projection_name_is(name, name_length, "publishedMixedTreeValue") ||
        projection_name_is(name, name_length, "packagedMixedTreeValue")) {
        static constexpr char expected[] = "{\"value\":8,\"children\":[]}";
        return value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_value != nullptr && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    return false;
}

bool projection_name_is(const char* name, size_t name_length, const char* expected) {
    return name != nullptr && expected != nullptr && name_length == std::strlen(expected) &&
           std::memcmp(name, expected, name_length) == 0;
}

bool accepts_structured_sink_value(const char* name, size_t name_length,
                                   const VjWorkflowArgumentSpec* value) {
    const char* expected = nullptr;
    if (projection_name_is(name, name_length, "reducedObject") ||
        projection_name_is(name, name_length, "publishedReducedObject") ||
        projection_name_is(name, name_length, "reducedPayload") ||
        projection_name_is(name, name_length, "publishedReducedPayload")) {
        expected = "{\"value\":7}";
    } else if (projection_name_is(name, name_length, "reducedEnvelope") ||
               projection_name_is(name, name_length, "publishedReducedEnvelope")) {
        expected = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
    } else if (projection_name_is(name, name_length, "reducedTree") ||
               projection_name_is(name, name_length, "publishedReducedTree")) {
        expected = "{\"value\":7,\"children\":[]}";
    } else if (projection_name_is(name, name_length, "packagedReducedObject") ||
               projection_name_is(name, name_length, "packagedReducedPayload")) {
        expected = "{\"value\":7}";
    } else if (projection_name_is(name, name_length, "packagedReducedEnvelope") ||
               projection_name_is(name, name_length, "packagedImportedEnvelope") ||
               projection_name_is(name, name_length, "packagedImportedAlias")) {
        expected = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
    } else if (projection_name_is(name, name_length, "packagedReducedTree") ||
               projection_name_is(name, name_length, "packagedImportedTree")) {
        expected = "{\"value\":7,\"children\":[]}";
    } else if (projection_name_is(name, name_length, "packagedImportedObjectEnvelope")) {
        expected = "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
    } else if (projection_name_is(name, name_length, "publishedAggregateObject") ||
               projection_name_is(name, name_length, "packagedAggregateObject") ||
               projection_name_is(name, name_length, "publishedAggregatePayload") ||
               projection_name_is(name, name_length, "packagedAggregatePayload")) {
        expected = "[{\"value\":7},{\"value\":7},{\"value\":7}]";
    } else if (projection_name_is(name, name_length, "publishedAggregateEnvelope") ||
               projection_name_is(name, name_length, "packagedAggregateEnvelope")) {
        expected = "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]";
    } else if (projection_name_is(name, name_length, "publishedAggregateTree") ||
               projection_name_is(name, name_length, "packagedAggregateTree")) {
        expected = "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]";
    } else if (projection_name_is(name, name_length, "publishedImportedObjectEnvelopeAggregate") ||
               projection_name_is(name, name_length, "packagedImportedObjectEnvelopeAggregate") ||
               projection_name_is(name, name_length, "mappedImportedObjectEnvelopeAggregate")) {
        expected = "[{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}]";
    } else if (projection_name_is(name, name_length, "publishedImportedAliasAggregate") ||
               projection_name_is(name, name_length, "packagedImportedAliasAggregate") ||
               projection_name_is(name, name_length, "mappedImportedAliasAggregate")) {
        expected = "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]";
    }
    return expected != nullptr && value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           value->string_value != nullptr && value->string_length == std::strlen(expected) &&
           std::memcmp(value->string_value, expected, value->string_length) == 0;
}

bool enumerate(void* raw_context, const VjWorkflowOperationSpec* operation,
               uint64_t* item_count) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || item_count == nullptr ||
        (operation->kind != VJ_WORKFLOW_OPERATION_FOR_EACH &&
         operation->kind != VJ_WORKFLOW_OPERATION_MAP) ||
        operation->binding_length != std::strlen("records") ||
        std::memcmp(operation->binding, "records", operation->binding_length) != 0) {
        return false;
    }
    *item_count = host->item_count;
    return true;
}

bool resolve_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                  uint64_t iteration_index, VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_TASK || iteration_index >= host->item_count) {
        return false;
    }
    *out_item = VjWorkflowArgumentSpec{};
    out_item->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
    out_item->integer_value = static_cast<int64_t>(iteration_index + 41);
    ++host->resolved_count;
    return true;
}

bool register_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                   const VjWorkflowExecutionContext*) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<Host*>(raw_context);
    const bool is_aggregate_consumer = operation != nullptr &&
        (projection_name_is(operation->binding, operation->binding_length, "consumeFloatValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeBoolValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeStringValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeNullValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeObjectValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumePayloadValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeEnvelopeValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeTreeValues") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeEnvelopeDirect") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeTreeDirect") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeDirect") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeObjectEnvelopeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeAliasDirect") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeAliasWith"));
    const bool is_typed_reduce_consumer = operation != nullptr &&
        (projection_name_is(operation->binding, operation->binding_length, "consumeFloat") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeFloatWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeBool") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeBoolWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeString") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeStringWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeNull") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeNullWith"));
    const bool is_structured_reduce_consumer = operation != nullptr &&
        (projection_name_is(operation->binding, operation->binding_length, "consumeObject") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeObjectWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumePayload") ||
         projection_name_is(operation->binding, operation->binding_length, "consumePayloadWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeEnvelope") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeEnvelopeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeTree") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeTreeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedEnvelope") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedEnvelopeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedTree") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedTreeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedObjectEnvelope") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedObjectEnvelopeWith") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedAlias") ||
         projection_name_is(operation->binding, operation->binding_length, "consumeImportedAliasWith"));
    if (host == nullptr || activity == nullptr || operation == nullptr ||
        arguments == nullptr || argument_count != 1) return false;
    const char* result_type = activity->canonical_result_type_name != nullptr
        ? activity->canonical_result_type_name : activity->result_type_name;
    const size_t result_type_length = activity->canonical_result_type_name != nullptr
        ? activity->canonical_result_type_name_length : activity->result_type_name_length;
    if (result != nullptr && result_type != nullptr &&
        result_type_length == std::strlen("ImportedEnvelope<Order>") &&
        std::memcmp(result_type, "ImportedEnvelope<Order>", result_type_length) == 0) {
        static const char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        *result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, json, sizeof(json) - 1};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr && result_type != nullptr &&
        result_type_length == std::strlen("ImportedTree<int>") &&
        std::memcmp(result_type, "ImportedTree<int>", result_type_length) == 0) {
        static const char json[] = "{\"value\":7,\"children\":[]}";
        static const char mixed_json[] =
            "{\"value\":7,\"children\":[{\"value\":8,\"children\":[]}] }";
        const char* selected = host->mixed_projection ? mixed_json : json;
        const size_t selected_length = host->mixed_projection ? sizeof(mixed_json) - 1 :
                                                                  sizeof(json) - 1;
        *result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, selected, selected_length};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr && result_type != nullptr &&
        result_type_length == std::strlen("ImportedObjectEnvelope<Order>") &&
        std::memcmp(result_type, "ImportedObjectEnvelope<Order>", result_type_length) == 0) {
        static const char json[] =
            "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}";
        *result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, json, sizeof(json) - 1};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr &&
        operation->binding_length == std::strlen("mapValue") &&
        std::memcmp(operation->binding, "mapValue", operation->binding_length) == 0 &&
        arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
        *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 7};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
        ((operation->binding_length == std::strlen("mapObject") &&
          std::memcmp(operation->binding, "mapObject", operation->binding_length) == 0) ||
         (operation->binding_length == std::strlen("mapPayload") &&
          std::memcmp(operation->binding, "mapPayload", operation->binding_length) == 0))) {
        static const char object_json[] = "{\"value\":7}";
        *result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, object_json, sizeof(object_json) - 1};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
        ((operation->binding_length == std::strlen("mapEnvelope") &&
          std::memcmp(operation->binding, "mapEnvelope", operation->binding_length) == 0) ||
         (operation->binding_length == std::strlen("mapTree") &&
          std::memcmp(operation->binding, "mapTree", operation->binding_length) == 0))) {
        static const char json[] = "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}";
        static const char tree[] = "{\"value\":7,\"children\":[]}";
        const bool envelope = operation->binding_length == std::strlen("mapEnvelope");
        *result = VjWorkflowArgumentSpec{
            VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false,
            envelope ? json : tree, envelope ? sizeof(json) - 1 : sizeof(tree) - 1};
        ++host->activity_count;
        return true;
    }
    if (result != nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER) {
        if (operation->binding_length == std::strlen("mapFloat") &&
            std::memcmp(operation->binding, "mapFloat", operation->binding_length) == 0) {
            *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_FLOAT, 0, 1.5};
        } else if (operation->binding_length == std::strlen("mapBool") &&
                   std::memcmp(operation->binding, "mapBool", operation->binding_length) == 0) {
            *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0, 0.0, true};
        } else if (operation->binding_length == std::strlen("mapString") &&
                   std::memcmp(operation->binding, "mapString", operation->binding_length) == 0) {
            static const char mapped[] = "mapped";
            *result = VjWorkflowArgumentSpec{
                VJ_WORKFLOW_ARGUMENT_STRING, 0, 0.0, false, mapped, sizeof(mapped) - 1};
        } else if (operation->binding_length == std::strlen("mapNull") &&
                   std::memcmp(operation->binding, "mapNull", operation->binding_length) == 0) {
            *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_NULL};
        } else {
            return false;
        }
        ++host->activity_count;
        return true;
    }
    const auto consume_aggregate = [&](const char* binding, const char* expected) {
        return operation->binding_length == std::strlen(binding) &&
               std::memcmp(operation->binding, binding, operation->binding_length) == 0 &&
               result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    const auto consume_typed_reduce = [&](const char* binding, VjWorkflowArgumentKind kind,
                                          double float_value, bool bool_value,
                                          const char* string_value) {
        if (operation->binding_length != std::strlen(binding) ||
            std::memcmp(operation->binding, binding, operation->binding_length) != 0 ||
            result != nullptr || arguments[0].kind != kind) return false;
        if (kind == VJ_WORKFLOW_ARGUMENT_FLOAT) return arguments[0].float_value == float_value;
        if (kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN) return arguments[0].boolean_value == bool_value;
        if (kind == VJ_WORKFLOW_ARGUMENT_STRING) {
            return string_value != nullptr && arguments[0].string_value != nullptr &&
                   arguments[0].string_length == std::strlen(string_value) &&
                   std::memcmp(arguments[0].string_value, string_value, arguments[0].string_length) == 0;
        }
        return kind == VJ_WORKFLOW_ARGUMENT_NULL;
    };
    const auto consume_structured_reduce = [&](const char* binding, const char* expected) {
        return operation->binding_length == std::strlen(binding) &&
               std::memcmp(operation->binding, binding, operation->binding_length) == 0 &&
               result == nullptr && arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               arguments[0].string_value != nullptr &&
               arguments[0].string_length == std::strlen(expected) &&
               std::memcmp(arguments[0].string_value, expected, arguments[0].string_length) == 0;
    };
    if (consume_aggregate("consumeFloatValues", "[1.5,1.5,1.5]") ||
        consume_aggregate("consumeBoolValues", "[true,true,true]") ||
        consume_aggregate("consumeStringValues", "[\"mapped\",\"mapped\",\"mapped\"]") ||
        consume_aggregate("consumeNullValues", "[null,null,null]") ||
        consume_aggregate("consumeObjectValues", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
        consume_aggregate("consumePayloadValues", "[{\"value\":7},{\"value\":7},{\"value\":7}]") ||
        consume_aggregate("consumeEnvelopeValues", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
        consume_aggregate("consumeTreeValues", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]") ||
        consume_aggregate("consumeEnvelopeDirect", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
        consume_aggregate("consumeEnvelopeWith", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
        consume_aggregate("consumeTreeDirect", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]") ||
        consume_aggregate("consumeTreeWith", "[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]}]") ||
        consume_aggregate("consumeObjectEnvelopeDirect", "[{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}]") ||
        consume_aggregate("consumeObjectEnvelopeWith", "[{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}},{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}]") ||
        consume_aggregate("consumeAliasDirect", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ||
        consume_aggregate("consumeAliasWith", "[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]") ) {
        ++host->activity_count;
        return true;
    }
    if (consume_typed_reduce("consumeFloat", VJ_WORKFLOW_ARGUMENT_FLOAT, 1.5, false, nullptr) ||
        consume_typed_reduce("consumeFloatWith", VJ_WORKFLOW_ARGUMENT_FLOAT, 1.5, false, nullptr) ||
        consume_typed_reduce("consumeBool", VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0.0, true, nullptr) ||
        consume_typed_reduce("consumeBoolWith", VJ_WORKFLOW_ARGUMENT_BOOLEAN, 0.0, true, nullptr) ||
        consume_typed_reduce("consumeString", VJ_WORKFLOW_ARGUMENT_STRING, 0.0, false, "mapped") ||
        consume_typed_reduce("consumeStringWith", VJ_WORKFLOW_ARGUMENT_STRING, 0.0, false, "mapped") ||
        consume_typed_reduce("consumeNull", VJ_WORKFLOW_ARGUMENT_NULL, 0.0, false, nullptr) ||
        consume_typed_reduce("consumeNullWith", VJ_WORKFLOW_ARGUMENT_NULL, 0.0, false, nullptr)) {
        ++host->activity_count;
        return true;
    }
    if (consume_structured_reduce("consumeObject", "{\"value\":7}") ||
        consume_structured_reduce("consumeObjectWith", "{\"value\":7}") ||
        consume_structured_reduce("consumePayload", "{\"value\":7}") ||
        consume_structured_reduce("consumePayloadWith", "{\"value\":7}") ||
        consume_structured_reduce("consumeEnvelope", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
        consume_structured_reduce("consumeEnvelopeWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
        consume_structured_reduce("consumeTree", "{\"value\":7,\"children\":[]}") ||
        consume_structured_reduce("consumeTreeWith", "{\"value\":7,\"children\":[]}") ||
        consume_structured_reduce("consumeImportedEnvelope", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
        consume_structured_reduce("consumeImportedEnvelopeWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
        consume_structured_reduce("consumeImportedTree", "{\"value\":7,\"children\":[]}") ||
        consume_structured_reduce("consumeImportedTreeWith", "{\"value\":7,\"children\":[]}") ||
        consume_structured_reduce("consumeImportedObjectEnvelope", "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}") ||
        consume_structured_reduce("consumeImportedObjectEnvelopeWith", "{\"value\":{\"id\":7},\"payload\":{\"ready\":true}}") ||
        consume_structured_reduce("consumeImportedAlias", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}") ||
        consume_structured_reduce("consumeImportedAliasWith", "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}")) {
        ++host->activity_count;
        return true;
    }
    if (operation->binding_length == std::strlen("consume") &&
        std::memcmp(operation->binding, "consume", operation->binding_length) == 0) {
        static const char expected[] = "[7,7,7]";
        const bool aggregate = arguments[0].kind == VJ_WORKFLOW_ARGUMENT_JSON &&
            arguments[0].string_value != nullptr &&
            arguments[0].string_length == sizeof(expected) - 1 &&
            std::memcmp(arguments[0].string_value, expected, sizeof(expected) - 1) == 0;
        const bool scalar = arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
            arguments[0].integer_value == 7;
        if (result != nullptr || (!aggregate && !scalar)) return false;
        if (scalar) host->processed.push_back(arguments[0].integer_value);
        ++host->activity_count;
        return true;
    }
    if (result != nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    host->processed.push_back(arguments[0].integer_value);
    ++host->activity_count;
    return true;
}

VjWorkflowHostCallbacks callbacks_for(Host* host) {
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = host;
    callbacks.enumerate_for_each = enumerate;
    callbacks.resolve_for_each_item = resolve_item;
    callbacks.register_wait = register_wait;
    callbacks.execute_activity = execute_activity;
    return callbacks;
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
    const bool imported_envelope =
        value_is_json("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]");
    const bool imported_tree =
        value_is_json("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},"
                      "{\"value\":7,\"children\":[]}]" );
    if (host == nullptr ||
        (!name_is("packaged") && !name_is("packagedEnvelope") && !name_is("packagedTree") &&
         !name_is("packagedReducedObject") && !name_is("packagedReducedPayload") &&
         !name_is("packagedReducedEnvelope") && !name_is("packagedReducedTree") &&
         !name_is("packagedImportedEnvelope") && !name_is("packagedImportedTree") &&
         !name_is("packagedImportedObjectEnvelope") && !name_is("packagedImportedAlias") &&
         !name_is("packagedAggregateObject") && !name_is("packagedAggregatePayload") &&
         !name_is("packagedAggregateEnvelope") && !name_is("packagedAggregateTree") &&
         !name_is("packagedImportedObjectEnvelopeAggregate") &&
         !name_is("packagedImportedAliasAggregate") &&
         !name_is("packagedReducedPayloadValue") &&
         !name_is("packagedReducedEnvelopeId")) ||
        !((value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 7) || value_is_json("[7,7,7]") ||
         (name_is("packagedEnvelope") && imported_envelope) ||
          (name_is("packagedTree") && imported_tree) ||
          ((name_is("packagedReducedPayloadValue") || name_is("packagedReducedEnvelopeId")) &&
           accepts_projection_value(value)) ||
          accepts_structured_sink_value(name, name_length, value))) {
        return false;
    }
    ++host->artifact_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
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
    const bool valid_value =
        (value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
         value->integer_value == 7) ||
        value_is_json("[7,7,7]") ||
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
                        "{\"value\":7,\"children\":[]}]")) ||
        ((name_is("reducedPayloadValue") || name_is("reducedEnvelopeId")) &&
         accepts_projection_value(value)) ||
        accepts_structured_sink_value(name, name_length, value);
    if (host == nullptr ||
        (!name_is("result") && !name_is("mapped") && !name_is("mappedFloat") &&
         !name_is("mappedBool") && !name_is("mappedString") && !name_is("mappedNull") &&
         !name_is("mappedObject") && !name_is("mappedPayload") &&
         !name_is("mappedEnvelope") && !name_is("mappedTree") &&
         !name_is("mappedImportedObjectEnvelopeAggregate") &&
         !name_is("mappedImportedAliasAggregate") &&
         !name_is("reducedPayloadValue") && !name_is("reducedEnvelopeId") &&
         !name_is("reducedObject") && !name_is("reducedPayload") &&
         !name_is("reducedEnvelope") && !name_is("reducedTree")) ||
        !valid_value) {
        return false;
    }
    ++host->output_count;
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
    const bool imported_envelope =
        value_is_json("[{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]},"
                      "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}]");
    const bool imported_tree =
        value_is_json("[{\"value\":7,\"children\":[]},{\"value\":7,\"children\":[]},"
                      "{\"value\":7,\"children\":[]}]" );
    if (host == nullptr ||
        (!name_is("published") && !name_is("publishedEnvelope") && !name_is("publishedTree") &&
         !name_is("publishedReducedObject") && !name_is("publishedReducedPayload") &&
         !name_is("publishedReducedEnvelope") && !name_is("publishedReducedTree") &&
         !name_is("publishedAggregateObject") && !name_is("publishedAggregatePayload") &&
         !name_is("publishedAggregateEnvelope") && !name_is("publishedAggregateTree") &&
         !name_is("publishedImportedObjectEnvelopeAggregate") &&
         !name_is("publishedImportedAliasAggregate") &&
         !name_is("publishedReducedPayloadValue") &&
         !name_is("publishedReducedEnvelopeId")) ||
        !((value != nullptr && value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
           value->integer_value == 7) || value_is_json("[7,7,7]") ||
          (name_is("publishedEnvelope") && imported_envelope) ||
          (name_is("publishedTree") && imported_tree) ||
          ((name_is("publishedReducedPayloadValue") || name_is("publishedReducedEnvelopeId")) &&
           accepts_projection_value(value)) ||
          accepts_structured_sink_value(name, name_length, value))) {
        return false;
    }
    ++host->publish_count;
    return true;
}

bool enumerate_blocking_external(void* raw_context, const VjWorkflowOperationSpec* operation,
                                 uint64_t* item_count) {
    auto* host = static_cast<BlockingExternalHost*>(raw_context);
    return host != nullptr && operation != nullptr && item_count != nullptr &&
           operation->kind == VJ_WORKFLOW_OPERATION_MAP &&
           operation->binding_length == std::strlen("records") &&
           std::memcmp(operation->binding, "records", operation->binding_length) == 0 &&
           ((*item_count = host->item_count), true);
}

bool resolve_blocking_external_item(void* raw_context, const VjWorkflowOperationSpec* operation,
                                    uint64_t iteration_index,
                                    VjWorkflowArgumentSpec* out_item) {
    auto* host = static_cast<BlockingExternalHost*>(raw_context);
    if (host == nullptr || operation == nullptr || out_item == nullptr ||
        operation->kind != VJ_WORKFLOW_OPERATION_TASK || iteration_index >= host->item_count) {
        return false;
    }
    *out_item = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER,
                                       static_cast<int64_t>(iteration_index + 41)};
    return true;
}

bool register_blocking_external_wait(void* raw_context, const VjWorkflowOperationSpec* operation,
                                     const VjWorkflowExecutionContext*) {
    auto* host = static_cast<BlockingExternalHost*>(raw_context);
    if (host == nullptr || operation == nullptr) return false;
    host->waits.push_back(operation->id);
    return true;
}

bool execute_blocking_external_activity(void* raw_context,
                                        const VjWorkflowOperationSpec* operation,
                                        const VjWorkflowActivitySpec*,
                                        const VjWorkflowArgumentSpec* arguments,
                                        size_t argument_count,
                                        VjWorkflowArgumentSpec* result) {
    auto* host = static_cast<BlockingExternalHost*>(raw_context);
    if (host == nullptr || operation == nullptr || arguments == nullptr || argument_count != 1 ||
        result == nullptr || arguments[0].kind != VJ_WORKFLOW_ARGUMENT_INTEGER) return false;
    if (arguments[0].integer_value == 41) {
        std::unique_lock<std::mutex> lock(host->mutex);
        host->started = true;
        host->condition.notify_all();
        host->condition.wait(lock, [host]() { return host->release; });
    }
    *result = VjWorkflowArgumentSpec{VJ_WORKFLOW_ARGUMENT_INTEGER, 7};
    return operation->kind == VJ_WORKFLOW_OPERATION_TASK;
}

void test_map_reduce_snapshot() {
    const char* source =
        "activity mapValue(value: any) -> int effect local { return 7; }\n"
        "activity reduceValue(left: int, right: int) -> int effect local { return left + right; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceSnapshot.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-reduce-snapshot");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationId map_operation = VJ_WORKFLOW_INVALID_ID;
    VjWorkflowOperationId reduce_operation = VJ_WORKFLOW_INVALID_ID;
    const VjWorkflowBlockId root_block = vj_workflow_ir_root_block(workflow);
    const size_t root_operation_count = vj_workflow_ir_block_operation_count(workflow, root_block);
    for (size_t index = 0; index < root_operation_count; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, root_block, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) map_operation = operation_id;
        if (operation.kind == VJ_WORKFLOW_OPERATION_REDUCE) reduce_operation = operation_id;
    }
    assert(map_operation != VJ_WORKFLOW_INVALID_ID &&
           reduce_operation != VJ_WORKFLOW_INVALID_ID);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);

    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(instance, &pending));
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_map_reduce(instance);
    assert(snapshot != nullptr);
    const size_t snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(snapshot_size > 0);
    std::vector<uint8_t> bytes(snapshot_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    const char* map_store_path = "/tmp/vj-workflow-source-vm-map-reduce.sqlite";
    std::remove(map_store_path);
    VjWorkflowStateStore* map_store = vj_workflow_state_store_open(map_store_path);
    assert(map_store != nullptr);
    assert(vj_workflow_state_store_save_map_reduce_snapshot(
        map_store, "source-vm-map-reduce", 19, snapshot));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(instance);
    vj_workflow_state_store_close(map_store);

    map_store = vj_workflow_state_store_open(map_store_path);
    assert(map_store != nullptr);
    uint64_t map_generation = 0;
    snapshot = vj_workflow_state_store_load_map_reduce_snapshot(
        map_store, "source-vm-map-reduce", &map_generation);
    assert(snapshot != nullptr && map_generation == 19);
    assert(snapshot != nullptr);
    Host recovered_host;
    VjWorkflowHostCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowVmInstance* recovered = vj_workflow_vm_instance_create(
        vm, workflow, 1, &recovered_callbacks);
    assert(recovered != nullptr);
    assert(vj_workflow_vm_instance_restore_map_reduce(recovered, snapshot));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    assert(vj_workflow_vm_instance_map_result_count(recovered, map_operation) == 3);
    VjWorkflowArgumentSpec reduced{};
    assert(vj_workflow_vm_instance_reduce_result(recovered, reduce_operation, &reduced));
    assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_INTEGER && reduced.integer_value == 21);
    assert(vj_workflow_vm_instance_resume_suspension(recovered, pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_vm_instance_destroy(recovered);
    vj_workflow_state_store_close(map_store);
    std::remove(map_store_path);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_reduce_result_binding() {
    const char* source =
        "activity mapValue(value: any) -> int effect external;\n"
        "activity mergeValues(left: int, right: int) -> int effect local { return left; }\n"
        "activity consume(value: int) effect external;\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with mergeValues as total\n"
        "  consume(total);\n"
        "  output result from total;\n"
        "  publish total as published;\n"
        "  artifact packaged from total;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceResultBindings.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-reduce-result-binding");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 4);
    assert(host.processed.size() == 1 && host.processed[0] == 7);
    assert(host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_typed_reduce_result_activity_arguments() {
    const char* source =
        "activity mapFloat(value: any) -> float effect external;\n"
        "activity mapBool(value: any) -> bool effect external;\n"
        "activity mapString(value: any) -> string effect external;\n"
        "activity mapNull(value: any) -> null effect external;\n"
        "activity mergeFloat(left: float, right: float) -> float effect local { return left; }\n"
        "activity mergeBool(left: bool, right: bool) -> bool effect local { return left; }\n"
        "activity mergeString(left: string, right: string) -> string effect local { return left; }\n"
        "activity mergeNull(left: null, right: null) -> null effect local { return left; }\n"
        "activity consumeFloat(value: float) effect external;\n"
        "activity consumeFloatWith(value: float) effect external;\n"
        "activity consumeBool(value: bool) effect external;\n"
        "activity consumeBoolWith(value: bool) effect external;\n"
        "activity consumeString(value: string) effect external;\n"
        "activity consumeStringWith(value: string) effect external;\n"
        "activity consumeNull(value: null) effect external;\n"
        "activity consumeNullWith(value: null) effect external;\n"
        "func release() {\n"
        "  map item in records as floatValues:\n"
        "    mapFloat(item);\n"
        "  reduce floatValues with mergeFloat as totalFloat\n"
        "  consumeFloat(totalFloat);\n"
        "  consumeFloatWith() with (totalFloat);\n"
        "  map item in records as boolValues:\n"
        "    mapBool(item);\n"
        "  reduce boolValues with mergeBool as totalBool\n"
        "  consumeBool(totalBool);\n"
        "  consumeBoolWith() with (totalBool);\n"
        "  map item in records as stringValues:\n"
        "    mapString(item);\n"
        "  reduce stringValues with mergeString as totalString\n"
        "  consumeString(totalString);\n"
        "  consumeStringWith() with (totalString);\n"
        "  map item in records as nullValues:\n"
        "    mapNull(item);\n"
        "  reduce nullValues with mergeNull as totalNull\n"
        "  consumeNull(totalNull);\n"
        "  consumeNullWith() with (totalNull);\n"
        "}\n";
    Arena* arena = arena_create(192 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceTypedResultActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-typed-reduce-result-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 20);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_structured_reduce_result_activity_arguments() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "activity mergeObject(left: object, right: object) -> object effect local { return left; }\n"
        "activity mergePayload(left: Payload, right: Payload) -> Payload effect local { return left; }\n"
        "activity mergeEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mergeTree(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "activity consumeObject(value: object) effect external;\n"
        "activity consumeObjectWith(value: object) effect external;\n"
        "activity consumePayload(value: Payload) effect external;\n"
        "activity consumePayloadWith(value: Payload) effect external;\n"
        "activity consumeEnvelope(value: Envelope<Order>) effect external;\n"
        "activity consumeEnvelopeWith(value: Envelope<Order>) effect external;\n"
        "activity consumeTree(value: Tree<int>) effect external;\n"
        "activity consumeTreeWith(value: Tree<int>) effect external;\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  reduce objectValues with mergeObject as totalObject\n"
        "  consumeObject(totalObject);\n"
        "  consumeObjectWith() with (totalObject);\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  reduce payloadValues with mergePayload as totalPayload\n"
        "  consumePayload(totalPayload);\n"
        "  consumePayloadWith() with (totalPayload);\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  reduce envelopeValues with mergeEnvelope as totalEnvelope\n"
        "  consumeEnvelope(totalEnvelope);\n"
        "  consumeEnvelopeWith() with (totalEnvelope);\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  reduce treeValues with mergeTree as totalTree\n"
        "  consumeTree(totalTree);\n"
        "  consumeTreeWith() with (totalTree);\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceStructuredResultActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-structured-reduce-result-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 20);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_structured_reduce_result_sinks() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "activity mergeObject(left: object, right: object) -> object effect local { return left; }\n"
        "activity mergePayload(left: Payload, right: Payload) -> Payload effect local { return left; }\n"
        "activity mergeEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mergeTree(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  reduce objectValues with mergeObject as totalObject\n"
        "  output reducedObject from totalObject;\n"
        "  publish totalObject as publishedReducedObject;\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  reduce payloadValues with mergePayload as totalPayload\n"
        "  output reducedPayload from totalPayload;\n"
        "  publish totalPayload as publishedReducedPayload;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  reduce envelopeValues with mergeEnvelope as totalEnvelope\n"
        "  output reducedEnvelope from totalEnvelope;\n"
        "  publish totalEnvelope as publishedReducedEnvelope;\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  reduce treeValues with mergeTree as totalTree\n"
        "  output reducedTree from totalTree;\n"
        "  publish totalTree as publishedReducedTree;\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceStructuredResultSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-structured-reduce-result-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 12 && host.output_count == 4 && host.publish_count == 4 &&
           host.artifact_count == 0);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_structured_reduce_result_artifact_sinks() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct LocalEnvelope<T> { value: T, history: [T], }\n"
        "struct LocalTree<T> { value: T, children: [LocalTree<T>], }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> LocalEnvelope<Order> effect external;\n"
        "activity mapTree(value: any) -> LocalTree<int> effect external;\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "activity mapImportedObjectEnvelope(value: any) -> ObjectEnvelope<Order> effect external;\n"
        "activity mapImportedAlias(value: any) -> EnvelopeAlias<Order> effect external;\n"
        "activity mergeObject(left: object, right: object) -> object effect local { return left; }\n"
        "activity mergePayload(left: Payload, right: Payload) -> Payload effect local { return left; }\n"
        "activity mergeEnvelope(left: LocalEnvelope<Order>, right: LocalEnvelope<Order>) -> LocalEnvelope<Order> effect local { return left; }\n"
        "activity mergeTree(left: LocalTree<int>, right: LocalTree<int>) -> LocalTree<int> effect local { return left; }\n"
        "activity mergeImportedEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mergeImportedTree(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "activity mergeImportedObjectEnvelope(left: ObjectEnvelope<Order>, right: ObjectEnvelope<Order>) -> ObjectEnvelope<Order> effect local { return left; }\n"
        "activity mergeImportedAlias(left: EnvelopeAlias<Order>, right: EnvelopeAlias<Order>) -> EnvelopeAlias<Order> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  reduce objectValues with mergeObject as totalObject\n"
        "  artifact packagedReducedObject from totalObject;\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  reduce payloadValues with mergePayload as totalPayload\n"
        "  artifact packagedReducedPayload from totalPayload;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  reduce envelopeValues with mergeEnvelope as totalEnvelope\n"
        "  artifact packagedReducedEnvelope from totalEnvelope;\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  reduce treeValues with mergeTree as totalTree\n"
        "  artifact packagedReducedTree from totalTree;\n"
        "  map item in records as importedEnvelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  reduce importedEnvelopeValues with mergeImportedEnvelope as totalImportedEnvelope\n"
        "  artifact packagedImportedEnvelope from totalImportedEnvelope;\n"
        "  map item in records as importedTreeValues:\n"
        "    mapImportedTree(item);\n"
        "  reduce importedTreeValues with mergeImportedTree as totalImportedTree\n"
        "  artifact packagedImportedTree from totalImportedTree;\n"
        "  map item in records as importedObjectEnvelopeValues:\n"
        "    mapImportedObjectEnvelope(item);\n"
        "  reduce importedObjectEnvelopeValues with mergeImportedObjectEnvelope as totalImportedObjectEnvelope\n"
        "  artifact packagedImportedObjectEnvelope from totalImportedObjectEnvelope;\n"
        "  map item in records as importedAliasValues:\n"
        "    mapImportedAlias(item);\n"
        "  reduce importedAliasValues with mergeImportedAlias as totalImportedAlias\n"
        "  artifact packagedImportedAlias from totalImportedAlias;\n"
        "}\n";
    Arena* arena = arena_create(320 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceStructuredResultArtifactSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-structured-reduce-result-artifact-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 24 && host.output_count == 0 && host.publish_count == 0 &&
           host.artifact_count == 8);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_imported_structured_reduce_result_activity_arguments() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "activity mapImportedObjectEnvelope(value: any) -> ObjectEnvelope<Order> effect external;\n"
        "activity mapImportedAlias(value: any) -> EnvelopeAlias<Order> effect external;\n"
        "activity mergeImportedEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "activity mergeImportedTree(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "activity mergeImportedObjectEnvelope(left: ObjectEnvelope<Order>, right: ObjectEnvelope<Order>) -> ObjectEnvelope<Order> effect local { return left; }\n"
        "activity mergeImportedAlias(left: EnvelopeAlias<Order>, right: EnvelopeAlias<Order>) -> EnvelopeAlias<Order> effect local { return left; }\n"
        "activity consumeImportedEnvelope(value: Envelope<Order>) effect external;\n"
        "activity consumeImportedEnvelopeWith(value: Envelope<Order>) effect external;\n"
        "activity consumeImportedTree(value: Tree<int>) effect external;\n"
        "activity consumeImportedTreeWith(value: Tree<int>) effect external;\n"
        "activity consumeImportedObjectEnvelope(value: ObjectEnvelope<Order>) effect external;\n"
        "activity consumeImportedObjectEnvelopeWith(value: ObjectEnvelope<Order>) effect external;\n"
        "activity consumeImportedAlias(value: EnvelopeAlias<Order>) effect external;\n"
        "activity consumeImportedAliasWith(value: EnvelopeAlias<Order>) effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  reduce envelopeValues with mergeImportedEnvelope as totalEnvelope\n"
        "  consumeImportedEnvelope(totalEnvelope);\n"
        "  consumeImportedEnvelopeWith() with (totalEnvelope);\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  reduce treeValues with mergeImportedTree as totalTree\n"
        "  consumeImportedTree(totalTree);\n"
        "  consumeImportedTreeWith() with (totalTree);\n"
        "  map item in records as objectEnvelopeValues:\n"
        "    mapImportedObjectEnvelope(item);\n"
        "  reduce objectEnvelopeValues with mergeImportedObjectEnvelope as totalObjectEnvelope\n"
        "  consumeImportedObjectEnvelope(totalObjectEnvelope);\n"
        "  consumeImportedObjectEnvelopeWith() with (totalObjectEnvelope);\n"
        "  map item in records as aliasValues:\n"
        "    mapImportedAlias(item);\n"
        "  reduce aliasValues with mergeImportedAlias as totalAlias\n"
        "  consumeImportedAlias(totalAlias);\n"
        "  consumeImportedAliasWith() with (totalAlias);\n"
        "}\n";
    Arena* arena = arena_create(256 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path =
        "tests/workflow/workflowMapReduceImportedStructuredResultActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-structured-reduce-result-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 20);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_aggregate_result_structured_sinks() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  publish objectValues as publishedAggregateObject;\n"
        "  artifact packagedAggregateObject from objectValues;\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  publish payloadValues as publishedAggregatePayload;\n"
        "  artifact packagedAggregatePayload from payloadValues;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  publish envelopeValues as publishedAggregateEnvelope;\n"
        "  artifact packagedAggregateEnvelope from envelopeValues;\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  publish treeValues as publishedAggregateTree;\n"
        "  artifact packagedAggregateTree from treeValues;\n"
        "}\n";
    Arena* arena = arena_create(192 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultStructuredSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-aggregate-structured-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 12 && host.output_count == 0 && host.publish_count == 4 &&
           host.artifact_count == 4);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_aggregate_result_activity_arguments() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapFloat(value: any) -> float effect external;\n"
        "activity mapBool(value: any) -> bool effect external;\n"
        "activity mapString(value: any) -> string effect external;\n"
        "activity mapNull(value: any) -> null effect external;\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "activity consumeFloatValues(values: [float]) effect external;\n"
        "activity consumeBoolValues(values: [bool]) effect external;\n"
        "activity consumeStringValues(values: [string]) effect external;\n"
        "activity consumeNullValues(values: [null]) effect external;\n"
        "activity consumeObjectValues(values: [object]) effect external;\n"
        "activity consumePayloadValues(values: [Payload]) effect external;\n"
        "activity consumeEnvelopeValues(values: [Envelope<Order>]) effect external;\n"
        "activity consumeTreeValues(values: [Tree<int>]) effect external;\n"
        "func release() {\n"
        "  map item in records as floatValues:\n"
        "    mapFloat(item);\n"
        "  consumeFloatValues(floatValues);\n"
        "  map item in records as boolValues:\n"
        "    mapBool(item);\n"
        "  consumeBoolValues(boolValues);\n"
        "  map item in records as stringValues:\n"
        "    mapString(item);\n"
        "  consumeStringValues(stringValues);\n"
        "  map item in records as nullValues:\n"
        "    mapNull(item);\n"
        "  consumeNullValues(nullValues);\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  consumeObjectValues(objectValues);\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  consumePayloadValues(payloadValues);\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  consumeEnvelopeValues(envelopeValues);\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  consumeTreeValues(treeValues);\n"
        "}\n";
    Arena* arena = arena_create(192 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-aggregate-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 32);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_aggregate_result_imported_object_alias_sinks() {
    const char* source =
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapObjectEnvelope(value: any) -> ObjectEnvelope<Order> effect external;\n"
        "activity mapAlias(value: any) -> EnvelopeAlias<Order> effect external;\n"
        "func release() {\n"
        "  map item in records as objectEnvelopeValues:\n"
        "    mapObjectEnvelope(item);\n"
        "  output mappedImportedObjectEnvelopeAggregate from objectEnvelopeValues;\n"
        "  publish objectEnvelopeValues as publishedImportedObjectEnvelopeAggregate;\n"
        "  artifact packagedImportedObjectEnvelopeAggregate from objectEnvelopeValues;\n"
        "  map item in records as aliasValues:\n"
        "    mapAlias(item);\n"
        "  output mappedImportedAliasAggregate from aliasValues;\n"
        "  publish aliasValues as publishedImportedAliasAggregate;\n"
        "  artifact packagedImportedAliasAggregate from aliasValues;\n"
        "}\n";
    Arena* arena = arena_create(192 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultImportedObjectAliasSinks.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-aggregate-imported-object-alias-sinks");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 6 && host.output_count == 2 && host.publish_count == 2 &&
           host.artifact_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_imported_aggregate_result_activity_arguments() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "import { ImportedObjectEnvelope as ObjectEnvelope } from \"./importedGenericObjectSchema\"\n"
        "import { ImportedEnvelopeAlias as EnvelopeAlias } from \"./importedGenericAliasSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "activity mapObjectEnvelope(value: any) -> ObjectEnvelope<Order> effect external;\n"
        "activity mapAlias(value: any) -> EnvelopeAlias<Order> effect external;\n"
        "activity consumeEnvelopeDirect(values: [Envelope<Order>]) effect external;\n"
        "activity consumeEnvelopeWith(values: [Envelope<Order>]) effect external;\n"
        "activity consumeTreeDirect(values: [Tree<int>]) effect external;\n"
        "activity consumeTreeWith(values: [Tree<int>]) effect external;\n"
        "activity consumeObjectEnvelopeDirect(values: [ObjectEnvelope<Order>]) effect external;\n"
        "activity consumeObjectEnvelopeWith(values: [ObjectEnvelope<Order>]) effect external;\n"
        "activity consumeAliasDirect(values: [EnvelopeAlias<Order>]) effect external;\n"
        "activity consumeAliasWith(values: [EnvelopeAlias<Order>]) effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  consumeEnvelopeDirect(envelopeValues);\n"
        "  consumeEnvelopeWith() with (envelopeValues);\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  consumeTreeDirect(treeValues);\n"
        "  consumeTreeWith() with (treeValues);\n"
        "  map item in records as objectEnvelopeValues:\n"
        "    mapObjectEnvelope(item);\n"
        "  consumeObjectEnvelopeDirect(objectEnvelopeValues);\n"
        "  consumeObjectEnvelopeWith() with (objectEnvelopeValues);\n"
        "  map item in records as aliasValues:\n"
        "    mapAlias(item);\n"
        "  consumeAliasDirect(aliasValues);\n"
        "  consumeAliasWith() with (aliasValues);\n"
        "}\n";
    Arena* arena = arena_create(224 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path =
        "tests/workflow/workflowMapAggregateResultImportedActivityArguments.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-map-aggregate-activity-arguments");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 20);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_result_binding() {
    const char* source =
        "activity mapValue(value: any) -> int effect external;\n"
        "activity consume(values: [int]) effect external;\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  consume(values);\n"
        "  output mapped from values;\n"
        "  publish values as published;\n"
        "  artifact packaged from values;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultBindings.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-result-binding");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 4);
    assert(host.output_count == 1 && host.publish_count == 1 && host.artifact_count == 1);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_scalar_result_bindings() {
    const char* source =
        "activity mapFloat(value: any) -> float effect external;\n"
        "activity mapBool(value: any) -> bool effect external;\n"
        "activity mapString(value: any) -> string effect external;\n"
        "activity mapNull(value: any) -> null effect external;\n"
        "func release() {\n"
        "  map item in records as floatValues:\n"
        "    mapFloat(item);\n"
        "  output mappedFloat from floatValues;\n"
        "  map item in records as boolValues:\n"
        "    mapBool(item);\n"
        "  output mappedBool from boolValues;\n"
        "  map item in records as stringValues:\n"
        "    mapString(item);\n"
        "  output mappedString from stringValues;\n"
        "  map item in records as nullValues:\n"
        "    mapNull(item);\n"
        "  output mappedNull from nullValues;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultScalarTypes.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-scalar-result-bindings");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 12);
    assert(host.output_count == 4);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_object_result_bindings() {
    const char* source =
        "struct Payload { value: int, }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  output mappedObject from objectValues;\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  output mappedPayload from payloadValues;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultObjectTypes.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-object-result-bindings");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 6);
    assert(host.output_count == 2);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_generic_recursive_result_bindings() {
    const char* source =
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree { value: int, children: [Tree], }\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  output mappedEnvelope from envelopeValues;\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  output mappedTree from treeValues;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultGenericRecursive.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-generic-recursive-results");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 6);
    assert(host.output_count == 2);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_imported_generic_recursive_result_bindings() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  output mappedEnvelope from envelopeValues;\n"
        "  publish envelopeValues as publishedEnvelope;\n"
        "  artifact packagedEnvelope from envelopeValues;\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  output mappedTree from treeValues;\n"
        "  publish treeValues as publishedTree;\n"
        "  artifact packagedTree from treeValues;\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultImportedGenericRecursive.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-imported-generic-recursive-results");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    assert(host.activity_count == 6);
    assert(host.output_count == 2 && host.publish_count == 2 && host.artifact_count == 2);

    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_imported_result_projection_bindings() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  output envelopeValue from envelopeValues[0].value.id;\n"
        "  publish envelopeValues[0].value.id as publishedEnvelopeValue;\n"
        "  artifact packagedEnvelopeValue from envelopeValues[0].value.id;\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  output treeValue from treeValues[0].value;\n"
        "  publish treeValues[0].value as publishedTreeValue;\n"
        "  artifact packagedTreeValue from treeValues[0].value;\n"
        "}\n";
    Arena* arena = arena_create(160 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultImportedProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-map-result-projection-bindings");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
            operation.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
            operation.kind != VJ_WORKFLOW_OPERATION_ARTIFACT) continue;
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT);
        ++projected_arguments;
    }
    assert(projected_arguments == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = [](void*, const char* name, size_t name_length,
                                            const VjWorkflowArgumentSpec* value) {
        const bool known = name != nullptr &&
            ((name_length == 13 && std::memcmp(name, "envelopeValue", 13) == 0) ||
             (name_length == 9 && std::memcmp(name, "treeValue", 9) == 0));
        return known && accepts_projection_value(value);
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                             const VjWorkflowArgumentSpec* value) {
        const bool known = name != nullptr &&
            ((name_length == 22 && std::memcmp(name, "publishedEnvelopeValue", 22) == 0) ||
             (name_length == 18 && std::memcmp(name, "publishedTreeValue", 18) == 0));
        return known && accepts_projection_value(value);
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                              const VjWorkflowArgumentSpec* value) {
        const bool known = name != nullptr &&
            ((name_length == 21 && std::memcmp(name, "packagedEnvelopeValue", 21) == 0) ||
             (name_length == 17 && std::memcmp(name, "packagedTreeValue", 17) == 0));
        return known && accepts_projection_value(value);
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 6);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_imported_dynamic_result_projection_bindings() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  input position: int\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  output dynamicEnvelopeValue from envelopeValues[position].value.id;\n"
        "  publish envelopeValues[position].value.id as publishedDynamicEnvelopeValue;\n"
        "  artifact packagedDynamicEnvelopeValue from envelopeValues[position].value.id;\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  output dynamicTreeValue from treeValues[position].value;\n"
        "  publish treeValues[position].value as publishedDynamicTreeValue;\n"
        "  artifact packagedDynamicTreeValue from treeValues[position].value;\n"
        "}\n";
    Arena* arena = arena_create(160 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultImportedDynamicProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-dynamic-map-result-projection");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
            operation.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
            operation.kind != VJ_WORKFLOW_OPERATION_ARTIFACT) continue;
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT);
        ++projected_arguments;
    }
    assert(projected_arguments == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.resolve_input = [](void*, const char* name, size_t name_length, const char* type,
                                 size_t type_length, VjWorkflowArgumentSpec* value) {
        if (!projection_name_is(name, name_length, "position") || type == nullptr ||
            type_length != 3 || std::memcmp(type, "int", 3) != 0 || value == nullptr) return false;
        *value = VjWorkflowArgumentSpec{};
        value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        value->integer_value = 1;
        return true;
    };
    callbacks.emit_output = [](void*, const char* name, size_t name_length,
                               const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "dynamicEnvelopeValue") ||
                projection_name_is(name, name_length, "dynamicTreeValue")) &&
               accepts_projection_value(value);
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "publishedDynamicEnvelopeValue") ||
                projection_name_is(name, name_length, "publishedDynamicTreeValue")) &&
               accepts_projection_value(value);
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                 const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "packagedDynamicEnvelopeValue") ||
                projection_name_is(name, name_length, "packagedDynamicTreeValue")) &&
               accepts_projection_value(value);
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 6);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_imported_mixed_dynamic_result_projection_bindings() {
    const char* source =
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapImportedEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapImportedTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  input position: int\n"
        "  input historyPosition: int\n"
        "  input childPosition: int\n"
        "  map item in records as envelopeValues:\n"
        "    mapImportedEnvelope(item);\n"
        "  output mixedEnvelopeValue from envelopeValues[position].history[historyPosition].id;\n"
        "  publish envelopeValues[position].history[historyPosition].id as publishedMixedEnvelopeValue;\n"
        "  artifact packagedMixedEnvelopeValue from envelopeValues[position].history[historyPosition].id;\n"
        "  map item in records as treeValues:\n"
        "    mapImportedTree(item);\n"
        "  output mixedTreeValue from treeValues[position].children[childPosition];\n"
        "  publish treeValues[position].children[childPosition] as publishedMixedTreeValue;\n"
        "  artifact packagedMixedTreeValue from treeValues[position].children[childPosition];\n"
        "}\n";
    Arena* arena = arena_create(160 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultImportedMixedDynamicProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-imported-mixed-map-result-projection");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileContext context{
        static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program_with_context(
        program, "release", std::strlen("release"), &context, &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
            operation.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
            operation.kind != VJ_WORKFLOW_OPERATION_ARTIFACT) continue;
        assert(operation.argument_count == 1 &&
               operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT &&
               operation.arguments[0].dynamic_result_selector_count == 2);
        ++projected_arguments;
    }
    assert(projected_arguments == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    host.mixed_projection = true;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.resolve_input = [](void*, const char* name, size_t name_length, const char* type,
                                 size_t type_length, VjWorkflowArgumentSpec* value) {
        if (type == nullptr || type_length != 3 || std::memcmp(type, "int", 3) != 0 ||
            value == nullptr || (!projection_name_is(name, name_length, "position") &&
                                  !projection_name_is(name, name_length, "historyPosition") &&
                                  !projection_name_is(name, name_length, "childPosition"))) return false;
        *value = VjWorkflowArgumentSpec{};
        value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        value->integer_value = projection_name_is(name, name_length, "position") ? 1 : 0;
        return true;
    };
    callbacks.emit_output = [](void*, const char* name, size_t name_length,
                               const VjWorkflowArgumentSpec* value) {
        return accepts_mixed_projection_value(name, name_length, value);
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
        return accepts_mixed_projection_value(name, name_length, value);
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                 const VjWorkflowArgumentSpec* value) {
        return accepts_mixed_projection_value(name, name_length, value);
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 6);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_vm_adapter_mid_map_snapshot() {
    const char* source =
        "activity mapValue(value: any) -> int effect external;\n"
        "activity reduceValue(left: int, right: int) -> int effect local { return left + right; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapReduceSnapshotExternal.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-reduce-mid-map");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationId map_operation = VJ_WORKFLOW_INVALID_ID;
    const VjWorkflowBlockId root_block = vj_workflow_ir_root_block(workflow);
    const size_t root_operation_count = vj_workflow_ir_block_operation_count(workflow, root_block);
    for (size_t index = 0; index < root_operation_count; ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, root_block, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) map_operation = operation_id;
    }
    assert(map_operation != VJ_WORKFLOW_INVALID_ID);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);

    BlockingExternalHost host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.enumerate_for_each = enumerate_blocking_external;
    callbacks.resolve_for_each_item = resolve_blocking_external_item;
    callbacks.register_wait = register_blocking_external_wait;
    callbacks.execute_activity = execute_blocking_external_activity;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    VjWorkflowVmExecutionResult start_result{};
    std::thread runner([&]() { start_result = vj_workflow_vm_instance_start(instance); });
    {
        std::unique_lock<std::mutex> lock(host.mutex);
        host.condition.wait(lock, [&host]() { return host.started; });
    }
    assert(vj_workflow_vm_instance_request_map_checkpoint(instance));
    {
        std::lock_guard<std::mutex> lock(host.mutex);
        host.release = true;
    }
    host.condition.notify_all();
    runner.join();
    assert(start_result.workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_map_reduce(instance);
    assert(snapshot != nullptr);
    const size_t snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(snapshot_size > 0);
    std::vector<uint8_t> bytes(snapshot_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    const char* mid_map_store_path = "/tmp/vj-workflow-source-vm-mid-map.sqlite";
    std::remove(mid_map_store_path);
    VjWorkflowStateStore* mid_map_store = vj_workflow_state_store_open(mid_map_store_path);
    assert(mid_map_store != nullptr);
    assert(vj_workflow_state_store_save_map_reduce_snapshot(
        mid_map_store, "source-vm-mid-map", 23, snapshot));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(instance);

    vj_workflow_state_store_close(mid_map_store);
    mid_map_store = vj_workflow_state_store_open(mid_map_store_path);
    assert(mid_map_store != nullptr);
    uint64_t mid_map_generation = 0;
    snapshot = vj_workflow_state_store_load_map_reduce_snapshot(
        mid_map_store, "source-vm-mid-map", &mid_map_generation);
    assert(snapshot != nullptr);
    assert(mid_map_generation == 23);
    BlockingExternalHost recovered_host;
    recovered_host.release = true;
    VjWorkflowHostCallbacks recovered_callbacks{};
    recovered_callbacks.context = &recovered_host;
    recovered_callbacks.enumerate_for_each = enumerate_blocking_external;
    recovered_callbacks.resolve_for_each_item = resolve_blocking_external_item;
    recovered_callbacks.register_wait = register_blocking_external_wait;
    recovered_callbacks.execute_activity = execute_blocking_external_activity;
    VjWorkflowVmInstance* recovered = vj_workflow_vm_instance_create(
        vm, workflow, 1, &recovered_callbacks);
    assert(recovered != nullptr);
    assert(vj_workflow_vm_instance_restore_map_reduce(recovered, snapshot));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    assert(vj_workflow_vm_instance_start(recovered).workflow_status ==
           VJ_WORKFLOW_RUNTIME_SUSPENDED);
    assert(vj_workflow_vm_instance_map_result_count(recovered, map_operation) == 3);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(recovered, &pending));
    assert(vj_workflow_vm_instance_resume_suspension(recovered, pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_vm_instance_destroy(recovered);
    vj_workflow_state_store_close(mid_map_store);
    std::remove(mid_map_store_path);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void run_schema_map_reduce_snapshot(const char* source, const char* source_path,
                                    const char* expected_type, const char* expected_json) {
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = source_path;
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-reduce-named-schema-snapshot");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    const bool imported_source = std::strncmp(source, "import ", std::strlen("import ")) == 0;
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    imported_source ? analyzer->module_loader : nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = nullptr;
    if (imported_source) {
        VjWorkflowCompileContext context{
            static_cast<VJModuleLoader*>(analyzer->module_loader), analyzer->source_path};
        workflow = vj_workflow_compile_program_with_context(
            program, "release", std::strlen("release"), &context, &compile_result);
    } else {
        workflow = vj_workflow_compile_program(
            program, "release", std::strlen("release"), &compile_result);
    }
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    VjWorkflowOperationId map_operation = VJ_WORKFLOW_INVALID_ID;
    VjWorkflowOperationId reduce_operation = VJ_WORKFLOW_INVALID_ID;
    const VjWorkflowBlockId root_block = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root_block); ++index) {
        const VjWorkflowOperationId operation_id =
            vj_workflow_ir_block_operation_at(workflow, root_block, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, operation_id, &operation) ==
               VJ_WORKFLOW_IR_OK);
        if (operation.kind == VJ_WORKFLOW_OPERATION_MAP) map_operation = operation_id;
        if (operation.kind == VJ_WORKFLOW_OPERATION_REDUCE) reduce_operation = operation_id;
    }
    assert(map_operation != VJ_WORKFLOW_INVALID_ID && reduce_operation != VJ_WORKFLOW_INVALID_ID);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(instance, &pending));
    VjWorkflowMapReduceSnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_map_reduce(instance);
    assert(snapshot != nullptr);
    const size_t snapshot_size = vj_workflow_map_reduce_snapshot_serialized_size(snapshot);
    assert(snapshot_size > 0);
    std::vector<uint8_t> bytes(snapshot_size);
    assert(vj_workflow_map_reduce_snapshot_serialize(snapshot, bytes.data(), bytes.size()));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(instance);
    snapshot = vj_workflow_map_reduce_snapshot_deserialize(bytes.data(), bytes.size());
    assert(snapshot != nullptr);
    Host recovered_host;
    VjWorkflowHostCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowVmInstance* recovered =
        vj_workflow_vm_instance_create(vm, workflow, 1, &recovered_callbacks);
    assert(recovered != nullptr &&
           vj_workflow_vm_instance_restore_map_reduce(recovered, snapshot));
    vj_workflow_map_reduce_snapshot_destroy(snapshot);
    assert(vj_workflow_vm_instance_map_result_count(recovered, map_operation) == 3);
    for (size_t index = 0; index < 3; ++index) {
        VjWorkflowArgumentSpec value{};
        assert(vj_workflow_vm_instance_map_result_at(recovered, map_operation, index, &value));
        assert(value.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value.string_length == std::strlen(expected_json) &&
               std::memcmp(value.string_value, expected_json, value.string_length) == 0 &&
               value.canonical_input_type_name != nullptr &&
               value.canonical_input_type_name_length == std::strlen(expected_type) &&
               std::memcmp(value.canonical_input_type_name, expected_type,
                           value.canonical_input_type_name_length) == 0);
    }
    VjWorkflowArgumentSpec reduced{};
    assert(vj_workflow_vm_instance_reduce_result(recovered, reduce_operation, &reduced));
    assert(reduced.kind == VJ_WORKFLOW_ARGUMENT_JSON &&
           reduced.string_length == std::strlen(expected_json) &&
           std::memcmp(reduced.string_value, expected_json, reduced.string_length) == 0 &&
           reduced.canonical_input_type_name != nullptr &&
           reduced.canonical_input_type_name_length == std::strlen(expected_type) &&
           std::memcmp(reduced.canonical_input_type_name, expected_type,
                       reduced.canonical_input_type_name_length) == 0);
    assert(vj_workflow_vm_instance_resume_suspension(recovered, pending.suspension_id)
               .workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    vj_workflow_vm_instance_destroy(recovered);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_named_schema_map_reduce_snapshot() {
    run_schema_map_reduce_snapshot(
        "struct Payload { value: int, }\n"
        "activity mapValue(value: any) -> Payload effect local { return Payload { value: 7 }; }\n"
        "activity reduceValue(left: Payload, right: Payload) -> Payload effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n",
        "tests/workflow/workflowMapReduceSnapshotNamedSchemaExternal.vj", "Payload",
        "{\"value\":7}");
}

void test_generic_schema_map_reduce_snapshot() {
    run_schema_map_reduce_snapshot(
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "activity mapValue(value: any) -> Envelope<Order> effect local { return Envelope { value: Order { id: 7 }, history: [Order { id: 7 }] }; }\n"
        "activity reduceValue(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n",
        "tests/workflow/workflowMapReduceSnapshotGenericSchemaExternal.vj", "Envelope<Order>",
        "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}");
}

void test_recursive_schema_map_reduce_snapshot() {
    run_schema_map_reduce_snapshot(
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapValue(value: any) -> Tree<int> effect local { return Tree { value: 7, children: [] }; }\n"
        "activity reduceValue(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n",
        "tests/workflow/workflowMapReduceSnapshotRecursiveSchemaExternal.vj", "Tree<int>",
        "{\"value\":7,\"children\":[]}");
}

void test_imported_generic_schema_map_reduce_snapshot() {
    run_schema_map_reduce_snapshot(
        "import { ImportedEnvelope as Envelope } from \"./importedGenericSchema\"\n"
        "struct Order { id: int, }\n"
        "activity mapValue(value: any) -> Envelope<Order> effect external;\n"
        "activity reduceValue(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n",
        "tests/workflow/workflowMapReduceSnapshotImportedGenericSchemaExternal.vj",
        "ImportedEnvelope<Order>",
        "{\"value\":{\"id\":7},\"history\":[{\"id\":7}]}" );
}

void test_imported_recursive_schema_map_reduce_snapshot() {
    run_schema_map_reduce_snapshot(
        "import { ImportedTree as Tree } from \"./importedRecursiveGenericSchema\"\n"
        "activity mapValue(value: any) -> Tree<int> effect external;\n"
        "activity reduceValue(left: Tree<int>, right: Tree<int>) -> Tree<int> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  reduce values with reduceValue as total\n"
        "  wait for \"approval\";\n"
        "}\n",
        "tests/workflow/workflowMapReduceSnapshotImportedRecursiveSchemaExternal.vj",
        "ImportedTree<int>", "{\"value\":7,\"children\":[]}");
}

void test_reduce_result_projection_bindings() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity reducePayload(left: Payload, right: Payload) -> Payload effect local { return left; }\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity reduceEnvelope(left: Envelope<Order>, right: Envelope<Order>) -> Envelope<Order> effect local { return left; }\n"
        "func release() {\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  reduce payloadValues with reducePayload as totalPayload\n"
        "  output reducedPayloadValue from totalPayload.value;\n"
        "  publish totalPayload.value as publishedReducedPayloadValue;\n"
        "  artifact packagedReducedPayloadValue from totalPayload.value;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  reduce envelopeValues with reduceEnvelope as totalEnvelope\n"
        "  output reducedEnvelopeId from totalEnvelope.value.id;\n"
        "  publish totalEnvelope.value.id as publishedReducedEnvelopeId;\n"
        "  artifact packagedReducedEnvelopeId from totalEnvelope.value.id;\n"
        "}\n";
    Arena* arena = arena_create(192 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowReduceResultProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-reduce-result-projection");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        for (size_t argument_index = 0; argument_index < operation.argument_count; ++argument_index) {
            const VjWorkflowArgumentSpec& argument = operation.arguments[argument_index];
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT) {
                ++projected_arguments;
                assert(argument.integer_value > 0 && argument.member_type_name != nullptr);
            }
        }
    }
    assert(projected_arguments == 6);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = emit_output;
    callbacks.emit_publish = emit_publish;
    callbacks.emit_artifact = emit_artifact;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.activity_count == 6 && host.output_count == 2 && host.publish_count == 2 &&
           host.artifact_count == 2);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_map_result_projection_bindings() {
    const char* source =
        "activity mapValue(value: any) -> int effect external;\n"
        "func release() {\n"
        "  input position: int\n"
        "  map item in records as values:\n"
        "    mapValue(item);\n"
        "  output dynamicValue from values[position];\n"
        "  publish values[0] as firstValue;\n"
        "  artifact packaged from values[position];\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-map-result-projection-bindings");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        for (size_t argument_index = 0; argument_index < operation.argument_count; ++argument_index) {
            const VjWorkflowArgumentSpec& argument = operation.arguments[argument_index];
            if (argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_RESULT) {
                ++projected_arguments;
                assert(argument.integer_value > 0 && argument.member_type_name != nullptr);
            }
        }
    }
    assert(projected_arguments == 3);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.resolve_input = [](void*, const char* name, size_t name_length,
                                 const char* type, size_t type_length,
                                 VjWorkflowArgumentSpec* out) {
        if (name == nullptr || type == nullptr || out == nullptr || name_length != 8 ||
            std::memcmp(name, "position", 8) != 0 || type_length != 3 ||
            std::memcmp(type, "int", 3) != 0) return false;
        *out = VjWorkflowArgumentSpec{};
        out->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out->integer_value = 1;
        return true;
    };
    callbacks.emit_output = [](void*, const char* name, size_t name_length,
                               const VjWorkflowArgumentSpec* value) {
        const bool known_name = name != nullptr &&
            ((name_length == 12 && std::memcmp(name, "dynamicValue", 12) == 0) ||
             (name_length == 10 && std::memcmp(name, "firstValue", 10) == 0));
        const bool valid_value = value != nullptr &&
               ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
                (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                 value->string_length == 1 && value->string_value[0] == '7'));
        return known_name && valid_value;
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
        return name != nullptr && name_length == 10 && std::memcmp(name, "firstValue", 10) == 0 &&
               value != nullptr &&
               ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
                (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                 value->string_length == 1 && value->string_value[0] == '7'));
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                 const VjWorkflowArgumentSpec* value) {
        return name != nullptr && name_length == 8 && std::memcmp(name, "packaged", 8) == 0 &&
               value != nullptr &&
               ((value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
                (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_value != nullptr &&
                 value->string_length == 1 && value->string_value[0] == '7'));
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 3);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

void test_typed_map_result_projection_bindings() {
    const char* source =
        "struct Payload { value: int, }\n"
        "struct Order { id: int, }\n"
        "struct Envelope<T> { value: T, history: [T], }\n"
        "struct Tree<T> { value: T, children: [Tree<T>], }\n"
        "activity mapObject(value: any) -> object effect external;\n"
        "activity mapPayload(value: any) -> Payload effect external;\n"
        "activity mapEnvelope(value: any) -> Envelope<Order> effect external;\n"
        "activity mapTree(value: any) -> Tree<int> effect external;\n"
        "func release() {\n"
        "  map item in records as objectValues:\n"
        "    mapObject(item);\n"
        "  output objectValue from objectValues[0].value;\n"
        "  publish objectValues[0].value as publishedObjectValue;\n"
        "  artifact packagedObjectValue from objectValues[0].value;\n"
        "  map item in records as payloadValues:\n"
        "    mapPayload(item);\n"
        "  output payloadValue from payloadValues[0].value;\n"
        "  publish payloadValues[0].value as publishedPayloadValue;\n"
        "  artifact packagedPayloadValue from payloadValues[0].value;\n"
        "  map item in records as envelopeValues:\n"
        "    mapEnvelope(item);\n"
        "  output envelopeValue from envelopeValues[0].value.id;\n"
        "  publish envelopeValues[0].value.id as publishedEnvelopeValue;\n"
        "  artifact packagedEnvelopeValue from envelopeValues[0].value.id;\n"
        "  map item in records as treeValues:\n"
        "    mapTree(item);\n"
        "  output treeValue from treeValues[0].value;\n"
        "  publish treeValues[0].value as publishedTreeValue;\n"
        "  artifact packagedTreeValue from treeValues[0].value;\n"
        "}\n";
    Arena* arena = arena_create(160 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowMapAggregateResultTypedProjection.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-typed-map-result-projection-bindings");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);
    size_t projected_arguments = 0;
    const VjWorkflowBlockId root = vj_workflow_ir_root_block(workflow);
    for (size_t index = 0; index < vj_workflow_ir_block_operation_count(workflow, root); ++index) {
        const VjWorkflowOperationId id = vj_workflow_ir_block_operation_at(workflow, root, index);
        VjWorkflowOperationSpec operation{};
        assert(vj_workflow_ir_get_operation_spec(workflow, id, &operation) == VJ_WORKFLOW_IR_OK);
        if (operation.kind != VJ_WORKFLOW_OPERATION_OUTPUT &&
            operation.kind != VJ_WORKFLOW_OPERATION_PUBLISH &&
            operation.kind != VJ_WORKFLOW_OPERATION_ARTIFACT) continue;
        assert(operation.argument_count == 1);
        const VjWorkflowArgumentSpec& argument = operation.arguments[0];
        assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
               argument.member_path != nullptr && argument.member_path_length != 0);
        ++projected_arguments;
    }
    assert(projected_arguments == 12);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks = callbacks_for(&host);
    callbacks.emit_output = [](void*, const char* name, size_t name_length,
                               const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "objectValue") ||
                projection_name_is(name, name_length, "payloadValue") ||
                projection_name_is(name, name_length, "envelopeValue") ||
                projection_name_is(name, name_length, "treeValue")) &&
               accepts_projection_value(value);
    };
    callbacks.emit_publish = [](void*, const char* name, size_t name_length,
                                const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "publishedObjectValue") ||
                projection_name_is(name, name_length, "publishedPayloadValue") ||
                projection_name_is(name, name_length, "publishedEnvelopeValue") ||
                projection_name_is(name, name_length, "publishedTreeValue")) &&
               accepts_projection_value(value);
    };
    callbacks.emit_artifact = [](void*, const char* name, size_t name_length,
                                 const VjWorkflowArgumentSpec* value) {
        return (projection_name_is(name, name_length, "packagedObjectValue") ||
                projection_name_is(name, name_length, "packagedPayloadValue") ||
                projection_name_is(name, name_length, "packagedEnvelopeValue") ||
                projection_name_is(name, name_length, "packagedTreeValue")) &&
               accepts_projection_value(value);
    };
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED && host.activity_count == 12);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
}

}  // namespace

int main() {
    test_reduce_result_binding();
    test_typed_reduce_result_activity_arguments();
    test_structured_reduce_result_activity_arguments();
    test_structured_reduce_result_sinks();
    test_structured_reduce_result_artifact_sinks();
    test_imported_structured_reduce_result_activity_arguments();
    test_map_aggregate_result_activity_arguments();
    test_map_aggregate_result_structured_sinks();
    test_map_imported_aggregate_result_activity_arguments();
    test_map_aggregate_result_imported_object_alias_sinks();
    test_map_result_binding();
    test_map_scalar_result_bindings();
    test_map_object_result_bindings();
    test_map_generic_recursive_result_bindings();
    test_map_imported_generic_recursive_result_bindings();
    test_reduce_result_projection_bindings();
    test_map_result_projection_bindings();
    test_typed_map_result_projection_bindings();
    test_map_imported_result_projection_bindings();
    test_map_imported_dynamic_result_projection_bindings();
    test_map_imported_mixed_dynamic_result_projection_bindings();
    const char* source =
        "activity process(value: any) effect external;\n"
        "func release() {\n"
        "  foreach item in records:\n"
        "    wait for \"approval\";\n"
        "    process(item);\n"
        "}\n";
    Arena* arena = arena_create(128 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    analyzer->source_path = "tests/workflow/workflowFanoutDurable.vj";
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-source-fanout-durable");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", std::strlen("release"));
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile_result{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(
        program, "release", std::strlen("release"), &compile_result);
    assert(workflow != nullptr && compile_result.error == VJ_WORKFLOW_COMPILE_OK);

    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host first_host;
    VjWorkflowHostCallbacks first_callbacks = callbacks_for(&first_host);
    VjWorkflowVmInstance* instance =
        vj_workflow_vm_instance_create(vm, workflow, 1, &first_callbacks);
    assert(instance != nullptr);
    assert(vj_workflow_vm_instance_start(instance).workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
    VjWorkflowPendingSuspension pending{};
    assert(vj_workflow_vm_instance_pending_suspension(instance, &pending));
    const VjWorkflowOperationId wait_operation = pending.operation_id;
    VjWorkflowForEachSnapshot* snapshot =
        vj_workflow_vm_instance_snapshot_for_each(instance);
    assert(snapshot != nullptr);

    const char* path = "/tmp/vj-workflow-source-fanout-durable.sqlite";
    std::remove(path);
    VjWorkflowStateStore* store = vj_workflow_state_store_open(path);
    assert(store != nullptr);
    assert(vj_workflow_state_store_save_for_each_snapshot(
        store, "source-fanout", 7, snapshot));
    vj_workflow_for_each_snapshot_destroy(snapshot);
    vj_workflow_vm_instance_destroy(instance);

    uint64_t generation = 0;
    VjWorkflowForEachSnapshot* restored_snapshot =
        vj_workflow_state_store_load_for_each_snapshot(store, "source-fanout", &generation);
    assert(restored_snapshot != nullptr && generation == 7);
    Host recovered_host;
    VjWorkflowHostCallbacks recovered_callbacks = callbacks_for(&recovered_host);
    VjWorkflowVmInstance* recovered =
        vj_workflow_vm_instance_create(vm, workflow, 1, &recovered_callbacks);
    assert(recovered != nullptr);
    assert(vj_workflow_vm_instance_restore_for_each(recovered, restored_snapshot));
    vj_workflow_for_each_snapshot_destroy(restored_snapshot);
    for (size_t index = 0; index < 3; ++index) {
        assert(vj_workflow_vm_instance_pending_suspension(recovered, &pending));
        assert(pending.operation_id == wait_operation);
        const VjWorkflowVmExecutionResult result =
            vj_workflow_vm_instance_resume_suspension(recovered, pending.suspension_id);
        if (index + 1 < 3) assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUSPENDED);
        else assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    }
    assert(recovered_host.processed == std::vector<int64_t>({41, 42, 43}));
    assert(recovered_host.resolved_count == 3 && recovered_host.activity_count == 3);

    vj_workflow_vm_instance_destroy(recovered);
    vj_vm_destroy(vm);
    vj_workflow_state_store_close(store);
    std::remove(path);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    test_map_reduce_snapshot();
    test_vm_adapter_mid_map_snapshot();
    test_named_schema_map_reduce_snapshot();
    test_generic_schema_map_reduce_snapshot();
    test_recursive_schema_map_reduce_snapshot();
    test_imported_generic_schema_map_reduce_snapshot();
    test_imported_recursive_schema_map_reduce_snapshot();
    return 0;
}
