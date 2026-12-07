#include "vj/component_database_service.hpp"
#include "vj/component_collection.hpp"
#include "vj/native_continuation.hpp"
#include "vj/sqlite_connection.hpp"
#include "doctest/doctest.h"
#include "support/host_linker_probe.hpp"
#include "isolated_doctest.hpp"
#include "support/isolated_module_runner.hpp"
#include <cstdlib>
#include <iostream>
#include <new>
#include <filesystem>
#include <sqlite3.h>
#include <condition_variable>
#include <cerrno>
#include <string_view>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>
static thread_local long fail_after=-1;
void* operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
using Service=ComponentDatabaseService;using I=VJCompilerHostIdentity;using T=VJCompilerHostType;
static CheckedTypeNode node(IRTypeKind kind,std::vector<unsigned> children={}){CheckedTypeNode n;n.kind=kind;n.children.assign(children.begin(), children.end());return n;}
struct Domain{
    std::shared_ptr<ComponentHeap> heap;
    std::shared_ptr<ComponentTaskStore> tasks;
    static bool validate(void* opaque,const CheckedValueLayouts& shapes,unsigned shape,VjValue value,std::string& error){
        auto& d=*static_cast<Domain*>(opaque);if(d.heap->shapes().get()!=&shapes)return false;
        return shapes.graph().nodes()[shape].kind==IR_TYPE_TASK?d.tasks->validate(shape,value,error):d.heap->validate(shape,value,error);
    }
};
struct CountingCompletionWake final : NativeCompletionWake {
    std::atomic<unsigned> notifications{0};
    void notify() noexcept override { notifications.fetch_add(1, std::memory_order_relaxed); }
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
    explicit Fixture(bool malformed=false,SqliteStorageConfig storage={}){
        std::vector<CheckedTypeNode> nodes{node(IR_TYPE_STRING),node(IR_TYPE_I1),node(IR_TYPE_VOID),node(IR_TYPE_I64),node(IR_TYPE_F64)};
        const auto nominal=[&](std::string name,unsigned id,std::vector<unsigned> children){auto n=node(IR_TYPE_STRUCT,std::move(children));n.name=std::move(name);n.defining_module="std.dbTypes";n.has_declaration_offset=true;n.nominal_declaration_id=id;for(unsigned i=0;i<n.children.size();++i){const auto field="field"+std::to_string(i);n.field_names.emplace_back(field.data(),field.size());}return n;};
        nodes.push_back(nominal("Database",1,{3}));nodes.push_back(nominal("Transaction",2,{3}));
        auto sql=nominal("SqlValue",3,{2,1,3,4,0});sql.is_variant=true;sql.field_names={"Null","Bool","Integer","Float","String"};sql.variant_tags={0,1,2,3,4};nodes.push_back(std::move(sql));
        nodes.push_back(node(IR_TYPE_ARRAY,{7}));nodes.push_back(node(IR_TYPE_ARRAY,{8}));nodes.push_back(node(IR_TYPE_NULLABLE,{9}));nodes.push_back(node(IR_TYPE_NULLABLE,{3}));
        for(unsigned child:{5u,6u,9u,10u,3u,11u,2u})nodes.push_back(node(IR_TYPE_TASK,{child}));
        nodes.push_back(node(IR_TYPE_ARRAY,{0}));
        types={{T::String,0},{T::Bool,1},{T::Void,2},{T::Int,3},{T::DbDatabase,5},{T::DbTransaction,6},{T::DbSqlValue,7},{T::DbSqlValues,8},{T::DbRows,9},{T::DbNullableRows,10},{T::NullableInt,11},{T::DbDatabaseTask,12},{T::DbTransactionTask,13},{T::DbRowsTask,14},{T::DbNullableRowsTask,15},{T::IntTask,16},{T::NullableIntTask,17},{T::VoidTask,18},{T::StringArray,19}};
        std::vector<unsigned> graph_roots;
        for(const auto& contract:vj_compiler_host_contracts())if(contract.module==vj_db_host_module){
            std::vector<unsigned> children{types.at(contract.result)};for(auto parameter:contract.parameters)children.push_back(types.at(parameter));
            if(malformed && contract.identity==I::DbExecute)children[0]=types.at(T::DbRowsTask);
            const auto index=static_cast<unsigned>(nodes.size());nodes.push_back(node(IR_TYPE_FUNCTION,std::move(children)));graph_roots.push_back(index);signatures.push_back({contract.identity,index+1});
        }
        auto graph=CheckedTypeGraph::admit_owned(std::move(nodes),graph_roots,error);REQUIRE_UNARY(graph);
        const ValueResourceShape resources[]{{5,VJCompilerHostType::DbDatabase},{6,VJCompilerHostType::DbTransaction}};
        auto layout=CheckedValueLayouts::build(std::move(*graph),4096,error,resources);REQUIRE_UNARY(layout);shapes=std::make_shared<const CheckedValueLayouts>(std::move(*layout));
        for(auto& signature:signatures)signature.word=*shapes->graph().identity(signature.word-1);
        auto cap=ComponentDatabaseCapabilities::create(256,error);REQUIRE_UNARY(cap);
        domain=std::make_shared<Domain>(Domain{std::make_shared<ComponentHeap>(shapes,512,16384,cap->policy()),ComponentTaskStore::create(shapes,512,error)});
        refs=std::make_shared<const ComponentReferenceOwner>(ComponentReferenceOwner{domain->heap->arena_id(),domain->tasks->arena_id(),domain,Domain::validate});
        REQUIRE_UNARY(domain->heap->bind_references(refs,error) && domain->tasks->bind_references(refs,error));roots=std::make_shared<ConstructionRoots>(refs);
        service=Service::bind(domain->heap,refs,roots,domain->tasks,std::move(cap),{word(T::DbDatabase),word(T::DbTransaction),word(T::DbSqlValue)},signatures,error,256,128*1024*1024,storage);
        if(malformed)REQUIRE_UNARY(!service);else REQUIRE_UNARY(service && !service->started());
    }
    unsigned word(T type){return *shapes->graph().identity(types.at(type));}
    std::uint64_t text(std::string_view value){auto p=domain->heap->make_string(word(T::String),value,error);REQUIRE_UNARY(p);return p->payload;}
    std::uint64_t empty_parameters(){auto p=domain->heap->make_array(word(T::DbSqlValues),0,{},error);REQUIRE_UNARY(p);return p->payload;}
    VjValue call(I identity,std::initializer_list<std::uint64_t> inputs,std::uint64_t diagnostic_request=0){
        const auto* binding=service->binding(identity);REQUIRE_UNARY(binding);std::vector<std::array<std::uint64_t,1>> storage;for(auto value:inputs)storage.push_back({value});
        std::vector<std::span<const std::uint64_t>> arguments;for(const auto& value:storage)arguments.push_back(value);
        auto result=ValueConstruction::create(shapes,roots,binding->task,error);REQUIRE_UNARY(result);
        const bool accepted=service->submit(identity,arguments,*result,error,diagnostic_request);
        if(!accepted)std::cerr<<"Database fixture submission "<<static_cast<unsigned>(identity)<<": "<<error<<std::endl;
        REQUIRE_UNARY(accepted);
        auto sealed=result->seal(error);REQUIRE_UNARY(sealed);VjValue task{VJ_VALUE_TASK_HANDLE,domain->tasks->arena_id(),0};
        REQUIRE_UNARY(sealed->borrow([&](auto words,auto&){task.payload=words[0];return true;},error));return task;
    }
    std::vector<std::uint64_t> finish(VjValue task,bool rejected=false,bool admission_fault=false){
        const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
        while(std::chrono::steady_clock::now()<end){
            REQUIRE_UNARY(service->drain(error));auto state=domain->tasks->state(task,error);REQUIRE_UNARY(state);
            if(*state!=ComponentTaskStore::State::Pending){
                if(rejected || (admission_fault && *state==ComponentTaskStore::State::Rejected)){REQUIRE_UNARY(*state==ComponentTaskStore::State::Rejected);auto diagnostic=domain->tasks->diagnostic(task,error);REQUIRE_UNARY(diagnostic && !diagnostic->empty());return {};}
                if(*state!=ComponentTaskStore::State::Fulfilled){auto why=domain->tasks->diagnostic(task,error);std::cerr<<"Unexpected terminal Task "<<task.payload<<": "<<(why?*why:error)<<std::endl;}
                REQUIRE_UNARY(*state==ComponentTaskStore::State::Fulfilled);std::vector<std::uint64_t> result;
                REQUIRE_UNARY(domain->tasks->borrow_result(task,[&](auto words,auto&){result.assign(words.begin(),words.end());return true;},error));return result;
            }std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }std::abort();
    }
    std::uint64_t database(){return finish(call(I::DbOpen,{text("sqlite::memory:")}))[0];}
    void collect(std::span<const VjValue> external={}){
        auto frozen=ConstructionRoots::freeze(roots,error);REQUIRE_UNARY(frozen);const auto registered=frozen->root_source();const RootSource source{&registered,&external,enumerate_root_span};
        REQUIRE_UNARY(ComponentCollector::collect(*domain->heap,domain->tasks.get(),&source,error));
    }
};
static void require_integer(Fixture&,const std::vector<std::uint64_t>&,std::uint64_t);
static void sqlite_single_statement_trailing_comments() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    const std::span<const SqliteValue> no_parameters{};
    REQUIRE_UNARY(connection->execute("CREATE TABLE statement_trivia(value INTEGER)", no_parameters, error));
    REQUIRE_UNARY(connection->execute(
        "INSERT INTO statement_trivia VALUES(1); -- accepted line comment\n", no_parameters, error));
    REQUIRE_UNARY(connection->execute(
        "INSERT INTO statement_trivia VALUES(2); /* accepted block comment */", no_parameters, error));
    REQUIRE_UNARY(!connection->execute(
        "INSERT INTO statement_trivia VALUES(3); DELETE FROM statement_trivia", no_parameters, error));
    REQUIRE_UNARY(error.message.find("Only one SQL statement is accepted") != std::string::npos);
    const auto rows = connection->query("SELECT count(*) FROM statement_trivia", no_parameters, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 2);
    std::cout << "SQLite accepts trailing comments while rejecting a second statement before effects\n";
}

static void sqlite_rejects_nonfinite_float_parameters_before_effects() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE values_table(value REAL)", {}, error));

    for (const auto value : {std::numeric_limits<double>::quiet_NaN(),
                             std::numeric_limits<double>::infinity(),
                             -std::numeric_limits<double>::infinity()}) {
        const std::array<SqliteValue, 1> parameters{value};
        REQUIRE_UNARY(!connection->execute("INSERT INTO values_table VALUES(?)", parameters, error));
        REQUIRE_UNARY(error.code == SQLITE_MISMATCH && error.phase == SqliteFailurePhase::Bind);
        REQUIRE_UNARY(!connection->query("SELECT ?", parameters, error));
        REQUIRE_UNARY(error.code == SQLITE_MISMATCH);
    }

    const std::array<SqliteValue, 1> finite{1.25};
    REQUIRE_UNARY(connection->execute("INSERT INTO values_table VALUES(?)", finite, error));
    const auto rows = connection->query("SELECT count(*) FROM values_table", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 1);
}

static void sqlite_execute_reports_no_stale_changes_for_ddl() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE values_table(value INTEGER)", {}, error) == 0);
    REQUIRE_UNARY(connection->execute("INSERT INTO values_table VALUES(7)", {}, error) == 1);
    REQUIRE_UNARY(connection->execute(
        "CREATE INDEX values_table_index ON values_table(value)", {}, error) == 0);
}

static void sqlite_query_rejects_second_statement_before_effects() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE values_table(value INTEGER)", {}, error) == 0);
    REQUIRE_UNARY(connection->execute("INSERT INTO values_table VALUES(7)", {}, error) == 1);
    REQUIRE_UNARY(!connection->query(
        "SELECT value FROM values_table; DELETE FROM values_table", {}, error));
    const auto rows = connection->query("SELECT COUNT(*) FROM values_table", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 1);
}

static void sqlite_query_rejects_invalid_utf8_text() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    const auto rows = connection->query("SELECT CAST(X'80' AS TEXT)", {}, error);
    REQUIRE_UNARY(!rows);
    REQUIRE_UNARY(error.code == SQLITE_MISMATCH);
    REQUIRE_UNARY(error.message == "SQLite TEXT result is not valid UTF-8");
    const auto valid_rows = connection->query("SELECT 'valid'", {}, error);
    REQUIRE_UNARY(valid_rows && valid_rows->size() == 1 && valid_rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::string>(valid_rows->front().front()) == "valid");
}

static void sqlite_rejects_sql_without_a_statement() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE values_table(value INTEGER)", {}, error) == 0);
    REQUIRE_UNARY(connection->execute("INSERT INTO values_table VALUES(7)", {}, error) == 1);
    REQUIRE_UNARY(!connection->execute("", {}, error));
    REQUIRE_UNARY(!connection->execute("; -- comment only\n /* trailing comment */", {}, error));
    const auto rows = connection->query("SELECT COUNT(*) FROM values_table", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 1);
}

static void sqlite_rejects_nul_sql_before_effects() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE values_table(value INTEGER)", {}, error) == 0);
    REQUIRE_UNARY(connection->execute("INSERT INTO values_table VALUES(7)", {}, error) == 1);
    std::string sql("INSERT INTO values_table VALUES(9)");
    sql.push_back('\0');
    REQUIRE_UNARY(!connection->execute(sql, {}, error));
    const auto rows = connection->query("SELECT COUNT(*) FROM values_table", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 1);
}

static void sqlite_enforces_foreign_keys_for_each_connection() {
    SqliteError error;
    auto connection = SqliteConnection::open(":memory:", SqliteStorageConfig{}, error);
    REQUIRE_UNARY(connection && !error.code);
    REQUIRE_UNARY(connection->execute("CREATE TABLE parents(id INTEGER PRIMARY KEY)", {}, error) == 0);
    REQUIRE_UNARY(connection->execute(
        "CREATE TABLE children(parent_id INTEGER REFERENCES parents(id))", {}, error) == 0);
    REQUIRE_UNARY(!connection->execute("INSERT INTO children VALUES(99)", {}, error));
    auto rows = connection->query("SELECT COUNT(*) FROM children", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 0);
    REQUIRE_UNARY(connection->execute("INSERT INTO parents VALUES(99)", {}, error) == 1);
    REQUIRE_UNARY(connection->execute("INSERT INTO children VALUES(99)", {}, error) == 1);
    rows = connection->query("SELECT COUNT(*) FROM children", {}, error);
    REQUIRE_UNARY(rows && rows->size() == 1 && rows->front().size() == 1);
    REQUIRE_UNARY(std::get<std::int64_t>(rows->front().front()) == 1);
}

static void database_worker_wake_coalesces_without_lost_completions(){
    Fixture f;
    auto wake=std::make_shared<CountingCompletionWake>();
    REQUIRE_UNARY(f.service->set_wakeup(wake,f.error));
    const auto db=f.database();
    wake->notifications.store(0,std::memory_order_relaxed);
    constexpr std::size_t request_count=32;
    std::vector<VjValue> tasks;tasks.reserve(request_count);
    for(std::size_t i=0;i<request_count;++i)
        tasks.push_back(f.call(I::DbQuery,{db,f.text("SELECT 1"),f.empty_parameters()}));
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const auto burst_notifications=wake->notifications.load(std::memory_order_relaxed);
    REQUIRE_UNARY(burst_notifications>0 && burst_notifications<request_count);
    for(const auto task:tasks)require_integer(f,f.finish(task),1);

    const auto before_next_completion=wake->notifications.load(std::memory_order_relaxed);
    require_integer(f,f.finish(f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()})),42);
    REQUIRE_UNARY(wake->notifications.load(std::memory_order_relaxed)>before_next_completion);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());
    f.service->close();
    std::cout<<"database worker wakeups coalesce while every completion remains drainable\n";
}
static void request_correlated_database_profile(){
    REQUIRE_UNARY(::setenv("VJ_HTTP_PROFILE","1",1)==0);
    Fixture f;ComponentRequestTierLedger<256> ledger;
    REQUIRE_UNARY(f.service->set_request_tier_ledger(&ledger,f.error));
    constexpr std::uint64_t request_count=16;
    std::vector<VjValue> tasks;tasks.reserve(request_count);
    for(std::uint64_t i=0;i<request_count;++i){
        const ComponentRequestTierLedger<256>::Identity request{77+i,1,1,1};
        REQUIRE_UNARY(ledger.register_transfer_request(request));
        tasks.push_back(f.call(I::DbOpen,{f.text("sqlite::memory:")},request.request));
    }
    // Let several worker completions accumulate before the owner drains them.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    for(const auto task:tasks)REQUIRE_UNARY(f.finish(task).size()==1);
    for(std::uint64_t i=0;i<request_count;++i){
        const auto& entry=ledger.transfer_entry(static_cast<std::size_t>(i));
        REQUIRE_UNARY(entry.identity.request==77+i && entry.database_calls==1);
        REQUIRE_UNARY(entry.database_queue_ns>0 && entry.database_worker_ns>0 &&
            entry.database_queue_publish_ns>0 && entry.database_publish_to_coordinator_drain_ns>0 &&
            entry.database_publish_to_drain_ns==entry.database_publish_to_coordinator_drain_ns+
                entry.database_coordinator_to_owner_drain_ns && entry.database_publish_to_drain_ns>0 &&
            entry.database_owner_accept_ns>0);
    }
    REQUIRE_UNARY(!ledger.transfer_incomplete());
    f.service->close();
}
static void contracts_and_values(){
    Fixture malformed(true);Fixture f;const auto contracts=vj_compiler_host_contracts();
    const auto expected=std::count_if(contracts.begin(),contracts.end(),[](const auto& contract){return contract.module==vj_db_host_module;});
    REQUIRE_UNARY(f.signatures.size()==static_cast<std::size_t>(expected));const auto db=f.database();
    auto exec=[&](I identity,std::uint64_t owner,std::string_view sql){return f.finish(f.call(identity,{owner,f.text(sql),f.empty_parameters()}));};
    REQUIRE_UNARY(exec(I::DbExecute,db,"CREATE TABLE items(value INTEGER UNIQUE)")[0]==0);
    REQUIRE_UNARY(exec(I::DbExecute,db,"INSERT INTO items VALUES(1)")[0]==1);
    auto data=exec(I::DbQuery,db,"SELECT value FROM items");auto rows=VjValue{VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),data[0]};REQUIRE_UNARY(f.domain->heap->array_count(rows,f.error)==1);
    REQUIRE_UNARY(exec(I::DbQueryOrNull,db,"SELECT * FROM absent")==std::vector<std::uint64_t>({0,0}));
    REQUIRE_UNARY(exec(I::DbExecuteOrNull,db,"INSERT INTO absent VALUES(1)")==std::vector<std::uint64_t>({0,0}));
    REQUIRE_UNARY(exec(I::DbQueryOrNull,db,"SELECT value FROM items")[0]==1);
    REQUIRE_UNARY(exec(I::DbExecuteOrNull,db,"INSERT INTO items VALUES(2)")==std::vector<std::uint64_t>({1,1}));
    auto tx=f.finish(f.call(I::DbBegin,{db}))[0];
    REQUIRE_UNARY(exec(I::DbExecuteTransaction,tx,"INSERT INTO items VALUES(3)")[0]==1);
    REQUIRE_UNARY(exec(I::DbQueryTransaction,tx,"SELECT value FROM items").size()==1);
    REQUIRE_UNARY(exec(I::DbQueryTransactionOrNull,tx,"SELECT value FROM items")[0]==1);
    REQUIRE_UNARY(exec(I::DbExecuteTransactionOrNull,tx,"INSERT INTO items VALUES(4)")==std::vector<std::uint64_t>({1,1}));
    REQUIRE_UNARY(f.finish(f.call(I::DbCommit,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];REQUIRE_UNARY(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];REQUIRE_UNARY(exec(I::DbQueryTransactionOrNull,tx,"SELECT * FROM absent")==std::vector<std::uint64_t>({0,0}));REQUIRE_UNARY(exec(I::DbQueryTransaction,tx,"SELECT value FROM items").size()==1);REQUIRE_UNARY(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];REQUIRE_UNARY(exec(I::DbExecuteTransactionOrNull,tx,"INSERT INTO absent VALUES(7)")==std::vector<std::uint64_t>({0,0}));REQUIRE_UNARY(f.finish(f.call(I::DbRollback,{tx})).empty());
    tx=f.finish(f.call(I::DbBegin,{db}))[0];REQUIRE_UNARY(exec(I::DbExecuteTransactionOrNull,tx,"INSERT OR ROLLBACK INTO items VALUES(1)")==std::vector<std::uint64_t>({0,0}));
    tx=f.finish(f.call(I::DbBegin,{db}))[0];REQUIRE_UNARY(f.finish(f.call(I::DbRollback,{tx})).empty());
    f.finish(f.call(I::DbQuery,{db,f.text("SELECT * FROM absent"),f.empty_parameters()}),true);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());
    f.service->close();f.service->close();
}
static void storage_profiles(){
    for(const auto& policy:sqlite_storage_policies){
        Fixture f(false,{policy.profile,37});
        std::filesystem::path directory;
        for(unsigned attempt=0;attempt<64;++attempt){
            auto candidate=vj::test::module_temp_root()/("vj-component-storage-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+"-"+std::to_string(attempt));
            if(std::filesystem::create_directory(candidate)){directory=std::move(candidate);break;}
        }
        REQUIRE_UNARY(!directory.empty());const auto pattern=(directory/"database.sqlite").string();
        const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+pattern)}))[0];
        auto resource=f.domain->heap->resource({VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error);
        auto native=std::dynamic_pointer_cast<DatabaseResource>(resource);REQUIRE_UNARY(native);
        SqliteError error;auto lease=native->acquire(error);REQUIRE_UNARY(lease && lease->busy_timeout_milliseconds()==37);
        const auto& effective=lease->effective_storage();
        REQUIRE_UNARY(!effective.ephemeral && effective.profile==policy.profile);
        if(effective.journal_mode!=policy.journal_mode || effective.synchronous!=2)
            std::cerr<<"storage profile "<<policy.name<<": mode="<<effective.journal_mode
                     <<", synchronous="<<effective.synchronous<<'\n';
        REQUIRE_UNARY(effective.journal_mode==policy.journal_mode && effective.synchronous==2);
        REQUIRE_UNARY(effective.autocheckpoint_pages==policy.autocheckpoint_pages);
        lease.reset();
        // Request SQL cannot change or inspect connection configuration.
        f.finish(f.call(I::DbQuery,{db,f.text("PRAGMA journal_mode"),f.empty_parameters()}),true);
        f.finish(f.call(I::DbQuery,{db,f.text("PRAGMA synchronous=OFF"),f.empty_parameters()}),true);
        REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());native.reset();resource.reset();f.service->close();
        std::filesystem::remove(pattern);std::filesystem::remove(pattern+"-journal");std::filesystem::remove(pattern+"-wal");std::filesystem::remove(pattern+"-shm");REQUIRE_UNARY(std::filesystem::remove(directory));
    }
}
static void require_integer(Fixture& f, const std::vector<std::uint64_t>& result, std::uint64_t expected);
static void writer_cleanup_releases_admission_retry() {
    NativeDatabaseOperations operations;
    using Operation = NativeDatabaseOperations::Operation;
    std::string error;
    const auto finish = [&](std::uint64_t id) {
        const auto end = NativeDatabaseOperations::Clock::now() + std::chrono::seconds(8);
        while (NativeDatabaseOperations::Clock::now() < end) {
            REQUIRE_UNARY(operations.poll(error));
            if (auto result = operations.take(error)) {
                REQUIRE_UNARY(result->id == id && !result->error.code);
                return std::move(*result);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        std::abort();
    };
    NativeDatabaseOperations::Input open;
    open.operation = Operation::Open;
    open.filename = (vj::test::module_temp_root() / "writer-retirement.sqlite").string();
    const auto open_id = operations.submit(std::move(open), error);
    REQUIRE_UNARY(open_id);
    auto database = std::make_shared<DatabaseResource>(finish(*open_id).pool);

    NativeDatabaseOperations::Input begin;
    begin.operation = Operation::Begin;
    begin.database = database;
    const auto first_id = operations.submit(begin, error);
    REQUIRE_UNARY(first_id);
    auto first = finish(*first_id);
    REQUIRE_UNARY(first.transaction && first.transaction->retirement->receipt);
    const auto second_id = operations.submit(begin, error);
    REQUIRE_UNARY(second_id && operations.deadline());

    const auto retirement = *first.transaction->retirement->receipt;
    first.transaction.reset();
    const auto end = NativeDatabaseOperations::Clock::now() + std::chrono::seconds(8);
    while (!retirement.ready() && NativeDatabaseOperations::Clock::now() < end)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    REQUIRE_UNARY(retirement.ready());
    REQUIRE_UNARY(operations.drain(error));
    // Draining cleanup removes the retry deadline before any next admission turn.
    REQUIRE_UNARY(!operations.deadline());
    auto second = finish(*second_id);
    REQUIRE_UNARY(second.transaction);
    NativeDatabaseOperations::Input rollback;
    rollback.operation = Operation::Rollback;
    rollback.database = database;
    rollback.transaction = second.transaction;
    const auto rollback_id = operations.submit(std::move(rollback), error);
    REQUIRE_UNARY(rollback_id);
    finish(*rollback_id);
}

static void asynchronous_read_admission(){
    Fixture f; const auto db=f.database();
    auto execute=[&](std::string_view sql){return f.finish(f.call(I::DbExecute,{db,f.text(sql),f.empty_parameters()}));};
    REQUIRE_UNARY(execute("CREATE TABLE async_items(value INTEGER)")[0]==0);
    REQUIRE_UNARY(execute("INSERT INTO async_items VALUES(7)")[0]==1);
    auto task=f.call(I::DbQuery,{db,f.text("SELECT value FROM async_items"),f.empty_parameters()});
    REQUIRE_UNARY(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.finish(task).size()==1);
    auto writes=f.call(I::DbQuery,{db,f.text("INSERT INTO async_items VALUES(8)"),f.empty_parameters()});
    REQUIRE_UNARY(f.domain->tasks->state(writes,f.error)==ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.finish(writes).size()==1);
    const auto scope=f.domain->tasks->execution_scope(f.error);REQUIRE_UNARY(scope);
    VjValue cancelled{};
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks,scope);
        cancelled=f.call(I::DbQueryOrNull,{db,f.text("SELECT value FROM async_items"),f.empty_parameters()});
    }
    auto independent=f.call(I::DbQuery,{db,f.text("SELECT value FROM async_items"),f.empty_parameters()});
    REQUIRE_UNARY(f.domain->tasks->state(cancelled,f.error)==ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.domain->tasks->cancel_execution(scope,f.error));
    REQUIRE_UNARY(f.finish(independent).size()==1);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(f.service->pending() && std::chrono::steady_clock::now()<end){
        REQUIRE_UNARY(f.service->drain(f.error));std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_UNARY(!f.service->pending());
    REQUIRE_UNARY(f.domain->tasks->state(cancelled,f.error)==ComponentTaskStore::State::Cancelled);
    REQUIRE_UNARY(f.domain->tasks->state(independent,f.error)==ComponentTaskStore::State::Fulfilled);
    REQUIRE_UNARY(f.finish(f.call(I::DbQuery,{db,f.text("SELECT value FROM async_items"),f.empty_parameters()})).size()==1);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());f.service->close();
    std::cout<<"asynchronous query admission, scoped cancellation and independent read recovery passed\n";
}
static std::vector<std::unique_ptr<SqlitePool::Lease>> occupy_sqlite_pool(DatabaseResource& database){
    std::vector<std::unique_ptr<SqlitePool::Lease>> held;
    for(unsigned i=0;i<64;++i){
        SqliteError error;auto lease=database.acquire_accepted(error);
        if(!lease){
            REQUIRE_UNARY(error.code==SQLITE_BUSY && error.retryable_admission);
            break;
        }
        REQUIRE_UNARY(!error.code);
        held.push_back(std::move(lease));
    }
    REQUIRE_UNARY(!held.empty() && held.size()<64);
    return held;
}
static void native_continuation_fairness_bounds_repeated_head_bypass(){
    std::shared_ptr<void> issuer=std::make_shared<int>(1);
    std::shared_ptr<void> resource=std::make_shared<int>(2);
    NativeAdmissionFairness fairness;
    auto first=std::make_shared<NativeAdmissionTurn>(issuer,resource);
    REQUIRE_UNARY(fairness.permits(resource,17,first));
    auto first_bypass=fairness.prepare(resource,17,first);
    first_bypass.commit();

    const auto now=NativeAdmissionTurn::Clock::now();
    REQUIRE_UNARY(first->consume(issuer,resource,now,1));
    REQUIRE_UNARY(first->complete(now,1));
    REQUIRE_UNARY(fairness.permits(resource,17,first));

    auto next=std::make_shared<NativeAdmissionTurn>(issuer,resource);
    REQUIRE_UNARY(!fairness.permits(resource,17,next));
    REQUIRE_UNARY(fairness.permits(resource,18,next));

    first->expire();
    REQUIRE_UNARY(!fairness.permits(resource,17,first));
}
static void saturated_pool_admission_retries_after_release(){
    Fixture f;const auto file=(vj::test::module_temp_root()/
        ("vj-pool-admission-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".sqlite")).string();
    const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+file)}))[0];
    const auto native=std::static_pointer_cast<DatabaseResource>(f.domain->heap->resource(
        {VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error));
    REQUIRE_UNARY(native);
    auto held=occupy_sqlite_pool(*native);
    SqliteError admission_error;
    REQUIRE_UNARY(!native->acquire_accepted(admission_error));
    REQUIRE_UNARY(admission_error.code==SQLITE_BUSY && admission_error.retryable_admission);
    const auto task=f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()});
    REQUIRE_UNARY(f.service->drain(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Pending);
    // The prior contention remains retryable after a slot becomes available.
    held.front().reset();
    REQUIRE_UNARY(admission_error.retryable_admission);
    require_integer(f,f.finish(task),42);
    held.clear();
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());f.service->close();
    REQUIRE_UNARY(std::filesystem::remove(file));std::filesystem::remove(file+"-journal");
    std::cout<<"bounded SQLite pool admission waits for capacity and retries after lease release passed\n";
}
static void saturated_pool_admission_timeout_and_cancellation(){
    SqliteStorageConfig storage;storage.busy_timeout_milliseconds=25;
    Fixture f(false,storage);const auto file=(vj::test::module_temp_root()/
        ("vj-pool-admission-timeout-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".sqlite")).string();
    const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+file)}))[0];
    const auto native=std::static_pointer_cast<DatabaseResource>(f.domain->heap->resource(
        {VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error));
    REQUIRE_UNARY(native);auto held=occupy_sqlite_pool(*native);

    const auto cancelled=f.call(I::DbQuery,{db,f.text("SELECT 1"),f.empty_parameters()});
    REQUIRE_UNARY(f.service->drain(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(cancelled,f.error)==ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.service->cancel(cancelled,f.error));
    const auto cancel_deadline=std::chrono::steady_clock::now()+std::chrono::seconds(2);
    while(f.service->pending() && std::chrono::steady_clock::now()<cancel_deadline){
        REQUIRE_UNARY(f.service->drain(f.error));std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_UNARY(!f.service->pending());
    REQUIRE_UNARY(f.domain->tasks->state(cancelled,f.error)==ComponentTaskStore::State::Cancelled);

    const auto timed_out=f.call(I::DbQuery,{db,f.text("SELECT 2"),f.empty_parameters()});
    REQUIRE_UNARY(f.finish(timed_out,true,true).empty());
    const auto diagnostic=f.domain->tasks->diagnostic(timed_out,f.error);
    REQUIRE_UNARY(diagnostic && *diagnostic=="SQLite pool admission timed out");
    held.clear();
    require_integer(f,f.finish(f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()})),42);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());f.service->close();
    REQUIRE_UNARY(std::filesystem::remove(file));std::filesystem::remove(file+"-journal");
    std::cout<<"bounded SQLite pool admission timeout, task cancellation and recovery passed\n";
}
// SQLite's public extension API supplies an execution barrier, not a runtime
// selector. The finite query exposes whether cancellation stops physical work.
struct ActiveQueryBarrier final {
    static inline ActiveQueryBarrier* installed = nullptr;
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false, released = false;
    std::atomic<unsigned> calls{0};
    static void count(sqlite3_context* context, int, sqlite3_value**) {
        auto& self = *static_cast<ActiveQueryBarrier*>(sqlite3_user_data(context));
        if (self.calls.fetch_add(1) == 0) {
            std::unique_lock lock(self.mutex);
            self.entered = true; self.changed.notify_all();
            REQUIRE_UNARY(self.changed.wait_for(lock, std::chrono::seconds(8), [&] { return self.released; }));
        }
        sqlite3_result_int(context, 1);
    }
    static int extension(sqlite3* db, char**, const sqlite3_api_routines*) {
        return sqlite3_create_function_v2(db, "vjCancellationCount", 1, SQLITE_UTF8,
            installed, count, nullptr, nullptr, nullptr);
    }
    ActiveQueryBarrier() {
        REQUIRE_UNARY(!installed); installed = this;
        REQUIRE_UNARY(sqlite3_auto_extension(reinterpret_cast<void(*)()>(extension)) == SQLITE_OK);
    }
    ~ActiveQueryBarrier() {
        REQUIRE_UNARY(sqlite3_cancel_auto_extension(reinterpret_cast<void(*)()>(extension)) == 1);
        installed = nullptr;
    }
    void await_entry() {
        std::unique_lock lock(mutex);
        REQUIRE_UNARY(changed.wait_for(lock, std::chrono::seconds(8), [&] { return entered; }));
    }
    void release() { std::lock_guard lock(mutex); released = true; changed.notify_all(); }
};
static void require_integer(Fixture& f, const std::vector<std::uint64_t>& result, std::uint64_t expected) {
    REQUIRE_UNARY(result.size() == 1);
    const VjValue rows{VJ_VALUE_HEAP_HANDLE, f.domain->heap->arena_id(), result[0]};
    REQUIRE_UNARY(f.domain->heap->array_count(rows, f.error) == 1);
    const auto row = f.domain->heap->array_element(rows, 0, f.error);
    REQUIRE_UNARY(row && row->size() == 1);
    const VjValue values{VJ_VALUE_HEAP_HANDLE, f.domain->heap->arena_id(), (*row)[0]};
    REQUIRE_UNARY(f.domain->heap->array_count(values, f.error) == 1);
    const auto cell = f.domain->heap->array_element(values, 0, f.error);
    REQUIRE_UNARY(cell && cell->size() == 2 && (*cell)[0] == 2 && (*cell)[1] == expected);
}
static void active_batch_cancellation() {
    ActiveQueryBarrier barrier;
    Fixture f;
    const auto db = f.database();
    const auto parameters = f.empty_parameters();
    REQUIRE_UNARY(f.finish(f.call(I::DbExecute,
        {db, f.text("CREATE TABLE cancelled_batch(value INTEGER)"), parameters}))[0] == 0);

    const auto sql = f.text(
        "WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n WHERE x<1000000) "
        "INSERT INTO cancelled_batch SELECT vjCancellationCount(x) FROM n");
    const std::uint64_t sql_words[]{sql};
    const auto statements = f.domain->heap->make_array(
        f.word(T::StringArray), 1, sql_words, f.error);
    REQUIRE_UNARY(statements);
    const std::uint64_t parameter_words[]{parameters};
    const auto parameter_rows = f.domain->heap->make_array(
        f.word(T::DbRows), 1, parameter_words, f.error);
    REQUIRE_UNARY(parameter_rows);

    const auto scope = f.domain->tasks->execution_scope(f.error);
    REQUIRE_UNARY(scope);
    VjValue batch{};
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        batch = f.call(I::DbExecuteBatchOrNull,
            {db, statements->payload, parameter_rows->payload});
    }
    barrier.await_entry();
    REQUIRE_UNARY(f.domain->tasks->cancel_execution(scope, f.error));
    REQUIRE_UNARY(f.service->drain(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(batch, f.error) == ComponentTaskStore::State::Cancelled);
    barrier.release();

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    bool drained = true;
    while (f.service->pending() && std::chrono::steady_clock::now() < deadline) {
        if (!f.service->drain(f.error)) {
            drained = false;
            break;
        }
        std::this_thread::yield();
    }
    REQUIRE_UNARY(drained && !f.service->pending());
    REQUIRE_UNARY(barrier.calls.load() < 1000000);
    require_integer(f, f.finish(f.call(I::DbQuery,
        {db, f.text("SELECT count(*) FROM cancelled_batch"), parameters})), 0);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose, {db})).empty());
    f.service->close();
    std::cout << "atomic database batch cancellation interrupted SQLite and rolled back all writes\n";
}
static void active_write_cancellation() {
    for (const auto identity : {I::DbExecuteTransaction, I::DbQueryTransaction}) {
        ActiveQueryBarrier barrier;
        Fixture f; const auto db = f.database();
        const auto parameters = f.empty_parameters();
        auto statement = [&](I operation, std::uint64_t owner, std::string_view sql) {
            return f.finish(f.call(operation, {owner, f.text(sql), parameters}));
        };
        REQUIRE_UNARY(statement(I::DbExecute, db, "CREATE TABLE cancelled_writes(value INTEGER)")[0] == 0);
        REQUIRE_UNARY(statement(I::DbExecute, db, "INSERT INTO cancelled_writes VALUES(7)")[0] == 1);
        const auto transaction = f.finish(f.call(I::DbBegin, {db}))[0];
        REQUIRE_UNARY(statement(I::DbExecuteTransaction, transaction, "INSERT INTO cancelled_writes VALUES(9)")[0] == 1);
        const auto scope = f.domain->tasks->execution_scope(f.error); REQUIRE_UNARY(scope);
        VjValue write{}, commit{};
        {
            ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
            const auto sql = identity == I::DbExecuteTransaction ?
                "WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n WHERE x<1000000) INSERT INTO cancelled_writes SELECT vjCancellationCount(x) FROM n" :
                "WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n WHERE x<1000000) INSERT INTO cancelled_writes SELECT vjCancellationCount(x) FROM n RETURNING value";
            write = f.call(identity, {transaction, f.text(sql), parameters});
            commit = f.call(I::DbCommit, {transaction});
        }
        barrier.await_entry();
        const auto independent = f.call(I::DbBegin, {db});
        REQUIRE_UNARY(f.domain->tasks->cancel_execution(scope, f.error));
        REQUIRE_UNARY(f.service->drain(f.error));
        REQUIRE_UNARY(f.domain->tasks->state(write, f.error) == ComponentTaskStore::State::Cancelled);
        REQUIRE_UNARY(f.domain->tasks->state(commit, f.error) == ComponentTaskStore::State::Cancelled);
        REQUIRE_UNARY(f.domain->tasks->state(independent, f.error) == ComponentTaskStore::State::Pending);
        const VjValue task_roots[]{write, commit, independent,
            {VJ_VALUE_HEAP_HANDLE, f.domain->heap->arena_id(), db}};
        f.collect(task_roots);
        barrier.release();
        const auto survivor = f.finish(independent)[0];
        REQUIRE_UNARY(barrier.calls.load() < 1000000);
        REQUIRE_UNARY(f.domain->tasks->state(write, f.error) == ComponentTaskStore::State::Cancelled);
        REQUIRE_UNARY(f.domain->tasks->state(commit, f.error) == ComponentTaskStore::State::Cancelled);
        // Collection above deliberately discarded unrelated construction values.
        const auto next_parameters = f.empty_parameters();
        REQUIRE_UNARY(f.finish(f.call(I::DbExecuteTransaction, {survivor, f.text("INSERT INTO cancelled_writes VALUES(43)"), next_parameters}))[0] == 1);
        f.finish(f.call(I::DbCommit, {survivor}));
        require_integer(f, f.finish(f.call(I::DbQuery, {db, f.text("SELECT count(*) FROM cancelled_writes"), next_parameters})), 2);
        require_integer(f, f.finish(f.call(I::DbQuery, {db, f.text("SELECT sum(value) FROM cancelled_writes"), next_parameters})), 50);
        require_integer(f, f.finish(f.call(I::DbQuery, {db, f.text("SELECT count(*) FROM cancelled_writes WHERE value IN (1,9)"), next_parameters})), 0);
        f.finish(f.call(I::DbClose, {db}));
        REQUIRE_UNARY(!f.service->pending());
        std::cout << "active transaction write cancellation: " << (identity == I::DbExecuteTransaction ? "execute" : "returning")
            << ", native calls=" << barrier.calls.load() << ", committed count=2 sum=50; interrupted/prior uncommitted rows=0 passed\n";
    }
}
static void active_database_shutdown() {
    for (const auto identity : {I::DbQueryTransaction, I::DbExecuteTransaction}) {
        const auto file = (vj::test::module_temp_root() /
            ("vj-active-shutdown-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".sqlite")).string();
        {
            ActiveQueryBarrier barrier;
            Fixture f;
            const auto db = f.finish(f.call(I::DbOpen, {f.text("sqlite:" + file)}))[0];
            auto execute = [&](I operation, std::uint64_t owner, std::string_view sql) {
                return f.finish(f.call(operation, {owner, f.text(sql), f.empty_parameters()}));
            };
            REQUIRE_UNARY(execute(I::DbExecute, db, "CREATE TABLE shutdown_items(value INTEGER)")[0] == 0);
            REQUIRE_UNARY(execute(I::DbExecute, db, "INSERT INTO shutdown_items VALUES(7)")[0] == 1);
            const auto transaction = f.finish(f.call(I::DbBegin, {db}))[0];
            REQUIRE_UNARY(execute(I::DbExecuteTransaction, transaction, "INSERT INTO shutdown_items VALUES(9)")[0] == 1);
            const auto sql = identity == I::DbQueryTransaction ?
                "WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n) SELECT sum(vjCancellationCount(x)) FROM n" :
                "WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n) INSERT INTO shutdown_items SELECT vjCancellationCount(x) FROM n";
            const auto task = f.call(identity, {transaction, f.text(sql), f.empty_parameters()});
            const auto native_database = std::static_pointer_cast<DatabaseResource>(f.domain->heap->resource(
                {VJ_VALUE_HEAP_HANDLE, f.domain->heap->arena_id(), db}, f.word(T::DbDatabase), f.error));
            REQUIRE_UNARY(native_database);
            barrier.await_entry();
            std::mutex mutex;
            std::condition_variable changed;
            bool finished = false;
            std::thread watchdog([&] {
                std::unique_lock lock(mutex);
                REQUIRE_UNARY(changed.wait_for(lock, std::chrono::seconds(8), [&] { return finished; }));
            });
            // The SQL has no natural terminal result. It stays active across
            // any owner preemption between barrier release and ordinary close.
            barrier.release();
            f.service->close();
            {
                std::lock_guard lock(mutex); finished = true;
            }
            changed.notify_all(); watchdog.join();
            const auto native_status = native_database->status();
            REQUIRE_UNARY(native_status.closed && !native_status.leased && !native_status.cleanup_pending &&
                !native_status.writer_reserved && !native_status.writer_execution_pending && !native_status.cleanup_error);
            REQUIRE_UNARY(!f.service->pending());
            REQUIRE_UNARY(f.domain->tasks->state(task, f.error) == ComponentTaskStore::State::Cancelled);
            f.service->close();
            sqlite3* probe = nullptr;
            REQUIRE_UNARY(sqlite3_open_v2(file.c_str(), &probe, SQLITE_OPEN_READWRITE, nullptr) == SQLITE_OK);
            REQUIRE_UNARY(sqlite3_exec(probe, "BEGIN EXCLUSIVE", nullptr, nullptr, nullptr) == SQLITE_OK);
            sqlite3_stmt* rows = nullptr;
            REQUIRE_UNARY(sqlite3_prepare_v2(probe, "SELECT count(*), sum(value), sum(value IN (1,9)) FROM shutdown_items", -1, &rows, nullptr) == SQLITE_OK);
            REQUIRE_UNARY(sqlite3_step(rows) == SQLITE_ROW);
            REQUIRE_UNARY(sqlite3_column_int64(rows, 0) == 1 && sqlite3_column_int64(rows, 1) == 7 && sqlite3_column_int64(rows, 2) == 0);
            REQUIRE_UNARY(sqlite3_step(rows) == SQLITE_DONE);
            REQUIRE_UNARY(sqlite3_finalize(rows) == SQLITE_OK);
            REQUIRE_UNARY(sqlite3_exec(probe, "ROLLBACK", nullptr, nullptr, nullptr) == SQLITE_OK);
            REQUIRE_UNARY(sqlite3_close(probe) == SQLITE_OK);
            Fixture recovered;
            const auto reopened = recovered.finish(recovered.call(I::DbOpen, {recovered.text("sqlite:" + file)}))[0];
            require_integer(recovered, recovered.finish(recovered.call(I::DbQuery,
                {reopened, recovered.text("SELECT sum(value) FROM shutdown_items"), recovered.empty_parameters()})), 7);
            recovered.finish(recovered.call(I::DbClose, {reopened}));
            std::cout << "active database shutdown: " << (identity == I::DbQueryTransaction ? "query" : "write")
                << ", native calls=" << barrier.calls.load() << ", exclusive lock recovered; committed count=1 sum=7; uncommitted rows=0 passed\n";
        }
        REQUIRE_UNARY(std::filesystem::remove(file));
        std::filesystem::remove(file + "-journal");
    }
}
// Public trace/VFS callbacks observe the first native busy sleep without
// replacing SQLite's busy handler, lock operation or retry semantics.
struct BusyWaitBarrier final {
    static inline BusyWaitBarrier* installed=nullptr;
    std::mutex mutex;std::condition_variable changed;
    bool entered=false,released=false;
    const char* target_sql;
    std::atomic<std::uint64_t> delegated_sleep_microseconds{0};
    sqlite3_vfs* original=nullptr;sqlite3_vfs observed{};
    static inline thread_local bool target_statement=false,target_sleep_accounting=false;
    static int trace(unsigned,void*,void* statement,void*) {
        const auto* sql=sqlite3_sql(static_cast<sqlite3_stmt*>(statement));
        target_statement=sql && std::string_view(sql)==installed->target_sql;
        target_sleep_accounting=target_statement;
        return 0;
    }
    static int sleep(sqlite3_vfs*,int microseconds){
        auto& self=*installed;
        if(target_statement){
            target_statement=false;
            std::unique_lock lock(self.mutex);self.entered=true;self.changed.notify_all();
            REQUIRE_UNARY(self.changed.wait_for(lock,std::chrono::seconds(8),[&]{return self.released;}));
        }
        const int slept=self.original->xSleep(self.original,microseconds);
        if(target_sleep_accounting)self.delegated_sleep_microseconds.fetch_add(
            static_cast<unsigned>(std::max(microseconds,slept)),std::memory_order_relaxed);
        return slept;
    }
    static int extension(sqlite3* db,char**,const sqlite3_api_routines*) {
        return sqlite3_trace_v2(db,SQLITE_TRACE_STMT,trace,installed);
    }
    explicit BusyWaitBarrier(const char* sql="INSERT INTO busy_items VALUES(99)"):target_sql(sql){
        REQUIRE_UNARY(!installed);installed=this;
        original=sqlite3_vfs_find(nullptr);REQUIRE_UNARY(original && original->xSleep);
        observed=*original;observed.zName="vjBusySleepWitness";observed.xSleep=sleep;
        REQUIRE_UNARY(sqlite3_vfs_register(&observed,1)==SQLITE_OK);
        REQUIRE_UNARY(sqlite3_auto_extension(reinterpret_cast<void(*)()>(extension))==SQLITE_OK);
    }
    ~BusyWaitBarrier(){
        REQUIRE_UNARY(sqlite3_cancel_auto_extension(reinterpret_cast<void(*)()>(extension))==1);
        REQUIRE_UNARY(sqlite3_vfs_register(original,1)==SQLITE_OK);
        REQUIRE_UNARY(sqlite3_vfs_unregister(&observed)==SQLITE_OK);
        installed=nullptr;
    }
    void await_entry(){
        std::unique_lock lock(mutex);
        REQUIRE_UNARY(changed.wait_for(lock,std::chrono::seconds(8),[&]{return entered;}));
    }
    void release(){std::lock_guard lock(mutex);released=true;changed.notify_all();}
};
static void busy_wait_cancellation_and_shutdown(){
    for(bool transaction_commit:{false,true})for(bool shutdown:{false,true}){
        BusyWaitBarrier barrier(transaction_commit?"COMMIT":"INSERT INTO busy_items VALUES(99)");
        const auto file=(vj::test::module_temp_root()/
            ("vj-busy-cancel-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".sqlite")).string();
        {
            Fixture f(false,{.busy_timeout_milliseconds=30000});
            const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+file)}))[0];
            const auto native_database=std::static_pointer_cast<DatabaseResource>(f.domain->heap->resource(
                {VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error));
            REQUIRE_UNARY(native_database);
            auto execute=[&](std::string_view sql){return f.finish(f.call(I::DbExecute,{db,f.text(sql),f.empty_parameters()}));};
            execute("CREATE TABLE busy_items(value INTEGER)");execute("INSERT INTO busy_items VALUES(7)");
            const auto transaction=transaction_commit?f.finish(f.call(I::DbBegin,{db}))[0]:0;
            if(transaction_commit)f.finish(f.call(I::DbExecuteTransaction,
                {transaction,f.text("INSERT INTO busy_items VALUES(99)"),f.empty_parameters()}));
            sqlite3* lock=nullptr;REQUIRE_UNARY(sqlite3_open_v2(file.c_str(),&lock,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK);
            REQUIRE_UNARY(sqlite3_exec(lock,transaction_commit?"BEGIN;SELECT value FROM busy_items":"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==SQLITE_OK);
            const auto scope=f.domain->tasks->execution_scope(f.error);REQUIRE_UNARY(scope);
            VjValue task{};
            {ComponentTaskStore::ScopeLease active(*f.domain->tasks,scope);
                task=transaction_commit?f.call(I::DbCommit,{transaction}):
                    f.call(I::DbExecute,{db,f.text("INSERT INTO busy_items VALUES(99)"),f.empty_parameters()});}
            barrier.await_entry();
            std::mutex mutex;std::condition_variable changed;bool retired=false;
            std::thread watchdog([&]{std::unique_lock guard(mutex);
                REQUIRE_UNARY(changed.wait_for(guard,std::chrono::seconds(8),[&]{return retired;}));});
            if(!shutdown){
                REQUIRE_UNARY(f.domain->tasks->cancel_execution(scope,f.error));
                REQUIRE_UNARY(f.service->drain(f.error));
            }
            barrier.release();
            if(shutdown)f.service->close();
            else {
                const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
                while(f.service->pending() && std::chrono::steady_clock::now()<end){
                    REQUIRE_UNARY(f.service->drain(f.error));std::this_thread::yield();
                }
            }
            REQUIRE_UNARY(!f.service->pending());
            REQUIRE_UNARY(barrier.delegated_sleep_microseconds.load()>0 &&
                barrier.delegated_sleep_microseconds.load()<30000000);
            {std::lock_guard guard(mutex);retired=true;}changed.notify_all();watchdog.join();
            REQUIRE_UNARY(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Cancelled);
            const auto status=native_database->status();
            REQUIRE_UNARY(!status.leased && !status.cleanup_pending && !status.writer_reserved &&
                !status.writer_execution_pending && !status.cleanup_error && status.closed==shutdown);
            // External contention is still held when physical work retires.
            REQUIRE_UNARY(sqlite3_exec(lock,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
            REQUIRE_UNARY(sqlite3_close(lock)==SQLITE_OK);
            if(!shutdown){
                execute("INSERT INTO busy_items VALUES(43)");
                require_integer(f,f.finish(f.call(I::DbQuery,{db,f.text("SELECT sum(value) FROM busy_items"),f.empty_parameters()})),50);
                f.finish(f.call(I::DbClose,{db}));
            }
            f.service->close();f.service->close();
        }
        {
            Fixture recovered;const auto db=recovered.finish(recovered.call(I::DbOpen,{recovered.text("sqlite:"+file)}))[0];
            require_integer(recovered,recovered.finish(recovered.call(I::DbQuery,
                {db,recovered.text("SELECT sum(value) FROM busy_items"),recovered.empty_parameters()})),shutdown?7:50);
            require_integer(recovered,recovered.finish(recovered.call(I::DbQuery,
                {db,recovered.text("SELECT count(*) FROM busy_items WHERE value=99"),recovered.empty_parameters()})),0);
            recovered.finish(recovered.call(I::DbClose,{db}));
        }
        REQUIRE_UNARY(std::filesystem::remove(file));std::filesystem::remove(file+"-journal");
        std::cout<<"SQLite busy wait: "<<(transaction_commit?"commit ":"insert ")<<(shutdown?"shutdown":"scope cancellation")
            <<", 30000ms policy, physical retirement before external lock release and recovery passed"<<std::endl;
    }
}
static void uncancelled_busy_budget_expires_and_recovers(){
    BusyWaitBarrier barrier;barrier.release();
    const auto file=(vj::test::module_temp_root()/
        ("vj-busy-budget-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".sqlite")).string();
    {
        Fixture f(false,{.busy_timeout_milliseconds=37});
        const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+file)}))[0];
        auto execute=[&](std::string_view sql){return f.finish(f.call(I::DbExecute,{db,f.text(sql),f.empty_parameters()}));};
        execute("CREATE TABLE busy_items(value INTEGER)");execute("INSERT INTO busy_items VALUES(7)");
        sqlite3* lock=nullptr;REQUIRE_UNARY(sqlite3_open_v2(file.c_str(),&lock,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK);
        REQUIRE_UNARY(sqlite3_exec(lock,"BEGIN IMMEDIATE",nullptr,nullptr,nullptr)==SQLITE_OK);
        const auto started=std::chrono::steady_clock::now();
        const auto task=f.call(I::DbExecute,{db,f.text("INSERT INTO busy_items VALUES(99)"),f.empty_parameters()});
        f.finish(task,true);
        REQUIRE_UNARY(std::chrono::steady_clock::now()-started>=std::chrono::milliseconds(37));
        barrier.await_entry();
        REQUIRE_UNARY(barrier.delegated_sleep_microseconds.load()>=37000);
        const auto diagnostic=f.domain->tasks->diagnostic(task,f.error);
        REQUIRE_UNARY(diagnostic && diagnostic->find("locked")!=std::string::npos);
        REQUIRE_UNARY(sqlite3_exec(lock,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
        REQUIRE_UNARY(sqlite3_close(lock)==SQLITE_OK);
        execute("INSERT INTO busy_items VALUES(43)");
        require_integer(f,f.finish(f.call(I::DbQuery,{db,f.text("SELECT sum(value) FROM busy_items"),f.empty_parameters()})),50);
        f.finish(f.call(I::DbClose,{db}));REQUIRE_UNARY(!f.service->pending());
    }
    REQUIRE_UNARY(std::filesystem::remove(file));std::filesystem::remove(file+"-journal");
    std::cout<<"SQLite busy wait: uncancelled37ms budget expiry, locked diagnostic and recovery sum50 passed"<<std::endl;
}
static void active_query_cancellation() {
    ActiveQueryBarrier barrier;
    Fixture f; const auto db = f.database();
    const auto scope = f.domain->tasks->execution_scope(f.error); REQUIRE_UNARY(scope);
    VjValue task{};
    {
        ComponentTaskStore::ScopeLease active(*f.domain->tasks, scope);
        task = f.call(I::DbQuery, {db, f.text("WITH RECURSIVE n(x) AS (VALUES(1) UNION ALL SELECT x+1 FROM n WHERE x<1000000) SELECT sum(vjCancellationCount(x)) FROM n"), f.empty_parameters()});
    }
    barrier.await_entry();
    REQUIRE_UNARY(f.domain->tasks->cancel_execution(scope, f.error));
    REQUIRE_UNARY(f.service->drain(f.error));
    REQUIRE_UNARY(f.domain->tasks->state(task, f.error) == ComponentTaskStore::State::Cancelled);
    barrier.release();
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(8);
    while (f.service->pending() && std::chrono::steady_clock::now() < end) {
        REQUIRE_UNARY(f.service->drain(f.error));
        std::this_thread::yield();
    }
    REQUIRE_UNARY(!f.service->pending());
    std::cout << "active query calls after cancellation: " << barrier.calls.load() << std::endl;
    REQUIRE_UNARY(barrier.calls.load() < 1000000);
    REQUIRE_UNARY(f.domain->tasks->state(task, f.error) == ComponentTaskStore::State::Cancelled);
    const auto recovered = f.finish(f.call(I::DbQuery, {db, f.text("SELECT 42"), f.empty_parameters()}));
    require_integer(f, recovered, 42);
    f.finish(f.call(I::DbClose, {db}));
    std::cout << "active SQLite query cancellation and connection recovery passed\n";
}
static void cancellation_and_roots(){
    Fixture f;auto task=f.call(I::DbOpen,{f.text("sqlite::memory:")});
    f.collect();REQUIRE_UNARY(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Pending);
    REQUIRE_UNARY(f.service->cancel(task,f.error));REQUIRE_UNARY(f.domain->tasks->state(task,f.error)==ComponentTaskStore::State::Cancelled);
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(f.service->pending() && std::chrono::steady_clock::now()<end){REQUIRE_UNARY(f.service->drain(f.error));std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    REQUIRE_UNARY(!f.service->pending());f.collect();REQUIRE_UNARY(!f.domain->tasks->state(task,f.error));
    task=f.call(I::DbOpen,{f.text("sqlite::memory:")});auto db=f.finish(task)[0];const VjValue root[]{task};f.collect(root);
    auto query=f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()});f.collect(root);auto rows=f.finish(query)[0];
    const VjValue results[]{task,query};f.collect(results);REQUIRE_UNARY(f.domain->heap->array_count({VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),rows},f.error)==1);
    bool denied=false;std::thread thread([&]{std::string error;denied=!f.service->drain(error);});thread.join();REQUIRE_UNARY(denied);
}
static void execution_scope_database_isolation(){
    Fixture f;auto& tasks=*f.domain->tasks;
    const auto scope=tasks.execution_scope(f.error);REQUIRE_UNARY(scope);
    VjValue owned{};
    {
        ComponentTaskStore::ScopeLease active(tasks,scope);
        owned=f.call(I::DbOpen,{f.text("sqlite::memory:")});
    }
    auto independent=f.call(I::DbOpen,{f.text("sqlite::memory:")});
    REQUIRE_UNARY(tasks.cancel_execution(scope,f.error));
    const auto db=f.finish(independent)[0];
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(8);
    while(f.service->pending() && std::chrono::steady_clock::now()<end){
        REQUIRE_UNARY(f.service->drain(f.error));std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_UNARY(!f.service->pending());
    REQUIRE_UNARY(tasks.state(owned,f.error)==ComponentTaskStore::State::Cancelled);
    REQUIRE_UNARY(tasks.state(independent,f.error)==ComponentTaskStore::State::Fulfilled);
    REQUIRE_UNARY(f.finish(f.call(I::DbQuery,{db,f.text("SELECT 42"),f.empty_parameters()})).size()==1);
    REQUIRE_UNARY(f.finish(f.call(I::DbClose,{db})).empty());f.service->close();
    std::cout<<"execution scopes: database cancellation, independent operation and recovery passed\n";
}
static void duplicate_database_close_is_rejected(){
    Fixture f;const auto db=f.database();auto first=f.call(I::DbClose,{db});
    const auto* binding=f.service->binding(I::DbClose);REQUIRE_UNARY(binding);
    auto second=ValueConstruction::create(f.shapes,f.roots,binding->task,f.error);REQUIRE_UNARY(second);
    const std::uint64_t words[]{db};const std::span<const std::uint64_t> arguments[]{words};
    REQUIRE_UNARY(!f.service->submit(I::DbClose,arguments,*second,f.error));
    REQUIRE_UNARY(f.error=="SQLite database capability is stale or invalid");
    REQUIRE_UNARY(!second->seal(f.error));
    REQUIRE_UNARY(f.finish(first).empty());
    f.service->close();
}
static void synchronous_query_is_rejected_after_close_admission(){
    Fixture f;const auto file=(vj::test::module_temp_root()/
        ("vj-sync-query-close-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".sqlite")).string();
    const auto db=f.finish(f.call(I::DbOpen,{f.text("sqlite:"+file)}))[0];
    const auto resource=f.domain->heap->resource(
        {VJ_VALUE_HEAP_HANDLE,f.domain->heap->arena_id(),db},f.word(T::DbDatabase),f.error);
    const auto native=std::dynamic_pointer_cast<DatabaseResource>(resource);REQUIRE_UNARY(native);
    SqliteError lease_error;auto held=native->acquire(lease_error);REQUIRE_UNARY(held && !lease_error.code);
    const auto close=f.call(I::DbClose,{db});
    const auto* binding=f.service->binding(I::DbQuerySync);REQUIRE_UNARY(binding);
    const std::uint64_t database_word[]{db};
    const std::uint64_t sql_word[]{f.text("SELECT 1")};
    const std::uint64_t parameters_word[]{f.empty_parameters()};
    const std::span<const std::uint64_t> arguments[]{database_word,sql_word,parameters_word};
    auto output=ValueConstruction::create(f.shapes,f.roots,binding->task,f.error);REQUIRE_UNARY(output);
    REQUIRE_UNARY(!f.service->query_sync(I::DbQuerySync,arguments,*output,f.error));
    REQUIRE_UNARY(f.error=="SQLite database capability is stale or invalid");
    held.reset();
    REQUIRE_UNARY(f.finish(close).empty());
    f.service->close();
    REQUIRE_UNARY(std::filesystem::remove(file));
}
static void rejected_output(){
    Fixture f;const auto db=f.database();f.finish(f.call(I::DbClose,{db}));
    auto output=ValueConstruction::create(f.shapes,f.roots,f.service->binding(I::DbQuery)->task,f.error);REQUIRE_UNARY(output);
    const std::uint64_t a[]{db},b[]{f.text("SELECT 1")},c[]{f.empty_parameters()};const std::span<const std::uint64_t> args[]{a,b,c};
    REQUIRE_UNARY(!f.service->submit(I::DbQuery,args,*output,f.error));REQUIRE_UNARY(!output->seal(f.error));
    auto child=ValueConstruction::create(f.shapes,f.roots,f.service->binding(I::DbQuery)->task,f.error);REQUIRE_UNARY(child);
    auto replacement=f.call(I::DbQuery,{f.database(),b[0],c[0]});const std::uint64_t words[]{replacement.payload};
    REQUIRE_UNARY(child->write({},words,f.error) && output->adopt({},*child,f.error));REQUIRE_UNARY(output->seal(f.error));f.finish(replacement);
}
static void allocation_failure(){
    for(long budget=0;budget<28;++budget){
        Fixture f;auto db=f.database();const auto identity=budget%2?I::DbQueryOrNull:I::DbQuery;const auto* binding=f.service->binding(identity);
        auto output=ValueConstruction::create(f.shapes,f.roots,binding->task,f.error);REQUIRE_UNARY(output);
        const std::uint64_t a[]{db},b[]{f.text("SELECT 1")},c[]{f.empty_parameters()};const std::span<const std::uint64_t> args[]{a,b,c};
        bool accepted=false;fail_after=budget;
        try{accepted=f.service->submit(identity,args,*output,f.error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(!accepted){REQUIRE_UNARY(!output->seal(f.error));REQUIRE_UNARY(f.service->submit(identity,args,*output,f.error));accepted=true;}
        if(accepted){auto sealed=output->seal(f.error);REQUIRE_UNARY(sealed);VjValue task{VJ_VALUE_TASK_HANDLE,f.domain->tasks->arena_id(),0};REQUIRE_UNARY(sealed->borrow([&](auto words,auto&){task.payload=words[0];return true;},f.error));auto result=f.finish(task,false,true);if(identity==I::DbQueryOrNull && !result.empty())REQUIRE_UNARY(result[0]==1);}
        auto retry=f.call(I::DbQuery,{db,f.text("SELECT 2"),f.empty_parameters()});REQUIRE_UNARY(f.finish(retry).size()==1);
    }
}

TEST_CASE("host_linker_identity") {
    vj::engine::cpp::test::require_host_linker_identity();
}

TEST_CASE("sqlite_single_statement_trailing_comments") {
    sqlite_single_statement_trailing_comments();
}

TEST_CASE("sqlite_rejects_nonfinite_float_parameters_before_effects") {
    sqlite_rejects_nonfinite_float_parameters_before_effects();
}

TEST_CASE("sqlite_execute_reports_no_stale_changes_for_ddl") {
    sqlite_execute_reports_no_stale_changes_for_ddl();
}

TEST_CASE("sqlite_query_rejects_second_statement_before_effects") {
    sqlite_query_rejects_second_statement_before_effects();
}

TEST_CASE("sqlite_query_rejects_invalid_utf8_text") {
    sqlite_query_rejects_invalid_utf8_text();
}

TEST_CASE("sqlite_rejects_sql_without_a_statement") {
    sqlite_rejects_sql_without_a_statement();
}

TEST_CASE("sqlite_rejects_nul_sql_before_effects") {
    sqlite_rejects_nul_sql_before_effects();
}

TEST_CASE("sqlite_enforces_foreign_keys_for_each_connection") {
    sqlite_enforces_foreign_keys_for_each_connection();
}

TEST_CASE("request_correlated_database_profile") {
    request_correlated_database_profile();
}

TEST_CASE("database_worker_wake_coalesces_without_lost_completions") {
    database_worker_wake_coalesces_without_lost_completions();
}

TEST_CASE("busy_wait_cancellation_and_shutdown") {
    busy_wait_cancellation_and_shutdown();
}

TEST_CASE("uncancelled_busy_budget_expires_and_recovers") {
    uncancelled_busy_budget_expires_and_recovers();
}

TEST_CASE("execution_scope_database_isolation") {
    execution_scope_database_isolation();
}

TEST_CASE("duplicate_database_close_is_rejected") {
    duplicate_database_close_is_rejected();
}

TEST_CASE("synchronous_query_is_rejected_after_close_admission") {
    synchronous_query_is_rejected_after_close_admission();
}

TEST_CASE("contracts_and_values") {
    contracts_and_values();
}

TEST_CASE("storage_profiles") {
    storage_profiles();
}

TEST_CASE("asynchronous_read_admission") {
    asynchronous_read_admission();
}

TEST_CASE("writer_cleanup_releases_admission_retry") {
    writer_cleanup_releases_admission_retry();
}

TEST_CASE("native_continuation_fairness_bounds_repeated_head_bypass") {
    native_continuation_fairness_bounds_repeated_head_bypass();
}

TEST_CASE("saturated_pool_admission_retries_after_release") {
    saturated_pool_admission_retries_after_release();
}

TEST_CASE("saturated_pool_admission_timeout_and_cancellation") {
    saturated_pool_admission_timeout_and_cancellation();
}

TEST_CASE("active_query_cancellation") {
    active_query_cancellation();
}

TEST_CASE("active_write_cancellation") {
    active_write_cancellation();
}

TEST_CASE("active_batch_cancellation") {
    active_batch_cancellation();
}

TEST_CASE("active_database_shutdown") {
    active_database_shutdown();
}

TEST_CASE("cancellation_and_roots") {
    cancellation_and_roots();
}

TEST_CASE("rejected_output") {
    rejected_output();
}

TEST_CASE("allocation_failure") {
    allocation_failure();
}

int main(int argc, char** argv) {
    return vj::test::run_doctest_modules(argc, argv, "database service");
}
