#include "doctest/doctest.h"
#include "vj/json_value_host.hpp"

using namespace vj::engine::cpp;

TEST_CASE("JsonValueHost matches the canonical JSON string escapes") {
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

    const std::string unicode_expected = std::string("\"café 🚀 ") +
        "\xe2\x80\xa8\xe2\x80\xa9\"";
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"("quote\" slash/ back\\")", R"("quote\" slash/ back\\")"},
        {R"("\u0000\u0001\u001f")", R"("\u0000\u0001\u001f")"},
        {R"("\u0008\u000c\u000a\u000d\u0009")", R"("\b\f\n\r\t")"},
        {R"("caf\u00e9 \uD83D\uDE80 \u2028\u2029")", unicode_expected},
        {R"("</script><>&")", R"("</script><>&")"},
    };
    for (const auto& [input, expected] : cases) {
        const auto input_value = values.make_string(input, error);
        REQUIRE((input_value));
        VjValue parsed{};
        REQUIRE((codec->parse(values, *input_value, parsed, error) == VJ_STATUS_OK));
        VjValue serialized{};
        REQUIRE((codec->stringify(values, parsed, serialized, error) == VJ_STATUS_OK));
        const auto output = values.string_view(serialized, error);
        REQUIRE((output));
        CHECK(*output == expected);
    }

    auto invalid_utf8 = values.make_string(std::string("\xc0\xaf", 2), error);
    REQUIRE((invalid_utf8));
    auto invalid_string = values.make_variant(codec->result_layout(), 77, *invalid_utf8, error);
    REQUIRE((invalid_string));
    VjValue unchanged{VJ_VALUE_INT, 0, 123};
    CHECK(codec->stringify(values, *invalid_string, unchanged, error) == VJ_STATUS_FAILED);
    CHECK(error == "JSON string contains invalid UTF-8");
    CHECK(unchanged.tag == VJ_VALUE_INT);
    CHECK(unchanged.payload == 123);
}
