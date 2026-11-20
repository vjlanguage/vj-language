#include "vj/component_job_frames.hpp"
#include "vj/checked_executable_body_jobs.hpp"
#include "vj/checked_program_tables_linker.hpp"
#include <cassert>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <new>
#include <thread>
using namespace vj::engine::cpp;
thread_local bool allocation_disabled=false;
void* operator new(std::size_t n){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static void shared_executable_body_lowering(){
    CheckedExecutableBodyJobRegistry registry;
    CheckedPackageId package{};package.digest[0]=7;
    std::array<std::uint8_t,32> generation{};generation[0]=11;
    std::string error;assert(registry.register_generation(package,generation,error));
    CheckedBodyRequest request{};request.package=package;request.package_generation=generation;
    request.function.package=package;request.function.symbol=3;request.body_fingerprint[0]=19;
    std::atomic<unsigned> calls=0;
    const auto lower=[&](const CheckedBodyRequest&){
        ++calls;std::this_thread::sleep_for(std::chrono::milliseconds(2));
        auto literals=std::make_shared<CheckedProgramLiterals>();
        std::string literal_error;
        assert(literals->append("deferred",literal_error));
        auto captures=std::make_shared<const CheckedExecutableBodyResources::CandidateCaptures>();
        auto capture_types=std::make_shared<const std::vector<std::uint32_t>>();
        return CheckedExecutableBodyJobRegistry::Result{
            std::make_shared<const CheckedFunctionTables>(),{},false,
            {std::move(literals),captures,capture_types}};
    };
    // Runtime requests must use the authenticated provider registry. They may
    // not inject a compiler callback at the request site.
    assert(registry.register_lowerer(request.function,generation,lower,error));
    std::vector<std::thread> workers;
    std::vector<CheckedExecutableBodyJobRegistry::Result> results(8);
    for(auto& result:results)workers.emplace_back([&]{result=registry.request(request);});
    for(auto& worker:workers)worker.join();
    assert(calls==1);for(const auto& result:results)assert(result.succeeded());
    assert(registry.published_body(request.function));
    assert(registry.published_resources(request.function).coherent());
    generation[0]=12;assert(registry.register_generation(package,generation,error));
    assert(registry.request(request).stale_generation);
}
static void deferred_body_relocation(){
    CheckedFunctionTables source;
    source.instructions = {
        {.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.immediate=2},
        {.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.target_function=3,.reserved=4,.reserved2=1},
        {.opcode=VJ_CPP_OPCODE_CALL_DIRECT,.target_function=5},
        {.opcode=VJ_CPP_OPCODE_FUNCTION_ID,.immediate=7,.target_function=8},
        {.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.local_slot=6},
    };
    std::string error;
    const CheckedProgramTablesLinker::FunctionRelocationBases bases{
        .function=10,.global=20,.capture=30,.literal=40};
    auto relocated=CheckedProgramTablesLinker::relocate_function(source,3,bases,error,5);
    assert(relocated && error.empty());
    assert(relocated->instructions[0].immediate==42);
    assert(relocated->instructions[1].target_function==13 && relocated->instructions[1].reserved==34);
    assert(relocated->instructions[2].target_function==15 && relocated->instructions[3].immediate==17 &&
        relocated->instructions[3].target_function==18 && relocated->instructions[4].local_slot==26);
    auto invalid=source;invalid.instructions[0].immediate=3;
    assert(!CheckedProgramTablesLinker::relocate_function(invalid,3,bases,error,5));
    assert(error=="deferred body relocation found an invalid string literal identity");
    invalid = source;
    invalid.instructions[1].reserved = 5;
    assert(!CheckedProgramTablesLinker::relocate_function(invalid,3,bases,error,5));
    assert(error=="deferred body relocation found an invalid capture range");
    CheckedProgramLiterals literals;
    assert(literals.append("literal", error));
    const VjCppScalarCfgCapture capture{1, 2, VJ_CPP_SCALAR_INT, VJ_CPP_CAPTURE_SHARED_CELL};
    const std::array<std::uint32_t, 1> capture_types{9};
    auto publication_source = source;
    publication_source.instructions[1].reserved = 0;
    auto published = CheckedProgramTablesLinker::relocate_deferred_body(
        publication_source, literals, std::span<const VjCppScalarCfgCapture>(&capture, 1),
        capture_types, bases, error);
    assert(published && published->coherent() && published->literals.strings().size() == 1 &&
        published->captures.size() == 1 && published->body.instructions[0].immediate == 42);
    const std::array<std::uint32_t, 0> no_capture_types{};
    assert(!CheckedProgramTablesLinker::relocate_deferred_body(
        publication_source, literals, std::span<const VjCppScalarCfgCapture>(&capture, 1),
        no_capture_types, bases, error));
    assert(error=="deferred body relocation has mismatched capture resources");
}
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static std::shared_ptr<const CheckedComponentProgram> string_program(){
    std::string error;const auto identity=VJCompilerHostIdentity::StringHostScalarLength;const auto* contract=vj_compiler_host_contract(identity);assert(contract);
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_I64),node(IR_TYPE_FUNCTION,{1}),node(IR_TYPE_FUNCTION,{1,0})},{2,3},error);assert(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(2)};t.function_results_={*graph->identity(1)};t.host_signatures_={{static_cast<unsigned>(identity),3}};
    t.checked_types_=std::move(*graph);t.function_names_={"scalarLength"};t.functions_.resize(1);assert(t.literals_.append("Aé🚀",error)==0);
    auto& b=t.functions_[0];b.descriptor.value_count=2;b.descriptor.result_type=VJ_CPP_SCALAR_INT;
    b.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=1,.result_type=VJ_CPP_SCALAR_INT,.host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),.host_result_type_index=static_cast<unsigned>(contract->result),.call_argument_count=1}};
    b.call_arguments={{0}};b.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=1,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);assert(source);auto p=CheckedComponentProgram::freeze(source,4096,error);assert(p);return p;
}
static std::shared_ptr<const CheckedComponentProgram> variant_program(){
    std::string error;auto choice=node(IR_TYPE_STRUCT,{0,2});choice.name="Choice";choice.defining_module="application";choice.has_declaration_offset=true;choice.declaration_offset=1;choice.is_variant=true;choice.field_names={"Number","Empty"};choice.variant_tags={7,9};
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),node(IR_TYPE_I1),node(IR_TYPE_VOID),choice,node(IR_TYPE_FUNCTION,{0})},{3,4},error);assert(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(4)};t.function_results_={*graph->identity(0)};t.checked_types_=std::move(*graph);t.function_names_={"variantPayload"};t.functions_.resize(1);
    auto& b=t.functions_[0];b.descriptor.value_count=4;b.descriptor.result_type=VJ_CPP_SCALAR_INT;
    b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=7},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=2,.result_type=VJ_CPP_SCALAR_HANDLE,.host_module_index=variant_runtime_module,.host_function_ordinal=1,.host_result_type_index=1,.call_argument_count=2},
        {.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=3,.result_type=VJ_CPP_SCALAR_INT,.host_module_index=variant_runtime_module,.host_function_ordinal=static_cast<unsigned>(VariantOperation::Payload),.host_result_type_index=1,.first_call_argument=2,.call_argument_count=2}};
    b.call_arguments={{0},{1},{2},{0}};b.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_INT}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);assert(source);auto p=CheckedComponentProgram::freeze(source,4096,error);assert(p);return p;
}
static void effect_completion_boundary(){
    std::string error;auto program=string_program();
    auto published_body=program->executable_body(0);
    assert(published_body);
    assert(program->publish_deferred_body(0,
        CheckedExecutableBodyJobRegistry::Result{published_body, {}, false, {}}, error));
    assert(program->executable_body(0).get()==published_body.get());
    auto heap=std::make_shared<ComponentHeap>(program->shapes(),8,4096);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,
        +[](void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& detail){
            auto& owner=*static_cast<ComponentHeap*>(context);return owner.shapes().get()==&shapes&&owner.validate(shape,value,detail);
        }});
    assert(heap->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);
    ComponentJobFrames job(program->shapes(),refs,4096,128);auto frame=job.push(program->functions()[0].executable->frame,error);assert(frame);
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);assert(job.bind_execution(*frame,program,0,error,code));
#else
    assert(job.bind_execution(*frame,program,0,error));
#endif
    auto first=job.advance(*frame,32,error);assert(first&&first->action==ComponentJobFrames::Action::Effect&&first->instruction==0);
    bool called=false;assert(job.complete_effect(*frame,[&](const auto& instruction,const auto&,auto& access,std::string& detail){
        called=true;assert(instruction.opcode==VJ_CPP_OPCODE_STRING_CONSTANT);assert(access.layout().get()==program->functions()[0].executable->frame.get());
        auto value=heap->make_string(*program->shapes()->graph().identity(0),"A",detail);return value&&access.publish_reference(0,value->payload,detail);
    },error));assert(called);
    auto second=job.advance(*frame,32,error);assert(second&&second->action==ComponentJobFrames::Action::Effect&&second->instruction==1);
    assert(job.complete_effect(*frame,[&](const auto& instruction,const auto&,auto& access,std::string& detail){
        return instruction.opcode==VJ_CPP_OPCODE_CALL_HOST&&access.publish_scalar(1,1,detail);
    },error));
    auto returned=job.advance(*frame,32,error);assert(returned&&returned->action==ComponentJobFrames::Action::Return);assert(job.pop(*frame,error));
}
static void allocating_completion(bool permanent=false,bool oom=false,bool split=false){
    std::string error;const auto identity=split?VJCompilerHostIdentity::StringHostSplit:VJCompilerHostIdentity::StringHostToLower;const auto* contract=vj_compiler_host_contract(identity);assert(contract);
    const unsigned resultShape=split?1:0,resultValue=split?2:1;const auto scalar=split?VJ_CPP_SCALAR_HANDLE:VJ_CPP_SCALAR_STRING;
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_ARRAY,{0}),node(IR_TYPE_FUNCTION,{resultShape}),node(IR_TYPE_FUNCTION,split?std::vector<unsigned>{1,0,0}:std::vector<unsigned>{0,0})},{1,2,3},error);assert(graph);
    auto layouts=CheckedAggregateLayoutPlan::capture(*graph,error);assert(layouts);const auto completion=split?*layouts->layout(1):static_cast<unsigned>(contract->result);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(2)};t.function_results_={*graph->identity(resultShape)};t.host_signatures_={{static_cast<unsigned>(identity),3}};
    t.checked_types_=std::move(*graph);t.function_names_={"allocatingString"};t.functions_.resize(1);assert(t.literals_.append(split?"a,b,c,d,e":"ABC",error)==0);
    auto& body=t.functions_[0];body.descriptor.value_count=resultValue+1;body.descriptor.result_type=scalar;
    body.instructions={{.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};body.call_arguments={{0}};
    if(split){assert(t.literals_.append(",",error)==1);body.instructions.push_back({.opcode=VJ_CPP_OPCODE_STRING_CONSTANT,.result=1,.result_type=VJ_CPP_SCALAR_STRING,.immediate=1});body.call_arguments.push_back({1});}
    body.instructions.push_back({.opcode=VJ_CPP_OPCODE_CALL_HOST,.result=resultValue,.result_type=scalar,.host_module_index=contract->module,.host_function_ordinal=static_cast<unsigned>(identity),.host_result_type_index=completion,.call_argument_count=contract->arity});
    body.blocks={{.instruction_count=resultValue+1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=resultValue,.result_type=scalar}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);assert(source);auto program=CheckedComponentProgram::freeze(source,4096,error);assert(program);
    auto heap=std::make_shared<ComponentHeap>(program->shapes(),permanent?1:4,4096);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,+[](void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& detail){auto& h=*static_cast<ComponentHeap*>(context);return h.shapes().get()==&shapes && h.validate(shape,value,detail);}});
    assert(heap->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);auto operations=std::make_shared<ComponentJobOperations>(program,heap,refs,roots);
    ComponentJobFrames job(program->shapes(),refs,4096,128);auto frame=job.push(program->functions()[0].executable->frame,error);assert(frame);
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);assert(job.bind_execution(*frame,program,0,error,code));
#else
    assert(job.bind_execution(*frame,program,0,error));
#endif
    assert(job.bind_operations(operations,error));assert(!job.complete_allocating_kernel(*frame,error));
    const auto word=*program->shapes()->graph().identity(0);if(!permanent)for(unsigned i=0;i<(split?2u:3u);++i)assert(heap->make_string(word,"garbage",error));
    auto boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    assert(job.complete_allocating_kernel(*frame,error)==ComponentJobFrames::KernelCompletion::NeedsCollection);assert(error.empty());
    auto globals=operations->root_source();auto all=job.root_source(&globals);
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && heap->collect(&all,error));}
    if(permanent || split){
        const auto available=heap->available_entries(error);assert(available);
        assert(!job.complete_allocating_kernel(*frame,error));assert(error=="allocating kernel capacity exhausted after its collection retry");assert(heap->available_entries(error)==available);
        assert(!job.advance(*frame,32,error));assert(!job.with_value(*frame,resultValue,[](auto){return true;},error));assert(job.pop(*frame,error));return;
    }
    if(oom){
        bool rejected=false;allocation_disabled=true;
        try{rejected=!job.complete_allocating_kernel(*frame,error);}catch(const std::bad_alloc&){rejected=true;}
        allocation_disabled=false;assert(rejected && !job.advance(*frame,32,error));
        assert(!job.with_value(*frame,resultValue,[](auto){return true;},error));
        assert(job.with_value(*frame,0,[&](auto words){return heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[0]},error)=="ABC";},error));
        assert(job.pop(*frame,error));return;
    }
    assert(job.complete_allocating_kernel(*frame,error)==ComponentJobFrames::KernelCompletion::Completed);assert(!job.complete_allocating_kernel(*frame,error));
    boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Return && boundary->result);
    {ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && heap->collect(&all,error));}
    assert(job.with_value(*frame,*boundary->result,[&](auto words){return heap->string({VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[0]},error)=="abc";},error));assert(job.pop(*frame,error));
}
static void invalid_array_completion(bool fixed){
    std::string error;auto array=node(IR_TYPE_ARRAY,{0});array.array_fixed_length=fixed;array.array_length=fixed?1:0;
    auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_I64),array,node(IR_TYPE_FUNCTION,{1})},{1,2},error);assert(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(2)};t.function_results_={*graph->identity(1)};t.checked_types_=std::move(*graph);t.function_names_={"invalidUpdate"};t.functions_.resize(1);
    auto& b=t.functions_[0];b.descriptor.value_count=4;b.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;
    b.instructions={{.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=0,.result_type=VJ_CPP_SCALAR_INT,.immediate=42},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=1,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=1,.immediate=1,.call_argument_count=1},
        {.opcode=VJ_CPP_OPCODE_INT_CONSTANT,.result=2,.result_type=VJ_CPP_SCALAR_INT,.immediate=9},
        {.opcode=VJ_CPP_OPCODE_ARRAY_PRIMITIVE,.result=3,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=1,.immediate=3,.first_call_argument=1,.call_argument_count=3}};
    b.call_arguments={{0},{1},{2},{0}};b.blocks={{.instruction_count=4,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=3,.result_type=VJ_CPP_SCALAR_HANDLE}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::fprintf(stderr,"Array admission: %s\n",error.c_str());assert(source);auto program=CheckedComponentProgram::freeze(source,4096,error);assert(program);
    auto heap=std::make_shared<ComponentHeap>(program->shapes(),8,4096);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,+[](void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& detail){auto& h=*static_cast<ComponentHeap*>(context);return h.shapes().get()==&shapes && h.validate(shape,value,detail);}});
    assert(heap->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);auto operations=std::make_shared<ComponentJobOperations>(program,heap,refs,roots);
    ComponentJobFrames job(program->shapes(),refs,4096,128);auto frame=job.push(program->functions()[0].executable->frame,error);assert(frame);
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);assert(job.bind_execution(*frame,program,0,error,code));
#else
    assert(job.bind_execution(*frame,program,0,error));
#endif
    assert(job.bind_operations(operations,error));auto boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    assert(job.complete_allocating_kernel(*frame,error)==ComponentJobFrames::KernelCompletion::Completed);
    boundary=job.advance(*frame,32,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    const auto available=heap->available_entries(error);assert(!job.complete_allocating_kernel(*frame,error));assert(!error.empty());assert(heap->available_entries(error)==available);
    assert(!job.advance(*frame,32,error));assert(!job.with_value(*frame,3,[](auto){return true;},error));
    auto globals=operations->root_source();auto all=job.root_source(&globals);{ComponentJobFrames::CollectionLease lease(job);auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen && heap->collect(&all,error));}
    assert(job.with_value(*frame,1,[&](auto words){const VjValue value{VJ_VALUE_HEAP_HANDLE,heap->arena_id(),words[0]};auto element=heap->array_element(value,0,error);return element && (*element)[0]==42 && heap->array_count(value,error)==1;},error));
    assert(job.pop(*frame,error));
}
static void module_state(){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRING),node(IR_TYPE_VOID),node(IR_TYPE_FUNCTION,{0}),node(IR_TYPE_FUNCTION,{1,0})},{2,3},error);assert(graph);
    CheckedProgramTables t;t.function_signatures_={*graph->identity(2),*graph->identity(3)};t.function_results_={*graph->identity(0),*graph->identity(1)};t.global_types_={*graph->identity(0)};t.globals_={{VJ_CPP_SCALAR_STRING,0,{}}};t.checked_types_=std::move(*graph);t.function_names_={"readModule","writeModule"};t.functions_.resize(2);
    auto& reader=t.functions_[0];reader.descriptor.value_count=1;reader.descriptor.result_type=VJ_CPP_SCALAR_STRING;reader.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_GLOBAL,.result=0,.result_type=VJ_CPP_SCALAR_STRING}};reader.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_STRING}}};
    auto& writer=t.functions_[1];writer.descriptor.value_count=1;writer.descriptor.local_count=1;writer.descriptor.result_type=VJ_CPP_SCALAR_VOID;writer.parameters={{0,VJ_CPP_SCALAR_STRING,0}};writer.instructions={{.opcode=VJ_CPP_OPCODE_STORE_GLOBAL,.result=UINT32_MAX,.result_type=VJ_CPP_SCALAR_STRING,.left=0}};writer.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);assert(source);auto program=CheckedComponentProgram::freeze(source,4096,error);assert(program);
    auto heap=std::make_shared<ComponentHeap>(program->shapes(),8,4096);auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,+[](void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& detail){auto& h=*static_cast<ComponentHeap*>(context);return h.shapes().get()==&shapes && h.validate(shape,value,detail);}});assert(heap->bind_references(refs,error));
    auto state=ComponentModuleState::create(program,refs,4096,error);assert(state);ComponentJobFrames job(program->shapes(),refs,4096,128);
#ifdef VJ_TEST_JOB_BASELINE
    auto code=ComponentBaselineCode::compile(program,error);assert(code);
#endif
    const auto bind=[&](unsigned function,std::span<const std::uint64_t> parameters={}){auto frame=job.push(program->functions()[function].executable->frame,error);assert(frame);
        if(!parameters.empty())assert(job.publish(*frame,0,parameters,error));
#ifdef VJ_TEST_JOB_BASELINE
        assert(job.bind_execution(*frame,program,function,error,code));
#else
        assert(job.bind_execution(*frame,program,function,error));
#endif
        return *frame;};
    auto foreign=ComponentModuleState::create(program,std::make_shared<const ComponentReferenceOwner>(*refs),4096,error);assert(foreign);
    auto invalid=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{refs->value_arena,refs->task_arena,refs->context,nullptr});assert(!ComponentModuleState::create(program,invalid,4096,error));
    auto unleased=state->root_source();std::vector<VjValue> enumerated;assert(!materialize_root_sources(&unleased,enumerated,error));
    auto frame=bind(0);assert(!job.bind_module_state(foreign,error));assert(job.bind_module_state(state,error));assert(!job.bind_module_state(state,error));assert(!job.complete_global_effect(frame,error));
    auto boundary=job.advance(frame,16,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);assert(!job.complete_global_effect(frame,error));assert(job.pop(frame,error));
    auto value=heap->make_string(*program->shapes()->graph().identity(0),"module-only root",error);assert(value);const std::uint64_t words[]{value->payload};frame=bind(1,words);
    boundary=job.advance(frame,16,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    allocation_disabled=true;const bool stored=job.complete_global_effect(frame,error);allocation_disabled=false;assert(stored);assert(!job.complete_global_effect(frame,error));
    boundary=job.advance(frame,16,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Return);assert(job.pop(frame,error));
    auto roots=state->root_source();frame=bind(0);boundary=job.advance(frame,16,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    {ComponentModuleState::CollectionLease frozen(*state);assert(!job.complete_global_effect(frame,error));assert(heap->collect(&roots,error));}
    assert(!job.advance(frame,16,error));assert(job.pop(frame,error));assert(heap->string(*value,error)=="module-only root");
    frame=bind(0);boundary=job.advance(frame,16,error);assert(boundary && boundary->action==ComponentJobFrames::Action::Effect);
    allocation_disabled=true;const bool loaded=job.complete_global_effect(frame,error);allocation_disabled=false;assert(loaded);
    boundary=job.advance(frame,16,error);assert(boundary && boundary->result);assert(job.with_value(frame,*boundary->result,[&](auto words){return words[0]==value->payload;},error));assert(job.pop(frame,error));
}
int main(){std::string error;
    shared_executable_body_lowering();
    deferred_body_relocation();
    effect_completion_boundary();
    module_state();
    invalid_array_completion(false);invalid_array_completion(true);
    allocating_completion();allocating_completion(true);allocating_completion(false,true);allocating_completion(false,false,true);
    for(const auto& program:{string_program(),variant_program()}){
        auto heap=std::make_shared<ComponentHeap>(program->shapes(),64,4096);
        auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),17,heap,+[](void* context,const CheckedValueLayouts& shapes,std::uint32_t shape,VjValue value,std::string& detail){auto& h=*static_cast<ComponentHeap*>(context);return h.shapes().get()==&shapes&&h.validate(shape,value,detail);}});
        assert(heap->bind_references(refs,error));auto roots=std::make_shared<ConstructionRoots>(refs);
        auto operations=std::make_shared<ComponentJobOperations>(program,heap,refs,roots);
        ComponentJobFrames job(program->shapes(),refs,4096,128);auto frame=job.push(program->functions()[0].executable->frame,error);assert(frame);
#ifdef VJ_TEST_JOB_BASELINE
        auto code=ComponentBaselineCode::compile(program,error);assert(code);assert(job.bind_execution(*frame,program,0,error,code));
#else
        assert(job.bind_execution(*frame,program,0,error));
#endif
        assert(job.bind_operations(operations,error));assert(!job.bind_operations(operations,error));
        allocation_disabled=true;auto result=job.advance(*frame,32,error);allocation_disabled=false;
        assert(result&&result->action==ComponentJobFrames::Action::Return&&result->result);
        assert(job.with_value(*frame,*result->result,[&](auto words){return words[0]==(program->functions()[0].executable->frame->ranges().values.size()==2?3u:42u);},error));
        auto globals=operations->root_source();auto source=job.root_source(&globals);{ComponentJobFrames::CollectionLease lease(job);auto globals_lease=ConstructionRoots::freeze(roots,error);assert(globals_lease);assert(heap->collect(&source,error));}
        assert(job.pop(*frame,error));
        frame=job.push(program->functions()[0].executable->frame,error);assert(frame&&job.bind_execution(*frame,program,0,error));
        allocation_disabled=true;result=job.advance(*frame,32,error);allocation_disabled=false;assert(result&&result->action==ComponentJobFrames::Action::Return);
        assert(job.pop(*frame,error));
    }
}
