#include "vj/component_job_frames.hpp"
#include "vj/component_collection.hpp"
#include "support/component_environment_program.hpp"
#include "doctest/doctest.h"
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
    auto graph=CheckedTypeGraph::admit_owned(std::move(nodes),{3,4,5,6,9,10},error);REQUIRE_UNARY(graph);
    t.function_signatures_.push_back(*graph->identity(9));t.function_results_.push_back(*graph->identity(7));
    t.function_signatures_.push_back(*graph->identity(10));t.function_results_.push_back(*graph->identity(8));t.checked_types_=std::move(*graph);
    t.function_names_.push_back("voidSource");t.function_names_.push_back("emptySource");
    CheckedFunctionTables nothing;nothing.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    nothing.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};t.functions_.push_back(std::move(nothing));
    CheckedFunctionTables empty;empty.descriptor.value_count=1;empty.descriptor.local_count=1;empty.descriptor.result_type=VJ_CPP_SCALAR_HANDLE;
    empty.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};empty.blocks={{.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=0,.result_type=VJ_CPP_SCALAR_HANDLE}}};t.functions_.push_back(std::move(empty));
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);REQUIRE_UNARY(source);auto p=CheckedComponentProgram::freeze(source,4096,error);REQUIRE_UNARY(p);
    REQUIRE_UNARY(p->ensure_all_function_plans(error) && p->ensure_all_call_sites(error));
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
TEST_CASE("Component code reads and writes captured environment cells") {
    auto p=program();std::string error;error.reserve(1024);
    for(const auto& site:p->closure_sites()){
        std::uint32_t offset=0;
        for(const auto& capture:site.captures){
            REQUIRE_UNARY(capture.offset==offset);
            REQUIRE_UNARY(capture.words==(capture.shared?1:p->shapes()->layouts()[capture.type_word-1].words));
            offset+=capture.words;
        }
        REQUIRE_UNARY(offset==site.payload_words);
    }
    auto d=std::make_shared<Domain>();d->program=p;
    ComponentCodePolicy codePolicy{p,[](const void* raw,VjValue value,std::string&){
        const auto& program=*static_cast<const CheckedComponentProgram*>(raw);
        return value.tag==VJ_VALUE_FUNCTION_ID && value.payload<program.functions().size() && !program.functions()[value.payload].closure_code;
    }};
    d->heap=std::make_shared<ComponentHeap>(p->shapes(),64,4096,ComponentNativePolicy{},std::move(codePolicy));
    d->tasks=ComponentTaskStore::create(p->shapes(),64,error);d->environments=ComponentEnvironmentStore::create(p,64,error);REQUIRE_UNARY(d->tasks && d->environments);
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),d->tasks->arena_id(),d,Domain::validate});
    auto roots=std::make_shared<ConstructionRoots>(refs);REQUIRE_UNARY(d->heap->bind_references(refs,error) && d->tasks->bind_references(refs,error) && d->environments->bind(refs,roots,error));
    auto& env=*d->environments;const auto word=[&](unsigned shape){return *p->shapes()->graph().identity(shape);};
    const auto cell=env.cell(word(2),error),integer=env.cell(word(0),error);REQUIRE_UNARY(cell && integer);
    REQUIRE_UNARY(!env.borrow_cell(*cell,[](auto,auto&){return true;},error));
    ComponentJobFrames job(p->shapes(),refs,4096,128);auto frame=job.push(p->functions()[0].executable->frame,error);REQUIRE_UNARY(frame);
    auto text=d->heap->make_string(word(1),"flat cell",error);REQUIRE_UNARY(text);const std::uint64_t record[]{42,text->payload};
    REQUIRE_UNARY(job.publish(*frame,2,record,error));
    allocation_disabled=true;
    const bool assigned_record = job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error);
    const bool borrowed_record = assigned_record && env.borrow_cell(*cell,[&](auto words,auto&){return words.size()==2 && words[0]==42 && words[1]==text->payload;},error);
    allocation_disabled=false;
    REQUIRE(assigned_record);
    REQUIRE(borrowed_record);
    REQUIRE_UNARY(!job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*integer,proof,error);},error));
    {ComponentJobFrames::CollectionLease lease(job);REQUIRE_UNARY(!job.with_canonical_value(*frame,2,[](const auto&){return true;},error));}
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && !job.with_canonical_value(*frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error));}
    REQUIRE_UNARY(job.with_canonical_value(*frame,2,[&](const auto& proof){
        bool denied=false;std::thread worker([&]{std::string detail;denied=!env.assign(*cell,proof,detail);});worker.join();return denied;
    },error));
    auto foreign_refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{d->heap->arena_id(),d->tasks->arena_id(),d,Domain::validate});
    ComponentJobFrames foreign(p->shapes(),foreign_refs,4096,128);auto foreign_frame=foreign.push(p->functions()[0].executable->frame,error);REQUIRE_UNARY(foreign_frame);
    REQUIRE_UNARY(foreign.publish(*foreign_frame,2,record,error));REQUIRE_UNARY(!foreign.with_canonical_value(*foreign_frame,2,[&](const auto& proof){return env.assign(*cell,proof,error);},error));
    REQUIRE_UNARY(foreign.pop(*foreign_frame,error));
    REQUIRE_UNARY(job.publish(*frame,0,std::array<std::uint64_t,1>{42},error));
    allocation_disabled=true;
    const bool assigned_integer = job.with_canonical_value(*frame,0,[&](const auto& proof){return env.assign(*integer,proof,error);},error);
    allocation_disabled=false;
    REQUIRE(assigned_integer);
    REQUIRE_UNARY(env.borrow_cell(*integer,[](auto words,auto&){return words.size()==1 && words[0]==42;},error));
    auto construction=ValueConstruction::create(p->shapes(),roots,word(2),error);REQUIRE_UNARY(construction);
    const std::uint64_t replacement[]{99,text->payload};REQUIRE_UNARY(construction->write({},replacement,error));
    d->throw_reference=true;bool threw=false;try{(void)env.set(*cell,*construction,error);}catch(const std::bad_alloc&){threw=true;}d->throw_reference=false;REQUIRE_UNARY(threw);
    REQUIRE_UNARY(env.borrow_cell(*cell,[](auto words,auto&){return words[0]==42;},error));
    allocation_disabled=true;
    const bool replaced_record = env.set(*cell,*construction,error);
    allocation_disabled=false;
    REQUIRE(replaced_record);
    REQUIRE_UNARY(!construction->borrow([](auto,auto&){return true;},error));
    REQUIRE_UNARY(env.borrow_cell(*cell,[](auto words,auto&){return words[0]==99;},error));
    const unsigned zero_types[]{word(7),word(8)};auto zero_layout=ComponentFrameLayout::freeze(p->shapes(),zero_types,4096,error);REQUIRE_UNARY(zero_layout);
    auto zero=job.push(zero_layout,error);REQUIRE_UNARY(zero && job.publish(*zero,0,{},error) && job.publish(*zero,1,{},error));
    auto unit=env.cell(word(7),error),empty=env.cell(word(8),error);REQUIRE_UNARY(unit && empty && !env.borrow_cell(*unit,[](auto,auto&){return true;},error));
    allocation_disabled=true;
    const bool assigned_unit = job.with_canonical_value(*zero,0,[&](const auto& proof){return env.assign(*unit,proof,error);},error);
    const bool assigned_empty = assigned_unit && job.with_canonical_value(*zero,1,[&](const auto& proof){return env.assign(*empty,proof,error);},error);
    allocation_disabled=false;
    REQUIRE(assigned_unit);
    REQUIRE(assigned_empty);
    REQUIRE_UNARY(!job.with_canonical_value(*zero,1,[&](const auto& proof){return env.assign(*unit,proof,error);},error));
    REQUIRE_UNARY(env.borrow_cell(*unit,[](auto words,auto&){return words.empty();},error));REQUIRE_UNARY(job.pop(*zero,error) && job.pop(*frame,error));
    REQUIRE_UNARY(word(6)==word(3));const unsigned alias_types[]{word(6)};
    auto alias_layout=ComponentFrameLayout::freeze(p->shapes(),alias_types,4096,error);REQUIRE_UNARY(alias_layout);
    auto alias=job.push(alias_layout,error);auto callable=env.cell(word(3),error);REQUIRE_UNARY(alias && callable);
    REQUIRE_UNARY(job.publish(*alias,0,std::array<std::uint64_t,1>{0},error));
    allocation_disabled=true;
    const bool assigned_callable = job.with_canonical_value(*alias,0,[&](const auto& proof){return env.assign(*callable,proof,error);},error);
    allocation_disabled=false;
    REQUIRE(assigned_callable);
    REQUIRE_UNARY(env.borrow_cell(*callable,[](auto words,auto&){return words.size()==1 && words[0]==0;},error));REQUIRE_UNARY(job.pop(*alias,error));
    const VjValue retained[]{*cell};auto globals=roots->root_source();const std::span<const VjValue> live(retained);
    const RootSource source{&globals,&live,enumerate_root_span};
    {
        ComponentJobFrames executing(p->shapes(),refs,4096,128);
        auto active=executing.push(p->functions()[0].executable->frame,error);REQUIRE_UNARY(active);
        REQUIRE_UNARY(executing.bind_execution(*active,p,0,error));
        REQUIRE_UNARY(executing.bind_environments(d->environments,roots,error));
        REQUIRE_UNARY(executing.bind_environments(d->environments,roots,error));
        auto foreign_roots=std::make_shared<ConstructionRoots>(refs);
        REQUIRE_UNARY(!executing.bind_environments(d->environments,foreign_roots,error));
        auto operations=std::make_shared<ComponentJobOperations>(p,d->heap,refs,roots);
        REQUIRE_UNARY(executing.bind_operations(operations,error));
        bool loaded=false;
        for(;;){
            auto boundary=executing.advance(*active,100,error);REQUIRE_UNARY(boundary);
            REQUIRE_UNARY(boundary->action==ComponentJobFrames::Action::Effect);
            const auto& op=p->source()->functions()[0].instructions[boundary->instruction];
            if(op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE)break;
            if(op.opcode==VJ_CPP_OPCODE_STORE_LOCAL || op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL){
                REQUIRE_UNARY(executing.complete_shared_local(*active,error));
                if(op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL){
                    REQUIRE_UNARY(executing.with_value(*active,7,[](auto value){return value.size()==2 && value[0]==7;},error));
                    loaded=true;
                }
            }else{
                auto completion=executing.complete_allocating_kernel(*active,error);
                REQUIRE_UNARY(completion && *completion==ComponentJobFrames::KernelCompletion::Completed);
            }
        }
        REQUIRE_UNARY(loaded);
        const auto local=p->functions()[0].local_base;
        REQUIRE_UNARY(!executing.with_value(*active,local,[](auto){return true;},error));
        REQUIRE_UNARY(!executing.with_canonical_value(*active,local,[](const auto&){return true;},error));
        auto execution_roots=executing.root_source(&source);std::vector<VjValue> observed_roots;
        {ComponentJobFrames::CollectionLease lease(executing);
            REQUIRE_UNARY(materialize_root_sources(&execution_roots,observed_roots,error));
            auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen);
            REQUIRE_UNARY(ComponentCollector::collect(*d->heap,d->tasks.get(),&execution_roots,error,d->environments.get()));
        }
        std::size_t bindings=0;
        const std::uint32_t binding_types[]{word(2),word(3)};
        for(auto value:observed_roots)if(value.auxiliary==env.cell_arena() && value.payload!=cell->payload){
            REQUIRE_UNARY(bindings<2 && env.validate_cell(value,binding_types[bindings],error));++bindings;
        }
        REQUIRE_UNARY(bindings==2 && executing.pop(*active,error));
    }
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*d->heap,d->tasks.get(),&source,error,d->environments.get()));}
    REQUIRE_UNARY(d->heap->string(*text,error)=="flat cell");
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen && ComponentCollector::collect(*d->heap,d->tasks.get(),&globals,error,d->environments.get()));}
    REQUIRE_UNARY(!env.validate_cell(*cell,word(2),error) && !d->heap->string(*text,error));
    auto reused=env.cell(word(2),error);REQUIRE_UNARY(reused && reused->payload!=cell->payload);
    auto observed=job.push(p->functions()[0].executable->frame,error);REQUIRE_UNARY(observed && job.publish(*observed,0,std::array<std::uint64_t,1>{7},error));
    REQUIRE_UNARY(!job.with_canonical_value(*observed,0,[&](const auto& proof){return env.assign(*cell,proof,error);},error));REQUIRE_UNARY(job.pop(*observed,error));
}
