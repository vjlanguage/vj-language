#pragma once
#include "component_environment_program.hpp"
namespace vj::engine::cpp::test {
inline std::shared_ptr<const CheckedComponentProgram> component_callback_program(bool asynchronous){
    std::string error;auto t=test::component_environment_tables();
    std::vector<CheckedTypeNode> nodes(t.checked_types_.nodes().begin(),t.checked_types_.nodes().end());
    nodes.push_back(test::environment_node(IR_TYPE_FUNCTION,{2,2})); // 7
    nodes.push_back(test::environment_node(IR_TYPE_I1)); // 8
    nodes.push_back(test::environment_node(IR_TYPE_TASK,{8})); // 9
    nodes.push_back(test::environment_node(IR_TYPE_TASK,{2})); // 10
    nodes.push_back(test::environment_node(IR_TYPE_FUNCTION,{10,2})); // 11
    nodes.push_back(test::environment_node(IR_TYPE_FUNCTION,{9,1})); // 12
    auto graph=CheckedTypeGraph::admit_owned(std::move(nodes),{3,4,5,6,7,9,10,11,12},error);assert(graph);t.checked_types_=std::move(*graph);
    const auto word=[&](unsigned shape){return *t.checked_types_.identity(shape);};
    // Shared capture installs before a snapshot, so OOM exercises partial installation.
    t.captures_.insert(t.captures_.begin()+1,{.source_local_slot=0,.target_local_slot=2,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_VALUE});
    t.capture_types_.insert(t.capture_types_.begin()+1,word(2));
    t.functions_[0].instructions[6].reserved2=2;t.functions_[0].instructions[7].reserved=2;t.functions_[0].instructions[8].reserved=3;
    t.function_signatures_[1]=word(asynchronous?11:7);t.function_results_[1]=word(2);t.function_signatures_[3]=word(7);t.function_results_[3]=word(2);
    for(unsigned fn:{1u,3u}){
        auto& b=t.functions_[fn];b.descriptor.value_count=fn==1?(asynchronous?6:3):2;b.descriptor.local_count=fn==1?3:2;b.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;b.parameters={{0,VJ_CPP_SCALAR_HANDLE,1}};
        b.instructions.clear();if(fn==1)b.instructions.push_back({.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=asynchronous?5u:2u,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=2});if(fn==1)b.instructions.push_back({.opcode=VJ_CPP_OPCODE_STORE_LOCAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_HANDLE,.left=0,.local_slot=0});
        b.instructions.push_back({.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=1,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0});
        b.blocks={{.instruction_count=static_cast<unsigned>(b.instructions.size()),.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_HANDLE}}};
        if(fn==1 && asynchronous){b.descriptor.asynchronous=1;b.instructions.push_back({.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_STRING});
            b.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=3,.result_type=VJ_CPP_SCALAR_TASK,.host_module_index=vj_fs_async_host_module,.host_function_ordinal=static_cast<unsigned>(VJCompilerHostIdentity::FsExistsAsync),.host_result_type_index=static_cast<unsigned>(VJCompilerHostType::BoolTask),.call_argument_count=1});
            b.instructions.push_back({.opcode=VJ_CPP_OPCODE_RESUME_VALUE,.result=4,.result_type=VJ_CPP_SCALAR_BOOL});b.call_arguments={{2}};
            b.blocks={{.instruction_count=5,.terminator={.kind=VJ_CPP_TERMINATOR_SUSPEND,.value=3,.first_block=1,.result_type=VJ_CPP_SCALAR_BOOL,.result_type_index=word(8)}},
                {.id=1,.first_instruction=5,.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_HANDLE}}};
            t.host_signatures_[static_cast<unsigned>(VJCompilerHostIdentity::FsExistsAsync)]=12;
        }
    }
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';assert(source);auto p=CheckedComponentProgram::freeze(source,4096,error);assert(p);return p;
}
}
