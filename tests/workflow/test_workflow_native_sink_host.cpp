#include "vj/workflow_native.hpp"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t output_count = 0;
    size_t publish_count = 0;
    size_t artifact_count = 0;
};

bool resolve_local_payload(void*, const char* name, size_t name_length,
                           const char* type_name, size_t type_name_length,
                           VjWorkflowArgumentSpec* out_value) {
    static constexpr const char input_name[] = "payload";
    static constexpr const char input_type[] = "object";
    static constexpr const char payload[] = "{\"value\":7,\"label\":\"ready\"}";
    if (out_value == nullptr || name_length != sizeof(input_name) - 1 ||
        std::memcmp(name, input_name, sizeof(input_name) - 1) != 0 ||
        type_name_length != sizeof(input_type) - 1 ||
        std::memcmp(type_name, input_type, sizeof(input_type) - 1) != 0) return false;
    *out_value = VjWorkflowArgumentSpec{
        VJ_WORKFLOW_ARGUMENT_JSON, 0, 0.0, false, payload, sizeof(payload) - 1};
    return true;
}

bool check_named_value(const char* name, size_t name_length,
                       const VjWorkflowArgumentSpec* value) {
    if (name == nullptr || value == nullptr) return false;
    if (name_length == 6 && std::memcmp(name, "result", 6) == 0) {
        return (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER &&
                    (value->integer_value == 7 || value->integer_value == 0)) ||
               (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 12 &&
                std::memcmp(value->string_value, "{\"value\":41}", 12) == 0);
    }
    if (name_length == 12 && std::memcmp(name, "memberResult", 12) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 41;
    }
    if (name_length == 14 && std::memcmp(name, "floatPublished", 14) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value->float_value == 2.5;
    }
    if (name_length == 9 && std::memcmp(name, "published", 9) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7;
    }
    if (name_length == 12 && std::memcmp(name, "boolPackaged", 12) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && value->boolean_value;
    }
    if (name_length == 8 && std::memcmp(name, "packaged", 8) == 0) {
        return (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
               (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 1 &&
                value->string_value != nullptr && value->string_value[0] == '7');
    }
    if (name_length == 10 && std::memcmp(name, "textResult", 10) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_STRING && value->string_length == 5 &&
               std::memcmp(value->string_value, "hello", 5) == 0;
    }
    if (name_length == 15 && std::memcmp(name, "aggregateResult", 15) == 0) {
        constexpr const char old_expected[] = "{\"value\":41}";
        constexpr const char new_expected[] = "{\"value\":7,\"label\":\"seven\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               ((value->string_length == sizeof(old_expected) - 1 &&
                 std::memcmp(value->string_value, old_expected, sizeof(old_expected) - 1) == 0) ||
                (value->string_length == sizeof(new_expected) - 1 &&
                 std::memcmp(value->string_value, new_expected, sizeof(new_expected) - 1) == 0));
    }
    if (name_length == 18 && std::memcmp(name, "aggregatePublished", 18) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 12 &&
               std::memcmp(value->string_value, "{\"value\":42}", 12) == 0;
    }
    if (name_length == 17 && std::memcmp(name, "aggregatePackaged", 17) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 12 &&
               std::memcmp(value->string_value, "{\"value\":43}", 12) == 0;
    }
    if (name_length == 11 && std::memcmp(name, "arrayResult", 11) == 0) {
        constexpr const char old_expected[] = "[41,42]";
        constexpr const char new_expected[] = "[7,8]";
        constexpr const char index_expected[] = "[[7,8],[3,4]]";
        constexpr const char scalar_index_expected[] = "[7,2.5,true,\"ready\",null]";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               ((value->string_length == sizeof(old_expected) - 1 &&
                 std::memcmp(value->string_value, old_expected, sizeof(old_expected) - 1) == 0) ||
                (value->string_length == sizeof(new_expected) - 1 &&
                 std::memcmp(value->string_value, new_expected, sizeof(new_expected) - 1) == 0) ||
                (value->string_length == sizeof(index_expected) - 1 &&
                 std::memcmp(value->string_value, index_expected,
                             sizeof(index_expected) - 1) == 0) ||
                (value->string_length == sizeof(scalar_index_expected) - 1 &&
                 std::memcmp(value->string_value, scalar_index_expected,
                             sizeof(scalar_index_expected) - 1) == 0));
    }
    if (name_length == 11 && std::memcmp(name, "namedResult", 11) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 12 &&
               std::memcmp(value->string_value, "{\"value\":44}", 12) == 0;
    }
    if (name_length == 11 && std::memcmp(name, "localResult", 11) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7;
    }
    if (name_length == 14 && std::memcmp(name, "localPublished", 14) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_FLOAT && value->float_value == 2.5;
    }
    if (name_length == 13 && std::memcmp(name, "localPackaged", 13) == 0) {
        return value->kind == VJ_WORKFLOW_ARGUMENT_BOOLEAN && value->boolean_value;
    }
    if (name_length == 11 && std::memcmp(name, "localObject", 11) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 5 && std::memcmp(name, "value", 5) == 0) {
        return (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
               (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 1 &&
                value->string_value != nullptr && value->string_value[0] == '7');
    }
    if (name_length == 4 && std::memcmp(name, "item", 4) == 0) {
        return (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 8) ||
               (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 1 &&
                value->string_value != nullptr && value->string_value[0] == '8');
    }
    if (name_length == 8 && std::memcmp(name, "packaged", 8) == 0) {
        return (value->kind == VJ_WORKFLOW_ARGUMENT_INTEGER && value->integer_value == 7) ||
               (value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == 1 &&
                value->string_value != nullptr && value->string_value[0] == '7');
    }
    if (name_length == 10 && std::memcmp(name, "localArray", 10) == 0) {
        constexpr const char expected[] = "[7,8]";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 10 && std::memcmp(name, "localTuple", 10) == 0) {
        constexpr const char expected[] = "[true,\"ready\"]";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 14 && std::memcmp(name, "localAggregate", 14) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 11 && std::memcmp(name, "inputObject", 11) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 14 && std::memcmp(name, "inputPublished", 14) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 13 && std::memcmp(name, "inputPackaged", 13) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"ready\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON && value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 12 && std::memcmp(name, "objectResult", 12) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"seven\"}";
        constexpr const char member_expected[] = "{\"value\":7,\"label\":\"five\"}";
        constexpr const char nested_member_expected[] =
            "{\"value\":{\"value\":7},\"label\":\"five\"}";
        constexpr const char scalar_member_expected[] =
            "{\"count\":7,\"ratio\":2.5,\"enabled\":true,\"text\":\"ready\",\"empty\":null}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               ((value->string_length == sizeof(expected) - 1 &&
                 std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0) ||
                (value->string_length == sizeof(member_expected) - 1 &&
                 std::memcmp(value->string_value, member_expected,
                             sizeof(member_expected) - 1) == 0) ||
                (value->string_length == sizeof(nested_member_expected) - 1 &&
                 std::memcmp(value->string_value, nested_member_expected,
                             sizeof(nested_member_expected) - 1) == 0) ||
                (value->string_length == sizeof(scalar_member_expected) - 1 &&
                 std::memcmp(value->string_value, scalar_member_expected,
                             sizeof(scalar_member_expected) - 1) == 0));
    }
    if (name_length == 11 && std::memcmp(name, "arrayResult", 11) == 0) {
        constexpr const char expected[] = "[7,8]";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    if (name_length == 15 && std::memcmp(name, "aggregateResult", 15) == 0) {
        constexpr const char expected[] = "{\"value\":7,\"label\":\"seven\"}";
        return value->kind == VJ_WORKFLOW_ARGUMENT_JSON &&
               value->string_length == sizeof(expected) - 1 &&
               std::memcmp(value->string_value, expected, sizeof(expected) - 1) == 0;
    }
    return false;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !check_named_value(name, name_length, value) ||
        ((name_length != 6 || std::memcmp(name, "result", 6) != 0) &&
         (name_length != 10 || std::memcmp(name, "textResult", 10) != 0) &&
         (name_length != 15 || std::memcmp(name, "aggregateResult", 15) != 0) &&
         (name_length != 11 || std::memcmp(name, "arrayResult", 11) != 0) &&
         (name_length != 11 || std::memcmp(name, "namedResult", 11) != 0) &&
         (name_length != 12 || std::memcmp(name, "memberResult", 12) != 0) &&
         (name_length != 11 || std::memcmp(name, "localResult", 11) != 0) &&
         (name_length != 11 || std::memcmp(name, "localObject", 11) != 0) &&
         (name_length != 5 || std::memcmp(name, "value", 5) != 0) &&
         (name_length != 12 || std::memcmp(name, "objectResult", 12) != 0) &&
         (name_length != 11 || std::memcmp(name, "inputObject", 11) != 0))) return false;
    ++host->output_count;
    return true;
}

bool emit_publish(void* raw_context, const char* name, size_t name_length,
                  const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !check_named_value(name, name_length, value) ||
        ((name_length != 14 || std::memcmp(name, "floatPublished", 14) != 0) &&
         (name_length != 9 || std::memcmp(name, "published", 9) != 0) &&
         (name_length != 18 || std::memcmp(name, "aggregatePublished", 18) != 0) &&
         (name_length != 14 || std::memcmp(name, "localPublished", 14) != 0) &&
         (name_length != 10 || std::memcmp(name, "localArray", 10) != 0) &&
         (name_length != 4 || std::memcmp(name, "item", 4) != 0) &&
         (name_length != 11 || std::memcmp(name, "arrayResult", 11) != 0) &&
         (name_length != 14 || std::memcmp(name, "inputPublished", 14) != 0))) return false;
    ++host->publish_count;
    return true;
}

bool emit_artifact(void* raw_context, const char* name, size_t name_length,
                   const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || !check_named_value(name, name_length, value) ||
        ((name_length != 12 || std::memcmp(name, "boolPackaged", 12) != 0) &&
         (name_length != 8 || std::memcmp(name, "packaged", 8) != 0) &&
         (name_length != 17 || std::memcmp(name, "aggregatePackaged", 17) != 0) &&
         (name_length != 13 || std::memcmp(name, "localPackaged", 13) != 0) &&
         (name_length != 10 || std::memcmp(name, "localTuple", 10) != 0) &&
         (name_length != 14 || std::memcmp(name, "localAggregate", 14) != 0) &&
         (name_length != 8 || std::memcmp(name, "packaged", 8) != 0) &&
         (name_length != 15 || std::memcmp(name, "aggregateResult", 15) != 0) &&
         (name_length != 13 || std::memcmp(name, "inputPackaged", 13) != 0))) return false;
    ++host->artifact_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr &&
           (program->operation_count == 2 || program->operation_count == 5 ||
            program->operation_count == 6 ||
            program->operation_count == 8 ||
            program->operation_count == 10 ||
            program->operation_count == 7 ||
            program->operation_count == 3));
    const bool namespace_fixture = program->operation_count == 2;
    const bool mutable_local_fixture = program->operation_count == 5 &&
        program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[1].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[2].kind == VJ_WORKFLOW_OPERATION_OUTPUT;
    const bool mutable_aggregate_fixture = program->operation_count == 7 &&
        program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[1].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[2].kind == VJ_WORKFLOW_OPERATION_OUTPUT;
    const bool scalar_member_assignment_fixture = program->operation_count == 7 &&
        program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[6].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
        program->operations[1].binding_length ==
            sizeof("__vj.workflow.object.member.set") - 1 &&
        std::memcmp(program->operations[1].binding,
                    "__vj.workflow.object.member.set",
                    sizeof("__vj.workflow.object.member.set") - 1) == 0 &&
        program->operations[5].binding_length ==
            sizeof("__vj.workflow.object.member.set") - 1 &&
        std::memcmp(program->operations[5].binding,
                    "__vj.workflow.object.member.set",
                    sizeof("__vj.workflow.object.member.set") - 1) == 0;
    const bool scalar_array_index_assignment_fixture = program->operation_count == 7 &&
        program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[6].kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
        program->operations[1].binding_length ==
            sizeof("__vj.workflow.array.index.set") - 1 &&
        std::memcmp(program->operations[1].binding,
                    "__vj.workflow.array.index.set",
                    sizeof("__vj.workflow.array.index.set") - 1) == 0 &&
        program->operations[5].binding_length ==
            sizeof("__vj.workflow.array.index.set") - 1 &&
        std::memcmp(program->operations[5].binding,
                    "__vj.workflow.array.index.set",
                    sizeof("__vj.workflow.array.index.set") - 1) == 0;
    const bool schema_result_fixture = program->operation_count == 5 &&
        !mutable_local_fixture;
    const bool scalar_generic_fixture = program->operation_count == 8;
    const bool aggregate_generic_fixture = program->operation_count == 10;
    const bool local_object_member_fixture = program->operation_count == 6 &&
        program->operations[1].arguments != nullptr &&
        program->operations[1].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT;
    const bool compound_operator_fixture = program->operation_count == 7 &&
        program->operations[0].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[1].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[2].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[3].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[4].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[5].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[6].kind == VJ_WORKFLOW_OPERATION_OUTPUT;
    const bool object_member_assignment_fixture = program->operation_count == 3 &&
        program->operations[1].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[1].binding_length ==
            sizeof("__vj.workflow.object.member.set") - 1 &&
        std::memcmp(program->operations[1].binding,
                    "__vj.workflow.object.member.set",
                    sizeof("__vj.workflow.object.member.set") - 1) == 0;
    const bool array_index_assignment_fixture = program->operation_count == 3 &&
        program->operations[1].kind == VJ_WORKFLOW_OPERATION_EVALUATE &&
        program->operations[1].binding_length ==
            sizeof("__vj.workflow.array.index.set") - 1 &&
        std::memcmp(program->operations[1].binding,
                    "__vj.workflow.array.index.set",
                    sizeof("__vj.workflow.array.index.set") - 1) == 0;
    const bool local_input_fixture = program->operation_count == 3 &&
        program->operations[0].arguments != nullptr &&
        program->operations[0].arguments[0].kind == VJ_WORKFLOW_ARGUMENT_INPUT;
    const bool local_literal_fixture = program->operation_count == 3 && !local_input_fixture;
    const VjWorkflowOperationKind expected_kinds[] = {
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_OUTPUT,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_PUBLISH,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_ARTIFACT,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_OUTPUT,
        VJ_WORKFLOW_OPERATION_EVALUATE, VJ_WORKFLOW_OPERATION_OUTPUT};
    size_t expected_operation_count = 6;
    if (local_input_fixture || local_literal_fixture) expected_operation_count = 3;
    else if (aggregate_generic_fixture) expected_operation_count = 10;
    else if (local_object_member_fixture) expected_operation_count = 6;
    else if (mutable_local_fixture) expected_operation_count = 5;
    else if (scalar_member_assignment_fixture || scalar_array_index_assignment_fixture)
        expected_operation_count = 7;
    else if (mutable_aggregate_fixture) expected_operation_count = 7;
    else if (scalar_generic_fixture) expected_operation_count = 8;
    else if (schema_result_fixture) expected_operation_count = 5;
    else if (namespace_fixture) expected_operation_count = 2;
    for (size_t index = 0; index < expected_operation_count; ++index) {
        const VjWorkflowNativeOperation& operation = program->operations[index];
        const VjWorkflowOperationKind expected_kind =
            scalar_member_assignment_fixture || scalar_array_index_assignment_fixture
                ? (index == 6 ? VJ_WORKFLOW_OPERATION_OUTPUT
                              : VJ_WORKFLOW_OPERATION_EVALUATE)
            : mutable_aggregate_fixture
                ? (index == 2 ? VJ_WORKFLOW_OPERATION_OUTPUT
                              : (index == 5 ? VJ_WORKFLOW_OPERATION_PUBLISH
                                            : (index == 6 ? VJ_WORKFLOW_OPERATION_ARTIFACT
                                                          : VJ_WORKFLOW_OPERATION_EVALUATE)))
            : mutable_local_fixture
                ? (index < 2 ? VJ_WORKFLOW_OPERATION_EVALUATE
                              : (index == 2 ? VJ_WORKFLOW_OPERATION_OUTPUT
                                            : (index == 3 ? VJ_WORKFLOW_OPERATION_PUBLISH
                                                          : VJ_WORKFLOW_OPERATION_ARTIFACT)))
            : schema_result_fixture && index == 3
                ? VJ_WORKFLOW_OPERATION_EVALUATE
                : (schema_result_fixture && index == 4
                       ? VJ_WORKFLOW_OPERATION_OUTPUT : expected_kinds[index]);
        if (compound_operator_fixture) {
            assert(operation.kind == (index < 6
                ? VJ_WORKFLOW_OPERATION_EVALUATE : VJ_WORKFLOW_OPERATION_OUTPUT));
            if (index == 6) {
                assert(operation.argument_count == 1 && operation.arguments != nullptr &&
                       operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       operation.arguments[0].integer_value ==
                           static_cast<int64_t>(program->operations[5].id));
            }
        } else if (object_member_assignment_fixture) {
            assert(operation.kind == (index < 2
                ? VJ_WORKFLOW_OPERATION_EVALUATE : VJ_WORKFLOW_OPERATION_OUTPUT));
            if (index == 2) {
                assert(operation.argument_count == 1 && operation.arguments != nullptr &&
                       operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       operation.arguments[0].integer_value ==
                           static_cast<int64_t>(program->operations[1].id));
            }
        } else if (array_index_assignment_fixture) {
            assert(operation.kind == (index < 2
                ? VJ_WORKFLOW_OPERATION_EVALUATE : VJ_WORKFLOW_OPERATION_OUTPUT));
            if (index == 2) {
                assert(operation.argument_count == 1 && operation.arguments != nullptr &&
                       operation.arguments[0].kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       operation.arguments[0].integer_value ==
                           static_cast<int64_t>(program->operations[1].id));
            }
        } else if (local_input_fixture || local_literal_fixture) {
            const VjWorkflowOperationKind local_kinds[] = {
                VJ_WORKFLOW_OPERATION_OUTPUT,
                VJ_WORKFLOW_OPERATION_PUBLISH,
                VJ_WORKFLOW_OPERATION_ARTIFACT};
            assert(operation.kind == local_kinds[index]);
        } else {
            assert(operation.kind == expected_kind);
        }
        if (operation.kind != VJ_WORKFLOW_OPERATION_EVALUATE) {
            assert(operation.argument_count == 1 && operation.arguments != nullptr);
            const VjWorkflowArgumentSpec& argument = operation.arguments[0];
            if (schema_result_fixture && index == 4) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT &&
                       argument.integer_value == static_cast<int64_t>(operation.id - 1) &&
                       argument.member_path_length == 10 &&
                       std::memcmp(argument.member_path, "history[0]", 10) == 0 &&
                       argument.member_type_name_length == 3 &&
                       std::memcmp(argument.member_type_name, "int", 3) == 0);
            } else if (local_object_member_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_MEMBER_RESULT ||
                       argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
            } else if (mutable_local_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       argument.integer_value ==
                           static_cast<int64_t>(program->operations[1].id));
            } else if (mutable_aggregate_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT);
            } else if (object_member_assignment_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       argument.integer_value ==
                           static_cast<int64_t>(program->operations[1].id));
            } else if (array_index_assignment_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       argument.integer_value ==
                           static_cast<int64_t>(program->operations[1].id));
            } else {
            if (local_input_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_INPUT);
            } else if (local_literal_fixture) {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_JSON);
            } else {
                assert(argument.kind == VJ_WORKFLOW_ARGUMENT_OPERATION_RESULT &&
                       argument.integer_value == static_cast<int64_t>(operation.id - 1));
            }
            }
        }
    }

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr,
        local_input_fixture ? resolve_local_payload : nullptr,
        emit_output, emit_publish, emit_artifact, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result =
        vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED);
    size_t expected_output_count = 1;
    if (local_input_fixture || local_literal_fixture || local_object_member_fixture ||
        object_member_assignment_fixture ||
        array_index_assignment_fixture ||
        scalar_member_assignment_fixture ||
        scalar_array_index_assignment_fixture ||
        compound_operator_fixture ||
        mutable_local_fixture || mutable_aggregate_fixture) {
        expected_output_count = 1;
    } else if (aggregate_generic_fixture) {
        expected_output_count = 3;
    } else if (scalar_generic_fixture) {
        expected_output_count = 2;
    } else if (schema_result_fixture) {
        expected_output_count = 2;
    }
    assert(host.output_count == expected_output_count &&
           host.publish_count == (namespace_fixture || schema_result_fixture ||
                                  object_member_assignment_fixture ||
                                  array_index_assignment_fixture ||
                                  scalar_member_assignment_fixture ||
                                  scalar_array_index_assignment_fixture ||
                                  compound_operator_fixture ? 0 : 1) &&
           host.artifact_count == (namespace_fixture || schema_result_fixture ||
                                   object_member_assignment_fixture ||
                                   array_index_assignment_fixture ||
                                   compound_operator_fixture ? 0 : 1));
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
