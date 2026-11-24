#include "doctest/doctest.h"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/session_aggregate_layouts.hpp"
#include "vj/checked_host_record.hpp"
#include "vj/sql_value_codec.hpp"

#include <array>
#include <cstdlib>
#include <new>

namespace {
thread_local bool forbid_allocation = false;
thread_local int fail_after = -1;
}
// Publishing-thread scalar allocation coverage; aligned/array allocation
// interception is not included. Sanitizers are acquired independently.
void* operator new(std::size_t size) {
    if (forbid_allocation) std::abort();
    if (fail_after == 0) { fail_after = -1; throw std::bad_alloc(); }
    if (fail_after > 0) --fail_after;
    if (auto* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }

TEST_CASE("aggregate layout publication preserves transactional ownership") {
    using namespace vj::engine::cpp;
    ValueStore values;
    std::string error;
    const std::array field{ValueType{ValueKind::Int}};
    const auto base = values.register_record_layout(field, error);
    REQUIRE((base && *base == 1));
    const VjValue seven{VJ_VALUE_INT, 0, 7};
    const auto old = values.make_record(*base, std::span(&seven, 1), error);
    REQUIRE((old));
    const std::array<AggregateLayout, 3> batch{{
        {AggregateKind::Record, {{ValueKind::NullableArray, 3}}},
        {AggregateKind::Array, {{ValueKind::NullableRecord, 2}}},
        AggregateLayout{AggregateKind::Variant, std::vector<ValueType>{}, std::nullopt,
            std::vector<VariantAlternative>{{0, std::nullopt}, {1, ValueType{ValueKind::Record, 2}}}}
    }};
    auto check_old = [&] {
        REQUIRE((values.aggregate_layout_count() == 1));
        const auto value = values.record_get(*old, *base, 0, error);
        REQUIRE((value && value->payload == 7));
    };
    auto wrong = batch;
    wrong[0].members[0] = {ValueKind::Record, 3};
    REQUIRE((!values.prepare_aggregate_layouts(wrong, error)));
    check_old();
    auto duplicate = batch;
    duplicate[2].alternatives[1].tag = 0;
    REQUIRE((!values.prepare_aggregate_layouts(duplicate, error)));
    check_old();
    auto withdrawn = values.prepare_aggregate_layouts(batch, error);
    REQUIRE((withdrawn && withdrawn->identities().size() == 3));
    REQUIRE((withdrawn->identities()[0] == 2 && withdrawn->identities()[2] == 4));
    REQUIRE((!values.prepare_aggregate_layouts(batch, error)));
    REQUIRE((!values.register_aggregate_layouts({}, error)));
    REQUIRE((!values.register_record_layout(field, error)));
    const VjValue null{VJ_VALUE_NULL, 0, 0};
    REQUIRE((!values.make_record(2, std::span(&null, 1), error)));
    check_old();
    withdrawn.reset();
    check_old();
    bool reached_success = false;
    for (int fault = 0; fault < 256; ++fault) {
        fail_after = fault;
        auto candidate = values.prepare_aggregate_layouts(batch, error);
        fail_after = -1;
        reached_success = candidate != nullptr;
        candidate.reset();
        check_old();
        if (reached_success) break;
    }
    REQUIRE((reached_success));
    auto accepted = values.prepare_aggregate_layouts(batch, error);
    REQUIRE((accepted));
    forbid_allocation = true;
    accepted->commit();
    accepted->commit();
    forbid_allocation = false;
    REQUIRE((values.aggregate_layout_count() == 4));
    const auto record = values.make_record(2, std::span(&null, 1), error);
    REQUIRE((record));
    const auto array = values.make_typed_array(3, std::span(&*record, 1), error);
    REQUIRE((array));
    const auto variant = values.make_variant(4, 1, *record, error);
    REQUIRE((variant));
    REQUIRE((values.variant_tag(*variant, 4, error) == 1));
    const auto member = values.record_get(*old, *base, 0, error);
    REQUIRE((member && member->payload == 7));

    // The checked binder privately remaps its local array identity into the
    // existing store, then joins the same reserved layout publication lease.
    IRType integer{}; integer.kind = IR_TYPE_I64;
    IRType source_array{}; source_array.kind = IR_TYPE_ARRAY;
    source_array.array = IRTypeArrayData{&integer, 0, false};
    const IRType* roots[]{&source_array};
    const auto graph = CheckedTypeGraph::capture(roots, error);
    REQUIRE((graph));
    const auto plan = CheckedAggregateLayoutPlan::capture(*graph, error);
    REQUIRE((plan));
    auto bound_withdrawn = CheckedAggregateLayouts::prepare(*plan, values, error);
    REQUIRE((bound_withdrawn));
    const auto mapped = bound_withdrawn->bindings().layout(0, values);
    REQUIRE((mapped && *mapped == 5 && values.aggregate_layout_count() == 4));
    REQUIRE((!values.make_typed_array(*mapped, std::span(&seven, 1), error)));
    REQUIRE((!CheckedAggregateLayouts::bind(*plan, values, error)));
    bound_withdrawn.reset();
    REQUIRE((values.aggregate_layout_count() == 4));
    auto bound = CheckedAggregateLayouts::prepare(*plan, values, error);
    REQUIRE((bound));
    // Destroying a committed predecessor cannot unlock the pending binder.
    accepted.reset();
    REQUIRE((!values.register_record_layout(field, error)));
    forbid_allocation = true;
    bound->commit();
    bound->commit();
    forbid_allocation = false;
    REQUIRE((values.aggregate_layout_count() == 5));
    const auto typed = values.make_typed_array(*mapped, std::span(&seven, 1), error);
    REQUIRE((typed));
    REQUIRE((values.array_layout(*typed, error) == *mapped));
    // Existing eager binding also uses prepared publication, with stable IDs.
    const auto eager = CheckedAggregateLayouts::bind(*plan, values, error);
    REQUIRE((eager && eager->layout(0, values) == 6 && values.aggregate_layout_count() == 6));

    // Host metadata can be validated against the exact provisional session
    // lease without publishing layouts or granting value allocation authority.
    IRType record_type{}; record_type.kind = IR_TYPE_STRUCT;
    char record_name[] = "HostRecord", module_path[] = "std.test", field_name[] = "value";
    record_type.name = record_name; record_type.name_length = sizeof(record_name) - 1;
    record_type.defining_module_path = module_path;
    record_type.has_declaration_offset = true; record_type.declaration_offset = 7;
    IRType* record_fields[]{&integer}; char* record_names[]{field_name};
    record_type.struct_type = IRTypeStructData{record_fields, 1, record_names};
    const IRType* record_roots[]{&record_type};
    auto record_graph = CheckedTypeGraph::capture(record_roots, error); REQUIRE((record_graph));
    SessionTypeCatalogue record_types;
    ValueStore record_values;
    SessionAggregateLayouts record_layouts(record_types, record_values);
    std::vector<std::uint64_t> record_tokens(record_graph->nodes().size());
    const auto record_node = record_graph->roots()[0]; record_tokens[record_node] = 41;
    auto record_type_lease = record_types.prepare(*record_graph, record_tokens, error); REQUIRE((record_type_lease));
    auto record_lease = record_layouts.prepare(*record_graph, record_type_lease, error); REQUIRE((record_lease));
    using RecordBinding = CheckedHostRecordBinding<1>;
    const std::array<std::string_view, 1> host_names{"value"};
    const std::array<IRTypeKind, 1> host_kinds{IR_TYPE_I64};
    auto metadata = RecordBinding::bind_prepared_node(record_node, *record_graph,
        record_layouts, *record_lease, host_names, host_kinds, error);
    REQUIRE((metadata && metadata->layout == 1 && metadata->fields[0] == 0));
    REQUIRE((record_types.size() == 0 && record_values.aggregate_layout_count() == 0));
    REQUIRE((!record_values.make_record(metadata->layout, std::span(&seven, 1), error)));
    SessionTypeCatalogue unrelated_types;
    SessionAggregateLayouts unrelated_layouts(unrelated_types, record_values);
    REQUIRE((!RecordBinding::bind_prepared_node(record_node, *record_graph, unrelated_layouts,
        *record_lease, host_names, host_kinds, error)));
    auto unrelated_graph = CheckedTypeGraph::capture(record_roots, error); REQUIRE((unrelated_graph));
    REQUIRE((!RecordBinding::bind_prepared_node(record_node, *unrelated_graph, record_layouts,
        *record_lease, host_names, host_kinds, error)));
    REQUIRE((!RecordBinding::bind_prepared_node(UINT32_MAX, *record_graph, record_layouts,
        *record_lease, host_names, host_kinds, error)));
    REQUIRE((!RecordBinding::bind_prepared_node(record_node, *record_graph, record_layouts,
        *record_lease, {"missing"}, host_kinds, error)));
    REQUIRE((!RecordBinding::bind_prepared_node(record_node, *record_graph, record_layouts,
        *record_lease, host_names, {IR_TYPE_I1}, error)));
    record_lease.reset(); metadata.reset();
    REQUIRE((record_types.size() == 0 && record_values.aggregate_layout_count() == 0));
    record_type_lease = record_types.prepare(*record_graph, record_tokens, error); REQUIRE((record_type_lease));
    record_lease = record_layouts.prepare(*record_graph, record_type_lease, error); REQUIRE((record_lease));
    metadata = RecordBinding::bind_prepared_node(record_node, *record_graph,
        record_layouts, *record_lease, host_names, host_kinds, error); REQUIRE((metadata));
    forbid_allocation = true;
    record_lease->commit();
    forbid_allocation = false;
    auto host_record = record_values.make_record(metadata->layout, std::span(&seven, 1), error);
    REQUIRE((host_record && record_values.record_get(*host_record, metadata->layout, 0, error)->payload == 7));
    record_lease.reset();
    record_type_lease = record_types.prepare(*record_graph, record_tokens, error); REQUIRE((record_type_lease));
    record_lease = record_layouts.prepare(*record_graph, record_type_lease, error); REQUIRE((record_lease));
    auto reused = RecordBinding::bind_prepared_node(record_node, *record_graph,
        record_layouts, *record_lease, host_names, host_kinds, error);
    REQUIRE((reused && reused->layout == metadata->layout));
    record_lease.reset();
    REQUIRE((record_values.record_get(*host_record, metadata->layout, 0, error)->payload == 7));

    // A session reuses layouts even when a later capture orders its nodes differently.
    SessionTypeCatalogue session_types;
    ValueStore session_values;
    SessionAggregateLayouts session_layouts(session_types, session_values);
    std::vector<std::uint64_t> tokens(graph->nodes().size());
    auto type_lease = session_types.prepare(*graph, tokens, error);
    REQUIRE((type_lease));
    const auto accepted_array_type = type_lease->identities()[graph->roots()[0]];
    auto layout_lease = session_layouts.prepare(*graph, type_lease, error);
    REQUIRE((layout_lease && layout_lease->layout(graph->roots()[0]) == 1));
    REQUIRE((!session_layouts.prepare(*graph, type_lease, error)));
    REQUIRE((session_values.aggregate_layout_count() == 0));
    layout_lease.reset();
    REQUIRE((!type_lease && session_types.size() == 0));
    REQUIRE((session_values.aggregate_layout_count() == 0));
    type_lease = session_types.prepare(*graph, tokens, error); REQUIRE((type_lease));
    layout_lease = session_layouts.prepare(*graph, type_lease, error);
    REQUIRE((layout_lease));
    forbid_allocation = true;
    REQUIRE((!type_lease));
    layout_lease->commit();
    layout_lease->commit();
    forbid_allocation = false;
    // Layout commit alone must commit its consumed type lease as well. An
    // unrelated type can never reuse this published type-to-layout identity.
    REQUIRE((session_types.size() == 2));
    REQUIRE((session_types.node(accepted_array_type)->kind == IR_TYPE_ARRAY));
    layout_lease.reset(); type_lease.reset();
    auto session_array = session_values.make_typed_array(1, std::span(&seven, 1), error);
    REQUIRE((session_array));
    IRType boolean{}; boolean.kind = IR_TYPE_I1;
    IRType boolean_array{}; boolean_array.kind = IR_TYPE_ARRAY;
    boolean_array.array = IRTypeArrayData{&boolean, 0, false};
    const IRType* later_roots[]{&boolean_array, &source_array};
    auto later = CheckedTypeGraph::capture(later_roots, error); REQUIRE((later));
    tokens.assign(later->nodes().size(), 0);
    type_lease = session_types.prepare(*later, tokens, error); REQUIRE((type_lease));
    REQUIRE((type_lease->identities()[later->roots()[0]] != accepted_array_type));
    REQUIRE((!session_layouts.prepare(*graph, type_lease, error)));
    SessionTypeCatalogue foreign_types;
    SessionAggregateLayouts foreign_layouts(foreign_types, session_values);
    REQUIRE((!foreign_layouts.prepare(*later, type_lease, error)));
    layout_lease = session_layouts.prepare(*later, type_lease, error);
    REQUIRE((layout_lease && layout_lease->layout(later->roots()[0]) == 2));
    REQUIRE((layout_lease->layout(later->roots()[1]) == 1));
    REQUIRE((session_values.aggregate_layout_count() == 1));
    forbid_allocation = true;
    layout_lease->commit();
    forbid_allocation = false;
    REQUIRE((session_values.aggregate_layout_count() == 2));
    REQUIRE((session_values.array_layout(*session_array, error) == 1));
    layout_lease.reset(); type_lease.reset();
    type_lease = session_types.prepare(*later, tokens, error); REQUIRE((type_lease));
    layout_lease = session_layouts.prepare(*later, type_lease, error); REQUIRE((layout_lease));
    forbid_allocation = true;
    layout_lease->commit();
    forbid_allocation = false;
    REQUIRE((session_values.aggregate_layout_count() == 2));
    layout_lease.reset(); type_lease.reset();
    IRType callable{}; callable.kind = IR_TYPE_FUNCTION;
    callable.function = IRTypeFunctionData{&integer, nullptr, 0, false};
    IRType callable_array{}; callable_array.kind = IR_TYPE_ARRAY;
    callable_array.array = IRTypeArrayData{&callable, 0, false};
    IRType recursive_array{}; recursive_array.kind = IR_TYPE_ARRAY;
    recursive_array.array = IRTypeArrayData{&recursive_array, 0, false};
    const IRType* final_roots[]{&callable_array, &recursive_array, &source_array};
    auto final_graph = CheckedTypeGraph::capture(final_roots, error); REQUIRE((final_graph));
    tokens.assign(final_graph->nodes().size(), 0);
    type_lease = session_types.prepare(*final_graph, tokens, error); REQUIRE((type_lease));
    const auto callable_node = final_graph->nodes()[final_graph->roots()[0]].children[0];
    const auto callable_id = type_lease->identities()[callable_node];
    REQUIRE((callable_id != *final_graph->identity(callable_node)));
    bool session_prepared = false;
    for (int fault = 0; fault < 512; ++fault) {
        fail_after = fault;
        layout_lease = session_layouts.prepare(*final_graph, type_lease, error);
        fail_after = -1;
        session_prepared = layout_lease != nullptr;
        layout_lease.reset();
        REQUIRE((session_values.aggregate_layout_count() == 2));
        if (session_prepared) {
            REQUIRE((!type_lease));
            type_lease = session_types.prepare(*final_graph, tokens, error); REQUIRE((type_lease));
            break;
        }
    }
    REQUIRE((session_prepared));
    layout_lease = session_layouts.prepare(*final_graph, type_lease, error); REQUIRE((layout_lease));
    const auto callable_layout = layout_lease->layout(final_graph->roots()[0]);
    const auto recursive_layout = layout_lease->layout(final_graph->roots()[1]);
    REQUIRE((callable_layout && recursive_layout));
    REQUIRE((layout_lease->layout(final_graph->roots()[2]) == 1));
    forbid_allocation = true;
    layout_lease->commit();
    forbid_allocation = false;
    REQUIRE((session_values.aggregate_layout_count() == 4));
    const auto callable_element = session_values.array_element_type(*callable_layout);
    REQUIRE((callable_element && callable_element->kind == ValueKind::Function));
    REQUIRE((callable_element->signature == callable_id));
    const auto recursive_element = session_values.array_element_type(*recursive_layout);
    REQUIRE((recursive_element && recursive_element->layout == *recursive_layout));
    REQUIRE((session_values.array_layout(*session_array, error) == 1));
    // Provisional SQL schema metadata preserves row identities across captures.
    IRType sql_enum{}, sql_void{}, sql_bool{}, sql_int{}, sql_float{}, sql_string{}, sql_row{}, sql_rows{};
    sql_void.kind=IR_TYPE_VOID; sql_bool.kind=IR_TYPE_I1; sql_int.kind=IR_TYPE_I64;
    sql_float.kind=IR_TYPE_F64; sql_string.kind=IR_TYPE_STRING;
    sql_enum.kind=IR_TYPE_STRUCT; sql_enum.is_checked_variant=true;
    char sql_name[]="SqlValue", sql_path[]="std/dbTypes.vj";
    sql_enum.name=sql_name; sql_enum.name_length=8; sql_enum.defining_module_path=sql_path;
    sql_enum.has_declaration_offset=true; sql_enum.declaration_offset=7;
    char sql_null_name[]="Null", sql_bool_name[]="Bool", sql_int_name[]="Integer", sql_float_name[]="Float", sql_string_name[]="String";
    IRCheckedVariantAlternative sql_alternatives[]{{0,sql_null_name,&sql_void},{1,sql_bool_name,&sql_bool},
        {2,sql_int_name,&sql_int},{3,sql_float_name,&sql_float},{4,sql_string_name,&sql_string}};
    sql_enum.checked_variants=sql_alternatives; sql_enum.checked_variant_count=5;
    sql_row.kind=IR_TYPE_ARRAY; sql_row.array.element_type=&sql_enum;
    sql_rows.kind=IR_TYPE_ARRAY; sql_rows.array.element_type=&sql_row;
    const IRType* sql_root=&sql_rows;
    std::unordered_map<const IRType*,std::uint32_t> sql_ids;
    auto sql_graph=CheckedTypeGraph::capture(std::span(&sql_root,1),error,&sql_ids); REQUIRE((sql_graph));
    SessionTypeCatalogue sql_types; ValueStore sql_values;
    SessionAggregateLayouts sql_layouts(sql_types,sql_values);
    std::vector<std::uint64_t> sql_tokens(sql_graph->nodes().size()); sql_tokens[sql_ids.at(&sql_enum)]=77;
    auto sql_type_lease=sql_types.prepare(*sql_graph,sql_tokens,error); REQUIRE((sql_type_lease));
    auto sql_lease=sql_layouts.prepare(*sql_graph,sql_type_lease,error); REQUIRE((sql_lease));
    auto sql_codec=SqlValueCodec::bind_prepared(sql_ids.at(&sql_enum),*sql_graph,sql_layouts,*sql_lease,error); REQUIRE((sql_codec));
    SessionTypeCatalogue other_sql_types; SessionAggregateLayouts other_sql_layouts(other_sql_types,sql_values);
    REQUIRE((!SqlValueCodec::bind_prepared(sql_ids.at(&sql_enum),*sql_graph,other_sql_layouts,*sql_lease,error)));
    REQUIRE((!sql_codec->publish_rows(sql_values,SqliteRows{{std::int64_t{42}}},error)));
    sql_lease.reset(); sql_codec.reset(); REQUIRE((sql_values.aggregate_layout_count()==0 && sql_types.size()==0));
    sql_type_lease=sql_types.prepare(*sql_graph,sql_tokens,error); REQUIRE((sql_type_lease));
    sql_lease=sql_layouts.prepare(*sql_graph,sql_type_lease,error); REQUIRE((sql_lease));
    sql_codec=SqlValueCodec::bind_prepared(sql_ids.at(&sql_enum),*sql_graph,sql_layouts,*sql_lease,error); REQUIRE((sql_codec));
    forbid_allocation=true; sql_lease->commit(); forbid_allocation=false;
    auto published_rows=sql_codec->publish_rows(sql_values,SqliteRows{{std::int64_t{42}}},error); REQUIRE((published_rows));
    sql_lease.reset();
    sql_root=&sql_row; sql_ids.clear();
    auto sql_parameters=CheckedTypeGraph::capture(std::span(&sql_root,1),error,&sql_ids); REQUIRE((sql_parameters));
    sql_tokens.assign(sql_parameters->nodes().size(),0); sql_tokens[sql_ids.at(&sql_enum)]=77;
    sql_type_lease=sql_types.prepare(*sql_parameters,sql_tokens,error); REQUIRE((sql_type_lease));
    sql_lease=sql_layouts.prepare(*sql_parameters,sql_type_lease,error); REQUIRE((sql_lease));
    auto parameter_codec=SqlValueCodec::bind_prepared(sql_ids.at(&sql_enum),*sql_parameters,sql_layouts,*sql_lease,error); REQUIRE((parameter_codec && !parameter_codec->rows_layout()));
    auto extended=parameter_codec->extend(*sql_codec,error); REQUIRE((extended && extended->rows_layout()==sql_codec->rows_layout()));
    auto retained=sql_codec->extend(*parameter_codec,error); REQUIRE((retained && retained->rows_layout()==sql_codec->rows_layout()));
    sql_lease.reset();
    ValueStore foreign_sql_values;
    auto foreign_sql_bindings=CheckedAggregateLayouts::bind(*sql_graph,foreign_sql_values,error); REQUIRE((foreign_sql_bindings));
    auto foreign_sql_codec=SqlValueCodec::bind_checked(sql_graph->nodes()[sql_graph->roots()[0]].children[0],
        *sql_graph,*foreign_sql_bindings,foreign_sql_values,error);
    // The wrong node is a row, not SqlValue. Verify a malformed codec is rejected.
    REQUIRE((!foreign_sql_codec));
    REQUIRE((!sql_codec->belongs_to(foreign_sql_values)));
    const auto sql_row_node=sql_graph->nodes()[sql_graph->roots()[0]].children[0];
    const auto sql_enum_node=sql_graph->nodes()[sql_row_node].children[0];
    foreign_sql_codec=SqlValueCodec::bind_checked(sql_enum_node,*sql_graph,*foreign_sql_bindings,foreign_sql_values,error);
    REQUIRE((foreign_sql_codec && !sql_codec->extend(*foreign_sql_codec,error)));

}
