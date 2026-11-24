#include "doctest/doctest.h"
#include "vj/json_value_host.hpp"

using namespace vj::engine::cpp;

TEST_CASE("JSON numbers use shortest round-trip Float encoding") {
    IRType value{}, field{}, unit{}, boolean{}, integer{}, floating{}, text{}, array{}, object{};
    unit.kind = IR_TYPE_VOID;
    boolean.kind = IR_TYPE_I1;
    integer.kind = IR_TYPE_I64;
    floating.kind = IR_TYPE_F64;
    text.kind = IR_TYPE_STRING;

    char value_name[] = "JsonValue";
    char field_name[] = "JsonField";
    char module_path[] = "std/jsonValue.vj";
    value.kind = IR_TYPE_STRUCT;
    value.is_checked_variant = true;
    value.name = value_name;
    value.name_length = 9;
    value.defining_module_path = module_path;
    value.has_declaration_offset = true;
    value.declaration_offset = 7;
    field.kind = IR_TYPE_STRUCT;
    field.name = field_name;
    field.name_length = 9;
    field.defining_module_path = module_path;
    field.has_declaration_offset = true;
    field.declaration_offset = 8;
    char key_name[] = "key";
    char field_value_name[] = "value";
    char* field_names[]{field_value_name, key_name};
    IRType* field_types[]{&value, &text};
    field.struct_type.field_count = 2;
    field.struct_type.field_names = field_names;
    field.struct_type.field_types = field_types;
    array.kind = IR_TYPE_ARRAY;
    array.array.element_type = &value;
    object.kind = IR_TYPE_ARRAY;
    object.array.element_type = &field;

    char null_name[] = "Null";
    char bool_name[] = "Bool";
    char integer_name[] = "Integer";
    char float_name[] = "Float";
    char string_name[] = "String";
    char array_name[] = "Array";
    char object_name[] = "Object";
    IRCheckedVariantAlternative alternatives[]{
        {31, null_name, &unit}, {9, bool_name, &boolean},
        {5, integer_name, &integer}, {-2, float_name, &floating},
        {77, string_name, &text}, {23, array_name, &array},
        {16, object_name, &object},
    };
    value.checked_variants = alternatives;
    value.checked_variant_count = 7;

    const IRType* root = &value;
    std::string error;
    std::unordered_map<const IRType*, std::uint32_t> ids;
    const auto graph = CheckedTypeGraph::capture(std::span(&root, 1), error, &ids);
    REQUIRE((graph));
    ValueStore values;
    const auto layouts = CheckedAggregateLayouts::bind(*graph, values, error);
    REQUIRE((layouts));
    const auto codec = JsonValueHost::bind_checked(
        ids.at(&value), ids.at(&field), *graph, *layouts, values, error);
    REQUIRE((codec));

    constexpr std::string_view input = "9223372036854775808";
    const auto input_value = values.make_string(input, error);
    REQUIRE((input_value));
    VjValue parsed{};
    REQUIRE((codec->parse(values, *input_value, parsed, error) == VJ_STATUS_OK));
    VjValue serialized{};
    REQUIRE((codec->stringify(values, parsed, serialized, error) == VJ_STATUS_OK));
    const auto output = values.string_view(serialized, error);
    REQUIRE((output));
    CHECK(*output == "9.223372036854776e+18");

    constexpr std::string_view negative_zero_input = "-0.0";
    const auto negative_zero_text = values.make_string(negative_zero_input, error);
    REQUIRE((negative_zero_text));
    VjValue negative_zero{};
    REQUIRE((codec->parse(values, *negative_zero_text, negative_zero, error) == VJ_STATUS_OK));
    VjValue negative_zero_serialized{};
    REQUIRE((codec->stringify(values, negative_zero, negative_zero_serialized, error) == VJ_STATUS_OK));
    const auto negative_zero_output = values.string_view(negative_zero_serialized, error);
    REQUIRE((negative_zero_output));
    CHECK(*negative_zero_output == "-0.0");

    for (const auto& [input, expected] : {
             std::pair{"1e-5", "0.00001"},
             std::pair{"1e-4", "0.0001"},
             std::pair{"1e-6", "1e-6"},
             std::pair{"1e-7", "1e-7"},
             std::pair{"1e15", "1000000000000000.0"},
             std::pair{"1.25e15", "1250000000000000.0"},
             std::pair{"1.234567890123456e15", "1234567890123456.0"},
             std::pair{"1e16", "1e+16"},
             std::pair{"1.25e-5", "0.0000125"},
             std::pair{"1.2345e-5", "0.000012345"},
             std::pair{"-1.25e-5", "-0.0000125"},
             std::pair{"1e20", "1e+20"},
             std::pair{"1e21", "1e+21"},
         }) {
        const auto number_input = values.make_string(input, error);
        REQUIRE((number_input));
        VjValue number{};
        REQUIRE((codec->parse(values, *number_input, number, error) == VJ_STATUS_OK));
        VjValue encoded{};
        REQUIRE((codec->stringify(values, number, encoded, error) == VJ_STATUS_OK));
        const auto output_text = values.string_view(encoded, error);
        REQUIRE((output_text));
        CHECK(*output_text == expected);
    }
}
