#include "vj/value_store.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/variant_runtime.hpp"
#include <array>
#include <bit>
#include <cassert>
#include <limits>
using namespace vj::engine::cpp;
static void test_checked_schema_binding() {
    IRType enumeration{},unit{},integer{},array{};
    enumeration.kind=IR_TYPE_STRUCT; enumeration.is_checked_variant=true;
    unit.kind=IR_TYPE_VOID; integer.kind=IR_TYPE_I64;
    array.kind=IR_TYPE_ARRAY; array.array.element_type=&enumeration;
    char empty_name[]="Empty",number_name[]="Integer",children[]="Children";
    IRCheckedVariantAlternative alternatives[]{{-5,empty_name,&unit},{7,number_name,&integer},{11,children,&array}};
    enumeration.checked_variants=alternatives; enumeration.checked_variant_count=3;
    const IRType* root=&enumeration; std::string error;
    auto graph=CheckedTypeGraph::capture(std::span(&root,1),error); assert(graph);
    ValueStore values; auto bindings=CheckedAggregateLayouts::bind(*graph,values,error); assert(bindings);
    auto layout=bindings->layout(graph->roots()[0],values); assert(layout);
    auto value=values.make_variant(*layout,7,VjValue{VJ_VALUE_INT,0,42},error); assert(value);
    VjValue result{};
    const VjValue tag{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(std::int64_t{-5})};
    assert(call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{tag},result,error)==VJ_STATUS_OK);
    const auto empty=result;
    assert(call_variant_runtime(values,VariantOperation::Tag,*layout,
        std::array{empty},result,error)==VJ_STATUS_OK && result.payload==tag.payload);
    assert(call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{empty,tag},result,error)==VJ_STATUS_FAILED);
    const VjValue number_tag{VJ_VALUE_INT,0,7},number{VJ_VALUE_INT,0,42};
    assert(call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{number_tag,number},result,error)==VJ_STATUS_OK);
    const auto constructed=result;
    assert(call_variant_runtime(values,VariantOperation::Copy,*layout,
        std::array{constructed},result,error)==VJ_STATUS_OK);
    assert(call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{result,number_tag},result,error)==VJ_STATUS_OK && result.payload==42);
    assert(call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{constructed,tag},result,error)==VJ_STATUS_FAILED);
    assert(call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{VjValue{VJ_VALUE_BOOL,0,1}},result,error)==VJ_STATUS_FAILED);
    assert(call_variant_runtime(values,VariantOperation::Construct,*layout,{},result,error)==VJ_STATUS_FAILED);
    assert(call_variant_runtime(values,static_cast<VariantOperation>(99),*layout,
        std::array{constructed},result,error)==VJ_STATUS_FAILED);
    assert(call_variant_runtime(values,VariantOperation::Tag,0,
        std::array{constructed},result,error)==VJ_STATUS_FAILED);
    assert(values.variant_payload(*value,*layout,7,error)->payload==42);
    assert(!values.make_record(*layout,{},error));
    assert(!values.make_variant(*layout,7,VjValue{VJ_VALUE_BOOL,0,1},error));
    auto array_layout=bindings->layout(graph->nodes()[graph->roots()[0]].children[2],values); assert(array_layout);
    auto nested=values.make_typed_array(*array_layout,std::array{*value},error); assert(nested);
    auto parent=values.make_variant(*layout,11,*nested,error); assert(parent);
    assert(values.collect(std::array{*parent},error));
    assert(values.variant_tag(*value,*layout,error)==7);
}
int main() {
    test_checked_schema_binding();
    ValueStore store; std::string error;
    const AggregateLayout shapes[]{
        {AggregateKind::Variant, {}, std::nullopt,
            {{-5,std::nullopt},{0,ValueType{ValueKind::Bool}},{1,ValueType{ValueKind::Int}},
             {2,ValueType{ValueKind::Float}},{3,ValueType{ValueKind::String}},
             {4,ValueType{ValueKind::Array,2}},{5,ValueType{ValueKind::Variant,1}},
             {6,ValueType{ValueKind::NullableVariant,1}}}},
        {AggregateKind::Array, {{ValueKind::Int}}},
        {AggregateKind::Variant,{},std::nullopt,{{-5,std::nullopt}}},
        {AggregateKind::Record,{{ValueKind::NullableVariant,1}}},
        {AggregateKind::Variant,{},std::nullopt,{}}
    };
    const auto layouts = store.register_aggregate_layouts(shapes,error); assert(layouts);
    assert(layouts->size()==5);
    auto unit=store.make_variant(1,-5,std::nullopt,error); assert(unit);
    assert(store.variant_tag(*unit,1,error)==-5);
    assert(!store.variant_payload(*unit,1,-5,error));
    assert(!store.variant_tag(*unit,3,error));
    assert(!store.make_variant(1,99,std::nullopt,error));
    assert(!store.make_variant(5,0,std::nullopt,error));
    const VjValue truth{VJ_VALUE_BOOL,0,1};
    auto boolean=store.make_variant(1,0,truth,error); assert(boolean);
    assert(store.variant_payload(*boolean,1,0,error)->tag==VJ_VALUE_BOOL);
    assert(!store.make_variant(1,0,std::nullopt,error));
    assert(!store.make_variant(1,-5,truth,error));
    assert(!store.make_variant(1,1,truth,error));
    assert(!store.variant_payload(*boolean,1,1,error));
    const VjValue integer{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min())};
    auto number=store.make_variant(1,1,integer,error); assert(number);
    assert(store.variant_payload(*number,1,1,error)->payload==integer.payload);
    const VjValue floating{VJ_VALUE_FLOAT64,0,std::bit_cast<std::uint64_t>(-0.0)};
    auto real=store.make_variant(1,2,floating,error); assert(real);
    assert(store.variant_payload(*real,1,2,error)->payload==floating.payload);
    auto text=store.make_string(std::string("a\0b",3),error); assert(text);
    auto string=store.make_variant(1,3,*text,error); assert(string);
    const auto copied=store.copy_value(*string,error); assert(copied);
    auto values=store.make_typed_array(2,std::array{integer},error); assert(values);
    auto array=store.make_variant(1,4,*values,error); assert(array);
    assert(store.array_append(*values,integer,error));
    auto extracted=store.variant_payload(*array,1,4,error); assert(extracted);
    assert(store.array_length(*extracted,error)==1);
    assert(store.array_append(*extracted,integer,error));
    auto again=store.variant_payload(*array,1,4,error); assert(again);
    assert(store.array_length(*again,error)==1);
    auto branch=unit;
    for (int i=0;i<2000;++i) { branch=store.make_variant(1,5,*branch,error); assert(branch); }
    const VjValue null{VJ_VALUE_NULL,0,0};
    auto nullable=store.make_variant(1,6,null,error); assert(nullable);
    assert(store.variant_payload(*nullable,1,6,error)->tag==VJ_VALUE_NULL);
    auto record=store.make_record(4,std::array{*branch},error); assert(record);
    auto absent=store.make_record(4,std::array{null},error); assert(absent);
    auto alternate=store.make_variant(3,-5,std::nullopt,error); assert(alternate);
    assert(!store.make_record(4,std::array{*alternate},error));
    ValueStore foreign;
    assert(!foreign.variant_tag(*unit,1,error));
    auto duplicate=shapes[0];duplicate.alternatives.push_back(duplicate.alternatives.front());
    const auto count=store.aggregate_layout_count();
    assert(!store.register_aggregate_layouts(std::array{duplicate},error));
    assert(store.aggregate_layout_count()==count);
    auto invalid=shapes[0]; invalid.alternatives[0].payload=ValueType{ValueKind::Variant,2};
    assert(!store.register_aggregate_layouts(std::array{invalid},error));
    assert(store.aggregate_layout_count()==count);
    assert(store.collect(std::array{*record,*array,*copied,*nullable},error));
    assert(store.variant_tag(*branch,1,error)==5);
    assert(store.array_length(*store.variant_payload(*array,1,4,error),error)==1);
    assert(store.string_view(*store.variant_payload(*copied,1,3,error),error)==std::string_view("a\0b",3));
    assert(!store.variant_tag(*alternate,3,error));
    assert(store.collect({},error));
    assert(!store.variant_tag(*branch,1,error));
}
