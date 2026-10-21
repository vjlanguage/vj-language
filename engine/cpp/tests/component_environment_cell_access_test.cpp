#include "vj/component_job_frames.hpp"
#include "vj/component_collection.hpp"
#include "support/component_environment_program.hpp"
#include "support/require.hpp"
#include <cstdlib>
#include <new>
#include <thread>
using namespace vj::engine::cpp;
static bool allocation_disabled=false;
void* operator new(std::size_t n){if(allocation_disabled)throw std::bad_alloc{};if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc{};}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p)noexcept{std::free(p);}
void operator delete[](void* p)noexcept{std::free(p);}
void operator delete(void* p,std::size_t)noexcept{std::free(p);}
void operator delete[](void* p,std::size_t)noexcept{std::free(p);}
static std::shared_ptr<const CheckedComponentProgram> program(){
    auto t=test::component_environment_tables();std::string error;
    t.functions_[0].descriptor.value_count=8;
    t.functions_[0].instructions.insert(t.functions_[0].instructions.begin()+4,
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=7,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0});
    ++t.functions_[0].blocks[0].instruction_count;
    std::vector<CheckedTypeNode> nodes(t.checked_types_.nodes().begin(),t.checked_types_.nodes().end());
    nodes.push_back(test::environment_node(IR_TYPE_VOID));nodes.push_back(test::environment_node(IR_TYPE_STRUCT));
    nodes.push_back(test::environment_node(IR_TYPE_FUNCTION,{7}));nodes.push_back(test::environment_node(IR_TYPE_FUNCTION,{8,8}));
    auto graph=CheckedTypeGraph::admit_owned(std::move(nodes),{3,4,5,6,9,10},error);VJ_TEST_REQUIRE(graph);
    t.function_signatures_.push_back(*graph->identity(9));t.function_results_.push_back(*graph->identity(7));
    t.function_signatures_.push_back(*graph->identity(10));t.function_results_.push_back(*graph->identity(8));t.checked_types_=std::move(*graph);
    t.function_names_.push_back("voidSource");t.function_names_.push_back("emptySource");
    CheckedFunctionTables nothing;nothing.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    nothing.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};t.functions_.push_back(std::move(nothing));
    CheckedFunctionTables empty;empty.descriptor.value_count=1;empty.descriptor.local_count=1;empty.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;
    empty.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};empty.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_HANDLE}}};t.functions_.push_back(std::move(empty));
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);VJ_TEST_REQUIRE(source);auto p=CheckedComponentProgram::freeze(source,4096,error);VJ_TEST_REQUIRE(p);
    VJ_TEST_REQUIRE(p->ensure_all_function_plans(error) && p->ensure_all_call_sites(error));
    return p;
}
struct Domain {
    std::shared_ptr<const CheckedComponentProgram> program;
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    std::shared_ptr<ComponentEnvironmentStore> environments;
    bool throw_reference=false;
    static bool validate(void* raw,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(raw);if(d.program->shapes().get()!=&shapes)return false;
        if(d.throw_reference)throw std::bad_alloc{};
        const auto kind=shapes.graph().nodes()[shape].kind;
        if(kind==IR_TYPE_FUNCTION && ComponentEnvironmentStore::is_closure(value.payload))return d.environments->validate_callable(shape,value,error);
        if(kind==IR_TYPE_FUNCTION)return value.tag==VJ_VALUE_FUNCTION_ID && value.auxiliary==d.heap->arena_id() &&
            value.payload<d.program->functions().size() && !d.program->functions()[value.payload].closure_code &&
            d.program->functions()[value.payload].signature==*shapes.graph().identity(shape);
        return kind==IR_TYPE_TASK?d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);
    }
};
int main(){
    auto p=program();std::string error;error.reserve(1024);
    for(const auto& site:p->closure_sites()){
        std::uint32_t offset=0;
        for(const auto& capture:site.captures){
            VJ_TEST_REQUIRE(capture.offset==offset);
            VJ_TEST_REQUIRE(capture.words==(capture.shared?1:p->shapes()->layouts()[capture.type_word-1].words));
            offset+=capture.words;
        }
        VJ_TEST_REQUIRE(offset==site.payload_words);
    }
    auto d=std::make_shared<Domain>();d->program=p;
    ComponentCodePolicy codePolicy{p,[](const void* raw,VjValue value,std::string&){
        const auto& program=*static_cast<const CheckedComponentProgram*>(raw);
        return value.tag==VJ_VALUE_FUNCTION_ID && value.payload<program.functions().size() && !program.functions()[value.payload].closure_code;
    }};
    d->heap=std::make_shared<ComponentHeap>(p->shapes(),64,4096,ComponentNativePolicy{},std::move(codePolicy));
    d->tasks=ComponentTaskStore::create(p->shapes(),64,error);d->environments=ComponentEnvironmentStore::create(p,64,error);VJ_TEST_REQUIRE(d->tasks && d->environments);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),d->tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);VJ_TEST_REQUIRE(d->heap->bind_references(refs,error) && d->tasks->bind_references(refs,error) && d->environments->bind(refs,roots,error));
    auto& env=*d->environments;const auto word=[&](unsigned shape){return *p->shapes()->graph().identity(shape);};
    const auto cell=env.cell(word(2),error),integer=env.cell(word(0),error);VJ_TEST_REQUIRE(cell && integer);
    VJ_TEST_REQUIRE(!env.borrow_cell(*cell,[](auto,auto&){return true;},error));
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(frame);
    auto text=d->heap->make_string(word(1),"flat cell",error);VJ_TEST_REQUIRE(text);const std::uint64_t record[]{42,text->payload};
    VJ_TEST_REQUIRE(job.publish(*frame,2,record,error));
    allocation_disabled=true;
    VJ_TEST_REQUIRE(job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error));
    VJ_TEST_REQUIRE(env.borrow_cell(*cell,[&](auto words,auto&){return words.size()==2 && words[0]==42 && words[1]==text->payload;},error));
    allocation_disabled=false;
    VJ_TEST_REQUIRE(!job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*integer,proof,error);},error));
    {ComponentJobFrames::CollectionLease lease(job);VJ_TEST_REQUIRE(!job.with_canonical_value(*frame,2,[](const auto&){return true;},error));}
    {auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen && !job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error));}
    VJ_TEST_REQUIRE(job.with_canonical_value(*frame,2,[&](const auto& proof){
        bool denied=false;std::thread worker([&]{std::string detail;denied=!env.assign(*cell,proof,detail);});worker.join();return denied;
    },error));
    auto foreign_refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),d->tasks->arena_id(),d,Domain::validate});
    ComponentJobFrames foreign(p->shapes(),foreign_refs,4096,128);auto foreign_frame=foreign.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(foreign_frame);
    VJ_TEST_REQUIRE(foreign.publish(*foreign_frame,2,record,error));VJ_TEST_REQUIRE(!foreign.with_canonical_value(*foreign_frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error));
    VJ_TEST_REQUIRE(foreign.pop(*foreign_frame,error));
    VJ_TEST_REQUIRE(job.publish(*frame,0,std::array<std::uint64_t,1>{42},error));
    allocation_disabled=true;VJ_TEST_REQUIRE(job.with_canonical_value(*frame,0,[&](const auto& proof){return env.assign(*integer,proof,error);},error));allocation_disabled=false;
    VJ_TEST_REQUIRE(env.borrow_cell(*integer,[](auto words,auto&){return words.size()==1 && words[0]==42;},error));
    auto construction=ValueConstruction::create(p->shapes(),roots,word(2),error);VJ_TEST_REQUIRE(construction);
    const std::uint64_t replacement[]{99,text->payload};VJ_TEST_REQUIRE(construction->write({},replacement,error));
    d->throw_reference=true;bool threw=false;try{(void)env.set(*cell,*construction,error);}catch(const std::bad_alloc&){threw=true;}d->throw_reference=false;VJ_TEST_REQUIRE(threw);
    VJ_TEST_REQUIRE(env.borrow_cell(*cell,[](auto words,auto&){return words[0]==42;},error));
    allocation_disabled=true;VJ_TEST_REQUIRE(env.set(*cell,*construction,error));allocation_disabled=false;
    VJ_TEST_REQUIRE(!construction->borrow([](auto,auto&){return true;},error));
    VJ_TEST_REQUIRE(env.borrow_cell(*cell,[](auto words,auto&){return words[0]==99;},error));
    const unsigned zero_types[]{word(7),word(8)};auto zero_layout=ComponentFrameLayout::freeze(p->shapes(),zero_types,4096,error);VJ_TEST_REQUIRE(zero_layout);
    auto zero=job.push(zero_layout,error);VJ_TEST_REQUIRE(zero && job.publish(*zero,0,{},error) && job.publish(*zero,1,{},error));
    auto unit=env.cell(word(7),error),empty=env.cell(word(8),error);VJ_TEST_REQUIRE(unit && empty && !env.borrow_cell(*unit,[](auto,auto&){return true;},error));
    allocation_disabled=true;VJ_TEST_REQUIRE(job.with_canonical_value(*zero,0,[&](const auto& proof){return env.assign(*unit,proof,error);},error));
    VJ_TEST_REQUIRE(job.with_canonical_value(*zero,1,[&](const auto& proof){return env.assign(*empty,proof,error);},error));allocation_disabled=false;
    VJ_TEST_REQUIRE(!job.with_canonical_value(*zero,1,[&](const auto& proof){return env.assign(*unit,proof,error);},error));
    VJ_TEST_REQUIRE(env.borrow_cell(*unit,[](auto words,auto&){return words.empty();},error));VJ_TEST_REQUIRE(job.pop(*zero,error) && job.pop(*frame,error));
    VJ_TEST_REQUIRE(word(6)==word(3));const unsigned alias_types[]{word(6)};
    auto alias_layout=ComponentFrameLayout::freeze(p->shapes(),alias_types,4096,error);VJ_TEST_REQUIRE(alias_layout);
    auto alias=job.push(alias_layout,error);auto callable=env.cell(word(3),error);VJ_TEST_REQUIRE(alias && callable);
    VJ_TEST_REQUIRE(job.publish(*alias,0,std::array<std::uint64_t,1>{0},error));
    allocation_disabled=true;VJ_TEST_REQUIRE(job.with_canonical_value(*alias,0,[&](const auto& proof){return env.assign(*callable,proof,error);},error));allocation_disabled=false;
    VJ_TEST_REQUIRE(env.borrow_cell(*callable,[](auto words,auto&){return words.size()==1 && words[0]==0;},error));VJ_TEST_REQUIRE(job.pop(*alias,error));
    const VjValue retained[]{*cell};auto globals=roots->root_source();const std::span<const VjValue> live(retained);
    const RootSource source{&globals,&live,enumerate_root_span};
    {
        ComponentJobFrames executing(p->shapes(),refs,4096,128);
        auto active=executing.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(active);
        VJ_TEST_REQUIRE(executing.bind_execution(*active,p,0,error));
        VJ_TEST_REQUIRE(executing.bind_environments(d->environments,roots,error));
        VJ_TEST_REQUIRE(executing.bind_environments(d->environments,roots,error));
        auto foreign_roots=std::make_shared<ConstructionRoots>(refs);
        VJ_TEST_REQUIRE(!executing.bind_environments(d->environments,foreign_roots,error));
        auto operations=std::make_shared<ComponentJobOperations>(p,d->heap,refs,roots);
        VJ_TEST_REQUIRE(executing.bind_operations(operations,error));
        bool loaded=false;
        for(;;){
            auto boundary=executing.advance(*active,100,error);VJ_TEST_REQUIRE(boundary);
            VJ_TEST_REQUIRE(boundary->action==ComponentJobFrames::Action::Effect);
            const auto& op=p->source()->functions()[0].instructions[boundary->instruction];
            if(op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE)break;
            if(op.opcode==VJ_CPP_OPCODE_STORE_LOCAL || op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL){
                VJ_TEST_REQUIRE(executing.complete_shared_local(*active,error));
                if(op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL){
                    VJ_TEST_REQUIRE(executing.with_value(*active,7,[](auto value){return value.size()==2 && value[0]==7;},error));
                    loaded=true;
                }
            }else{
                auto completion=executing.complete_allocating_kernel(*active,error);
                VJ_TEST_REQUIRE(completion && *completion==ComponentJobFrames::KernelCompletion::Completed);
            }
        }
        VJ_TEST_REQUIRE(loaded);
        const auto local=p->functions()[0].local_base;
        VJ_TEST_REQUIRE(!executing.with_value(*active,local,[](auto){return true;},error));
        VJ_TEST_REQUIRE(!executing.with_canonical_value(*active,local,[](const auto&){return true;},error));
        auto execution_roots=executing.root_source(&source);std::vector<VjValue> observed_roots;
        {ComponentJobFrames::CollectionLease lease(executing);
            VJ_TEST_REQUIRE(materialize_root_sources(&execution_roots,observed_roots,error));
            auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen);
            VJ_TEST_REQUIRE(ComponentCollector::collect(*d->heap,d->tasks.get(),&execution_roots,error,d->environments.get()));
        }
        std::size_t bindings=0;
        const std::uint32_t binding_types[]{word(2),word(3)};
        for(auto value:observed_roots)if(value.auxiliary==env.cell_arena() && value.payload!=cell->payload){
            VJ_TEST_REQUIRE(bindings<2 && env.validate_cell(value,binding_types[bindings],error));++bindings;
        }
        VJ_TEST_REQUIRE(bindings==2 && executing.pop(*active,error));
    }
    {auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen && ComponentCollector::collect(*d->heap,d->tasks.get(),&source,error,d->environments.get()));}
    VJ_TEST_REQUIRE(d->heap->string(*text,error)=="flat cell");
    {auto frozen=ConstructionRoots::freeze(roots,error);VJ_TEST_REQUIRE(frozen && ComponentCollector::collect(*d->heap,d->tasks.get(),&globals,error,d->environments.get()));}
    VJ_TEST_REQUIRE(!env.validate_cell(*cell,word(2),error) && !d->heap->string(*text,error));
    auto reused=env.cell(word(2),error);VJ_TEST_REQUIRE(reused && reused->payload!=cell->payload);
    auto observed=job.push(p->functions()[0].executable->frame,error);VJ_TEST_REQUIRE(observed && job.publish(*observed,0,std::array<std::uint64_t,1>{7},error));
    VJ_TEST_REQUIRE(!job.with_canonical_value(*observed,0,[&](const auto& proof){return env.assign(*cell,proof,error);},error));VJ_TEST_REQUIRE(job.pop(*observed,error));
}
