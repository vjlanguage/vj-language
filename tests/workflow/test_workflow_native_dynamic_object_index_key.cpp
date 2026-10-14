#include "vj/workflow_native.hpp"
#include "dynamic_input_test_helpers.h"

#include <cassert>
#include <cstring>

extern "C" const VjWorkflowNativeProgram* vj_workflow_native_generated_program(void);

namespace {

struct Host {
    size_t input_count = 0;
    size_t output_count = 0;
};

bool resolve_input(void* raw_context, const char* name, size_t name_length,
                  const char* type_name, size_t type_name_length,
                  VjWorkflowArgumentSpec* out_value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || out_value == nullptr || name == nullptr || type_name == nullptr) {
        return false;
    }
    *out_value = VjWorkflowArgumentSpec{};
    if (name_length == 7 && std::memcmp(name, "payload", 7) == 0 &&
        type_name_length == 6 && std::memcmp(type_name, "object", 6) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_JSON;
        out_value->string_value =
            "{\"history\":[{\"payload\":{\"customer\":{\"value\":42}}}],"
            "\"deepHistory\":[{\"items\":[{\"rows\":[{\"pages\":[{\"tiers\":[{\"ranks\":[{\"levels\":[{\"bands\":[{\"strands\":[{\"heights\":[{\"depths\":[{\"payload\":{\"customer\":{\"value\":55}}}]}]}]}]}]}]}]}]}]}],"
            "\"customer\":[{\"value\":43}],"
            "\"cube\":[[[{\"value\":44}]]],"
            "\"nested\":{\"items\":[{\"value\":45}]},"
            "\"deepNested\":{\"items\":[[[{\"value\":46}]]]}}";
        out_value->string_length = std::strlen(out_value->string_value);
        static const char corrected_payload[] = R"JSON({"history":[{"payload":{"customer":{"value":42}}}],"deepHistory":[{"items":[{"rows":[{"pages":[{"tiers":[{"ranks":[{"levels":[{"bands":[{"strands":[{"widths":[{"lengths":[{"depthTwos":[{"depthThrees":[{"depthFours":[{"depthFives":[{"depthSixes":[{"depthSevens":[{"depthEights":[{"depthNines":[{"depthTens":[{"depthElevens":[{"depthTwelves":[{"depthThirteens":[{"depthFourteens":[{"depthFifteens":[{"depthSixteens":[{"depthSeventeens":[{"depthEighteens":[{"depthNineteens":[{"depthTwenties":[{"depthTwentyOnes":[{"depthTwentyTwos":[{"depthTwentyThrees":[{"depthTwentyFours":[{"depthTwentyFives":[{"depthTwentySixes":[{"depthTwentySevens":[{"depthTwentyEights":[{"depthTwentyNines":[{"depthThirties":[{"depthThirtyOnes":[{"depthThirtyTwos":[{"heights":[{"depths":[{"payload":{"customer":{"value":88}}}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}]}],"payload":{"customer":{"value":53}}}]}]}]}]}]}],"payload":{"customer":{"value":47}}}]}]}],"customer":[{"value":43}],"cube":[[[{"value":44}]]],"nested":{"items":[{"value":45}]},"deepNested":{"items":[[[{"value":46}]]]}})JSON";
        out_value->string_value = corrected_payload;
        out_value->string_length = std::strlen(corrected_payload);
    } else if (name_length == 8 && std::memcmp(name, "position", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "field", 5) == 0 &&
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
    } else if (name_length == 5 && std::memcmp(name, "layer", 5) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 6 && std::memcmp(name, "column", 6) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 4 && std::memcmp(name, "page", 4) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 4 && std::memcmp(name, "tier", 4) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 4 && std::memcmp(name, "rank", 4) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "level", 5) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 4 && std::memcmp(name, "band", 4) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 6 && std::memcmp(name, "strand", 6) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "depth", 5) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 6 && std::memcmp(name, "height", 6) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 5 && std::memcmp(name, "width", 5) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 6 && std::memcmp(name, "length", 6) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 8 && std::memcmp(name, "depthTwo", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 10 && std::memcmp(name, "depthThree", 10) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 9 && std::memcmp(name, "depthFour", 9) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 9 && std::memcmp(name, "depthFive", 9) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 8 && std::memcmp(name, "depthSix", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 10 && std::memcmp(name, "depthSeven", 10) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 10 && std::memcmp(name, "depthEight", 10) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 9 && std::memcmp(name, "depthNine", 9) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 8 && std::memcmp(name, "depthTen", 8) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 11 && std::memcmp(name, "depthEleven", 11) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 11 && std::memcmp(name, "depthTwelve", 11) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 13 && std::memcmp(name, "depthThirteen", 13) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 13 && std::memcmp(name, "depthFourteen", 13) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 12 && std::memcmp(name, "depthFifteen", 12) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 12 && std::memcmp(name, "depthSixteen", 12) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 14 && std::memcmp(name, "depthSeventeen", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 13 && std::memcmp(name, "depthEighteen", 13) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 13 && std::memcmp(name, "depthNineteen", 13) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 11 && std::memcmp(name, "depthTwenty", 11) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
        } else if (name_length == 14 && std::memcmp(name, "depthTwentyOne", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 14 && std::memcmp(name, "depthTwentyTwo", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 16 && std::memcmp(name, "depthTwentyThree", 16) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 15 && std::memcmp(name, "depthTwentyFour", 15) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 15 && std::memcmp(name, "depthTwentyFive", 15) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 14 && std::memcmp(name, "depthTwentySix", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 16 && std::memcmp(name, "depthTwentySeven", 16) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 16 && std::memcmp(name, "depthTwentyEight", 16) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 15 && std::memcmp(name, "depthTwentyNine", 15) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 11 && std::memcmp(name, "depthThirty", 11) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 14 && std::memcmp(name, "depthThirtyOne", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else if (name_length == 14 && std::memcmp(name, "depthThirtyTwo", 14) == 0 &&
               type_name_length == 3 && std::memcmp(type_name, "int", 3) == 0) {
        out_value->kind = VJ_WORKFLOW_ARGUMENT_INTEGER;
        out_value->integer_value = 0;
    } else {
        return false;
    }
    ++host->input_count;
    return true;
}

bool emit_output(void* raw_context, const char* name, size_t name_length,
                 const VjWorkflowArgumentSpec* value) {
    auto* host = static_cast<Host*>(raw_context);
    if (host == nullptr || value == nullptr || name == nullptr ||
        value->kind != VJ_WORKFLOW_ARGUMENT_JSON || value->string_value == nullptr) return false;
    if (name_length == 8 && std::memcmp(name, "selected", 8) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "42", 2) != 0) {
            return false;
        }
    } else if (name_length == 21 && std::memcmp(name, "selectedIndexedTriple", 21) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "47", 2) != 0) {
            return false;
        }
    } else if (name_length == 19 && std::memcmp(name, "selectedIndexedNona", 19) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "53", 2) != 0) {
            return false;
        }
    } else if (name_length == 19 && std::memcmp(name, "selectedIndexedDeca", 19) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "88", 2) != 0) {
            return false;
        }
    } else if (name_length == 16 && std::memcmp(name, "selectedKeyFirst", 16) == 0) {
        if (value->string_length != 12 ||
            std::memcmp(value->string_value, "{\"value\":43}", 12) != 0) return false;
    } else if (name_length == 22 && std::memcmp(name, "selectedKeyFirstNested", 22) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "44", 2) != 0) {
            return false;
        }
    } else if (name_length == 25 && std::memcmp(name, "selectedKeyFirstContainer", 25) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "45", 2) != 0) {
            return false;
        }
    } else if (name_length == 31 &&
               std::memcmp(name, "selectedKeyFirstContainerNested", 31) == 0) {
        if (value->string_length != 2 || std::memcmp(value->string_value, "46", 2) != 0) {
            return false;
        }
    } else {
        return false;
    }
    ++host->output_count;
    return true;
}

}  // namespace

int main() {
    const VjWorkflowNativeProgram* program = vj_workflow_native_generated_program();
    assert(program != nullptr && program->abi_version == VJ_WORKFLOW_NATIVE_ABI_VERSION &&
           program->operation_count == 8);
    const VjWorkflowNativeOperation& output = program->operations[0];
    assert(output.kind == VJ_WORKFLOW_OPERATION_OUTPUT && output.argument_count == 1 &&
           output.arguments != nullptr);
    const VjWorkflowArgumentSpec& argument = output.arguments[0];
    assert_dynamic_input_shape(argument, 2, "history", "value");
    assert_dynamic_input_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                                  "position", nullptr);
    assert_dynamic_input_selector(argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                                  "field", "payload");
    const VjWorkflowNativeOperation& indexed_triple_output = program->operations[1];
    assert(indexed_triple_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           indexed_triple_output.argument_count == 1 && indexed_triple_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& indexed_triple_argument = indexed_triple_output.arguments[0];
    assert_dynamic_input_shape(indexed_triple_argument, 4, "deepHistory", "value");
    assert_dynamic_input_selector(indexed_triple_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr);
    assert_dynamic_input_selector(indexed_triple_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", "items");
    assert_dynamic_input_selector(indexed_triple_argument, 2,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", "rows");
    assert_dynamic_input_selector(indexed_triple_argument, 3,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload");
    const VjWorkflowNativeOperation& indexed_nona_output = program->operations[2];
    assert(indexed_nona_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           indexed_nona_output.argument_count == 1 && indexed_nona_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& indexed_nona_argument = indexed_nona_output.arguments[0];
    assert_dynamic_input_shape(indexed_nona_argument, 10, "deepHistory", "value");
    assert_dynamic_input_selector(indexed_nona_argument, 7,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "band", "bands");
    assert_dynamic_input_selector(indexed_nona_argument, 8,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "strand", "strands");
    assert_dynamic_input_selector(indexed_nona_argument, 9,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload");
    const VjWorkflowNativeOperation& indexed_deca_output = program->operations[3];
    assert(indexed_deca_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           indexed_deca_output.argument_count == 1 && indexed_deca_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& indexed_deca_argument = indexed_deca_output.arguments[0];
    assert_dynamic_input_shape(indexed_deca_argument, 45, "deepHistory", "value");
    assert_dynamic_input_selector(indexed_deca_argument, 9,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "width", "widths");
    assert_dynamic_input_selector(indexed_deca_argument, 10,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "length", "lengths");
    assert_dynamic_input_selector(indexed_deca_argument, 11,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwo", "depthTwos");
    assert_dynamic_input_selector(indexed_deca_argument, 12,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThree", "depthThrees");
    assert_dynamic_input_selector(indexed_deca_argument, 13,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFour", "depthFours");
    assert_dynamic_input_selector(indexed_deca_argument, 14,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFive", "depthFives");
    assert_dynamic_input_selector(indexed_deca_argument, 15,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSix", "depthSixes");
    assert_dynamic_input_selector(indexed_deca_argument, 16,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSeven", "depthSevens");
    assert_dynamic_input_selector(indexed_deca_argument, 17,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEight", "depthEights");
    assert_dynamic_input_selector(indexed_deca_argument, 18,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthNine", "depthNines");
    assert_dynamic_input_selector(indexed_deca_argument, 19,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTen", "depthTens");
    assert_dynamic_input_selector(indexed_deca_argument, 20,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEleven", "depthElevens");
    assert_dynamic_input_selector(indexed_deca_argument, 21,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwelve", "depthTwelves");
    assert_dynamic_input_selector(indexed_deca_argument, 22,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirteen", "depthThirteens");
    assert_dynamic_input_selector(indexed_deca_argument, 23,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFourteen", "depthFourteens");
    assert_dynamic_input_selector(indexed_deca_argument, 24,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthFifteen", "depthFifteens");
    assert_dynamic_input_selector(indexed_deca_argument, 25,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSixteen", "depthSixteens");
    assert_dynamic_input_selector(indexed_deca_argument, 26,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthSeventeen", "depthSeventeens");
    assert_dynamic_input_selector(indexed_deca_argument, 27,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthEighteen", "depthEighteens");
    assert_dynamic_input_selector(indexed_deca_argument, 28,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthNineteen", "depthNineteens");
    assert_dynamic_input_selector(indexed_deca_argument, 29,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwenty", "depthTwenties");
    assert_dynamic_input_selector(indexed_deca_argument, 30,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyOne", "depthTwentyOnes");
    assert_dynamic_input_selector(indexed_deca_argument, 31,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyTwo", "depthTwentyTwos");
    assert_dynamic_input_selector(indexed_deca_argument, 32,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyThree", "depthTwentyThrees");
    assert_dynamic_input_selector(indexed_deca_argument, 33,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyFour", "depthTwentyFours");
    assert_dynamic_input_selector(indexed_deca_argument, 34,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyFive", "depthTwentyFives");
    assert_dynamic_input_selector(indexed_deca_argument, 35,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentySix", "depthTwentySixes");
    assert_dynamic_input_selector(indexed_deca_argument, 36,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentySeven", "depthTwentySevens");
    assert_dynamic_input_selector(indexed_deca_argument, 37,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyEight", "depthTwentyEights");
    assert_dynamic_input_selector(indexed_deca_argument, 38,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthTwentyNine", "depthTwentyNines");
    assert_dynamic_input_selector(indexed_deca_argument, 39,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirty", "depthThirties");
    assert_dynamic_input_selector(indexed_deca_argument, 40,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirtyOne", "depthThirtyOnes");
    assert_dynamic_input_selector(indexed_deca_argument, 41,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depthThirtyTwo", "depthThirtyTwos");
    assert_dynamic_input_selector(indexed_deca_argument, 42,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "height", "heights");
    assert_dynamic_input_selector(indexed_deca_argument, 43,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "depth", "depths");
    assert_dynamic_input_selector(indexed_deca_argument, 44,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload");
    const VjWorkflowNativeOperation& key_first_output = program->operations[4];
    assert(key_first_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           key_first_output.argument_count == 1 && key_first_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& key_first_argument = key_first_output.arguments[0];
    assert_dynamic_input_shape(key_first_argument, 2);
    assert_dynamic_input_selector(key_first_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", nullptr);
    assert_dynamic_input_selector(key_first_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr);
    const VjWorkflowNativeOperation& nested_key_first_output = program->operations[5];
    assert(nested_key_first_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           nested_key_first_output.argument_count == 1 &&
           nested_key_first_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& nested_key_first_argument =
        nested_key_first_output.arguments[0];
    assert_dynamic_input_shape(nested_key_first_argument, 4, nullptr, "value");
    assert_dynamic_input_selector(nested_key_first_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "nestedField", nullptr);
    assert_dynamic_input_selector(nested_key_first_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr);
    assert_dynamic_input_selector(nested_key_first_argument, 2,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", nullptr);
    assert_dynamic_input_selector(nested_key_first_argument, 3,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", nullptr);
    const VjWorkflowNativeOperation& container_key_first_output = program->operations[6];
    assert(container_key_first_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           container_key_first_output.argument_count == 1 &&
           container_key_first_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& container_key_first_argument =
        container_key_first_output.arguments[0];
    assert_dynamic_input_shape(container_key_first_argument, 2, nullptr, "value");
    assert_dynamic_input_selector(container_key_first_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "containerField", nullptr);
    assert_dynamic_input_selector(container_key_first_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "items");
    const VjWorkflowNativeOperation& nested_container_key_first_output = program->operations[7];
    assert(nested_container_key_first_output.kind == VJ_WORKFLOW_OPERATION_OUTPUT &&
           nested_container_key_first_output.argument_count == 1 &&
           nested_container_key_first_output.arguments != nullptr);
    const VjWorkflowArgumentSpec& nested_container_key_first_argument =
        nested_container_key_first_output.arguments[0];
    assert_dynamic_input_shape(nested_container_key_first_argument, 4, nullptr, "value");
    assert_dynamic_input_selector(nested_container_key_first_argument, 0,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                                  "deepContainerField", nullptr);
    assert_dynamic_input_selector(nested_container_key_first_argument, 1,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", "items");
    assert_dynamic_input_selector(nested_container_key_first_argument, 2,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "layer", nullptr);
    assert_dynamic_input_selector(nested_container_key_first_argument, 3,
                                  VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", nullptr);
    const auto assert_selector = [](const VjWorkflowArgumentSpec& value, size_t index,
                                    VjWorkflowDynamicSelectorKind kind,
                                    const char* name, const char* path) {
        assert(value.dynamic_input_selectors != nullptr &&
               index < value.dynamic_input_selector_count);
        const VjWorkflowDynamicSelectorSpec& selector = value.dynamic_input_selectors[index];
        assert(selector.kind == kind && selector.input_name_length == std::strlen(name) &&
               std::memcmp(selector.input_name, name, selector.input_name_length) == 0);
        if (path == nullptr) {
            assert(selector.member_path == nullptr && selector.member_path_length == 0);
        } else {
            assert(selector.member_path != nullptr &&
                   selector.member_path_length == std::strlen(path) &&
                   std::memcmp(selector.member_path, path, selector.member_path_length) == 0);
        }
    };
    assert(argument.kind == VJ_WORKFLOW_ARGUMENT_DYNAMIC_MEMBER_INPUT &&
           argument.member_path_length == 7 && argument.dynamic_input_selector_count == 2);
    assert_selector(argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "position", nullptr);
    assert_selector(argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "field", "payload");
    assert(indexed_triple_argument.dynamic_input_selector_count == 4);
    assert_selector(indexed_triple_argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "position", nullptr);
    assert_selector(indexed_triple_argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "layer", "items");
    assert_selector(indexed_triple_argument, 2, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "column", "rows");
    assert_selector(indexed_triple_argument, 3, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "field", "payload");
    assert(indexed_nona_argument.dynamic_input_selector_count == 10);
    assert_selector(indexed_nona_argument, 7, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "band", "bands");
    assert_selector(indexed_nona_argument, 8, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "strand", "strands");
    assert_selector(indexed_nona_argument, 9, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "field", "payload");
    assert(indexed_deca_argument.dynamic_input_selector_count == 45);
    assert_selector(indexed_deca_argument, 9, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "width", "widths");
    assert_selector(indexed_deca_argument, 10, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "length", "lengths");
    assert_selector(indexed_deca_argument, 11, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwo", "depthTwos");
    assert_selector(indexed_deca_argument, 12, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthThree", "depthThrees");
    assert_selector(indexed_deca_argument, 13, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthFour", "depthFours");
    assert_selector(indexed_deca_argument, 14, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthFive", "depthFives");
    assert_selector(indexed_deca_argument, 15, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthSix", "depthSixes");
    assert_selector(indexed_deca_argument, 16, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthSeven", "depthSevens");
    assert_selector(indexed_deca_argument, 17, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthEight", "depthEights");
    assert_selector(indexed_deca_argument, 18, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthNine", "depthNines");
    assert_selector(indexed_deca_argument, 19, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTen", "depthTens");
    assert_selector(indexed_deca_argument, 20, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthEleven", "depthElevens");
    assert_selector(indexed_deca_argument, 21, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwelve", "depthTwelves");
    assert_selector(indexed_deca_argument, 22, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthThirteen", "depthThirteens");
    assert_selector(indexed_deca_argument, 23, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthFourteen", "depthFourteens");
    assert_selector(indexed_deca_argument, 24, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthFifteen", "depthFifteens");
    assert_selector(indexed_deca_argument, 25, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthSixteen", "depthSixteens");
    assert_selector(indexed_deca_argument, 26, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthSeventeen", "depthSeventeens");
    assert_selector(indexed_deca_argument, 27, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthEighteen", "depthEighteens");
    assert_selector(indexed_deca_argument, 28, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthNineteen", "depthNineteens");
    assert_selector(indexed_deca_argument, 29, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwenty", "depthTwenties");
    assert_selector(indexed_deca_argument, 30, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyOne", "depthTwentyOnes");
    assert_selector(indexed_deca_argument, 31, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyTwo", "depthTwentyTwos");
    assert_selector(indexed_deca_argument, 32, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyThree", "depthTwentyThrees");
    assert_selector(indexed_deca_argument, 33, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyFour", "depthTwentyFours");
    assert_selector(indexed_deca_argument, 34, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyFive", "depthTwentyFives");
    assert_selector(indexed_deca_argument, 35, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentySix", "depthTwentySixes");
    assert_selector(indexed_deca_argument, 36, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentySeven", "depthTwentySevens");
    assert_selector(indexed_deca_argument, 37, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyEight", "depthTwentyEights");
    assert_selector(indexed_deca_argument, 38, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthTwentyNine", "depthTwentyNines");
    assert_selector(indexed_deca_argument, 39, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthThirty", "depthThirties");
    assert_selector(indexed_deca_argument, 40, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthThirtyOne", "depthThirtyOnes");
    assert_selector(indexed_deca_argument, 41, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depthThirtyTwo", "depthThirtyTwos");
    assert_selector(indexed_deca_argument, 42, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "height", "heights");
    assert_selector(indexed_deca_argument, 43, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "depth", "depths");
    assert_selector(indexed_deca_argument, 44, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "field", "payload");
    assert(key_first_argument.dynamic_input_selector_count == 2);
    assert_selector(key_first_argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "field", nullptr);
    assert_selector(key_first_argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "position", nullptr);
    assert(nested_key_first_argument.dynamic_input_selector_count == 4);
    assert_selector(nested_key_first_argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "nestedField", nullptr);
    assert_selector(nested_key_first_argument, 3, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "column", nullptr);
    assert(container_key_first_argument.dynamic_input_selector_count == 2);
    assert_selector(container_key_first_argument, 0, VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY,
                    "containerField", nullptr);
    assert_selector(container_key_first_argument, 1, VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER,
                    "position", "items");
    assert(nested_container_key_first_argument.dynamic_input_selector_count == 4);
    assert_selector(nested_container_key_first_argument, 0,
                    VJ_WORKFLOW_DYNAMIC_SELECTOR_STRING_KEY, "deepContainerField", nullptr);
    assert_selector(nested_container_key_first_argument, 3,
                    VJ_WORKFLOW_DYNAMIC_SELECTOR_INTEGER, "column", nullptr);

    Host host;
    const VjWorkflowHostCallbacks callbacks{
        nullptr, nullptr, &host, nullptr, nullptr, resolve_input,
        emit_output, nullptr, nullptr, nullptr};
    VjWorkflowNativeInstance* instance =
        vj_workflow_native_instance_create(program, 1, &callbacks);
    assert(instance != nullptr);
    const VjWorkflowNativeExecutionResult result = vj_workflow_native_instance_start(instance);
    assert(result.status == VJ_WORKFLOW_RUNTIME_SUCCEEDED &&
           result.failed_operation_id == VJ_WORKFLOW_INVALID_ID && host.input_count == 81 &&
           host.output_count == 8);
    vj_workflow_native_instance_destroy(instance);
    return 0;
}
