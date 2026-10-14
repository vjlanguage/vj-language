#include "vj/url_runtime.hpp"
#include "vj/string_runtime.hpp"
#include "vj/value_store.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/record_runtime.hpp"
#include "vj/array_runtime.hpp"
#include "vj/stdout_host.hpp"
#include "vj/bytes_runtime.hpp"
#include "vj/optional_runtime.hpp"
#include "vj/root_source.hpp"

#include <array>
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace vj::engine::cpp;

void test_borrowed_root_source_collection() {
    ValueStore values;
    std::string error;
    const auto ancestor = *values.make_string("ancestor", error);
    const auto child = *values.make_string("child", error);
    const auto dead = *values.make_string("dead", error);
    const std::array parent_values{ancestor};
    const std::array child_values{child};
    const std::span<const VjValue> parent_span(parent_values);
    const std::span<const VjValue> child_span(child_values);
    RootSource parent{nullptr, &parent_span, enumerate_root_span};
    RootSource current{&parent, &child_span, enumerate_root_span};
    std::vector<VjValue> roots;
    assert(materialize_root_sources(&current, roots, error));
    assert(roots.size() == 2 && roots[0].payload == child.payload &&
        roots[1].payload == ancestor.payload);
    std::vector<VjValue> reachable;
    assert(values.trace_root_sources(&current, reachable, error));
    assert(values.prepare_collection(error));
    assert(values.sweep_traced(reachable));
    assert(values.string_view(ancestor, error) && values.string_view(child, error));
    assert(!values.string_view(dead, error));
    const auto previous_size = roots.size();
    const auto unchanged = [&] {
        return roots.size() == previous_size && roots[0].tag == child.tag &&
            roots[0].auxiliary == child.auxiliary && roots[0].payload == child.payload &&
            roots[1].tag == ancestor.tag && roots[1].auxiliary == ancestor.auxiliary &&
            roots[1].payload == ancestor.payload;
    };
    parent.parent = &current;
    assert(!materialize_root_sources(&current, roots, error));
    assert(unchanged());
    parent.parent = nullptr;
    RootSource invalid{&parent, nullptr, nullptr};
    assert(!materialize_root_sources(&invalid, roots, error));
    assert(unchanged());
    RootSource failing{&parent, nullptr,
        [](const void*, RootSink, void*, std::string& detail) -> bool {
            detail = "test enumeration failure";
            return false;
        }};
    assert(!materialize_root_sources(&failing, roots, error));
    assert(unchanged());
    RootSource partial{&failing, &child_span, enumerate_root_span};
    assert(!materialize_root_sources(&partial, roots, error));
    assert(unchanged());
    RootSource exhausted{nullptr, nullptr,
        [](const void*, RootSink, void*, std::string&) -> bool {
            throw std::bad_alloc{};
        }};
    assert(!materialize_root_sources(&exhausted, roots, error));
    assert(unchanged());
    assert(materialize_root_sources(nullptr, roots, error) && roots.empty());
    assert(values.collect(roots, error));
    assert(!values.string_view(ancestor, error) && !values.string_view(child, error));
}

void test_stdout_host_boundary() {
    ValueStore values;
    std::string error;
    const auto text = *values.make_string(std::string_view("A\0B", 3), error);
    VjValue result{VJ_VALUE_INT, 0, 123};
    auto* stream = std::tmpfile();
    assert(stream);
    assert(call_stdout_host(values, std::array{text}, result, error, stream) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_NULL && result.auxiliary == 0 && result.payload == 0);
    std::rewind(stream);
    char bytes[4]{};
    assert(std::fread(bytes, 1, sizeof(bytes), stream) == 3);
    assert(std::string_view(bytes, 3) == std::string_view("A\0B", 3));
    const auto before = result;
    assert(call_stdout_host(values, {}, result, error, stream) == VJ_STATUS_FAILED);
    assert(result.tag == before.tag && result.payload == before.payload);
    ValueStore foreign;
    const auto other = *foreign.make_string("foreign", error);
    assert(call_stdout_host(values, std::array{other}, result, error, stream) == VJ_STATUS_FAILED);
    assert(call_stdout_host(values, std::array{text}, result, error, nullptr) == VJ_STATUS_FAILED);
    std::fclose(stream);
}

void test_array_runtime_boundary() {
    ValueStore values;
    std::string error;
    const AggregateLayout rows[]{
        {AggregateKind::Array, {{ValueKind::Int}}},
        {AggregateKind::Array, {{ValueKind::Bool}}},
        {AggregateKind::Array, {{ValueKind::Int}}, 0},
    };
    assert(values.register_aggregate_layouts(rows, error));
    VjValue result{VJ_VALUE_INT, 0, 999};
    const VjValue number{VJ_VALUE_INT, 0, 7}, zero{VJ_VALUE_INT, 0, 0};
    assert(call_array_runtime(values, ArrayOperation::Construct, 1,
        std::array{number}, result, error) == VJ_STATUS_OK);
    auto array = result;
    assert(call_array_runtime(values, ArrayOperation::Copy, 1,
        std::array{array}, result, error) == VJ_STATUS_OK);
    const auto copy = result;
    assert(call_array_runtime(values, ArrayOperation::Write, 1,
        std::array{copy, zero, VjValue{VJ_VALUE_INT, 0, 9}}, result, error) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_HEAP_HANDLE);
    assert(call_array_runtime(values, ArrayOperation::Read, 1,
        std::array{array, zero}, result, error) == VJ_STATUS_OK && result.payload == 7);
    const auto before = result;
    assert(call_array_runtime(values, ArrayOperation::Read, 2,
        std::array{array, zero}, result, error) == VJ_STATUS_FAILED);
    assert(result.payload == before.payload);
    assert(call_array_runtime(values, ArrayOperation::Read, 1,
        std::array{array, VjValue{VJ_VALUE_INT, 0, UINT64_MAX}}, result, error) == VJ_STATUS_FAILED);
    assert(call_array_runtime(values, ArrayOperation::Append, 1,
        std::array{array, number}, result, error) == VJ_STATUS_OK);
    assert(call_array_runtime(values, ArrayOperation::Length, 1,
        std::array{result}, result, error) == VJ_STATUS_OK && result.payload == 2);
    assert(call_array_runtime(values, ArrayOperation::Construct, 3, {}, result, error) == VJ_STATUS_OK);
    assert(call_array_runtime(values, ArrayOperation::Append, 3,
        std::array{result, number}, result, error) == VJ_STATUS_FAILED);
    assert(call_array_runtime(values, static_cast<ArrayOperation>(99), 1,
        {}, result, error) == VJ_STATUS_FAILED);
}

void test_aggregate_borrowed_receivers() {
    ValueStore values;
    std::string error;
    const AggregateLayout layouts[]{
        {AggregateKind::Array, {{ValueKind::Int}}},
        {AggregateKind::Record, {{ValueKind::Array, 1}}},
        {AggregateKind::Array, {{ValueKind::Record, 2}}},
    };
    assert(values.register_aggregate_layouts(layouts, error));
    const VjValue zero{VJ_VALUE_INT, 0, 0}, seven{VJ_VALUE_INT, 0, 7};
    const auto leaf = *values.make_typed_array(1, std::array{seven}, error);
    auto record = *values.make_record(2, std::array{leaf}, error);
    const auto root = *values.make_typed_array(3, std::array{record}, error);
    const auto before = values.allocation_count();
    VjValue borrowed_record{}, borrowed_array{}, owned_array{}, result{};
    assert(call_array_runtime(values, ArrayOperation::BorrowRead, 3,
        std::array{root, zero}, borrowed_record, error) == VJ_STATUS_OK);
    assert(call_record_runtime(values, RecordOperation::BorrowRead, 2,
        std::array{borrowed_record, zero}, borrowed_array, error) == VJ_STATUS_OK);
    assert(values.allocation_count() == before);
    assert(values.collect(std::array{borrowed_array}, error));
    assert(call_array_runtime(values, ArrayOperation::Length, 1,
        std::array{borrowed_array}, result, error) == VJ_STATUS_OK && result.payload == 1);
    assert(call_array_runtime(values, ArrayOperation::Copy, 1,
        std::array{borrowed_array}, owned_array, error) == VJ_STATUS_OK);
    assert(call_array_runtime(values, ArrayOperation::Write, 1,
        std::array{owned_array, zero, VjValue{VJ_VALUE_INT, 0, 9}}, result, error) == VJ_STATUS_OK);
    assert(values.array_get(borrowed_array, 0, error)->payload == 7);
    assert(values.array_get(result, 0, error)->payload == 9);
    assert(call_array_runtime(values, ArrayOperation::BorrowRead, 1,
        std::array{borrowed_array, VjValue{VJ_VALUE_INT, 0, UINT64_MAX}}, result, error) == VJ_STATUS_FAILED);
    assert(call_record_runtime(values, RecordOperation::BorrowRead, 2,
        std::array{borrowed_array, zero}, result, error) == VJ_STATUS_FAILED);
}

void test_array_identity_partition() {
    std::string error;
    IRType integer{}, integer_copy{}, boolean{}, record{}, other_record{};
    integer.kind = integer_copy.kind = IR_TYPE_I64;
    boolean.kind = IR_TYPE_I1;
    record.kind = other_record.kind = IR_TYPE_STRUCT;
    std::array<IRType, 12> arrays{};
    for (auto& array : arrays) {
        array.kind = IR_TYPE_ARRAY;
        array.array = IRTypeArrayData{&integer, 0, false};
    }
    arrays[1].array.element_type = &integer_copy;
    arrays[2].array.element_type = &boolean;
    arrays[3].array.fixed_length = true;
    arrays[4].array = IRTypeArrayData{&arrays[0], 0, false};
    arrays[5].array = IRTypeArrayData{&arrays[1], 0, false};
    arrays[6].array.element_type = &record;
    arrays[7].array.element_type = &other_record;
    arrays[8].array.element_type = &arrays[8];
    arrays[9].array.element_type = &arrays[10];
    arrays[10].array.element_type = &arrays[9];
    arrays[11].array = IRTypeArrayData{&arrays[11], 2, true};
    std::vector<const IRType*> roots;
    for (const auto& array : arrays) roots.push_back(&array);
    const auto graph = CheckedTypeGraph::capture(roots, error);
    assert(graph && error.empty());
    ValueStore values;
    const auto binding = CheckedAggregateLayouts::bind(*graph, values, error);
    assert(binding && error.empty());
    const auto layout = [&](std::size_t root) {
        return *binding->layout(graph->roots()[root], values);
    };
    assert(layout(0) == layout(1));
    assert(layout(0) != layout(2) && layout(0) != layout(3));
    assert(layout(4) == layout(5));
    assert(layout(6) != layout(7));
    assert(layout(8) == layout(9) && layout(9) == layout(10));
    assert(layout(8) != layout(11));

    // Captured plans are reusable without creating a value arena. Binding into
    // an occupied arena relocates recursive references, never the source plan.
    const auto plan = CheckedAggregateLayoutPlan::capture(*graph, error);
    assert(plan && error.empty());
    const auto count_before = values.aggregate_layout_count();
    assert(count_before == plan->descriptors().size());
    const auto shifted = CheckedAggregateLayouts::bind(*plan, values, error);
    ValueStore independent;
    const auto independent_binding = CheckedAggregateLayouts::bind(*plan, independent, error);
    assert(shifted && independent_binding);
    assert(values.aggregate_layout_count() == count_before * 2);
    for (const auto node : graph->roots()) {
        assert(shifted->layout(node, values) == *plan->layout(node) + count_before);
        assert(independent_binding->layout(node, independent) == plan->layout(node));
        assert(!shifted->layout(node, independent));
    }
    const auto recursive = shifted->layout(graph->roots()[8], values);
    auto empty_recursive = values.make_typed_array(*recursive, std::span<const VjValue>{}, error);
    assert(empty_recursive);
    assert(values.array_append(*empty_recursive, *empty_recursive, error));

    IRType text{}, null_type{}, optional{}, union_type{};
    text.kind = IR_TYPE_STRING;
    null_type.kind = IR_TYPE_NULL;
    optional.kind = IR_TYPE_NULLABLE;
    optional.nullable_inner = &text;
    IRType* alternatives[]{&text, &null_type};
    union_type.kind = IR_TYPE_UNION;
    union_type.union_type = IRTypeUnionData{alternatives, 2};
    IRType optional_array{}, union_array{}, text_array{};
    optional_array.kind = union_array.kind = text_array.kind = IR_TYPE_ARRAY;
    optional_array.array = IRTypeArrayData{&optional, 0, false};
    union_array.array = IRTypeArrayData{&union_type, 0, false};
    text_array.array = IRTypeArrayData{&text, 0, false};
    const IRType* optional_roots[]{&optional_array, &union_array, &text_array};
    const auto optional_graph = CheckedTypeGraph::capture(optional_roots, error);
    assert(optional_graph && error.empty());
    const auto optional_binding = CheckedAggregateLayouts::bind(*optional_graph, values, error);
    assert(optional_binding && error.empty());
    const auto first = optional_binding->layout(optional_graph->roots()[0], values);
    assert(first == optional_binding->layout(optional_graph->roots()[1], values));
    assert(first != optional_binding->layout(optional_graph->roots()[2], values));

    std::vector<IRType> deep(20000);
    for (std::size_t i = 0; i < deep.size(); ++i) {
        deep[i].kind = IR_TYPE_ARRAY;
        deep[i].array = IRTypeArrayData{i + 1 < deep.size() ? &deep[i + 1] : &integer, 0, false};
    }
    const IRType* deep_roots[]{&deep[0]};
    const auto deep_graph = CheckedTypeGraph::capture(deep_roots, error);
    assert(deep_graph && error.empty());
    const auto representatives = canonical_array_nodes(*deep_graph);
    assert(representatives.size() == deep.size() + 1);
    for (std::size_t i = 0; i < deep.size(); ++i) assert(representatives[i] == i);
}

void test_checked_record_array_graph() {
    std::string error;
    std::optional<CheckedTypeGraph> graph;
    {
        IRType record{};
        record.kind = IR_TYPE_STRUCT;
        IRType array{};
        array.kind = IR_TYPE_ARRAY;
        array.array = IRTypeArrayData{&record, 0, false};
        IRType* fields[]{&array};
        char children[] = "children";
        char* names[]{children};
        record.struct_type = IRTypeStructData{fields, 1, names};
        const IRType* roots[]{&record, &array};
        graph = CheckedTypeGraph::capture(roots, error);
        assert(graph && error.empty());
    }
    ValueStore values;
    const auto binding = CheckedAggregateLayouts::bind(*graph, values, error);
    assert(binding && error.empty() && values.aggregate_layout_count() == 2);
    const auto record_layout = *binding->layout(graph->roots()[0], values);
    const auto array_layout = *binding->layout(graph->roots()[1], values);
    auto empty = *values.make_typed_array(array_layout, {}, error);
    const auto leaf = *values.make_record(record_layout, std::array{empty}, error);
    const auto children = *values.make_typed_array(array_layout, std::array{leaf}, error);
    auto parent = *values.make_record(record_layout, std::array{children}, error);
    auto copied_parent = *values.copy_value(parent, error);
    auto copied_children = *values.record_get(copied_parent, record_layout, 0, error);
    assert(values.array_layout(copied_children, error) == array_layout);
    assert(values.array_append(copied_children, leaf, error));
    assert(values.record_set(copied_parent, record_layout, 0, copied_children, error));
    const auto original_children = *values.record_get(parent, record_layout, 0, error);
    assert(values.array_length(original_children, error) == 1);
    assert(values.array_length(copied_children, error) == 2);
    const auto dynamic = *values.make_array(std::array{leaf}, error);
    assert(!values.make_record(record_layout, std::array{dynamic}, error));
    error.clear();
    assert(!values.array_set(copied_children, 0, dynamic, error));
    error.clear();
    assert(!values.array_append(copied_children, VjValue{VJ_VALUE_INT, 0, 1}, error));
    error.clear();
    assert(values.array_length(copied_children, error) == 2);
    assert(!values.make_typed_array(record_layout, {}, error));
    error.clear();
    assert(!values.make_record(array_layout, {}, error));
    error.clear();
    ValueStore foreign;
    assert(!binding->layout(graph->roots()[0], foreign));
    const auto foreign_dynamic = *foreign.make_array({}, error);
    assert(!values.array_append(copied_children, foreign_dynamic, error));
    error.clear();
    assert(values.collect(std::array{copied_parent}, error));
    const auto retained_children = *values.record_get(copied_parent, record_layout, 0, error);
    const auto retained_leaf = *values.array_get(retained_children, 0, error);
    const auto retained_empty = *values.record_get(retained_leaf, record_layout, 0, error);
    assert(values.array_layout(retained_empty, error) == array_layout);
    assert(values.array_length(retained_empty, error) == 0);
    assert(!values.array_layout(children, error));
    error.clear();
    ValueStore moved(std::move(values));
    assert(!values.array_length(retained_children, error));
    error.clear();
    assert(!values.array_layout(retained_children, error));
    error.clear();
    assert(moved.array_layout(retained_children, error) == array_layout);
    assert(binding->layout(graph->roots()[1], moved) == array_layout);
}

void test_aggregate_registration_atomicity() {
    ValueStore values;
    std::string error;
    const AggregateLayout invalid[]{
        {AggregateKind::Record, {{ValueKind::Array, 2}}},
        {AggregateKind::Array, {{ValueKind::Record, 2}}},
    };
    assert(!values.register_aggregate_layouts(invalid, error));
    assert(values.aggregate_layout_count() == 0);
    error.clear();
    const AggregateLayout valid[]{
        {AggregateKind::Record, {{ValueKind::Array, 2}}},
        {AggregateKind::Array, {{ValueKind::NullableRecord, 1}}},
    };
    const auto layouts = values.register_aggregate_layouts(valid, error);
    assert(layouts && (*layouts)[0] == 1 && (*layouts)[1] == 2);
    auto array = *values.make_typed_array(2, std::array{VjValue{VJ_VALUE_NULL, 0, 0}}, error);
    auto record = *values.make_record(1, std::array{array}, error);
    assert(values.array_append(array, record, error));
    assert(!values.array_append(array, VjValue{VJ_VALUE_NULL, 1, 0}, error));
    error.clear();
    assert(values.array_length(array, error) == 2);
    const AggregateLayout no_element[]{ {AggregateKind::Array, {}} };
    assert(!values.register_aggregate_layouts(no_element, error));
    assert(values.aggregate_layout_count() == 2);
    error.clear();
    const auto other_record = *values.register_record_layout({}, error);
    const auto wrong = *values.make_record(other_record, {}, error);
    assert(!values.array_append(array, wrong, error));
    error.clear();
    assert(values.array_length(array, error) == 2);
}

void test_fixed_array_shapes() {
    IRType integer{};
    integer.kind = IR_TYPE_I64;
    IRType zero{};
    zero.kind = IR_TYPE_ARRAY;
    zero.array = IRTypeArrayData{&integer, 0, true};
    IRType pair{};
    pair.kind = IR_TYPE_ARRAY;
    pair.array = IRTypeArrayData{&integer, 2, true};
    const IRType* roots[]{&zero, &pair};
    std::string error;
    const auto graph = CheckedTypeGraph::capture(roots, error);
    assert(graph && graph->nodes()[graph->roots()[0]].array_fixed_length);
    ValueStore values;
    const auto binding = CheckedAggregateLayouts::bind(*graph, values, error);
    assert(binding);
    const auto zero_layout = *binding->layout(graph->roots()[0], values);
    const auto pair_layout = *binding->layout(graph->roots()[1], values);
    auto empty = *values.make_typed_array(zero_layout, {}, error);
    assert(!values.array_append(empty, VjValue{VJ_VALUE_INT, 0, 1}, error));
    error.clear();
    assert(!values.make_typed_array(zero_layout, std::array{VjValue{VJ_VALUE_INT, 0, 1}}, error));
    error.clear();
    assert(!values.make_typed_array(pair_layout, {}, error));
    error.clear();
    auto pair_value = *values.make_typed_array(pair_layout,
        std::array{VjValue{VJ_VALUE_INT, 0, 1}, VjValue{VJ_VALUE_INT, 0, 2}}, error);
    assert(values.array_set(pair_value, 1, VjValue{VJ_VALUE_INT, 0, 3}, error));
    assert(!values.array_append(pair_value, VjValue{VJ_VALUE_INT, 0, 4}, error));
    error.clear();
    const auto copied = *values.copy_value(pair_value, error);
    assert(values.array_layout(copied, error) == pair_layout);
    assert(values.array_get(copied, 1, error)->payload == 3);
}

void test_record_runtime_boundary() {
    ValueStore values;
    std::string error;
    const auto layout = *values.register_record_layout(
        std::array{ValueType{ValueKind::Int}}, error);
    const auto other = *values.register_record_layout(
        std::array{ValueType{ValueKind::Int}}, error);
    VjValue original{}, copied{}, result{};
    assert(call_record_runtime(values, RecordOperation::Construct, layout,
        std::array{VjValue{VJ_VALUE_INT, 0, 7}}, original, error) == VJ_STATUS_OK);
    assert(call_record_runtime(values, RecordOperation::Copy, layout,
        std::array{original}, copied, error) == VJ_STATUS_OK);
    assert(call_record_runtime(values, RecordOperation::Write, layout,
        std::array{copied, VjValue{VJ_VALUE_INT, 0, 0}, VjValue{VJ_VALUE_INT, 0, 9}},
        result, error) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_HEAP_HANDLE);
    copied = result;
    assert(call_record_runtime(values, RecordOperation::Read, layout,
        std::array{original, VjValue{VJ_VALUE_INT, 0, 0}}, result, error) == VJ_STATUS_OK);
    assert(result.tag == VJ_VALUE_INT && result.payload == 7);
    assert(call_record_runtime(values, RecordOperation::Copy, other,
        std::array{original}, result, error) == VJ_STATUS_FAILED);
    error.clear();
    assert(call_record_runtime(values, RecordOperation::Read, layout,
        std::array{original, VjValue{VJ_VALUE_INT, 1, 0}}, result, error) == VJ_STATUS_FAILED);
    error.clear();
    assert(call_record_runtime(values, RecordOperation::Read, layout,
        std::array{original, VjValue{VJ_VALUE_INT, 0, 1}}, result, error) == VJ_STATUS_FAILED);
    error.clear();
    assert(call_record_runtime(values, static_cast<RecordOperation>(99), layout,
        std::span<const VjValue>{}, result, error) == VJ_STATUS_FAILED);
    error.clear();
    assert(values.collect(std::array{copied}, error));
    assert(call_record_runtime(values, RecordOperation::Copy, layout,
        std::array{original}, result, error) == VJ_STATUS_FAILED);
    error.clear();
    assert(call_record_runtime(values, RecordOperation::Read, layout,
        std::array{copied, VjValue{VJ_VALUE_INT, 0, 0}}, result, error) == VJ_STATUS_OK);
    assert(result.payload == 9);
}

void test_checked_record_layout_binding() {
    std::string error;
    std::optional<CheckedTypeGraph> graph;
    {
        IRType string_type{};
        string_type.kind = IR_TYPE_STRING;
        IRType left{};
        left.kind = IR_TYPE_STRUCT;
        IRType right{};
        right.kind = IR_TYPE_STRUCT;
        IRType same_shape{};
        same_shape.kind = IR_TYPE_STRUCT;
        IRType optional_left{};
        optional_left.kind = IR_TYPE_NULLABLE;
        optional_left.nullable_inner = &left;
        IRType null_type{};
        null_type.kind = IR_TYPE_NULL;
        IRType optional_right{};
        optional_right.kind = IR_TYPE_UNION;
        IRType* variants[]{&null_type, &right};
        optional_right.union_type = IRTypeUnionData{variants, 2};
        IRType* left_fields[]{&optional_right, &string_type};
        IRType* right_fields[]{&optional_left};
        char peer[] = "peer";
        char label[] = "label";
        char* left_names[]{peer, label};
        char* right_names[]{peer};
        left.struct_type = IRTypeStructData{left_fields, 2, left_names};
        same_shape.struct_type = left.struct_type;
        right.struct_type = IRTypeStructData{right_fields, 1, right_names};
        const IRType* roots[]{&left, &right, &same_shape};
        graph = CheckedTypeGraph::capture(roots, error);
        assert(graph && error.empty());
    } // Binding borrows no compiler IR.
    ValueStore values;
    assert(values.register_record_layout({}, error) == 1);
    const auto binding = CheckedAggregateLayouts::bind(*graph, values, error);
    assert(binding && error.empty() && values.aggregate_layout_count() == 4);
    const auto left = *binding->layout(graph->roots()[0], values);
    const auto right = *binding->layout(graph->roots()[1], values);
    const auto same_shape = *binding->layout(graph->roots()[2], values);
    assert(left == 2 && right == 3 && same_shape == 4);
    ValueStore foreign;
    assert(!binding->layout(graph->roots()[0], foreign));
    assert(!binding->layout(99999, values));
    const auto text = *values.make_string("mutual recursion", error);
    const auto leaf = *values.make_record(left,
        std::array{VjValue{VJ_VALUE_NULL, 0, 0}, text}, error);
    const auto middle = *values.make_record(right, std::array{leaf}, error);
    const auto root = *values.make_record(left, std::array{middle, text}, error);
    const auto unrelated = *values.make_record(same_shape,
        std::array{VjValue{VJ_VALUE_NULL, 0, 0}, text}, error);
    assert(!values.make_record(right, std::array{unrelated}, error));
    error.clear();
    assert(values.collect(std::array{root}, error));
    const auto retained_middle = *values.record_get(root, left, 0, error);
    const auto retained_leaf = *values.record_get(retained_middle, right, 0, error);
    const auto retained_text = *values.record_get(retained_leaf, left, 1, error);
    assert(values.string_view(retained_text, error) == "mutual recursion");
    // A rejected batch consumes no IDs and leaves existing layouts usable.
    const auto count = values.aggregate_layout_count();
    const std::array<std::vector<ValueType>, 2> invalid{
        std::vector<ValueType>{ValueType{ValueKind::NullableRecord,
            static_cast<std::uint32_t>(count + 2)}},
        std::vector<ValueType>{ValueType{ValueKind::Record,
            static_cast<std::uint32_t>(count + 3)}}};
    assert(!values.register_record_layouts(invalid, error));
    assert(values.aggregate_layout_count() == count);
    error.clear();
    IRType integer{};
    integer.kind = IR_TYPE_I64;
    IRType optional_integer{};
    optional_integer.kind = IR_TYPE_NULLABLE;
    optional_integer.nullable_inner = &integer;
    IRType optional_record{};
    optional_record.kind = IR_TYPE_STRUCT;
    IRType* optional_fields[]{&optional_integer};
    char field_name[] = "optionalInteger";
    char* names[]{field_name};
    optional_record.struct_type = IRTypeStructData{optional_fields, 1, names};
    const IRType* optional_roots[]{&optional_record};
    const auto optional_graph = *CheckedTypeGraph::capture(optional_roots, error);
    const auto optional_binding = CheckedAggregateLayouts::bind(optional_graph, values, error);
    assert(optional_binding);
    const auto optional_layout = *optional_binding->layout(optional_graph.roots()[0], values);
    const auto zero_box = *values.make_optional_scalar(ValueKind::Int, {VJ_VALUE_INT, 0, 0}, error);
    assert(values.make_record(optional_layout, std::array{zero_box}, error));
    assert(values.make_record(optional_layout, std::array{VjValue{VJ_VALUE_NULL, 0, 0}}, error));
    assert(!values.make_record(optional_layout, std::array{VjValue{VJ_VALUE_INT, 0, 0}}, error));
    const auto after_optional = values.aggregate_layout_count();
    IRType unsupported{}; unsupported.kind = IR_TYPE_VOID;
    optional_integer.nullable_inner = &unsupported;
    const auto bad_graph = *CheckedTypeGraph::capture(optional_roots, error);
    assert(!CheckedAggregateLayouts::bind(bad_graph, values, error));
    assert(values.aggregate_layout_count() == after_optional);
    error.clear();
    ValueStore moved(std::move(values));
    assert(binding->layout(graph->roots()[0], moved) == left);
    assert(!binding->layout(graph->roots()[0], values));
    assert(moved.record_get(root, left, 0, error));
}

void test_indexed_records() {
    ValueStore values;
    ValueStore foreign;
    std::string error;
    std::array fields{ValueType{ValueKind::Int},
                      ValueType{ValueKind::NullableString}};
    const auto layout = *values.register_record_layout(fields, error);
    fields[0].kind = ValueKind::Bool; // Registered metadata is owned.
    const auto text = *values.make_string("record", error);
    const std::array initial{VjValue{VJ_VALUE_INT, 0, 7}, text};
    auto original = *values.make_record(layout, initial, error);
    auto snapshot = *values.copy_value(original, error);
    assert(snapshot.payload == original.payload);
    assert(values.record_set(original, layout, 0, VjValue{VJ_VALUE_INT, 0, 8}, error));
    assert(values.record_get(original, layout, 0, error)->payload == 8);
    assert(values.record_get(snapshot, layout, 0, error)->payload == 7);
    assert(!values.record_set(original, layout, 0, VjValue{VJ_VALUE_BOOL, 0, 1}, error));
    error.clear();
    assert(values.record_get(original, layout, 0, error)->payload == 8);
    assert(!values.record_get(original, layout, 2, error));
    error.clear();
    const auto same_shape = *values.register_record_layout(
        std::array{ValueType{ValueKind::Int},
                   ValueType{ValueKind::NullableString}}, error);
    assert(!values.record_get(original, same_shape, 0, error));
    error.clear();
    assert(!values.make_record(layout, std::span(initial).first(1), error));
    error.clear();
    const auto foreign_text = *foreign.make_string("foreign", error);
    assert(!values.make_record(layout, std::array{initial[0], foreign_text}, error));
    error.clear();
    assert(!values.record_set(original, layout, 1, VjValue{VJ_VALUE_NULL, 0, 1}, error));
    error.clear();
    const auto parent_layout = *values.register_record_layout(
        std::array{ValueType{ValueKind::Record, layout}}, error);
    auto parent = *values.make_record(parent_layout, std::array{snapshot}, error);
    const auto parent_copy = *values.copy_value(parent, error);
    auto nested = *values.record_get(parent, parent_layout, 0, error);
    assert(values.record_set(nested, layout, 0, VjValue{VJ_VALUE_INT, 0, 99}, error));
    assert(values.record_set(parent, parent_layout, 0, nested, error));
    const auto retained = *values.record_get(parent_copy, parent_layout, 0, error);
    assert(values.record_get(retained, layout, 0, error)->payload == 7);
    // A parent root alone retains the nested record and its string.
    assert(values.collect(std::array{parent_copy}, error));
    auto alive = *values.record_get(parent_copy, parent_layout, 0, error);
    const auto alive_text = *values.record_get(alive, layout, 1, error);
    assert(values.string_view(alive_text, error) == "record");
    assert(!values.record_get(original, layout, 0, error));
    error.clear();
    assert(!values.record_set(alive, layout, 1, foreign_text, error));
    error.clear();
    const auto recursive_layout = parent_layout + 1;
    assert(values.register_record_layout(
        std::array{ValueType{ValueKind::NullableRecord, recursive_layout}}, error)
        == recursive_layout);
    const auto leaf = *values.make_record(recursive_layout,
        std::array{VjValue{VJ_VALUE_NULL, 0, 0}}, error);
    const auto branch = *values.make_record(recursive_layout, std::array{leaf}, error);
    assert(values.collect(std::array{branch}, error));
    const auto child = *values.record_get(branch, recursive_layout, 0, error);
    assert(values.record_get(child, recursive_layout, 0, error)->tag == VJ_VALUE_NULL);
    assert(!values.register_record_layout(
        std::array{ValueType{ValueKind::Int, layout}}, error));
    error.clear();
    assert(!values.register_record_layout(
        std::array{ValueType{ValueKind::Record, recursive_layout + 2}}, error));
    error.clear();
    const auto empty_layout = *values.register_record_layout({}, error);
    auto empty = values.make_record(empty_layout, {}, error);
    assert(empty && error.empty());
    const auto scalar_layout = *values.register_record_layout(
        std::array{ValueType{ValueKind::Bool},
                   ValueType{ValueKind::Float},
                   ValueType{ValueKind::String}}, error);
    const auto scalar_text = *values.make_string("scalar fields", error);
    const std::array scalar_fields{VjValue{VJ_VALUE_BOOL, 0, 1},
                                  VjValue{VJ_VALUE_FLOAT64, 0, 0}, scalar_text};
    auto scalars = *values.make_record(scalar_layout, scalar_fields, error);
    assert(values.record_get(scalars, scalar_layout, 1, error)->tag == VJ_VALUE_FLOAT64);
    assert(!values.record_set(scalars, scalar_layout, 0, VjValue{VJ_VALUE_BOOL, 0, 2}, error));
    error.clear();
    assert(!values.record_set(scalars, scalar_layout, 1, VjValue{VJ_VALUE_FLOAT64, 1, 0}, error));
    error.clear();
    assert(!values.record_set(scalars, scalar_layout, 2, VjValue{VJ_VALUE_NULL, 0, 0}, error));
    error.clear();
    assert(!values.register_record_layout(
        std::array{ValueType{static_cast<ValueKind>(255)}}, error));
    error.clear();
    ValueStore moved(std::move(values));
    assert(!values.make_record(layout, initial, error));
    error.clear();
    assert(moved.record_get(branch, recursive_layout, 0, error));
}

void test_string_concatenation() {
    ValueStore values;
    ValueStore foreign;
    std::string error;
    const auto left = *values.make_string(std::string("a\0b", 3), error);
    const auto right = *values.make_string("suffix", error);
    const auto joined = *values.concatenate_strings(left, right, error);
    assert(values.string_view(joined, error) == std::string("a\0bsuffix", 9));
    assert(values.string_view(left, error) == std::string("a\0b", 3));
    auto empty = *values.make_string("", error);
    assert(values.string_view(*values.concatenate_strings(empty, empty, error), error) == "");
    assert(values.string_view(*values.concatenate_strings(left, left, error), error) ==
        std::string("a\0ba\0b", 6));
    const auto foreign_text = *foreign.make_string("foreign", error);
    assert(!values.concatenate_strings(left, foreign_text, error));
    error.clear();
    assert(!values.concatenate_strings(VjValue{VJ_VALUE_INT, 0, 1}, right, error));
    error.clear();
    // Repeated publication forces heap-table relocation while small strings
    // use inline storage. No borrowed input view may outlive publication.
    for (int index = 0; index < 300; ++index) {
        const auto copy = *values.concatenate_strings(left, right, error);
        assert(values.string_view(copy, error) == std::string("a\0bsuffix", 9));
    }
    assert(values.collect(std::array{joined}, error));
    assert(values.string_view(joined, error) == std::string("a\0bsuffix", 9));
    assert(!values.concatenate_strings(left, right, error));
    error.clear();
    ValueStore moved(std::move(values));
    assert(!values.string_view(joined, error));
    error.clear();
    assert(!values.concatenate_strings(joined, joined, error));
    error.clear();
    assert(moved.string_view(*moved.concatenate_strings(joined, joined, error), error) ==
        std::string("a\0bsuffixa\0bsuffix", 18));
}

void test_string_content_equality() {
    ValueStore values;
    ValueStore foreign;
    std::string error;
    const std::string binary("a\0b", 3);
    const auto first = *values.make_string(binary, error);
    const auto second = *values.make_string(binary, error);
    assert(first.payload != second.payload);
    assert(values.strings_equal(first, second, error) == true);
    const auto different = *values.make_string(std::string("a\0c", 3), error);
    const auto prefix = *values.make_string("a", error);
    assert(values.strings_equal(first, different, error) == false);
    assert(values.strings_equal(first, prefix, error) == false);
    auto empty = *values.make_string("", error);
    assert(values.strings_equal(empty, *values.make_string("", error), error) == true);
    const auto foreign_text = *foreign.make_string(binary, error);
    assert(!values.strings_equal(first, foreign_text, error));
    error.clear();
    auto array = *values.make_array({}, error);
    assert(!values.strings_equal(array, array, error));
    error.clear();
    assert(!values.strings_equal(VjValue{VJ_VALUE_INT, 0, 0}, first, error));
    error.clear();
    const std::array roots{first};
    assert(values.collect(roots, error));
    assert(!values.strings_equal(second, second, error));
    error.clear();
    ValueStore moved(std::move(values));
    assert(!values.strings_equal(first, first, error));
    error.clear();
    assert(moved.strings_equal(first, first, error) == true);
}

void test_string_runtime() {
    ValueStore values;
    std::string error;
    const auto make = [&](std::string_view text) { return *values.make_string(text, error); };
    assert(std::string_view(string_unicode_version()).size() > 0);
    assert(unicode_trim_space("\xe3\x80\x80 \t").empty());
    assert(unicode_trim_space("\xe3\x80\x80hello\xc2\xa0") == "hello");
    assert(unicode_simple_case("\xc3\x89\xce\xa3", false) == "\xc3\xa9\xcf\x83");
    assert(unicode_simple_case("\xc3\xa9\xcf\x83", true) == "\xc3\x89\xce\xa3");
    assert(unicode_simple_case(std::string_view("A\0B", 3), false) == std::string("a\0b", 3));
    const auto text = make("A\xc3\xa9\xf0\x9f\x98\x80");
    auto empty = make("");
    const auto e = make("\xc3\xa9");
    const auto dash = make("-");
    VjValue result{};
    const auto run = [&](StringOperation operation, std::span<const VjValue> args, std::uint32_t layout = 0) {
        assert(call_string_runtime(values, operation, layout, args, result, error) == VJ_STATUS_OK);
        assert(error.empty());
    };
    run(StringOperation::ByteLength, std::array{text}); assert(result.payload == 7);
    run(StringOperation::ScalarLength, std::array{text}); assert(result.payload == 3);
    run(StringOperation::SliceScalars, std::array{text, VjValue{VJ_VALUE_INT, 0, 1}, VjValue{VJ_VALUE_INT, 0, 2}});
    assert(*values.string_view(result, error) == "\xc3\xa9");
    run(StringOperation::IndexOf, std::array{text, e}); assert(result.payload == 1);
    run(StringOperation::IndexOf, std::array{text, dash}); assert(result.payload == UINT64_MAX);
    run(StringOperation::Contains, std::array{text, e}); assert(result.payload == 1);
    run(StringOperation::StartsWith, std::array{text, empty}); assert(result.payload == 1);
    run(StringOperation::EndsWith, std::array{text, e}); assert(result.payload == 0);
    run(StringOperation::Replace, std::array{text, e, dash});
    assert(*values.string_view(result, error) == "A-\xf0\x9f\x98\x80");
    run(StringOperation::Replace, std::array{text, empty, dash});
    assert(*values.string_view(result, error) == "-A-\xc3\xa9-\xf0\x9f\x98\x80-");
    const AggregateLayout string_array{AggregateKind::Array, {{ValueKind::String}}, std::nullopt};
    const auto layouts = values.register_aggregate_layouts(std::array{string_array}, error);
    assert(layouts);
    run(StringOperation::Split, std::array{text, empty}, (*layouts)[0]);
    const auto split = result;
    const AggregateLayout wrong_array{AggregateKind::Array, {{ValueKind::Int}}, std::nullopt};
    const auto wrong = values.register_aggregate_layouts(std::array{wrong_array}, error);
    assert(wrong);
    assert(call_string_runtime(values, StringOperation::Split, (*wrong)[0],
        std::array{empty, empty}, result, error) == VJ_STATUS_FAILED);
    assert(result.payload == split.payload);
    const AggregateLayout invalid_layouts[]{
        {AggregateKind::Array, {{ValueKind::NullableString}}, std::nullopt},
        {AggregateKind::Array, {{ValueKind::String}}, 0},
    };
    const auto invalid_ids = values.register_aggregate_layouts(invalid_layouts, error);
    assert(invalid_ids);
    for (const auto layout : *invalid_ids)
        assert(call_string_runtime(values, StringOperation::Split, layout,
            std::array{empty, empty}, result, error) == VJ_STATUS_FAILED);


    assert(values.array_length(split, error) == 3);
    assert(*values.string_view(*values.array_get(split, 1, error), error) == "\xc3\xa9");
    assert(values.collect(std::array{split}, error));
    assert(*values.string_view(*values.array_get(split, 2, error), error) == "\xf0\x9f\x98\x80");
    const auto minimum = VjValue{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(INT64_MIN)};
    run(StringOperation::IntegerToString, std::array{minimum});
    assert(*values.string_view(result, error) == "-9223372036854775808");
    const auto malformed = make("\xed\xa0\x80");
    const auto before = result;
    assert(call_string_runtime(values, StringOperation::ScalarLength, 0,
        std::array{malformed}, result, error) == VJ_STATUS_FAILED);
    assert(result.payload == before.payload);
    const auto valid = make("ok");
    assert(call_string_runtime(values, StringOperation::SliceScalars, 0,
        std::array{valid, VjValue{VJ_VALUE_INT, 0, 2}, VjValue{VJ_VALUE_INT, 0, 1}},
        result, error) == VJ_STATUS_FAILED);
    assert(call_string_runtime(values, StringOperation::SliceScalars, 0,
        std::array{valid, VjValue{VJ_VALUE_INT, 0, 0}, VjValue{VJ_VALUE_INT, 0, 3}},
        result, error) == VJ_STATUS_FAILED);
    ValueStore foreign;
    const auto other = *foreign.make_string("ok", error);
    assert(call_string_runtime(values, StringOperation::ByteLength, 0,
        std::array{other}, result, error) == VJ_STATUS_FAILED);
}

void test_url_runtime() {
    ValueStore values;
    std::string error;
    const AggregateLayout layouts[]{
        {AggregateKind::Array, {{ValueKind::String}}, std::nullopt},
        {AggregateKind::Array, {{ValueKind::Array, 1}}, std::nullopt},
    };
    const auto ids = values.register_aggregate_layouts(layouts, error);
    assert(ids);
    const auto query = *values.make_string("?a=1&a=2&space=x+y&bad=%E0%A4&literal=%ZZ&bom=%EF%BB%BF&&empty", error);
    VjValue result{};
    assert(parse_url_query_pairs(values, (*ids)[1], std::array{query}, result, error) == VJ_STATUS_OK);
    assert(values.array_length(result, error) == 7);
    const auto get = [&](std::size_t i, std::size_t j) {
        return *values.string_view(*values.array_get(*values.array_get(result, i, error), j, error), error);
    };
    assert(get(0, 0) == "a" && get(1, 1) == "2");
    assert(get(2, 1) == "x y");
    assert(get(3, 1) == "\xef\xbf\xbd");
    assert(get(4, 1) == "%ZZ");
    assert(get(5, 1) == "\xef\xbb\xbf");
    assert(get(6, 1).empty());
    assert(values.collect(std::array{result}, error));
    assert(get(1, 1) == "2");
    const auto good = *values.make_string("a+b%20%C3%A9", error);
    assert(decode_url_path_segment(values, std::array{good}, result, error) == VJ_STATUS_OK);
    assert(*values.string_view(result, error) == "a+b é");
    for (const auto text : {"%", "%ZZ", "%ED%A0%80", "%F0%9F"}) {
        const auto bad = *values.make_string(text, error);
        assert(decode_url_path_segment(values, std::array{bad}, result, error) == VJ_STATUS_OK);
        assert(result.tag == VJ_VALUE_NULL && result.payload == 0);
    }
    auto empty = *values.make_string("", error);
    assert(parse_url_query_pairs(values, (*ids)[0], std::array{empty}, result, error) == VJ_STATUS_FAILED);
    assert(url_detail::replacement_utf8("\xed\xa0\x80") == "\xef\xbf\xbd\xef\xbf\xbd\xef\xbf\xbd");
}

void test_binary_buffer_ownership() {
    ValueStore values;
    std::string error;
    std::array<std::uint8_t, 256> input{};
    for (std::size_t index = 0; index < input.size(); ++index)
        input[index] = static_cast<std::uint8_t>(index);
    const auto bytes = *values.make_bytes(input, error);
    const auto view = *values.bytes_view(bytes, error);
    assert(view.size() == 256 && view[0] == 0 && view[255] == 255);
    input[0] = 99;
    assert(view[0] == 0); // Construction owns a copy, including invalid UTF-8.
    const auto copied = *values.copy_value(bytes, error);
    assert(copied.payload == bytes.payload);
    auto empty = *values.make_bytes({}, error);
    assert(values.bytes_view(empty, error)->empty());
    const auto text = *values.make_string("text", error);
    assert(!values.bytes_view(text, error));
    assert(!values.string_view(bytes, error));
    ValueStore foreign;
    assert(!foreign.bytes_view(bytes, error));
    const AggregateLayout layouts[]{
        {AggregateKind::Record, {{ValueKind::Bytes}, {ValueKind::NullableBytes}}},
        {AggregateKind::Array, {{ValueKind::Bytes}}},
        {AggregateKind::Array, {{ValueKind::String}}},
    };
    assert(values.register_aggregate_layouts(layouts, error));
    const VjValue null{VJ_VALUE_NULL, 0, 0};
    assert(!values.make_record(1, std::array{text, null}, error));
    assert(!values.make_record(1, std::array{bytes, text}, error));
    assert(!values.make_typed_array(3, std::array{bytes}, error));
    auto record = *values.make_record(1, std::array{bytes, null}, error);
    auto array = *values.make_typed_array(2, std::array{empty}, error);
    assert(values.collect(std::array{record, array}, error));
    assert(values.bytes_view(bytes, error)->size() == 256);
    assert(values.bytes_view(empty, error)->empty());
    assert(!values.string_view(text, error));
    assert(values.collect({}, error));
    assert(!values.bytes_view(bytes, error));
    const auto reused = *values.make_bytes(input, error);
    assert(reused.payload != bytes.payload);
    assert(!values.bytes_view(bytes, error));
    ValueStore moved(std::move(values));
    assert(!values.bytes_view(reused, error));
    assert(!values.make_bytes(input, error));
    assert(moved.bytes_view(reused, error)->size() == 256);
}

void test_bytes_runtime_contract() {
    ValueStore values;
    std::string error;
    VjValue result{VJ_VALUE_INT, 0, 987};
    const auto integer = [](std::int64_t n) {
        return VjValue{VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(n)};
    };
    const auto run = [&](BytesOperation op, std::span<const VjValue> args) {
        assert(call_bytes_runtime(values, op, args, result, error) == VJ_STATUS_OK);
        assert(error.empty());
        return result;
    };
    const auto reject = [&](BytesOperation op, std::span<const VjValue> args) {
        const auto before = result;
        assert(call_bytes_runtime(values, op, args, result, error) == VJ_STATUS_FAILED);
        assert(!error.empty() && result.tag == before.tag &&
            result.auxiliary == before.auxiliary && result.payload == before.payload);
    };
    std::array<std::uint8_t, 256> raw{};
    for (std::size_t i = 0; i < raw.size(); ++i) raw[i] = static_cast<std::uint8_t>(i);
    const auto input = *values.make_bytes(raw, error);
    assert(run(BytesOperation::Length, std::array{input}).payload == 256);
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const auto byte = run(BytesOperation::ByteAt, std::array{input, integer(i)});
        assert(byte.tag == VJ_VALUE_INT && byte.payload == i);
    }
    for (const auto index : {-1LL, 256LL, INT64_MAX}) {
        const auto absent = run(BytesOperation::ByteAt, std::array{input, integer(index)});
        assert(absent.tag == VJ_VALUE_NULL && absent.auxiliary == 0 && absent.payload == 0);
    }
    const auto slice = run(BytesOperation::Slice, std::array{input, integer(0), integer(256)});
    assert(slice.payload != input.payload);
    const auto slice_view = *values.bytes_view(slice, error);
    assert(std::equal(slice_view.begin(), slice_view.end(), raw.begin(), raw.end()));
    auto empty = run(BytesOperation::Slice, std::array{input, integer(256), integer(256)});
    assert(values.bytes_view(empty, error)->empty());
    const auto last = run(BytesOperation::Slice, std::array{input, integer(255), integer(256)});
    assert(run(BytesOperation::Contains, std::array{input, last}).payload == 1);
    assert(run(BytesOperation::StartsWith, std::array{input, last}).payload == 0);
    assert(run(BytesOperation::Contains, std::array{input, empty}).payload == 1);
    assert(run(BytesOperation::Contains, std::array{empty, empty}).payload == 1);
    assert(run(BytesOperation::StartsWith, std::array{empty, empty}).payload == 1);
    assert(run(BytesOperation::Contains, std::array{empty, input}).payload == 0);
    const auto text = *values.make_string(std::string_view("A\0\xc3\xa9", 4), error);
    const auto encoded = run(BytesOperation::FromString, std::array{text});
    assert(values.bytes_view(encoded, error)->size() == 4);
    const auto needle = *values.make_string("a", error);
    assert(run(BytesOperation::ContainsAsciiIgnoreCase, std::array{encoded, needle}).payload == 1);
    const auto non_ascii = *values.make_string("\xc3\xa9", error);
    reject(BytesOperation::ContainsAsciiIgnoreCase, std::array{input, non_ascii});
    const auto invalid_utf8 = *values.make_string("\xff", error);
    reject(BytesOperation::FromString, std::array{invalid_utf8});
    reject(BytesOperation::Length, {});
    reject(BytesOperation::Length, std::array{text});
    reject(BytesOperation::ByteAt, std::array{input, VjValue{VJ_VALUE_INT, 1, 0}});
    reject(BytesOperation::Slice, std::array{input, integer(-1), integer(1)});
    reject(BytesOperation::Slice, std::array{input, integer(10), integer(9)});
    reject(BytesOperation::Slice, std::array{input, integer(0), integer(257)});
    reject(BytesOperation::Contains, std::array{input, text});
    reject(static_cast<BytesOperation>(999), {});
    ValueStore foreign;
    const auto other = *foreign.make_bytes(raw, error);
    reject(BytesOperation::Length, std::array{other});
    // Repeated-prefix cases exercise the KMP fallback without timing claims.
    std::vector<std::uint8_t> repeated(4096, 'a'); repeated.back() = 'b';
    const auto long_input = *values.make_bytes(repeated, error);
    std::array<std::uint8_t, 5> prefix{'a', 'a', 'a', 'a', 'b'};
    const auto long_needle = *values.make_bytes(prefix, error);
    assert(run(BytesOperation::Contains, std::array{long_input, long_needle}).payload == 1);
    // Exhaustive short binary alphabets compare search against the STL oracle.
    for (unsigned x = 0; x < 32; ++x) {
        std::array<std::uint8_t, 5> hay{};
        for (unsigned i = 0; i < 5; ++i) hay[i] = (x >> i) & 1;
        for (unsigned y = 0; y < 8; ++y) {
            std::array<std::uint8_t, 3> pattern{};
            for (unsigned i = 0; i < 3; ++i) pattern[i] = (y >> i) & 1;
            assert(bytes_contains(hay, pattern, false) ==
                (std::search(hay.begin(), hay.end(), pattern.begin(), pattern.end()) != hay.end()));
        }
    }
    assert(values.collect(std::array{slice}, error));
    assert(run(BytesOperation::Length, std::array{slice}).payload == 256);
    reject(BytesOperation::Length, std::array{input});
}

void test_optional_scalar_ownership() {
    ValueStore values;
    std::string error;
    const VjValue null{VJ_VALUE_NULL, 0, 0};
    const std::array<std::uint64_t, 5> integers{0, 1, UINT64_MAX, 0x8000000000000000ULL, 0x7fffffffffffffffULL};
    std::vector<VjValue> roots;
    for (const auto bits : integers) {
        const VjValue input{VJ_VALUE_INT, 0, bits};
        const auto box = *values.make_optional_scalar(ValueKind::Int, input, error);
        assert(box.tag == VJ_VALUE_HEAP_HANDLE && box.payload != 0);
        const auto restored = *values.optional_scalar_value(ValueKind::Int, box, error);
        assert(restored.tag == input.tag && restored.payload == bits && restored.auxiliary == 0);
        assert(values.copy_value(box, error)->payload == box.payload);
        assert(!values.optional_scalar_value(ValueKind::Bool, box, error));
        roots.push_back(box);
    }
    const auto absent = *values.make_optional_scalar(ValueKind::Int, null, error);
    assert(absent.tag == VJ_VALUE_NULL && absent.payload == 0);
    assert(values.optional_scalar_value(ValueKind::Int, absent, error)->tag == VJ_VALUE_NULL);
    const auto false_box = *values.make_optional_scalar(ValueKind::Bool, {VJ_VALUE_BOOL, 0, 0}, error);
    assert(values.optional_scalar_value(ValueKind::Bool, false_box, error)->tag == VJ_VALUE_BOOL);
    const auto nan_box = *values.make_optional_scalar(ValueKind::Float,
        {VJ_VALUE_FLOAT64, 0, 0x7ff8000000001234ULL}, error);
    assert(values.optional_scalar_value(ValueKind::Float, nan_box, error)->payload == 0x7ff8000000001234ULL);
    VjValue result{VJ_VALUE_INT, 0, 999};
    assert(call_optional_runtime(values, OptionalOperation::HasValue, 1,
        std::array{false_box}, result, error) == VJ_STATUS_OK && result.payload == 1);
    assert(call_optional_runtime(values, OptionalOperation::Unwrap, 3,
        std::array{nan_box}, result, error) == VJ_STATUS_OK && result.payload == 0x7ff8000000001234ULL);
    const auto before = result;
    assert(call_optional_runtime(values, OptionalOperation::Unwrap, 2,
        std::array{null}, result, error) == VJ_STATUS_FAILED);
    assert(result.tag == before.tag && result.payload == before.payload);
    assert(call_optional_runtime(values, OptionalOperation::HasValue, 2,
        std::array{false_box}, result, error) == VJ_STATUS_FAILED);
    assert(call_optional_runtime(values, OptionalOperation::Wrap, 2,
        std::array{null}, result, error) == VJ_STATUS_FAILED);
    for (std::uint32_t reference_identity : {4U, 5U}) {
        VjValue reference_result{VJ_VALUE_INT, 0, 999};
        assert(call_optional_runtime(values, OptionalOperation::None, reference_identity,
            {}, reference_result, error) == VJ_STATUS_OK);
        assert(reference_result.tag == VJ_VALUE_NULL && reference_result.auxiliary == 0 && reference_result.payload == 0);
        assert(call_optional_runtime(values, OptionalOperation::Wrap, reference_identity,
            {}, reference_result, error) == VJ_STATUS_FAILED);
        assert(call_optional_runtime(values, OptionalOperation::None, reference_identity,
            std::span<const VjValue>(&reference_result, 1), reference_result, error) == VJ_STATUS_FAILED);
        assert(reference_result.tag == VJ_VALUE_NULL && reference_result.payload == 0);
    }
    assert(call_optional_runtime(values, OptionalOperation::None, 99, {}, result, error) == VJ_STATUS_FAILED);
    assert(call_optional_runtime(values, OptionalOperation::None, 2,
        std::array{null}, result, error) == VJ_STATUS_FAILED);
    assert(call_optional_runtime(values, static_cast<OptionalOperation>(99), 2,
        std::array{roots[0]}, result, error) == VJ_STATUS_FAILED);
    assert(result.tag == before.tag && result.payload == before.payload);
    assert(!values.make_optional_scalar(ValueKind::Bool, {VJ_VALUE_BOOL, 0, 2}, error));
    assert(!values.make_optional_scalar(ValueKind::Int, {VJ_VALUE_INT, 1, 0}, error));
    assert(!values.make_optional_scalar(ValueKind::Int, {VJ_VALUE_NULL, 0, 1}, error));
    assert(!values.make_optional_scalar(ValueKind::String, null, error));
    const std::array fields{ValueType{ValueKind::NullableInt}, ValueType{ValueKind::NullableBool},
        ValueType{ValueKind::NullableFloat}};
    const auto layout = *values.register_record_layout(fields, error);
    auto record = *values.make_record(layout, std::array{roots[0], false_box, nan_box}, error);
    assert(!values.make_record(layout, std::array{null, roots[0], nan_box}, error));
    assert(!values.make_record(layout, std::array{VjValue{VJ_VALUE_INT, 0, 0}, null, null}, error));
    const auto copy = *values.copy_value(record, error);
    assert(values.collect(std::array{copy}, error));
    const auto retained = *values.record_get(copy, layout, 0, error);
    assert(values.optional_scalar_value(ValueKind::Int, retained, error)->payload == 0);
    assert(values.optional_scalar_value(ValueKind::Bool, false_box, error));
    assert(values.optional_scalar_value(ValueKind::Float, nan_box, error));
    assert(!values.optional_scalar_value(ValueKind::Int, roots[1], error));
    ValueStore foreign;
    const auto other = *foreign.make_optional_scalar(ValueKind::Int, {VJ_VALUE_INT, 0, 1}, error);
    assert(!values.optional_scalar_value(ValueKind::Int, other, error));
    assert(values.collect({}, error));
    assert(!values.optional_scalar_value(ValueKind::Int, retained, error));
    const auto replacement = *values.make_optional_scalar(ValueKind::Int, {VJ_VALUE_INT, 0, 9}, error);
    assert(replacement.payload != retained.payload);
    ValueStore moved(std::move(values));
    assert(moved.optional_scalar_value(ValueKind::Int, replacement, error)->payload == 9);
    assert(!values.optional_scalar_value(ValueKind::Int, replacement, error));
}

int main() {
    test_aggregate_borrowed_receivers();
    test_borrowed_root_source_collection();
    {
        ValueStore callable_values;
        std::string error;
        const ValueType fields[] = {{ValueKind::Function, 0, 7}};
        const auto layout = callable_values.register_record_layout(fields, error);
        assert(layout);
        const VjValue function{VJ_VALUE_FUNCTION_ID, 0, 55};
        assert(!callable_values.make_record(*layout, std::array{function}, error));
        std::uint64_t accepted_identity = 55;
        const auto validator = [](void* context, VjValue value, std::uint32_t signature) noexcept {
            return value.tag == VJ_VALUE_FUNCTION_ID && value.auxiliary == 0 &&
                value.payload == *static_cast<std::uint64_t*>(context) && signature == 7;
        };
        assert(callable_values.bind_callable_validator(&accepted_identity, validator, error));
        assert(!callable_values.bind_callable_validator(&accepted_identity, validator, error));
        auto record = callable_values.make_record(*layout, std::array{function}, error);
        assert(record);
        const auto stored = callable_values.record_get(*record, *layout, 0, error);
        assert(stored && stored->payload == 55);
        auto invalid = function;
        invalid.payload = 56;
        assert(!callable_values.record_set(*record, *layout, 0, invalid, error));
        const ValueType invalid_signature[] = {{ValueKind::Function, 0, 8}};
        const auto other = callable_values.register_record_layout(invalid_signature, error);
        assert(other && !callable_values.make_record(*other, std::array{function}, error));
        std::vector<VjValue> reachable;
        assert(callable_values.trace_reachable(std::array{*record}, reachable, error));
        bool found = false;
        for (const auto value : reachable)
            found = found || (value.tag == VJ_VALUE_FUNCTION_ID && value.payload == 55);
        assert(found);
        callable_values.invalidate_callable_validator(&accepted_identity);
        assert(!callable_values.make_record(*layout, std::array{function}, error));
        assert(!callable_values.bind_callable_validator(&accepted_identity, validator, error));
    }
    test_optional_scalar_ownership();
    test_bytes_runtime_contract();
    test_binary_buffer_ownership();
    test_url_runtime();
    test_string_runtime();
    test_stdout_host_boundary();
    test_array_runtime_boundary();
    test_array_identity_partition();
    test_checked_record_array_graph();
    test_aggregate_registration_atomicity();
    test_fixed_array_shapes();
    test_record_runtime_boundary();
    test_string_concatenation();
    test_checked_record_layout_binding();
    test_indexed_records();
    test_string_content_equality();
    ValueStore values(17);
    std::string error;

    std::array<VjValue, 2> initial{
        VjValue{VJ_VALUE_INT, 0, 10},
        VjValue{VJ_VALUE_BOOL, 0, 1},
    };
    auto original = values.make_array(initial, error);
    assert(original && error.empty());
    ValueStore other_values(18);
    ValueStore allocated_owner;
    ValueStore another_allocated_owner;
    assert(allocated_owner.arena_id() != values.arena_id());
    assert(allocated_owner.arena_id() != other_values.arena_id());
    assert(allocated_owner.arena_id() != another_allocated_owner.arena_id());
    std::uint32_t retired_id = 0;
    {
        ValueStore temporary_owner;
        retired_id = temporary_owner.arena_id();
    }
    ValueStore after_retirement;
    assert(after_retirement.arena_id() > retired_id);
    assert(!other_values.array_length(*original, error));
    error.clear();
    bool rejected_duplicate_owner = false;
    try {
        ValueStore duplicate_owner(17);
    } catch (const std::invalid_argument&) {
        rejected_duplicate_owner = true;
    }
    assert(rejected_duplicate_owner);
    auto snapshot = values.copy_value(*original, error);
    assert(snapshot && error.empty());

    assert(values.array_append(*original, VjValue{VJ_VALUE_INT, 0, 20}, error));
    auto original_length = values.array_length(*original, error);
    auto snapshot_length = values.array_length(*snapshot, error);
    assert(original_length && *original_length == 3);
    assert(snapshot_length && *snapshot_length == 2);
    assert(values.array_set(*snapshot, 0, VjValue{VJ_VALUE_INT, 0, 99}, error));
    auto first_original = values.array_get(*original, 0, error);
    auto first_snapshot = values.array_get(*snapshot, 0, error);
    assert(first_original && first_original->payload == 10);
    assert(first_snapshot && first_snapshot->payload == 99);

    auto object = values.make_object(error);
    assert(object && values.object_set(*object, "items", *original, error));
    auto object_copy = values.copy_value(*object, error);
    assert(object_copy && values.object_set(*object, "count", VjValue{VJ_VALUE_INT, 0, 3}, error));
    auto copied_items = values.object_get(*object_copy, "items", error);
    assert(copied_items);
    auto copied_items_length = values.array_length(*copied_items, error);
    assert(copied_items_length && *copied_items_length == 3);
    assert(values.array_append(*copied_items, VjValue{VJ_VALUE_INT, 0, 30}, error));
    auto retained_items = values.object_get(*object_copy, "items", error);
    assert(retained_items);
    auto retained_items_length = values.array_length(*retained_items, error);
    assert(retained_items_length && *retained_items_length == 3);

    auto text = values.make_string("value-store", error);
    assert(text);
    auto view = values.string_view(*text, error);
    assert(view && *view == "value-store");

    const std::array<VjValue, 1> roots{*object_copy};
    std::vector<VjValue> reachable;
    assert(values.trace_reachable(roots, reachable, error));
    bool found_root = false;
    bool found_scalar = false;
    for (const auto value : reachable) {
        found_root = found_root || (value.tag == object_copy->tag &&
            value.auxiliary == object_copy->auxiliary && value.payload == object_copy->payload);
        found_scalar = found_scalar || (value.tag == VJ_VALUE_INT && value.payload == 10);
    }
    assert(found_root && found_scalar);
    // Traversal alone does not reclaim an otherwise unreachable value.
    assert(values.string_view(*text, error));
    assert(values.prepare_collection(error));
    auto foreign = reachable;
    foreign.push_back(VjValue{VJ_VALUE_HEAP_HANDLE, 0, 1});
    assert(!values.sweep_traced(foreign));
    assert(values.string_view(*text, error));
    assert(values.sweep_traced(reachable));
    assert(values.object_get(*object_copy, "items", error));
    assert(values.array_length(*original, error) == 3);
    assert(!values.array_length(*snapshot, error));
    error.clear();
    auto replacement = values.make_array(std::span<const VjValue>{}, error);
    assert(replacement && replacement->payload != original->payload);

    auto self_snapshot = values.make_array(std::span<const VjValue>{}, error);
    assert(self_snapshot && values.array_append(*self_snapshot, *self_snapshot, error));
    assert(values.live_allocation_count() >= 1);
    const std::array<VjValue, 1> self_snapshot_root{*self_snapshot};
    assert(values.collect(self_snapshot_root, error));
    assert(values.live_allocation_count() > 0);
    auto self_snapshot_length = values.array_length(*self_snapshot, error);
    assert(self_snapshot_length && *self_snapshot_length == 1);
    assert(values.collect(std::span<const VjValue>{}, error));
    assert(values.live_allocation_count() == 0);
    error.clear();
    assert(!values.array_length(*self_snapshot, error));

    std::cout << "C++ immutable value-store and tracing checks passed\n";
    return 0;
}
