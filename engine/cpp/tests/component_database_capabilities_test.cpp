#include "vj/component_database_capabilities.hpp"
#include "vj/component_collection.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
static thread_local long fail_after=-1;
void* operator new(std::size_t size){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;if(auto* p=std::malloc(size?size:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    static bool validate(void* opaque,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(opaque);return d.heap->shapes().get()==&shapes && d.heap->validate(shape,value,error);
    }
};
static CheckedTypeNode resource(std::string name,unsigned declaration){
    CheckedTypeNode n;n.kind=IR_TYPE_STRUCT;n.children={1};n.field_names={"token"};n.name=std::move(name);
    n.defining_module="std.dbTypes";n.has_declaration_offset=true;n.nominal_declaration_id=declaration;return n;
}
struct Fixture{
    SqliteCleanupQueue cleanup;
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::unique_ptr<ComponentDatabaseCapabilities> capabilities;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    explicit Fixture(unsigned limit=8,bool bind=true){
        CheckedTypeNode integer;integer.kind=IR_TYPE_I64;
        auto graph=CheckedTypeGraph::admit_owned({resource("Database",1),integer,resource("Transaction",2),resource("Database",3)},{0,2,3},error);assert(graph);
        const ValueResourceShape bindings[]{{0,VJCompilerHostType::DbDatabase},{2,VJCompilerHostType::DbTransaction},{3,VJCompilerHostType::DbDatabase}};
        auto layouts=CheckedValueLayouts::build(std::move(*graph),4096,error,bindings);assert(layouts);
        shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layouts));capabilities=ComponentDatabaseCapabilities::create(limit,error);assert(capabilities);
        domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes,16,4096,capabilities->policy())});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),17,domain,Domain::validate});
        assert(domain->heap->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        if(bind)assert(capabilities->bind(domain->heap,refs,roots,word(0),word(2),error));
    }
    ~Fixture(){roots.reset();refs.reset();capabilities.reset();domain.reset();cleanup.stop();assert(!cleanup.outcome().first_error);}
    unsigned word(unsigned node){return *shapes->graph().identity(node);}
    auto output(unsigned node){auto out=ValueConstruction::create(shapes,roots,word(node),error);assert(out);return out;}
    std::unique_ptr<SqlitePool> pool(){SqliteError detail;auto p=SqlitePool::open(":memory:",1,{},cleanup,detail);assert(p);return p;}
    VjValue handle(ValueConstruction& out){auto sealed=out.seal(error);assert(sealed);VjValue result{VJ_VALUE_HEAP_HANDLE,domain->heap->arena_id(),0};assert(sealed->borrow([&](auto words,auto&){assert(words.size()==1);result.payload=words[0];return true;},error));return result;}
    VjValue database(){auto out=output(0);assert(capabilities->publish_database(pool(),*out,error));return handle(*out);}
    bool collect(std::span<const VjValue> external={}){
        auto lease=ConstructionRoots::freeze(roots,error);assert(lease);const auto registered=lease->root_source();
        const RootSource source{&registered,&external,enumerate_root_span};return ComponentCollector::collect(*domain->heap,nullptr,&source,error);
    }
};
static void native_pool_and_transaction(){
    Fixture f;auto output=f.output(0);assert(f.capabilities->publish_database(f.pool(),*output,f.error));
    assert(f.collect());const auto value=f.handle(*output);output.reset();
    auto database=f.capabilities->database(value,f.error);assert(database);SqliteError detail;
    auto lease=database->acquire(detail);assert(lease);
    assert(lease->execute("CREATE TABLE items(value INTEGER)",{},detail));
    assert(lease->control(SqliteTransactionControl::Begin,detail));
    auto state=std::make_shared<DatabaseTransactionState>();state->database=database;state->lease=std::move(lease);
    auto transaction_out=f.output(2);assert(f.capabilities->publish_transaction(state,*transaction_out,f.error));
    const auto transaction=f.handle(*transaction_out);transaction_out.reset();state.reset();
    auto borrowed=f.capabilities->transaction(transaction,f.error);assert(borrowed);
    assert(borrowed->lease->execute("INSERT INTO items VALUES(7)",{},detail));
    const auto receipt=borrowed->lease->retirement_receipt();
    const VjValue live[]{value};assert(f.collect(live)); // Native borrow retains the unreachable transaction state.
    assert(borrowed->lease->transaction_active());borrowed.reset();receipt.wait();assert(receipt.ready());
    auto read=database->acquire(detail);assert(read);
    auto rows=read->query("SELECT count(*) FROM items",{},detail);assert(rows && std::get<std::int64_t>((*rows)[0][0])==0);read.reset();
    assert(!f.capabilities->transaction(transaction,f.error));
    database->begin_close();assert(f.capabilities->database(value,f.error)); // Semantic close is native state, not provenance.
    database.reset();assert(f.collect());
}
static void authorities_and_revocation(){
    Fixture f,other;
    auto foreign=other.database();assert(!f.capabilities->database(foreign,f.error));
    auto unissued=std::make_shared<DatabaseResource>(f.pool());assert(!f.domain->heap->make_resource(f.word(0),unissued,f.error));unissued.reset();
    auto wrong=f.output(3);assert(!f.capabilities->publish_database(f.pool(),*wrong,f.error));
    auto duplicate=std::make_shared<const ComponentReferenceOwner>(*f.refs);auto duplicate_roots=std::make_shared<ConstructionRoots>(duplicate);
    auto cap=ComponentDatabaseCapabilities::create(4,f.error);assert(cap);
    assert(!cap->bind(f.domain->heap,f.refs,f.roots,f.word(0),f.word(2),f.error)); // Different native policy.
    assert(!f.capabilities->bind(f.domain->heap,duplicate,duplicate_roots,f.word(0),f.word(2),f.error));
    auto displaced_roots=std::make_shared<ConstructionRoots>(f.refs);auto displaced=ValueConstruction::create(f.shapes,displaced_roots,f.word(0),f.error);assert(displaced);
    assert(!f.capabilities->publish_database(f.pool(),*displaced,f.error));
    const auto value=f.database();auto wrong_tx=f.output(2);auto state=std::make_shared<DatabaseTransactionState>();
    state->database=other.capabilities->database(foreign,other.error);SqliteError detail;state->lease=state->database->acquire(detail);assert(state->lease);
    assert(!f.capabilities->publish_transaction(state,*wrong_tx,f.error));state.reset();
    // Declared database identity cannot certify a foreign physical lease.
    state=std::make_shared<DatabaseTransactionState>();state->database=f.capabilities->database(value,f.error);
    auto other_db=other.capabilities->database(foreign,other.error);state->lease=other_db->acquire(detail);assert(state->lease);
    assert(state->lease->control(SqliteTransactionControl::Begin,detail));
    assert(!f.capabilities->publish_transaction(state,*wrong_tx,f.error));state.reset();
    // Default Active metadata alone cannot certify BEGIN.
    state=std::make_shared<DatabaseTransactionState>();state->database=f.capabilities->database(value,f.error);
    state->lease=state->database->acquire(detail);assert(state->lease && !state->lease->observed_transaction_active());
    assert(!f.capabilities->publish_transaction(state,*wrong_tx,f.error));state.reset();
    // A suspended native query is not an idle transaction lease.
    state=std::make_shared<DatabaseTransactionState>();state->database=f.capabilities->database(value,f.error);
    state->lease=state->database->acquire(detail);assert(state->lease && state->lease->control(SqliteTransactionControl::Begin,detail));
    bool needs_writer=false;assert(state->lease->start_query("SELECT 1",{},detail,true,needs_writer));
    assert(state->lease->has_query());assert(!f.capabilities->publish_transaction(state,*wrong_tx,f.error));
    state.reset();
    {
        Fixture fresh(8,false);auto duplicate_refs=std::make_shared<const ComponentReferenceOwner>(*fresh.refs);
        auto duplicate_registry=std::make_shared<ConstructionRoots>(duplicate_refs);
        assert(!fresh.capabilities->bind(fresh.domain->heap,duplicate_refs,duplicate_registry,fresh.word(0),fresh.word(2),fresh.error));
        assert(!fresh.capabilities->bind(fresh.domain->heap,fresh.refs,fresh.roots,fresh.word(2),fresh.word(0),fresh.error));
        assert(fresh.capabilities->bind(fresh.domain->heap,fresh.refs,fresh.roots,fresh.word(0),fresh.word(2),fresh.error));
    }
    bool denied=false;std::thread worker([&]{std::string error;denied=!f.capabilities->database(value,error) && !f.capabilities->revoke(error);});worker.join();assert(denied);
    assert(f.capabilities->revoke(f.error));assert(!f.capabilities->database(value,f.error));
    assert(f.domain->heap->validate(0,value,f.error));const VjValue roots[]{value};assert(f.collect(roots));assert(f.collect());
}
static void limits_and_failures(){
    {
        Fixture f(1);const auto value=f.database();auto retained=f.capabilities->database(value,f.error);assert(retained);
        assert(f.collect());auto rejected=f.output(0);assert(!f.capabilities->publish_database(f.pool(),*rejected,f.error));
        retained.reset();assert(f.capabilities->publish_database(f.pool(),*rejected,f.error));
    }
    for(long budget=0;budget<24;++budget){
        Fixture f(1);auto output=f.output(0);auto pool=f.pool();bool ok=false;fail_after=budget;
        try{ok=f.capabilities->publish_database(std::move(pool),*output,f.error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(!ok){assert(!output->seal(f.error));assert(f.collect());assert(f.capabilities->publish_database(f.pool(),*output,f.error));}
        const auto value=f.handle(*output);assert(f.capabilities->database(value,f.error));output.reset();assert(f.collect());
    }
    {
        Fixture f;auto output=f.output(0);assert(f.capabilities->publish_database(f.pool(),*output,f.error));
        assert(!f.capabilities->publish_database(f.pool(),*output,f.error));const auto value=f.handle(*output);assert(f.capabilities->database(value,f.error));
    }
}
int main(){native_pool_and_transaction();authorities_and_revocation();limits_and_failures();std::cout<<"Typed database capability authority, native rollback and failure gates passed\n";}
