#include "doctest/doctest.h"
#include "vj/component_json.hpp"
#include "vj/json_string.hpp"

using namespace vj::engine::cpp;

namespace {
CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result;
    result.kind = kind;
    for (const auto child : children) result.children.push_back(child);
    return result;
}
}

TEST_CASE("ComponentJson matches the canonical JSON string escapes") {
    std::string error;
    auto value = node(IR_TYPE_STRUCT, {5, 4, 1, 3, 2, 8, 7});
    value.name = "JsonValue";
    value.defining_module = "std/jsonValue.vj";
    value.has_declaration_offset = true;
    value.declaration_offset = 7;
    value.is_variant = true;
    value.field_names = {"String", "Float", "Null", "Integer", "Bool", "Object", "Array"};
    value.variant_tags = {77, -2, 31, 5, 9, 16, 23};
    auto field = node(IR_TYPE_STRUCT, {0, 5});
    field.field_names = {"value", "key"};
    field.name = "JsonField";
    field.defining_module = value.defining_module;
    field.has_declaration_offset = true;
    field.declaration_offset = 8;
    auto graph = CheckedTypeGraph::admit_owned({value, node(IR_TYPE_VOID), node(IR_TYPE_I1),
        node(IR_TYPE_I64), node(IR_TYPE_F64), node(IR_TYPE_STRING), field,
        node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {6})}, {0}, error);
    REQUIRE((graph));

    const auto value_word = *graph->identity(0);
    const auto field_word = *graph->identity(6);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 32, error);
    REQUIRE((layouts));
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap = std::make_shared<ComponentHeap>(shapes, 64, 4096);
    auto references = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->arena_id(), 17, heap,
        [](void* context, const CheckedValueLayouts& checked_shapes, std::uint32_t shape,
            VjValue reference, std::string& detail) {
            auto& owner = *static_cast<ComponentHeap*>(context);
            return owner.shapes().get() == &checked_shapes && owner.validate(shape, reference, detail);
        }});
    auto roots = std::make_shared<ConstructionRoots>(references);
    const std::uint32_t words[]{value_word};
    std::shared_ptr<ComponentFrame> frame(ComponentFrame::create(
        ComponentFrameLayout::freeze(shapes, words, 32, error), references, error));
    REQUIRE((frame));
    auto token = RegisteredComponentFrame::create(roots, frame, error);
    REQUIRE((token));
    auto codec = ComponentJson::bind(heap, references, value_word, field_word, error);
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
        auto output = ValueConstruction::create(shapes, roots, value_word, error);
        REQUIRE((output));
        REQUIRE((codec->parse(input, *output, error)));
        REQUIRE((output->commit(*token, 0, error)));
        std::string encoded;
        REQUIRE((codec->stringify(frame->read(0, error), encoded, error)));
        CHECK(encoded == expected);
    }

    const std::string invalid_utf8("\xc0\xaf", 2);
    CHECK_FALSE(heap->make_string(*shapes->graph().identity(5), invalid_utf8, error));
    CHECK(error == "typed string requires String shape and well-formed WTF-8");

    const std::string high_surrogate("\xed\xa0\x80", 3);
    const auto stored_surrogate = heap->make_string(
        *shapes->graph().identity(5), high_surrogate, error);
    REQUIRE((stored_surrogate));
    CHECK(heap->string(*stored_surrogate, error) == high_surrogate);
    std::string encoded_surrogate;
    REQUIRE(append_json_string(high_surrogate, encoded_surrogate));
    CHECK(encoded_surrogate == R"("\ud800")");
}
