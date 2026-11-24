#ifdef NDEBUG
#undef NDEBUG
#endif

#include "doctest/doctest.h"
#include "vj/component_json.hpp"
#include <bit>

using namespace vj::engine::cpp;

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode result;
    result.kind = kind;
    result.children.assign(children.begin(), children.end());
    return result;
}

TEST_CASE("ComponentJson rejects invalid input without poisoning construction") {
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
    auto graph = CheckedTypeGraph::admit_owned(
        {value, node(IR_TYPE_VOID), node(IR_TYPE_I1), node(IR_TYPE_I64), node(IR_TYPE_F64),
         node(IR_TYPE_STRING), field, node(IR_TYPE_ARRAY, {0}), node(IR_TYPE_ARRAY, {6})},
        {0}, error);
    REQUIRE_UNARY(graph);
    const auto value_word = *graph->identity(0);
    const auto field_word = *graph->identity(6);
    auto layouts = CheckedValueLayouts::build(std::move(*graph), 128, error);
    REQUIRE_UNARY(layouts);
    auto shapes = std::make_shared<const CheckedValueLayouts>(std::move(*layouts));
    auto heap = std::make_shared<ComponentHeap>(shapes, 16, 256);
    auto references = std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{
        heap->arena_id(), 17, heap,
        [](void* context, const CheckedValueLayouts& owner, std::uint32_t shape,
            VjValue reference, std::string& detail) {
            auto& value_heap = *static_cast<ComponentHeap*>(context);
            return value_heap.shapes().get() == &owner && value_heap.validate(shape, reference, detail);
        }});
    auto roots = std::make_shared<ConstructionRoots>(references);
    auto codec = ComponentJson::bind(heap, references, value_word, field_word, error);
    REQUIRE_UNARY(codec);
    auto output = ValueConstruction::create(shapes, roots, value_word, error);
    REQUIRE_UNARY(output);

    CHECK(codec->parse_bounded("{", *output, error) == ComponentJson::BoundedParseResult::Failed);
    CHECK(error == "invalid JSON");
    CHECK_FALSE(codec->parse("{", *output, error));
    CHECK(error == "invalid JSON");
    CHECK(codec->parse("null", *output, error));
    CHECK(error.empty());
    CHECK(output->abort(error));
}
