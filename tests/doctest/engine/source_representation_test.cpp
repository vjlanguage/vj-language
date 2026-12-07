#include "doctest/doctest.h"
#include "vj/checked_aggregate_layouts.hpp"
#include <array>
#include <unordered_map>

TEST_CASE("source type representation preserves canonical layouts") {
    using namespace vj::engine::cpp;
    ASTDecl declaration{}; declaration.type = ASTDeclType::DECL_STRUCT;
    declaration.as.struct_decl.name = "Box"; declaration.as.struct_decl.name_length = 3;
    ASTDecl foreign = declaration;
    Type integer{}; integer.kind = TypeKind::TYPE_INT;
    Type boolean{}; boolean.kind = TypeKind::TYPE_BOOL;
    Type first{}, second{}, other{}, different{};
    Type first_array{}, second_array{};
    first.kind = second.kind = other.kind = different.kind = TypeKind::TYPE_STRUCT;
    first_array.kind = second_array.kind = TypeKind::TYPE_ARRAY;
    first_array.as.array.element_type = &first; first_array.as.array.size = -1;
    second_array.as.array.element_type = &second; second_array.as.array.size = -1;
    Type* integer_args[]{&integer}; Type* boolean_args[]{&boolean};
    TypeField first_fields[]{ {"value",5,&integer}, {"next",4,&first_array} };
    TypeField second_fields[]{ {"value",5,&integer}, {"next",4,&second_array} };
    for (Type* type : {&first,&second,&other,&different}) {
        auto& record = type->as.structure;
        record.definition_declaration = &declaration;
        record.name = "Box"; record.name_length = 3;
        record.defining_module_path = "/checked/boxes.vj";
        record.has_declaration_offset = true; record.declaration_offset = 10;
        record.fields = first_fields; record.field_count = 2;
        record.applied_args = integer_args; record.applied_arg_count = 1;
    }
    second.as.structure.fields = second_fields;
    other.as.structure.definition_declaration = &foreign;
    other.as.structure.defining_module_path = "/checked/foreign_boxes.vj";
    different.as.structure.applied_args = boolean_args;
    const std::array<const Type*,6> roots{&first,&second,&other,&different,&first_array,&second_array};
    std::unordered_map<const Type*,uint32_t> ids; std::string error;
    auto graph = CheckedTypeGraph::capture_source(roots,error,&ids); REQUIRE((graph));
    REQUIRE((graph->equivalent(ids.at(&first),ids.at(&second))));
    REQUIRE((graph->equivalent(ids.at(&first_array),ids.at(&second_array))));
    REQUIRE((!graph->equivalent(ids.at(&first),ids.at(&other))));
    REQUIRE((!graph->equivalent(ids.at(&first),ids.at(&different))));
    ValueStore values;
    auto layouts = CheckedAggregateLayouts::bind(*graph,values,error); REQUIRE((layouts));
    const auto a = layouts->layout(ids.at(&first),values), b = layouts->layout(ids.at(&second),values);
    REQUIRE((a && b && a == b));
    REQUIRE((layouts->layout(ids.at(&first_array),values) == layouts->layout(ids.at(&second_array),values)));
    REQUIRE((a != layouts->layout(ids.at(&other),values)));
    REQUIRE((a != layouts->layout(ids.at(&different),values)));
    // Missing declaration provenance remains distinct in low-level captures.
    first.as.structure.definition_declaration = second.as.structure.definition_declaration = nullptr;
    graph = CheckedTypeGraph::capture_source(roots,error,&ids); REQUIRE((graph));
    REQUIRE((!graph->equivalent(ids.at(&first),ids.at(&second))));
}
