#include "vj/component_database_service.hpp"
#include "vj/component_collection.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <filesystem>
static thread_local long fail_after=-1;
void* operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
using Service=ComponentDatabaseService;using I=VJCompilerHostIdentity;using T=VJCompilerHostType;
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children=std::move(children);return n;}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* opaque,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(opaque);if(d.heap->shapes().get()!=&shapes)return false;
        return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);
    }
};
struct Fixture{
    std::string error;
    std::shared_ptr<const CheckedValueLayouts> shapes;
    std::shared_ptr<Domain> domain;
    std::shared_ptr<const ComponentReferenceOwner> refs;
    std::shared_ptr<ConstructionRoots> roots;
    std::unique_ptr<Service> service;
    std::map<T,unsigned> types;
    std::vector<Service::Signature> signatures;
    explicit Fixture(bool malformed=false,SqliteStorageConfig storage={},bool inline_read_queries=false){
        std::vector<CheckedTypeNode> nodes{node(IR_TYPE_STRING),node(IR_TYPE_I1),node(IR_TYPE_VOID),node(IR_TYPE_I64),node(IR_TYPE_F64)};
        const auto nominal=[&](std::string name,unsigned id,std::vector<unsigned> children){auto n=node(IR_TYPE_STRUCT,std::move(children));n.name=std::move(name);n.defining_module="std.dbTypes";n.has_declaration_offset=true;n.nominal_declaration_id=id;for(unsigned i=0;i<n.children.size();++i)n.field_names.push_back("field"+std::to_string(i));return n;};
        nodes.push_back(nominal("Database",1,{3}));nodes.push_back(nominal("Transaction",2,{3}));
        auto sql=nominal("SqlValue",3,{2,1,3,4,0});sql.is_variant=true;sql.field_names={"Null","Bool","Integer","Float","String"};sql.variant_tags={0,1,2,3,4};nodes.push_back(std::move(sql));
        nodes.push_back(node(IR_TYPE_ARRAY,{7}));nodes.push_back(node(IR_TYPE_ARRAY,{8}));nodes.push_back(node(IR_TYPE_NULLABLE,{9}));nodes.push_back(node(IR_TYPE_NULLABLE,{3}));
        for(unsigned child:{5u,6u,9u,10u,3u,11u,2u})nodes.push_back(node(IR_TYPE_TASK,{child}));
        types={{T::String,0},{T::Bool,1},{T::Void,2},{T::Int,3},{T::DbDatabase,5},{T::DbTransaction,6},{T::DbSqlValue,7},{T::DbSqlValues,8},{T::DbRows,9},{T::DbNullableRows,10},{T::NullableInt,11},{T::DbDatabaseTask,12},{T::DbTransactionTask,13},{T::DbRowsTask,14},{T::DbNullableRowsTask,15},{T::IntTask,16},{T::NullableIntTask,17},{T::VoidTask,18}};
        std::vector<unsigned> graph_roots;
        for(const auto& contract:vj_compiler_host_contracts())if(contract.module==vj_db_host_module){
            std::vector<unsigned> children{types.at(contract.result)};for(auto parameter:contract.parameters)children.push_back(types.at(parameter));
            if(malformed && contract.identity==I::DbExecute)children[0]=types.at(T::DbRowsTask);
            const auto index=static_cast<unsigned>(nodes.size());nodes.push_back(node(IR_TYPE_FUNCTION,std::move(children)));graph_roots.push_back(index);signatures.push_back({contract.identity,index+1});
        }
        auto graph=CheckedTypeGraph::admit_owned(std::move(nodes),graph_roots,error);assert(graph);
        const ValueResourceShape resources[]{{5,VJCompilerHostType::DbDatabase},{6,VJCompilerHostType::DbTransaction}};
        auto layout=CheckedValueLayouts::build(std::move(*graph),4096,error,resources);assert(layout);shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        for(auto& signature:signatures)signature.word=*shapes->graph().identity(signature.word-1);
        auto cap=ComponentDatabaseCapabilities::create(256,error);assert(cap);
        domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes,512,16384,cap->policy()),ComponentTaskStore::create(shapes,512,error)});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),domain->tasks->arena_id(),domain,Domain::validate});
        assert(domain->heap->bind_references(refs,error) && domain->tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        service=Service::bind(domain->heap,refs,roots,domain->tasks,std::move(cap),{word(T::DbDatabase),word(T::DbTransaction),word(T::DbSqlValue)},signatures,error,256,128*1024*1024,storage,inline_read_queries?Service::ReadDispatchPolicy::InlineReadQueries:Service::ReadDispatchPolicy::WorkerOnly);
        if(malformed)assert(!service);else assert(service && !service->started());
    }
    unsigned word(T type){return *shapes->graph().identity(types.at(type));}
    std::uint64_t text(std::string_view value){auto p=domain->heap->make_string(word(T::String),value,error);assert(p);return p->payload;}
    std::uint64_t empty_parameters(){auto p=domain->heap->make_array(word(T::DbSqlValues),0,{},error);assert(p);return p->payload;}
    VjValue call(I identity,std::initializer_list<std::uint64_t> inputs){
        const auto* binding=service->binding(identity);assert(binding);std::vector<std::array<std::uint64_t,1>> storage;for(auto value:inputs)storage.push_back({value});
        std::vector<std::span<const std::uint64_t>> arguments;for(const auto& value:storage)arguments.push_back(value);
        auto result=ValueConstruction::create(shapes,roots,binding->task,error);assert(result && service->submit(identity,arguments,*result,error));
        auto sealed=result->seal(error);assert(sealed);VjValue task{VJ_VALUE_TASK_HANDLE,domain->tasks->arena_id(),0};
        assert(sealed->borrow([&](auto words,auto&){task.payload=words[0];return true;},error));return task;
    }
    std::vector<std::uint64_t> finish(VjValue task,bool rejected=false,bool admission_fault=false){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
        while(std::chrono::steady_clock::now()<end){
            assert(service->drain(error));auto state=domain->tasks->state(task,error);assert(state);
            if(*state!=ComponentTaskStore::State::Pending){
                if(rejected || (admission_fault && *state==ComponentTaskStore::State::Rejected)){assert(*state==ComponentTaskStore::State::Rejected);auto diagnostic=domain->tasks->diagnostic(task,error);assert(diagnostic && !diagnostic->empty());return {};}
                if(*state!=ComponentTaskStore::State::Fulfilled){auto why=domain->tasks->diagnostic(task,error);std::cerr<<"Unexpected terminal Task "<<task.payload<<": "<<(why?*why:error)<<std::endl;}
                assert(*state==ComponentTaskStore::State::Fulfilled);std::vector<std::uint64_t> result;
                assert(domain->tasks->borrow_result(task,[&](auto words,auto&){result.assign(words.begin(),words.end());return true;},error));return result;
            }std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }std::abort();
    }
    std::uint64_t database(){return finish(call(I::DbOpen,{text("sqlite::memory:")}))[0];}
    void collect(std::span<const VjValue> external={}){
        auto frozen=ConstructionRoots::freeze(roots,error);assert(frozen);const auto registered=frozen->root_source();const RootSource source{&registered,&external,enumerate_root_span};
        assert(ComponentCollector::collect(*domain->heap,domain->tasks.get(),&source,error));
    }
};
static void contracts_and_values(){
    Fixture malformed(true);Fixture f;assert(f.signatures.size()==13);const auto db=f.database();
    auto exec=[&](I identity,std::uint64_t owner,std::string_view sql){return f.finish(f.call(identity,{owner,f.text(sql),f.empty_parameters()}));};
    assert(exec(I::DbExecute,db,"CREATE TABLE items(value INTEGER UNIQUE)")[0]==0);
    assert(exec(I::DbExecute,db,"INSERT INTO items VALUES(1)")[0]==1);
    auto data=exec(I::DbQuery,db,"SELECT value FROM items");auto rows=VjValue{VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),data[0]};assert(f.domain->heap->array_count(rows,f.error)==1);
    assert(exec(I::DbQueryOrNull,db,"SELECT * FROM absent")==std::vector<std::uint64_t>({0,0}));
    assert(exec(I::DbExecuteOrNull,db,"INSERT INTO absent VALUES(1)")==std::vector<std::uint64_t>({0,0}));
    assert(exec(I::DbQueryOrNull,db,"SELECT value FROM items")[0]==1);
    assert(exec(I::DbExecuteOrNull,db,"INSERT INTO items VALUES(2)")==std::vector<std::uint64_t>({1,1}));
    auto tx=f.finish(f.call(I::DbBegin,{db}))[0];
    assert(exec(I::DbExecuteTransaction,tx,"INSERT INTO items VALUES(3)")[0]==1);
    assert(exec(I::DbQueryTransaction,tx,"SELECT value FROM items").size()==1);
    assert(exec(I::DbQueryTransactionOrNull,tx,"SELECT value FROM items")[0]==1);
    assert(exec(I::DbExecuteTransactionOrNull,tx,"INSERT INTO items VALUES(4)")==std::vector<std::uint64_t>({1,1}));
    assert(f.finish(f.call(I::DbCommit,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];assert(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];assert(exec(I::DbQueryTransactionOrNull,tx,"SELECT * FROM absent")==std::vector<std::uint64_t>({0,0}));assert(exec(I::DbQueryTransaction,tx,"SELECT value FROM items").size()==1);assert(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];assert(exec(I::DbExecuteTransactionOrNull,tx,"INSERT INTO absent VALUES(7)")==std::vector<std::uint64_t>({0,0}));assert(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];assert(exec(I::DbExecuteTransactionOrNull,tx,"INSERT OR ROLLBACK INTO items VALUES(1)")==std::vector<std::uint64_t>({0,0}));
    tx=f.finish(f.call(I::DbBegin,{db}))[0];assert(f.finish(f.call(I::DbRollback,{tx})).empty());
    f.finish(f.call(I::DbQuery,{db,f.text("SELECT * FROM absent"),f.empty_parameters()}),true);
    assert(f.finish(f.call(I::DbClose,{db})).empty());
    f.service->close();f.service->close();
}
static void storage_profiles(){
    for(const auto& policy:sqlite_storage_policies){
        Fixture f(false,{policy.profile,37});
        std::filesystem::path directory;
        for(unsigned attempt=0;attempt<64;++attempt){
            auto candidate=std::filesystem::temp_directory_path()/("vj-component-storage-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(attempt));
            if(std::filesystem::create_directory(candidate)){directory=std::move(candidate);break;}
        }
        assert(!directory.empty());const auto pattern=(directory/"database.sqlite").string();
        const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+pattern)}))[0];
        auto resource=f.domain->heap->resource({VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error);
        auto native=std::dynamic_pointer_cast<DatabaseResource>(resource);assert(native);
        SqliteError error;auto lease=native->acquire(error);assert(lease && lease->busy_timeout_milliseconds()==37);
        const auto& effective=lease->effective_storage();
        assert(!effective.ephemeral && effective.profile==policy.profile);
        assert(effective.journal_mode==policy.journal_mode && effective.synchronous==2);
        assert(effective.autocheckpoint_pages==policy.autocheckpoint_pages);
        lease.reset();
        // Request SQL cannot change or inspect connection configuration.
        f.finish(f.call(I::DbQuery,{db,f.text("PRAGMA journal_mode"),f.empty_parameters()}),true);
        f.finish(f.call(I::DbQuery,{db,f.text("PRAGMA synchronous=OFF"),f.empty_parameters()}),true);
        assert(f.finish(f.call(I::DbClose,{db})).empty());native.reset();resource.reset();f.service->close();
        std::filesystem::remove(pattern);std::filesystem::remove(pattern+"-journal");std::filesystem::remove(pattern+"-wal");std::filesystem::remove(pattern+"-shm");assert(std::filesystem::remove(directory));
    }
}
static void inline_read_policy(){
    Fixture f(false,{},true); const auto db=f.database();
    auto execute=[&](std::string_view sql){return f.finish(f.call(I::DbExecute,{db,f.text(sql),f.empty_parameters()}));};
    assert(execute("CREATE TABLE inline_items(value INTEGER)")[0]==0);
    assert(execute("INSERT INTO inline_items VALUES(7)")[0]==1);
    auto task=f.call(I::DbQuery,{db,f.text("SELECT value FROM inline_items"),f.empty_parameters()});
    auto state=f.domain->tasks->state(task,f.error);assert(state && *state==ComponentTaskStore::State::Fulfilled);
    assert(f.finish(task).size()==1);
    auto fallback=f.call(I::DbQuery,{db,f.text("INSERT INTO inline_items VALUES(8)"),f.empty_parameters()});
    state=f.domain->tasks->state(fallback,f.error);assert(state && (*state==ComponentTaskStore::State::Pending || *state==ComponentTaskStore::State::Fulfilled));
    assert(f.finish(fallback).size()==1);
}
static void cancellation_and_roots(){
    Fixture f;auto task=f.call(I::DbOpen,{f.text("sqlite::memory:")});
    f.collect();assert(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Pending);
    assert(f.service->cancel(task,f.error));assert(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Cancelled);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(f.service->pending() && std::chrono::steady_clock::now()<end){assert(f.service->drain(f.error));std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    assert(!f.service->pending());f.collect();assert(!f.domain->tasks->state(task,f.error));
    task=f.call(I::DbOpen,{f.text("sqlite::memory:")});auto db=f.finish(task)[0];const VjValue root[]{task};f.collect(root);
    auto query=f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()});f.collect(root);auto rows=f.finish(query)[0];
    const VjValue results[]{task,query};f.collect(results);assert(f.domain->heap->array_count({VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),rows},f.error)==1);
    bool denied=false;std::thread thread([&]{std::string error;denied=!f.service->drain(error);});thread.join();assert(denied);
}
static void rejected_output(){
    Fixture f;const auto db=f.database();f.finish(f.call(I::DbClose,{db}));
    auto output=ValueConstruction::create(f.shapes,f.roots,f.service->binding(I::DbQuery)->task,f.error);assert(output);
    const std::uint64_t a[]{db},b[]{f.text("SELECT 1")},c[]{f.empty_parameters()};const std::span<const std::uint64_t> args[]{a,b,c};
    assert(!f.service->submit(I::DbQuery,args,*output,f.error));assert(!output->seal(f.error));
    auto child=ValueConstruction::create(f.shapes,f.roots,f.service->binding(I::DbQuery)->task,f.error);assert(child);
    auto replacement=f.call(I::DbQuery,{f.database(),b[0],c[0]});const std::uint64_t words[]{replacement.payload};
    assert(child->write({},words,f.error) && output->adopt({},*child,f.error));assert(output->seal(f.error));f.finish(replacement);
}
static void allocation_failure(){
    for(long budget=0;budget<28;++budget){
        Fixture f;auto db=f.database();const auto identity=budget%2?I::DbQueryOrNull:I::DbQuery;const auto* binding=f.service->binding(identity);
        auto output=ValueConstruction::create(f.shapes,f.roots,binding->task,f.error);assert(output);
        const std::uint64_t a[]{db},b[]{f.text("SELECT 1")},c[]{f.empty_parameters()};const std::span<const std::uint64_t> args[]{a,b,c};
        bool accepted=false;fail_after=budget;
        try{accepted=f.service->submit(identity,args,*output,f.error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(!accepted){assert(!output->seal(f.error));assert(f.service->submit(identity,args,*output,f.error));accepted=true;}
        if(accepted){auto sealed=output->seal(f.error);assert(sealed);VjValue task{VJ_VALUE_TASK_HANDLE,f.domain->tasks->arena_id(),0};assert(sealed->borrow([&](auto words,auto&){task.payload=words[0];return true;},f.error));auto result=f.finish(task,false,true);if(identity==I::DbQueryOrNull && !result.empty())assert(result[0]==1);}
        auto retry=f.call(I::DbQuery,{db,f.text("SELECT 2"),f.empty_parameters()});assert(f.finish(retry).size()==1);
    }
}
int main(){contracts_and_values();storage_profiles();inline_read_policy();cancellation_and_roots();rejected_output();allocation_failure();std::cout<<"Thirteen typed database contracts, Task roots and failure gates passed\n";}
