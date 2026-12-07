#include "doctest/doctest.h"
#include "vj/component_environment_store.hpp"
#include "vj/component_collection.hpp"
#include <iostream>
using namespace vj::engine::cpp;
static CheckedTypeNode node(IRTypeKind kind,std::vector<std::uint32_t> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
static std::shared_ptr<const CheckedComponentProgram> program(){
    std::string error;auto graph=CheckedTypeGraph::admit_owned({node(IR_TYPE_STRUCT),node(IR_TYPE_FUNCTION,{2}),node(IR_TYPE_VOID),node(IR_TYPE_FUNCTION,{2,0})},{1,3},error);REQUIRE((graph));
    CheckedProgramTables t;t.checked_types_=std::move(*graph);const auto word=[&](unsigned i){return *t.checked_types_.identity(i);};
    t.function_names_={"zeroCaptureEntry","zeroCaptureTarget"};t.function_signatures_={word(3),word(1)};t.function_results_={word(2),word(2)};t.functions_.resize(2);
    t.captures_={{.source_local_slot=0,.target_local_slot=0,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_VALUE},
        {.source_local_slot=0,.target_local_slot=1,.scalar_type=VJ_CPP_SCALAR_HANDLE,.mode=VJ_CPP_CAPTURE_SHARED_CELL}};t.capture_types_={word(0),word(0)};
    auto& b=t.functions_[0];b.descriptor.value_count=2;b.descriptor.local_count=1;b.descriptor.result_type=VJ_CPP_SCALAR_VOID;b.parameters={{0,VJ_CPP_SCALAR_HANDLE,0}};
    b.instructions={{.opcode=VJ_CPP_OPCODE_MAKE_CLOSURE,.result=1,.result_type=VJ_CPP_SCALAR_FUNCTION,.target_function=1,.reserved2=2}};
    b.blocks={{.instruction_count=1,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto& c=t.functions_[1];c.descriptor.value_count=2;c.descriptor.local_count=2;c.descriptor.result_type=VJ_CPP_SCALAR_VOID;
    c.instructions={{.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=0,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=0},
        {.opcode=VJ_CPP_OPCODE_LOAD_LOCAL,.result=1,.result_type=VJ_CPP_SCALAR_HANDLE,.local_slot=1}};
    c.blocks={{.instruction_count=2,.terminator={.kind=VJ_CPP_TERMINATOR_RETURN,.value=UINT32_MAX,.result_type=VJ_CPP_SCALAR_VOID}}};
    auto source=CheckedSourceProgram::publish_tables(std::move(t),error);if(!source)std::cerr<<error<<'\n';REQUIRE((source));
    auto p=CheckedComponentProgram::freeze(source,4096,error);REQUIRE((p));return p;
}
struct Domain{
    std::shared_ptr<ComponentEnvironmentStore> environments;
    static bool validate(void* raw,const CheckedValueLayouts&,std::uint32_t shape,VjValue value,std::string& error){return static_cast<Domain*>(raw)->environments->validate_callable(shape,value,error);}
};
TEST_CASE("Component environment zero-width captures preserve initialization and collection") {
    auto p=program();std::string error;auto d=std::make_shared<Domain>();auto heap=std::make_shared<ComponentHeap>(p->shapes(),16,4096);auto tasks=ComponentTaskStore::create(p->shapes(),16,error);REQUIRE((tasks));
    auto refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{heap->arena_id(),tasks->arena_id(),d,Domain::validate});auto roots=std::make_shared<ConstructionRoots>(refs);
    d->environments=ComponentEnvironmentStore::create(p,16,error);REQUIRE((d->environments&&heap->bind_references(refs,error)&&tasks->bind_references(refs,error)&&d->environments->bind(refs,roots,error)));
    REQUIRE((p->ensure_call_sites(0,error)));
    auto& env=*d->environments;const auto empty=*p->shapes()->graph().identity(0);const auto& plan=p->closure_sites()[0];
    REQUIRE((plan.captures.size()==2&&plan.payload_words==1));
    REQUIRE((plan.captures[0].offset==0&&plan.captures[0].words==0&&!plan.captures[0].shared));
    REQUIRE((plan.captures[1].offset==0&&plan.captures[1].words==1&&plan.captures[1].shared));
    auto cell=env.cell(empty,error);REQUIRE((cell&&!env.borrow_cell(*cell,[](auto,auto&){return true;},error)));
    auto shared=ValueConstruction::create(p->shapes(),roots,empty,error);REQUIRE((shared&&shared->write({},std::span<const std::uint64_t>{},error)&&env.set(*cell,*shared,error)));
    REQUIRE((env.borrow_cell(*cell,[](auto words,auto&){return words.empty();},error)));
    auto copied=ValueConstruction::create(p->shapes(),roots,empty,error);REQUIRE((copied&&copied->write({},std::span<const std::uint64_t>{},error)));
    std::vector<ComponentEnvironmentStore::Capture> inputs;inputs.push_back({copied->seal(error),{}});inputs.push_back({{},*cell});REQUIRE((inputs[0].value));
    auto closure=env.closure(0,std::move(inputs),error);REQUIRE((closure&&env.validate_callable(1,*closure,error)));
    auto check=[&](const auto& site,const auto& captures,auto&){
        REQUIRE((&site==&plan&&captures.size()==2));
        REQUIRE((captures[0].words.empty()&&!captures[0].cell.payload));
        REQUIRE((captures[1].words.empty()&&captures[1].cell.payload==cell->payload&&captures[1].cell.auxiliary==cell->auxiliary));return true;
    };
    REQUIRE((env.borrow_closure(*closure,check,error)));
    auto direct=env.build_closure(0,[&](auto& writer,auto& detail){return writer.copy_cell(*cell,detail)&&writer.share(*cell,detail);},error);
    REQUIRE((direct&&env.validate_callable(1,*direct,error)&&env.borrow_closure(*direct,check,error)));
    REQUIRE((!env.build_closure(0,[&](auto& writer,auto& detail){const bool copied=writer.copy_cell(*cell,detail);CHECK(copied);return true;},error)));
    const VjValue values[]{*closure,*direct};const std::span<const VjValue> live(values);auto base=roots->root_source();RootSource source{&base,&live,enumerate_root_span};
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE((frozen&&ComponentCollector::collect(*heap,tasks.get(),&source,error,&env)));}
    REQUIRE((env.borrow_closure(*closure,check,error)&&env.borrow_closure(*direct,check,error)&&env.validate_cell(*cell,empty,error)));
    REQUIRE((env.borrow_cell(*cell,[](auto words,auto&){return words.empty();},error)));
    {auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE((frozen&&ComponentCollector::collect(*heap,tasks.get(),&base,error,&env)));}
    REQUIRE((!env.validate_cell(*cell,empty,error)&&!env.validate_callable(1,*closure,error)&&!env.validate_callable(1,*direct,error)));
    std::cout<<"zero-width copied and shared captures preserve layout, initialization and collection\n";
}
