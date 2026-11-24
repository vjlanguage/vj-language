#include "doctest/doctest.h"
#include "vj/http_route_index_values.hpp"
#include "vj/compiler_host_contract.hpp"
#include <iostream>
using namespace vj::engine::cpp;
TEST_CASE("HTTP route index values preserve checked owner semantics") {
    for (const auto& contract : vj_compiler_host_contracts()) {
        if (contract.publication == VJCompilerHostPublication::SourceIntrinsic) REQUIRE((vj_compiler_host_source_owner(contract.module)));
    }
    REQUIRE((std::string_view(vj_compiler_host_source_owner(vj_http_router_host_module)) ==
        "std.httpRouter"));
    REQUIRE((!vj_compiler_host_source_owner(0)));
    IRType integer{}, nominal{}, string{}, strings{};
    integer.kind = IR_TYPE_I64; string.kind = IR_TYPE_STRING;
    strings.kind = IR_TYPE_ARRAY; strings.array.element_type = &string;
    nominal.kind = IR_TYPE_STRUCT;
    nominal.name = const_cast<char*>("RouteIndex"); nominal.name_length = 10;
    nominal.defining_module_path = const_cast<char*>("/checked/std/httpRouterTypes.vj");
    nominal.has_declaration_offset = true; nominal.declaration_offset = 1;
    char* names[]{const_cast<char*>("routeCount")}; IRType* types[]{&integer};
    nominal.struct_type.field_names = names; nominal.struct_type.field_types = types;
    nominal.struct_type.field_count = 1;
    std::string error; std::unordered_map<const IRType*, std::uint32_t> ids;
    const IRType* roots[]{&nominal, &strings};
    auto graph = CheckedTypeGraph::capture(roots, error, &ids); REQUIRE((graph));
    ValueStore values, foreign;
    auto layouts = CheckedAggregateLayouts::bind(*graph, values, error); REQUIRE((layouts));
    auto binding = HttpRouteIndexValues::bind_checked(ids.at(&nominal), *graph, *layouts, values, error);
    REQUIRE((binding));
    const auto array_layout = *layouts->layout(ids.at(&strings), values);
    auto get = values.make_string("GET", error), method = values.make_string("POST", error);
    auto first = values.make_string("/:x/b", error), second = values.make_string("/a/:y", error);
    auto literal = values.make_string("/a/b", error), path = values.make_string("/a/b", error);
    REQUIRE((get && method && first && second && literal && path));
    const VjValue methods[]{*get, *get, *method};
    const VjValue patterns[]{*first, *second, *literal};
    auto method_array = values.make_typed_array(array_layout, methods, error);
    auto pattern_array = values.make_typed_array(array_layout, patterns, error);
    REQUIRE((method_array && pattern_array));
    const VjValue args[]{*method_array, *pattern_array};
    auto index = binding->compile(values, args, error); REQUIRE((index));
    auto copy = values.copy_value(*index, error); REQUIRE((copy));
    HttpRouteIndex::Scratch scratch;
    std::array<VjValue, 3> match_args{*copy, *get, *path};
    auto selected = binding->match(values, scratch, match_args, error);
    REQUIRE((selected && selected->payload == 0));
    match_args[1] = *method;
    REQUIRE((binding->match(values, scratch, match_args, error)->payload == 2));
    REQUIRE((!binding->match(foreign, scratch, match_args, error)));
    REQUIRE((!binding->match(values, scratch, std::span(match_args).first(2), error)));
    const VjValue count[]{VjValue{VJ_VALUE_INT, 0, 3}};
    auto forged = values.make_record(binding->result_layout(), count, error); REQUIRE((forged));
    match_args[0] = *forged;
    REQUIRE((!binding->match(values, scratch, match_args, error)));
    auto foreign_layout = foreign.register_record_layout(std::array{ValueType{ValueKind::Int}}, error);
    REQUIRE((foreign_layout));
    auto foreign_record = foreign.make_record(*foreign_layout, count, error); REQUIRE((foreign_record));
    match_args[0] = *foreign_record;
    REQUIRE((!binding->match(values, scratch, match_args, error)));
    match_args[0] = *copy;
    auto mutable_copy = *copy;
    REQUIRE((!values.record_set(mutable_copy, binding->result_layout(), 0, {VJ_VALUE_INT, 0, 4}, error)));
    auto empty = values.make_typed_array(array_layout, {}, error); REQUIRE((empty));
    const VjValue mismatched[]{*method_array, *empty};
    REQUIRE((!binding->compile(values, mismatched, error)));
    const std::array integer_layouts{AggregateLayout{AggregateKind::Array, {{ValueKind::Int}}}};
    const auto integers = values.register_aggregate_layouts(integer_layouts, error);
    REQUIRE((integers));
    const auto wrong_array = values.make_typed_array(integers->front(), {}, error);
    REQUIRE((wrong_array));
    const VjValue wrong_args[]{*wrong_array, *empty};
    REQUIRE((!binding->compile(values, wrong_args, error)));
    const VjValue empty_args[]{*empty, *empty};
    auto empty_index = binding->compile(values, empty_args, error); REQUIRE((empty_index));
    match_args[0] = *empty_index;
    auto absent = binding->match(values, scratch, match_args, error);
    REQUIRE((absent && std::bit_cast<std::int64_t>(absent->payload) == -1));
    REQUIRE((values.collect(std::array{*copy, *get, *method, *path}, error)));
    match_args[0] = *copy;
    REQUIRE((binding->match(values, scratch, match_args, error)->payload == 2));
    REQUIRE((values.collect({}, error)));
    REQUIRE((!binding->match(values, scratch, match_args, error)));
    std::cout << "ROUTE_INDEX_VALUES_PASS\n";
}
