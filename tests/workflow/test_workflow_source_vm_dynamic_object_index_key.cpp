#include "../parser/llstar_test_helpers.h"
#include "vj/bytecode.hpp"
#include "vj/ir_builder.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/vm.hpp"
#include "vj/workflow_compiler.hpp"
#include "vj/workflow_vm.hpp"

#include <cassert>
#include <cstring>
#include <string>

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
    size_t input_count = 0;
    size_t activity_count = 0;
    size_t output_count = 0;
    std::string payload_json;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || type_name == nullptr || out_value == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        const auto wrap_array = [](const char* key, const std::string& child) {
            return std::string("{\"") + key + "\":[" + child + "]}";
        };
        std::string deca = "{\"payload\":{\"customer\":{\"value\":88}}}";
        const char* deca_path[] = {
            "depths", "heights", "depthThirtyTwos", "depthThirtyOnes", "depthThirties",
            "depthTwentyNines", "depthTwentyEights", "depthTwentySevens",
            "depthTwentySixes", "depthTwentyFives", "depthTwentyFours",
            "depthTwentyThrees", "depthTwentyTwos", "depthTwentyOnes", "depthTwenties",
            "depthNineteens", "depthEighteens", "depthSeventeens", "depthSixteens",
            "depthFifteens", "depthFourteens", "depthThirteens", "depthTwelves",
            "depthElevens", "depthTens", "depthNines", "depthEights", "depthSevens",
            "depthSixes", "depthFives", "depthFours", "depthThrees", "depthTwos",
            "lengths"};
        for (const char* component : deca_path) deca = wrap_array(component, deca);
        std::string nona =
            "{\"payload\":{\"customer\":{\"value\":53}},\"widths\":[" + deca + "]}";
        const char* nona_path[] = {"strands", "bands", "levels", "ranks", "tiers"};
        for (const char* component : nona_path) nona = wrap_array(component, nona);
        std::string row =
            "{\"payload\":{\"customer\":{\"value\":47}},\"pages\":[" + nona + "]}";
        host->payload_json = wrap_array("deepHistory", wrap_array("items", wrap_array("rows", row)));
        host->payload_json.pop_back();
        host->payload_json +=
            ",\"history\":[{\"payload\":{\"customer\":{\"value\":42}}}],"
            "\"customer\":[{\"value\":43}],"
            "\"cube\":[[[{\"value\":44}]]],"
            "\"nested\":{\"items\":[{\"value\":45}]},"
            "\"deepNested\":{\"items\":[[[{\"value\":46}]]]}}";
        const char* value = host->payload_json.c_str();
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value = value;
        out_value->string_length = std::strlen(value);
    } else if (type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if ((name_length == 5 && std::memcmp(name, "field", 5) == 0) &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "customer";
        out_value->string_length = 8;
    } else if (name_length == 11 && std::memcmp(name, "nestedField", 11) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "cube";
        out_value->string_length = 4;
    } else if (name_length == 14 && std::memcmp(name, "containerField", 14) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "nested";
        out_value->string_length = 6;
    } else if (name_length == 18 && std::memcmp(name, "deepContainerField", 18) == 0 &&
               type_name_length == 6 && std::memcmp(type_name, "string", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_STRING;
        out_value->string_value = "deepNested";
        out_value->string_length = 10;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool execute_activity(void* raw_context, const VjWorkflowOperationSpec* operation,
                      const VjWorkflowActivitySpec* activity,
                      const VjWorkflowArgumentSpec* arguments, size_t argument_count,
                      VjWorkflowArgumentSpec* out_result) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || operation == nullptr || activity == nullptr ||
        arguments == nullptr || argument_count != 1 || out_result != nullptr ||
        operation->binding_length != std::strlen("consumeIndexedDeca") ||
        std::memcmp(operation->binding, "consumeIndexedDeca", operation->binding_length) != 0 ||
        arguments[0].kind != VJ_WORKFLOW_ARGUMENT_JSON || arguments[0].string_value == nullptr ||
        arguments[0].string_length != 2 || std::memcmp(arguments[0].string_value, "88", 2) != 0) {
        return false;
    }
    ++host->activity_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || name == nullptr || value == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) {
        return false;
    }
    const char* expected = nullptr;
    size_t expected_length = 0;
    if (name_length == 8 && std::memcmp(name, "selected", 8) == 0) {
        expected = "42";
        expected_length = 2;
    } else if (name_length == 21 && std::memcmp(name, "selectedIndexedTriple", 21) == 0) {
        expected = "47";
        expected_length = 2;
    } else if (name_length == 19 && std::memcmp(name, "selectedIndexedNona", 19) == 0) {
        expected = "53";
        expected_length = 2;
    } else if (name_length == 19 && std::memcmp(name, "selectedIndexedDeca", 19) == 0) {
        expected = "88";
        expected_length = 2;
    } else if (name_length == 16 && std::memcmp(name, "selectedKeyFirst", 16) == 0) {
        expected = "{\"value\":43}";
        expected_length = 12;
    } else if (name_length == 22 && std::memcmp(name, "selectedKeyFirstNested", 22) == 0) {
        expected = "44";
        expected_length = 2;
    } else if (name_length == 25 && std::memcmp(name, "selectedKeyFirstContainer", 25) == 0) {
        expected = "45";
        expected_length = 2;
    } else if (name_length == 31 &&
               std::memcmp(name, "selectedKeyFirstContainerNested", 31) == 0) {
        expected = "46";
        expected_length = 2;
    } else {
        return false;
    }
    if (value->string_length != expected_length ||
        std::memcmp(value->string_value, expected, expected_length) != 0) {
        return false;
    }
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const char* source =
        "activity consumeIndexedDeca(value: any) effect external;\n"
        "func release() {\n"
        "  input payload: object\n"
        "  input position: int\n"
        "  input field: string\n"
        "  input nestedField: string\n"
        "  input containerField: string\n"
        "  input deepContainerField: string\n"
        "  input layer: int\n"
        "  input column: int\n"
        "  input page: int\n"
        "  input tier: int\n"
        "  input rank: int\n"
        "  input level: int\n"
        "  input band: int\n"
        "  input strand: int\n"
        "  input depth: int\n"
        "  input height: int\n"
        "  input width: int\n"
        "  input length: int\n"
        "  input depthTwo: int\n"
        "  input depthThree: int\n"
        "  input depthFour: int\n"
        "  input depthFive: int\n"
        "  input depthSix: int\n"
        "  input depthSeven: int\n"
        "  input depthEight: int\n"
        "  input depthNine: int\n"
        "  input depthTen: int\n"
        "  input depthEleven: int\n"
        "  input depthTwelve: int\n"
        "  input depthThirteen: int\n"
        "  input depthFourteen: int\n"
        "  input depthFifteen: int\n"
        "  input depthSixteen: int\n"
        "  input depthSeventeen: int\n"
        "  input depthEighteen: int\n"
        "  input depthNineteen: int\n"
        "  input depthTwenty: int\n"
        "  input depthTwentyOne: int\n"
        "  input depthTwentyTwo: int\n"
        "  input depthTwentyThree: int\n"
        "  input depthTwentyFour: int\n"
        "  input depthTwentyFive: int\n"
        "  input depthTwentySix: int\n"
        "  input depthTwentySeven: int\n"
        "  input depthTwentyEight: int\n"
        "  input depthTwentyNine: int\n"
        "  input depthThirty: int\n"
        "  input depthThirtyOne: int\n"
        "  input depthThirtyTwo: int\n"
        "  consumeIndexedDeca(payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand].widths[width].lengths[length].depthTwos[depthTwo].depthThrees[depthThree].depthFours[depthFour].depthFives[depthFive].depthSixes[depthSix].depthSevens[depthSeven].depthEights[depthEight].depthNines[depthNine].depthTens[depthTen].depthElevens[depthEleven].depthTwelves[depthTwelve].depthThirteens[depthThirteen].depthFourteens[depthFourteen].depthFifteens[depthFifteen].depthSixteens[depthSixteen].depthSeventeens[depthSeventeen].depthEighteens[depthEighteen].depthNineteens[depthNineteen].depthTwenties[depthTwenty].depthTwentyOnes[depthTwentyOne].depthTwentyTwos[depthTwentyTwo].depthTwentyThrees[depthTwentyThree].depthTwentyFours[depthTwentyFour].depthTwentyFives[depthTwentyFive].depthTwentySixes[depthTwentySix].depthTwentySevens[depthTwentySeven].depthTwentyEights[depthTwentyEight].depthTwentyNines[depthTwentyNine].depthThirties[depthThirty].depthThirtyOnes[depthThirtyOne].depthThirtyTwos[depthThirtyTwo].heights[height].depths[depth].payload[field].value);\n"
        "  output selected from payload.history[position].payload[field].value;\n"
        "  output selectedIndexedTriple from payload.deepHistory[position].items[layer].rows[column].payload[field].value;\n"
        "  output selectedIndexedNona from payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand].payload[field].value;\n"
        "  output selectedIndexedDeca from payload.deepHistory[position].items[layer].rows[column].pages[page].tiers[tier].ranks[rank].levels[level].bands[band].strands[strand].widths[width].lengths[length].depthTwos[depthTwo].depthThrees[depthThree].depthFours[depthFour].depthFives[depthFive].depthSixes[depthSix].depthSevens[depthSeven].depthEights[depthEight].depthNines[depthNine].depthTens[depthTen].depthElevens[depthEleven].depthTwelves[depthTwelve].depthThirteens[depthThirteen].depthFourteens[depthFourteen].depthFifteens[depthFifteen].depthSixteens[depthSixteen].depthSeventeens[depthSeventeen].depthEighteens[depthEighteen].depthNineteens[depthNineteen].depthTwenties[depthTwenty].depthTwentyOnes[depthTwentyOne].depthTwentyTwos[depthTwentyTwo].depthTwentyThrees[depthTwentyThree].depthTwentyFours[depthTwentyFour].depthTwentyFives[depthTwentyFive].depthTwentySixes[depthTwentySix].depthTwentySevens[depthTwentySeven].depthTwentyEights[depthTwentyEight].depthTwentyNines[depthTwentyNine].depthThirties[depthThirty].depthThirtyOnes[depthThirtyOne].depthThirtyTwos[depthThirtyTwo].heights[height].depths[depth].payload[field].value;\n"
        "  output selectedKeyFirst from payload[field][position];\n"
        "  output selectedKeyFirstNested from payload[nestedField][position][layer][column].value;\n"
        "  output selectedKeyFirstContainer from payload[containerField].items[position].value;\n"
        "  output selectedKeyFirstContainerNested from payload[deepContainerField].items[position][layer][column].value;\n"
        "}\n";
    Arena* arena = arena_create(64 * 1024);
    assert(arena != nullptr);
    ASTProgram* program = parse(arena, source);
    TypeContext* types = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    assert(types != nullptr && type_context_init(types, arena));
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, types, arena);
    assert(analyzer != nullptr && semantic_register_builtins(analyzer));
    assert(semantic_analyze(analyzer, program) && !analyzer->has_errors);
    IRBuilder* builder = ir_builder_create("workflow-vm-dynamic-object-index-key-deca");
    assert(builder != nullptr);
    ir_builder_set_excluded_function(builder, "release", 7);
    assert(ir_builder_build_program(builder, program, analyzer->symbol_table,
                                    analyzer->module_loader));
    BCModule* bytecode = bc_emit_module(ir_builder_get_module(builder));
    assert(bytecode != nullptr);
    VjWorkflowCompileResult compile{};
    VjWorkflowIr* workflow = vj_workflow_compile_program(program, "release", 7, &compile);
    assert(workflow != nullptr && compile.error == VJ_WORKFLOW_COMPILE_OK);
    VjVM* vm = vj_vm_create();
    assert(vm != nullptr && vj_vm_load_module(vm, bytecode) == VJ_RESULT_OK);
    Host host;
    VjWorkflowHostCallbacks callbacks{};
    callbacks.context = &host;
    callbacks.resolve_input = resolve_input;
    callbacks.execute_activity = execute_activity;
    callbacks.emit_output = emit_output;
    VjWorkflowVmInstance* instance = vj_workflow_vm_instance_create(vm, workflow, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowVmExecutionResult result = vj_workflow_vm_instance_start(instance);
    assert(result.workflow_status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           host.input_count > 46 && host.activity_count == 1 && host.output_count == 8);
    vj_workflow_vm_instance_destroy(instance);
    vj_vm_destroy(vm);
    vj_workflow_ir_destroy(workflow);
    bc_module_destroy(bytecode);
    ir_builder_destroy(builder);
    semantic_analyzer_destroy(analyzer);
    arena_destroy(arena);
    return 0;
}
