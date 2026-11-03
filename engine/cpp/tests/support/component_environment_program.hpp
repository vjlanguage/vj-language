#pragma once
#include "vj/checked_component_program.hpp"
#include "require.hpp"
#include <iostream>
namespace vj::engine::cpp::test {
inline CheckedTypeNode environment_node(IRTypeKind kind, std::vector<std::uint32_t> children = {}) {
    CheckedTypeNode n; n.kind = kind; n.children.assign(children.begin(), children.end()); return n;
}
inline CheckedProgramTables component_environment_tables() {
    std::string error;
    auto record = environment_node(IR_TYPE_STRUCT, {0, 1}); record.field_names = {"number", "text"};
    auto graph = CheckedTypeGraph::admit_owned({environment_node(IR_TYPE_I64), environment_node(IR_TYPE_STRING), record,
        environment_node(IR_TYPE_FUNCTION, {0}), environment_node(IR_TYPE_TASK, {3}), environment_node(IR_TYPE_ARRAY, {3}), environment_node(IR_TYPE_FUNCTION, {0})}, {3,4,5,6}, error); VJ_TEST_REQUIRE(graph);
    const auto signature = *graph->identity(3), integer = *graph->identity(0);
    CheckedProgramTables t; t.function_signatures_ = {signature, signature, signature, signature};
    t.function_results_ = {integer, integer, integer, integer}; t.checked_types_ = std::move(*graph);
    t.function_names_ = {"entry", "recordCapture", "functionCapture", "snapshotCapture"}; t.functions_.resize(4);
    VJ_TEST_REQUIRE(t.literals_.append("source text", error) == 0);
    t.captures_ = {{.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_SHARED_CELL},
        {.source_local_slot=1,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_FUNCTION,.mode=VJ_CPP_CAPTURE_SHARED_CELL},
        {.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_VALUE}};
    t.capture_types_ = {*t.checked_types_.identity(2), signature, *t.checked_types_.identity(2)};
    auto& b = t.functions_[0]; b.descriptor.value_count=7; b.descriptor.local_count=2; b.descriptor.result_type=VJ_CPP_SCALAR_INT;
    b.instructions = {{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_RECORD_PRIMITIVE,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=1,.immediate=1,.call_argument_count=2},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_HANDLE,.left=2,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.result=3,.result_type=VJ_CPP_SCALAR_FUNCTION,.immediate=0,.target_function=0},
        {.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_FUNCTION,.left=3,.local_slot=1},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=4,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=1},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=5,.result_type=VJ_CPP_SCALAR_FUNCTION,.reserved=1,.target_function=2,.reserved2=1},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=6,.result_type=VJ_CPP_SCALAR_FUNCTION,.reserved=2,.target_function=3,.reserved2=1}};
    b.call_arguments={{0},{1}};
    b.blocks={{.instruction_count=9,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_INT}}};
    for (unsigned i=1; i<4; ++i) {
        auto& c=t.functions_[i];c.descriptor.value_count=2;c.descriptor.local_count=1;c.descriptor.result_type=VJ_CPP_SCALAR_INT;
        c.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=0,.result_type=i==2?VJ_CPP_SCALAR_FUNCTION:VJ_CPP_SCALAR_HANDLE,.local_slot=0},
            {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=7}};
        c.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    }
    return t;
}
inline std::shared_ptr<const CheckedComponentProgram> component_environment_program() {
    std::string error;
    auto source=CheckedSourceProgram::publish_tables(component_environment_tables(),error);
    if(!source)std::cerr<<error<<'\n';VJ_TEST_REQUIRE(source);
    auto code=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(code);return code;
}
}
