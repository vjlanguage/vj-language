#include "doctest/doctest.h"
#include "vj/json_value_host.hpp"
#include <cstdlib>
#include <new>
using namespace vj::engine::cpp;
namespace { thread_local int allocation_failure = -1; }
// Consume the injected failure once so normal error reporting can allocate.
void* operator new(std::size_t size) {
    if (allocation_failure >= 0 && allocation_failure-- == 0) {
        allocation_failure = -1; throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size ? size : 1)) return memory;
    throw std::bad_alloc();
}
void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
TEST_CASE("JSON value host preserves checked variant and publication contracts") {
    IRType enumeration{}, field{}, unit{}, boolean{}, integer{}, floating{}, text{}, array{}, object{};
    unit.kind=IR_TYPE_VOID; boolean.kind=IR_TYPE_I1; integer.kind=IR_TYPE_I64;
    floating.kind=IR_TYPE_F64; text.kind=IR_TYPE_STRING;
    char name[]="JsonValue", fn[]="JsonField", path[]="std/jsonValue.vj";
    enumeration.kind=IR_TYPE_STRUCT; enumeration.is_checked_variant=true;
    enumeration.name=name; enumeration.name_length=9; enumeration.defining_module_path=path;
    enumeration.has_declaration_offset=true; enumeration.declaration_offset=7;
    field.kind=IR_TYPE_STRUCT; field.name=fn; field.name_length=9; field.defining_module_path=path;
    field.has_declaration_offset=true; field.declaration_offset=8;
    char key[]="key", value[]="value";
    char* fields[]{value,key}; IRType* types[]{&enumeration,&text};
    field.struct_type.field_count=2; field.struct_type.field_names=fields; field.struct_type.field_types=types;
    array.kind=IR_TYPE_ARRAY; array.array.element_type=&enumeration;
    object.kind=IR_TYPE_ARRAY; object.array.element_type=&field;
    char n[]="Null", b[]="Bool", i[]="Integer", f[]="Float", t[]="String", a[]="Array", o[]="Object";
    IRCheckedVariantAlternative alternatives[]{{77,t,&text},{-2,f,&floating},{31,n,&unit},{5,i,&integer},{9,b,&boolean},{16,o,&object},{23,a,&array}};
    enumeration.checked_variants=alternatives; enumeration.checked_variant_count=7;
    const IRType* root=&enumeration; std::string error;
    std::unordered_map<const IRType*,std::uint32_t> ids;
    auto graph=CheckedTypeGraph::capture(std::span(&root,1),error,&ids); REQUIRE((graph));
    ValueStore values,other; auto layouts=CheckedAggregateLayouts::bind(*graph,values,error); REQUIRE((layouts));
    auto codec=JsonValueHost::bind_checked(ids.at(&enumeration),ids.at(&field),*graph,*layouts,values,error); REQUIRE((codec));
    const auto parse=[&](std::string_view source) {
        auto input=values.make_string(source,error); REQUIRE((input));
        VjValue out{}; REQUIRE((codec->parse(values,*input,out,error)==VJ_STATUS_OK)); REQUIRE((error.empty())); return out;
    };
    const auto wire=[&](VjValue value) {
        VjValue out{}; REQUIRE((codec->stringify(values,value,out,error)==VJ_STATUS_OK));
        const auto text=values.string_view(out,error);REQUIRE((text));
        return std::string(*text);
    };
    auto result=parse(R"({"a":[null,true,false,-9223372036854775808,9223372036854775807,1.25],"x":"\u0000\uD83D\uDE80","dup":1,"dup":2})");
    auto encoded=wire(result);
    REQUIRE((encoded=="{\"a\":[null,true,false,-9223372036854775808,9223372036854775807,1.25],\"x\":\"\\u0000🚀\",\"dup\":1,\"dup\":2}"));
    REQUIRE((wire(parse("[]"))=="[]")); REQUIRE((wire(parse("{}"))=="{}"));
    REQUIRE((wire(parse("9223372036854775808"))=="9.223372036854776e+18"));
    for(const auto input : {"", "{", "[1,]", "/*x*/null", "NaN", "1e999", "true false", "\"\\uD800\""}) {
        auto text_value=values.make_string(input,error); REQUIRE((text_value)); VjValue valid{};
        REQUIRE((JsonValueHost::is_valid(values,*text_value,valid,error)==VJ_STATUS_OK && valid.payload==0));
        VjValue invalid_output{VJ_VALUE_INT,0,123};
        REQUIRE((codec->parse(values,*text_value,invalid_output,error)==VJ_STATUS_FAILED));
        REQUIRE((error=="invalid JSON"));
        REQUIRE((invalid_output.tag==VJ_VALUE_INT && invalid_output.auxiliary==0 && invalid_output.payload==123));
    }
    auto invalid_utf8=values.make_string(std::string("\"\xc0\xaf\"",4),error); REQUIRE((invalid_utf8));
    VjValue output{VJ_VALUE_INT,0,123};
    REQUIRE((JsonValueHost::is_valid(values,*invalid_utf8,output,error)==VJ_STATUS_OK && output.payload==0));
    auto valid_text=values.make_string("[\"hello\",0]",error); REQUIRE((valid_text));
    REQUIRE((JsonValueHost::is_valid(values,*valid_text,output,error)==VJ_STATUS_OK && output.payload==1));
    auto foreign=other.make_string("null",error); REQUIRE((foreign));
    output={VJ_VALUE_INT,0,123};
    REQUIRE((codec->parse(values,*foreign,output,error)==VJ_STATUS_FAILED && output.payload==123));
    REQUIRE((codec->parse(other,*foreign,output,error)==VJ_STATUS_FAILED && output.payload==123));
    REQUIRE((JsonValueHost::is_valid(values,{VJ_VALUE_INT,0,0},output,error)==VJ_STATUS_FAILED));
    const auto nested=[](unsigned count) {return std::string(count,'[')+"null"+std::string(count,']');};
    REQUIRE((!wire(parse(nested(512))).empty()));
    auto too_deep=values.make_string(nested(513),error); REQUIRE((too_deep)); output={VJ_VALUE_INT,0,123};
    REQUIRE((codec->parse(values,*too_deep,output,error)==VJ_STATUS_FAILED && output.payload==123));
    REQUIRE((error.find("depth limit")!=std::string::npos));
    // Cover output-slot atomicity across C++ allocation failures. yyjson uses
    // C allocations; this budget does not inject its document allocator.
    auto allocation_input=values.make_string("{\"long field name\":[\"a long string with owned storage\",1,true,null]}",error);
    REQUIRE((allocation_input));
    unsigned failures=0,successes=0;
    for (int budget=0;budget<100;++budget) {
        output={VJ_VALUE_INT,0,123};
        allocation_failure=budget;
        const auto status=codec->parse(values,*allocation_input,output,error);
        allocation_failure=-1;
        if(status==VJ_STATUS_OK) {
            ++successes; REQUIRE((error.empty()));
            REQUIRE((wire(output)=="{\"long field name\":[\"a long string with owned storage\",1,true,null]}"));
        } else {
            ++failures; REQUIRE((!error.empty()));
            REQUIRE((output.tag==VJ_VALUE_INT && output.auxiliary==0 && output.payload==123));
        }
    }
    REQUIRE((failures && successes));
    // Temporary documents and input strings no longer own the published result.
    REQUIRE((values.collect(std::span(&result,1),error))); REQUIRE((wire(result)==encoded));
    REQUIRE((codec->parse(values,*valid_text,output,error)==VJ_STATUS_FAILED));
    REQUIRE((values.collect({},error)));
    REQUIRE((codec->stringify(values,result,output,error)==VJ_STATUS_FAILED));
}
