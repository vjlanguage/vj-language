#include "doctest/doctest.h"
#include "vj/value_store.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/variant_runtime.hpp"
#include <array>
#include <bit>
#include <limits>
#include <vector>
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
    auto graph=CheckedTypeGraph::capture(std::span(&root,1),error); REQUIRE((graph));
    ValueStore values; auto bindings=CheckedAggregateLayouts::bind(*graph,values,error); REQUIRE((bindings));
    auto layout=bindings->layout(graph->roots()[0],values); REQUIRE((layout));
    auto value=values.make_variant(*layout,7,VjValue{VJ_VALUE_INT,0,42},error); REQUIRE((value));
    VjValue result{};
    const VjValue tag{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(std::int64_t{-5})};
    REQUIRE((call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{tag},result,error)==VJ_STATUS_OK));
    const auto empty=result;
    REQUIRE((call_variant_runtime(values,VariantOperation::Tag,*layout,
        std::array{empty},result,error)==VJ_STATUS_OK && result.payload==tag.payload));
    REQUIRE((call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{empty,tag},result,error)==VJ_STATUS_FAILED));
    const VjValue number_tag{VJ_VALUE_INT,0,7},number{VJ_VALUE_INT,0,42};
    REQUIRE((call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{number_tag,number},result,error)==VJ_STATUS_OK));
    const auto constructed=result;
    REQUIRE((call_variant_runtime(values,VariantOperation::Copy,*layout,
        std::array{constructed},result,error)==VJ_STATUS_OK));
    REQUIRE((call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{result,number_tag},result,error)==VJ_STATUS_OK && result.payload==42));
    REQUIRE((call_variant_runtime(values,VariantOperation::Payload,*layout,
        std::array{constructed,tag},result,error)==VJ_STATUS_FAILED));
    REQUIRE((call_variant_runtime(values,VariantOperation::Construct,*layout,
        std::array{VjValue{VJ_VALUE_BOOL,0,1}},result,error)==VJ_STATUS_FAILED));
    REQUIRE((call_variant_runtime(values,VariantOperation::Construct,*layout,{},result,error)==VJ_STATUS_FAILED));
    REQUIRE((call_variant_runtime(values,static_cast<VariantOperation>(99),*layout,
        std::array{constructed},result,error)==VJ_STATUS_FAILED));
    REQUIRE((call_variant_runtime(values,VariantOperation::Tag,0,
        std::array{constructed},result,error)==VJ_STATUS_FAILED));
    const auto checked_payload=values.variant_payload(*value,*layout,7,error);
    REQUIRE((checked_payload));
    REQUIRE((checked_payload->payload==42));
    REQUIRE((!values.make_record(*layout,{},error)));
    REQUIRE((!values.make_variant(*layout,7,VjValue{VJ_VALUE_BOOL,0,1},error)));
    auto array_layout=bindings->layout(graph->nodes()[graph->roots()[0]].children[2],values); REQUIRE((array_layout));
    auto nested=values.make_typed_array(*array_layout,std::array{*value},error); REQUIRE((nested));
    auto parent=values.make_variant(*layout,11,*nested,error); REQUIRE((parent));
    REQUIRE((values.collect(std::array{*parent},error)));
    REQUIRE((values.variant_tag(*value,*layout,error)==7));
}
TEST_CASE("variant values preserve checked schemas and immutable payloads") {
    test_checked_schema_binding();
    ValueStore store; std::string error;
    const AggregateLayout shapes[]{
        {AggregateKind::Variant, std::vector<ValueType>{}, std::nullopt,
            std::vector<VariantAlternative>{{-5,std::nullopt},{0,ValueType{ValueKind::Bool}},{1,ValueType{ValueKind::Int}},
             {2,ValueType{ValueKind::Float}},{3,ValueType{ValueKind::String}},
             {4,ValueType{ValueKind::Array,2}},{5,ValueType{ValueKind::Variant,1}},
             {6,ValueType{ValueKind::NullableVariant,1}}}},
        {AggregateKind::Array, {{ValueKind::Int}}},
        {AggregateKind::Variant,std::vector<ValueType>{},std::nullopt,std::vector<VariantAlternative>{{-5,std::nullopt}}},
        {AggregateKind::Record,{{ValueKind::NullableVariant,1}}},
        {AggregateKind::Variant,std::vector<ValueType>{},std::nullopt,std::vector<VariantAlternative>{}}
    };
    const auto layouts = store.register_aggregate_layouts(shapes,error); REQUIRE((layouts));
    REQUIRE((layouts->size()==5));
    auto unit=store.make_variant(1,-5,std::nullopt,error); REQUIRE((unit));
    REQUIRE((store.variant_tag(*unit,1,error)==-5));
    REQUIRE((!store.variant_payload(*unit,1,-5,error)));
    REQUIRE((!store.variant_tag(*unit,3,error)));
    REQUIRE((!store.make_variant(1,99,std::nullopt,error)));
    REQUIRE((!store.make_variant(5,0,std::nullopt,error)));
    const VjValue truth{VJ_VALUE_BOOL,0,1};
    auto boolean=store.make_variant(1,0,truth,error); REQUIRE((boolean));
    const auto boolean_payload=store.variant_payload(*boolean,1,0,error);
    REQUIRE((boolean_payload));
    REQUIRE((boolean_payload->tag==VJ_VALUE_BOOL));
    REQUIRE((!store.make_variant(1,0,std::nullopt,error)));
    REQUIRE((!store.make_variant(1,-5,truth,error)));
    REQUIRE((!store.make_variant(1,1,truth,error)));
    REQUIRE((!store.variant_payload(*boolean,1,1,error)));
    const VjValue integer{VJ_VALUE_INT,0,std::bit_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min())};
    auto number=store.make_variant(1,1,integer,error); REQUIRE((number));
    const auto number_payload=store.variant_payload(*number,1,1,error);
    REQUIRE((number_payload));
    REQUIRE((number_payload->payload==integer.payload));
    const VjValue floating{VJ_VALUE_FLOAT64,0,std::bit_cast<std::uint64_t>(-0.0)};
    auto real=store.make_variant(1,2,floating,error); REQUIRE((real));
    const auto real_payload=store.variant_payload(*real,1,2,error);
    REQUIRE((real_payload));
    REQUIRE((real_payload->payload==floating.payload));
    auto text=store.make_string(std::string("a\0b",3),error); REQUIRE((text));
    auto string=store.make_variant(1,3,*text,error); REQUIRE((string));
    const auto copied=store.copy_value(*string,error); REQUIRE((copied));
    auto values=store.make_typed_array(2,std::array{integer},error); REQUIRE((values));
    auto array=store.make_variant(1,4,*values,error); REQUIRE((array));
    REQUIRE((store.array_append(*values,integer,error)));
    auto extracted=store.variant_payload(*array,1,4,error); REQUIRE((extracted));
    REQUIRE((store.array_length(*extracted,error)==1));
    REQUIRE((store.array_append(*extracted,integer,error)));
    auto again=store.variant_payload(*array,1,4,error); REQUIRE((again));
    REQUIRE((store.array_length(*again,error)==1));
    auto branch=unit;
    for (int i=0;i<2000;++i) { branch=store.make_variant(1,5,*branch,error); REQUIRE((branch)); }
    const VjValue null{VJ_VALUE_NULL,0,0};
    auto nullable=store.make_variant(1,6,null,error); REQUIRE((nullable));
    const auto nullable_payload=store.variant_payload(*nullable,1,6,error);
    REQUIRE((nullable_payload));
    REQUIRE((nullable_payload->tag==VJ_VALUE_NULL));
    auto record=store.make_record(4,std::array{*branch},error); REQUIRE((record));
    auto absent=store.make_record(4,std::array{null},error); REQUIRE((absent));
    auto alternate=store.make_variant(3,-5,std::nullopt,error); REQUIRE((alternate));
    REQUIRE((!store.make_record(4,std::array{*alternate},error)));
    ValueStore foreign;
    REQUIRE((!foreign.variant_tag(*unit,1,error)));
    auto duplicate=shapes[0];duplicate.alternatives.push_back(duplicate.alternatives.front());
    const auto count=store.aggregate_layout_count();
    REQUIRE((!store.register_aggregate_layouts(std::array{duplicate},error)));
    REQUIRE((store.aggregate_layout_count()==count));
    auto invalid=shapes[0]; invalid.alternatives[0].payload=ValueType{ValueKind::Variant,2};
    REQUIRE((!store.register_aggregate_layouts(std::array{invalid},error)));
    REQUIRE((store.aggregate_layout_count()==count));
    REQUIRE((store.collect(std::array{*record,*array,*copied,*nullable},error)));
    REQUIRE((store.variant_tag(*branch,1,error)==5));
    const auto final_array_payload=store.variant_payload(*array,1,4,error);
    REQUIRE((final_array_payload));
    REQUIRE((store.array_length(*final_array_payload,error)==1));
    const auto final_string_payload=store.variant_payload(*copied,1,3,error);
    REQUIRE((final_string_payload));
    REQUIRE((store.string_view(*final_string_payload,error)==std::string_view("a\0b",3)));
    REQUIRE((!store.variant_tag(*alternate,3,error)));
    REQUIRE((store.collect({},error)));
    REQUIRE((!store.variant_tag(*branch,1,error)));
}
