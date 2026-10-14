#include "vj/sql_value_codec.hpp"
#include <cassert>
#include <limits>
#include <iostream>
using namespace vj::engine::cpp;
int main() {
    IRType enumeration{},unit{},boolean{},integer{},floating{},text{},row{},rows{};
    unit.kind=IR_TYPE_VOID;boolean.kind=IR_TYPE_I1;integer.kind=IR_TYPE_I64;
    floating.kind=IR_TYPE_F64;text.kind=IR_TYPE_STRING;
    enumeration.kind=IR_TYPE_STRUCT;enumeration.is_checked_variant=true;
    char name[]="SqlValue",path[]="std/dbTypes.vj";
    enumeration.name=name;enumeration.name_length=8;enumeration.defining_module_path=path;
    enumeration.has_declaration_offset=true;enumeration.declaration_offset=7;
    char n[]="Null",b[]="Bool",i[]="Integer",f[]="Float",t[]="String";
    IRCheckedVariantAlternative alternatives[]{{77,t,&text},{-2,f,&floating},{31,n,&unit},{5,i,&integer},{9,b,&boolean}};
    enumeration.checked_variants=alternatives;enumeration.checked_variant_count=5;
    row.kind=IR_TYPE_ARRAY;row.array.element_type=&enumeration;
    rows.kind=IR_TYPE_ARRAY;rows.array.element_type=&row;
    const IRType* root=&rows;std::string error;
    std::unordered_map<const IRType*, std::uint32_t> checked_ids;
    auto graph=CheckedTypeGraph::capture(std::span(&root,1),error,&checked_ids);assert(graph);
    ValueStore values,other;
    auto layouts=CheckedAggregateLayouts::bind(*graph,values,error);assert(layouts);
    auto codec=SqlValueCodec::bind_checked(checked_ids.at(&enumeration),*graph,*layouts,values,error);assert(codec);
    SqliteRows native{{std::monostate{},true,std::numeric_limits<std::int64_t>::min(),-0.0,std::string("a\0b",3)}, {}};
    auto result=codec->publish_rows(values,native,error);assert(result);
    assert(values.array_length(*result,error)==2);
    auto first=values.inspect_array_element(*result,0,error);assert(first);
    assert(!codec->detach_parameters(values,*first,error,5*sizeof(SqliteValue)+2));
    auto detached=codec->detach_parameters(values,*first,error,5*sizeof(SqliteValue)+3);assert(detached && *detached==native[0]);
    assert(std::bit_cast<std::uint64_t>(std::get<double>((*detached)[3]))==std::bit_cast<std::uint64_t>(-0.0));
    auto empty=values.inspect_array_element(*result,1,error);assert(empty);
    assert(codec->detach_parameters(values,*empty,error)->empty());
    auto wrong_layout=values.register_record_layout(std::array{ValueType{ValueKind::Int}},error);assert(wrong_layout);
    auto wrong=values.make_record(*wrong_layout,std::array{VjValue{VJ_VALUE_INT,0,1}},error);assert(wrong);
    assert(!codec->detach_parameters(values,*wrong,error));
    assert(!codec->publish_rows(other,native,error));
    assert(values.collect({},error));
    assert(std::get<std::string>((*detached)[4])==std::string("a\0b",3));
    assert(!codec->detach_parameters(values,*first,error));
    floating.kind=IR_TYPE_I64;
    std::unordered_map<const IRType*, std::uint32_t> malformed_ids;
    auto malformed=CheckedTypeGraph::capture(std::span(&root,1),error,&malformed_ids);assert(malformed);
    auto malformed_layouts=CheckedAggregateLayouts::bind(*malformed,values,error);assert(malformed_layouts);
    assert(!SqlValueCodec::bind_checked(malformed_ids.at(&enumeration),*malformed,*malformed_layouts,values,error));
    std::cout << "C++ checked SQL value codec tests passed\n";
}
