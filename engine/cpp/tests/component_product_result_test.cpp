#include "vj/component_product_session.hpp"
#include "support/component_json_program.hpp"
#include <bit>
#include <cassert>
#include <iostream>
#include <type_traits>

using namespace vj::engine::cpp;
static_assert(!std::is_copy_constructible_v<ComponentProductResult>);
static std::shared_ptr<const CheckedComponentProgram> program(unsigned shape,bool absent=false){
    std::string error;
    auto record=fixture::node(IR_TYPE_STRUCT,{0,1});record.name="Reply";record.defining_module="test.product";record.has_declaration_offset=true;record.declaration_offset=10;record.field_names={"number","text"};
    auto empty=fixture::node(IR_TYPE_STRUCT);empty.name="EmptyReply";empty.defining_module=record.defining_module;empty.has_declaration_offset=true;empty.declaration_offset=11;
    auto choice=fixture::node(IR_TYPE_STRUCT,{4,2});choice.name="ReplyChoice";choice.defining_module=record.defining_module;choice.has_declaration_offset=true;choice.declaration_offset=12;choice.is_variant=true;choice.field_names={"Reply","None"};choice.variant_tags={-7,99};
    auto graph=CheckedTypeGraph::admit_owned({fixture::node(IR_TYPE_I64),fixture::node(IR_TYPE_STRING),fixture::node(IR_TYPE_VOID),fixture::node(IR_TYPE_I1),record,empty,choice,
        fixture::node(IR_TYPE_NULLABLE,{0}),fixture::node(IR_TYPE_ARRAY,{4}),fixture::node(IR_TYPE_NULL),fixture::node(IR_TYPE_FUNCTION,{shape})},{10,4,5,6,7,8},error);assert(graph);
    auto plan=CheckedAggregateLayoutPlan::capture(*graph,error);assert(plan);
    CheckedProgramTables t;t.checked_types_=*graph;t.function_signatures_={*graph->identity(10)};t.function_results_={*graph->identity(shape)};t.function_names_={"resultEntry"};t.functions_.resize(1);
    assert(t.literals_.append(std::string_view("owned\0text",10),error)==0);
    auto& b=t.functions_[0];const unsigned kind=shape==0?VJ_CPP_SCALAR_INT:shape==2?VJ_CPP_SCALAR_VOID:shape==3?VJ_CPP_SCALAR_BOOL:shape==7?VJ_CPP_SCALAR_NULLABLE_HANDLE:VJ_CPP_SCALAR_HANDLE;
    b.descriptor.result_type=kind;b.descriptor.value_count=(shape==3 || shape==5 || shape==7 || shape==8)?4u:3u;
    b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=INT64_MIN},
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_RECORD_PRIMITIVE,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*plan->layout(4),.immediate=1,.call_argument_count=2}};
    b.call_arguments={{0},{1}};unsigned returned=2;
    if(shape==0)returned=0;
    else if(shape==2)returned=UINT32_MAX;
    else if(shape==3){b.instructions.push_back({.opcode=VJ_CPP_OPCODE_BOOL_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_BOOL,.immediate=1});returned=3;}
    else if(shape==5){b.instructions.push_back({.opcode=VJ_CPP_OPCODE_RECORD_PRIMITIVE,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*plan->layout(5),.immediate=1});returned=3;}
    else if(shape==8){b.instructions.push_back({.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=*plan->layout(8),.immediate=1,.first_call_argument=2,.call_argument_count=2});b.call_arguments.insert(b.call_arguments.end(),{{2},{2}});returned=3;}
    else if(shape==6){
        b.descriptor.value_count=5;b.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=3,.result_type=VJ_CPP_SCALAR_INT,.immediate=-7});
        b.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=4,.result_type=VJ_CPP_SCALAR_HANDLE,.host_module_index=variant_runtime_module,.host_function_ordinal=1,.host_result_type_index=*plan->layout(6),.first_call_argument=2,.call_argument_count=2});b.call_arguments.insert(b.call_arguments.end(),{{3},{2}});returned=4;
    }else if(shape==7){
        // Optional intrinsic metadata uses Integer=2, distinct from host type IDs.
        b.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=3,.result_type=VJ_CPP_SCALAR_NULLABLE_HANDLE,.host_module_index=optional_runtime_module,.host_function_ordinal=absent?1u:2u,.host_result_type_index=2,.first_call_argument=2,.call_argument_count=absent?0u:1u});if(!absent)b.call_arguments.push_back({0});returned=3;
    }
    b.blocks={{.instruction_count=static_cast<unsigned>(b.instructions.size()),.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=returned,.result_type=kind}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);auto code=CheckedComponentProgram::freeze(source,4096,error);assert(code);return code;
}
static std::shared_ptr<const CheckedComponentProgram> floating(std::string_view input){
    std::string error;auto t=fixture::program(input)->source()->owned_tables();
    std::vector<CheckedTypeNode> nodes(t.checked_types_.nodes().begin(),t.checked_types_.nodes().end());nodes.push_back(fixture::node(IR_TYPE_FUNCTION,{4}));
    auto g=CheckedTypeGraph::admit_owned(std::move(nodes),{0,9,10,11,12,13},error);assert(g);
    t.checked_types_=*g;t.function_signatures_[0]=*g->identity(13);t.function_results_[0]=*g->identity(4);
    auto plan=CheckedAggregateLayoutPlan::capture(*g,error);assert(plan);auto& b=t.functions_[0];b.descriptor.value_count=6;b.descriptor.result_type=VJ_CPP_SCALAR_FLOAT;
    b.instructions.push_back({.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=4,.result_type=VJ_CPP_SCALAR_INT,.immediate=9});
    b.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=5,.result_type=VJ_CPP_SCALAR_FLOAT,.host_module_index=variant_runtime_module,.host_function_ordinal=3,.host_result_type_index=*plan->layout(0),.first_call_argument=3,.call_argument_count=2});b.call_arguments.insert(b.call_arguments.end(),{{1},{4}});
    b.blocks[0].instruction_count=6;b.blocks[0].terminator.value=5;b.blocks[0].terminator.result_type=VJ_CPP_SCALAR_FLOAT;
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);auto code=CheckedComponentProgram::freeze(source,4096,error);assert(code);return code;
}
int main(){
    using K=ComponentProductResult::Segment::Kind;using S=ComponentProductResult::Segment;
    std::string error;
    for(unsigned shape:{0u,2u,3u,4u,5u,6u,7u,8u}){
        auto code=program(shape);auto owner=ComponentProductSession::create(code,32,4096,error);assert(owner);
        auto value=owner->execute(error);if(!value)std::cerr<<error<<'\n';assert(value && value->type_word()==code->source()->owned_tables().function_results_[0]);
        assert(owner->submit(0,error));assert(owner->close(error));owner.reset();
        if(shape==0){auto scalar=value->scalar(error);assert(scalar && scalar->kind==ComponentProductResult::Scalar::Kind::Integer && std::bit_cast<std::int64_t>(scalar->bits)==INT64_MIN);}
        else if(shape==2){assert(value->words(error).empty() && error.empty());assert(value->scalar(error)->kind==ComponentProductResult::Scalar::Kind::Void);}
        else if(shape==3)assert(value->scalar(error)->bits==1);
        else{
            assert(!value->scalar(error) && !error.empty());
            if(shape==4){assert(value->words(error).size()==2 && value->type()->name=="Reply");const S path[]{{K::Field,1}};assert(value->string_at(path,error)==std::string_view("owned\0text",10));}
            if(shape==5)assert(value->words(error).empty() && error.empty() && value->type()->kind==IR_TYPE_STRUCT);
            if(shape==6){assert(value->words(error).size()==3 && value->alternative({},error)==0);const S path[]{{K::Alternative,0},{K::Field,1}};assert(value->string_at(path,error)==std::string_view("owned\0text",10));const S wrong[]{{K::Alternative,1}};assert(!value->view(wrong,error));}
            if(shape==7){assert(value->alternative({},error)==0);const S path[]{{K::Alternative,0}};assert(std::bit_cast<std::int64_t>(value->scalar_at(path,error)->bits)==INT64_MIN);}
            if(shape==8){assert(value->array_size({},error)==2);const S path[]{{K::Index,1},{K::Field,1}};assert(value->string_at(path,error)==std::string_view("owned\0text",10));const S bad[]{{K::Index,2}};assert(!value->view(bad,error));}
        }
        std::thread foreign([&]{std::string detail;(void)value->words(detail);assert(!detail.empty());});foreign.join();
        ComponentProductResult moved(std::move(*value));assert(value->type()==nullptr && value->type_word()==0);(void)value->words(error);assert(!error.empty());assert(moved.type());
        const S bad[]{{K::Field,99}};assert(!moved.view(bad,error));
    }
    {auto owner=ComponentProductSession::create(program(7,true),32,4096,error);assert(owner);auto value=owner->execute(error);assert(value && value->alternative({},error)==UINT32_MAX);const S path[]{{K::Alternative,0}};assert(!value->view(path,error));assert(owner->close(error));}
    for(auto input:{"1.5","-0.0"}){auto owner=ComponentProductSession::create(floating(input),32,4096,error);assert(owner);auto value=owner->execute(error);if(!value)std::cerr<<error<<'\n';assert(value);auto result=value->scalar(error);assert(result && result->kind==ComponentProductResult::Scalar::Kind::Float && result->bits==std::bit_cast<std::uint64_t>(std::string_view(input)=="1.5"?1.5:-0.0));assert(owner->close(error));}
    std::cout<<"sealed typed scalar, inline, tagged and managed product results passed\n";
}
