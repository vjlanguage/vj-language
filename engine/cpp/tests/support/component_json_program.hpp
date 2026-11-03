#pragma once

#include "vj/component_host_executor.hpp"
#include "require.hpp"
#include <iostream>

namespace vj::engine::cpp::fixture {

static CheckedTypeNode node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode value; value.kind=kind; value.children.assign(children.begin(), children.end()); return value;
}
static std::shared_ptr<const CheckedComponentProgram> program(std::string_view text, unsigned negative=0, bool validation_only=false) {
    std::string error;
    auto value=node(IR_TYPE_STRUCT,{1,2,3,4,5,6,8});
    value.name="JsonValue"; value.defining_module="std.jsonValue"; value.has_declaration_offset=true;
    value.declaration_offset=7; value.is_variant=true;
    value.field_names={"Null","Bool","Integer","Float","String","Array","Object"};
    value.variant_tags={31,-2,5,9,77,23,16};
    auto field=node(IR_TYPE_STRUCT,{0,5}); field.name="JsonField"; field.defining_module=value.defining_module;
    field.has_declaration_offset=true;field.declaration_offset=8;field.field_names={"value","key"};
    auto graph=CheckedTypeGraph::admit_owned({value,node(IR_TYPE_VOID),node(IR_TYPE_I1),node(IR_TYPE_I64),
        node(IR_TYPE_F64),node(IR_TYPE_STRING),node(IR_TYPE_ARRAY,{0}),field,node(IR_TYPE_ARRAY,{7}),
        node(IR_TYPE_FUNCTION,{validation_only ? 2u : 5u}),node(IR_TYPE_FUNCTION,negative==1 ? std::vector<std::uint32_t>{5,5} : std::vector<std::uint32_t>{0,5}),
        node(IR_TYPE_FUNCTION,{5,0}),node(IR_TYPE_FUNCTION,{2,5})},{0,9,10,11,12},error);VJ_TEST_REQUIRE(graph);
    auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);VJ_TEST_REQUIRE(layouts);
    const auto json_layout=*layouts->layout(0);
    CheckedProgramTables tables;
    tables.function_signatures_={*graph->identity(9)};tables.function_results_={*graph->identity(validation_only ? 2 : 5)};
    tables.host_nominals_={{static_cast<std::uint32_t>(VJCompilerHostType::JsonValue),0},
        {static_cast<std::uint32_t>(VJCompilerHostType::JsonField),7}};
    if(negative==2)tables.host_nominals_.erase(static_cast<std::uint32_t>(VJCompilerHostType::JsonField));
    tables.host_signatures_={{static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonParseValue),10},
        {static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonStringifyValue),11},
        {static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonIsValid),12}};
    tables.checked_types_=std::move(*graph);tables.function_names_={"jsonPipeline"};tables.functions_.resize(1);
    VJ_TEST_REQUIRE(tables.literals_.append(text,error)==0);
    auto& body=tables.functions_[0];body.descriptor.value_count=4;body.descriptor.result_type=VJ_CPP_SCALAR_STRING;
    const auto host=[&](std::uint32_t id,VJCompilerHostIdentity identity,std::uint32_t type,std::uint32_t completion,std::uint32_t first){
        VjCppScalarCfgInstruction op{};op.opcode=VJ_CPP_OPCODE_CALL_HOST;op.result=id;op.result_type=type;
        op.host_module_index=negative==3 ? 0x123456 : vj_json_host_module;op.host_function_ordinal=static_cast<std::uint32_t>(identity);
        op.host_result_type_index=completion;op.first_call_argument=first;op.call_argument_count=1;return op;
    };
    body.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},
        host(1,VJCompilerHostIdentity::JsonParseValue,VJ_CPP_SCALAR_HANDLE,json_layout,0),
        host(2,VJCompilerHostIdentity::JsonStringifyValue,VJ_CPP_SCALAR_STRING,static_cast<std::uint32_t>(VJCompilerHostType::String),1),
        host(3,VJCompilerHostIdentity::JsonIsValid,VJ_CPP_SCALAR_BOOL,static_cast<std::uint32_t>(VJCompilerHostType::Bool),2)};
    body.call_arguments={{0},{1},{0}};
    body.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=2,.result_type=VJ_CPP_SCALAR_STRING}}};
    if(validation_only){
        tables.host_nominals_.clear();
        tables.host_signatures_.erase(static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonParseValue));
        tables.host_signatures_.erase(static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonStringifyValue));
        body.descriptor.value_count=2;body.descriptor.result_type=VJ_CPP_SCALAR_BOOL;
        body.instructions.resize(1);body.instructions.push_back(host(1,VJCompilerHostIdentity::JsonIsValid,VJ_CPP_SCALAR_BOOL,static_cast<std::uint32_t>(VJCompilerHostType::Bool),0));
        body.call_arguments={{0}};body.blocks[0].instruction_count=2;body.blocks[0].terminator.value=1;body.blocks[0].terminator.result_type=VJ_CPP_SCALAR_BOOL;
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(tables),error);
    if(negative){VJ_TEST_REQUIRE(!source && !error.empty());return {};}
    if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto result=CheckedComponentProgram::freeze(source,4096,error);if(!result)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(result);return result;
}

} // namespace vj::engine::cpp::fixture
