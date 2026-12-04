#include "vj/native_database_operations.hpp"
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <new>
#include <filesystem>
#include <unistd.h>
#include <sqlite3.h>
static thread_local long fail_after=-1;
void* operator new(std::size_t n){if(fail_after==0){fail_after=-1;throw std::bad_alloc();}if(fail_after>0)--fail_after;if(auto* p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](std::size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}
void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,std::size_t) noexcept{std::free(p);}
void operator delete[](void* p,std::size_t) noexcept{std::free(p);}
using namespace vj::engine::cpp;
using Owner=NativeDatabaseOperations;
using Op=Owner::Operation;
static Owner::Outcome wait(Owner& owner,std::uint64_t id){
    std::string error;const auto end=Owner::Clock::now()+std::chrono::seconds(8);
    while(Owner::Clock::now()<end){
        assert(owner.poll(error));if(auto result=owner.take(error)){assert(result->id==id);return std::move(*result);}
        assert(error.empty());std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }std::cerr<<"native database outcome timeout "<<id<<'\n';std::abort();
}
static void idle(Owner& owner){
    std::string error;const auto end=Owner::Clock::now()+std::chrono::seconds(8);
    while(owner.pending() && Owner::Clock::now()<end){assert(owner.poll(error));std::this_thread::sleep_for(std::chrono::milliseconds(1));}
    assert(!owner.pending());
}
static std::uint64_t submit(Owner& owner,Owner::Input input){std::string error;auto id=owner.submit(std::move(input),error);if(!id)std::cerr<<error<<'\n';assert(id);return *id;}
static std::shared_ptr<DatabaseResource> open(Owner& owner){auto result=wait(owner,submit(owner,{.operation=Op::Open,.filename=":memory:"}));assert(!result.error.code && result.pool);return std::make_shared<DatabaseResource>(std::move(result.pool));}
static Owner::Outcome statement(Owner& owner,std::shared_ptr<DatabaseResource> db,Op op,std::string sql,std::vector<SqliteValue> params={}){
    return wait(owner,submit(owner,{.operation=op,.sql=std::move(sql),.parameters=std::move(params),.database=std::move(db)}));
}
static Owner::Outcome transaction(Owner& owner,std::shared_ptr<DatabaseTransactionState> state,Op op,std::string sql={}){
    return wait(owner,submit(owner,{.operation=op,.sql=std::move(sql),.transaction=std::move(state)}));
}
struct Wake final:NativeCompletionWake{std::atomic<unsigned> count=0;void notify() noexcept override{++count;}};
static void lifecycle(){
    Owner owner;std::string error;assert(!owner.started());
    assert(!owner.submit({.operation=Op::Open},error) && !owner.started());
    auto wake=std::make_shared<Wake>();assert(owner.set_wakeup(wake,error));auto db=open(owner);assert(owner.started());
    assert(statement(owner,db,Op::Execute,"CREATE TABLE items(value INTEGER)").affected==0);
    assert(statement(owner,db,Op::Execute,"INSERT INTO items VALUES(?)",{std::int64_t(1)}).affected==1);
    auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));assert(!begun.error.code && begun.transaction);
    auto state=std::move(begun.transaction);assert(!owner.pending());
    assert(!transaction(owner,state,Op::Execute,"INSERT INTO items VALUES(2)").error.code);
    assert(!transaction(owner,state,Op::Query,"SELECT * FROM items").error.code);
    assert(!transaction(owner,state,Op::Commit).error.code);assert(state->status==DatabaseTransactionState::Status::Done);state.reset();idle(owner);
    begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));state=std::move(begun.transaction);
    assert(!transaction(owner,state,Op::Execute,"INSERT INTO items VALUES(3)").error.code);
    assert(!transaction(owner,state,Op::Rollback).error.code);state.reset();idle(owner);
    begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));state=std::move(begun.transaction);
    assert(!transaction(owner,state,Op::Execute,"INSERT INTO items VALUES(4)").error.code);
    const auto receipt=state->lease->retirement_receipt();state.reset();idle(owner);assert(receipt.ready());
    auto rows=statement(owner,db,Op::Query,"SELECT count(*) FROM items");assert(rows.rows && std::get<std::int64_t>((*rows.rows)[0][0])==2);
    auto bad=statement(owner,db,Op::Query,"SELECT * FROM absent");assert(bad.error.code && bad.failure==Owner::Failure::Worker);idle(owner);
    begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));state=std::move(begun.transaction);
    bad=transaction(owner,state,Op::Query,"SELECT * FROM absent");assert(bad.error.code && state->status==DatabaseTransactionState::Status::Active);assert(!transaction(owner,state,Op::Query,"SELECT 1").error.code);assert(!transaction(owner,state,Op::Rollback).error.code);state.reset();idle(owner);
    auto closed=wait(owner,submit(owner,{.close=true,.database=db}));assert(!closed.error.code && db->status().closed);
    assert(!owner.submit({.operation=Op::Query,.sql="SELECT 1",.database=db},error));assert(wake->count>0);
    owner.shutdown();owner.shutdown();assert(!owner.pending());
}
static void classified_write_and_serialization(){
    Owner owner(2,8);auto db=open(owner);assert(!statement(owner,db,Op::Execute,"CREATE TABLE items(value INTEGER)").error.code);
    auto sql=std::make_shared<const std::string>("INSERT INTO items VALUES(1) RETURNING value");
    auto retained=std::weak_ptr<const std::string>(sql);
    const auto id=submit(owner,{.operation=Op::Query,
        .sql={std::shared_ptr<const char>(sql,sql->data()),sql->size()},.database=db});
    sql.reset();
    assert(!retained.expired());
    auto returning=wait(owner,id);assert(returning.rows && std::get<std::int64_t>((*returning.rows)[0][0])==1);idle(owner);
    assert(retained.expired());
    auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));auto state=std::move(begun.transaction);
    const auto a=submit(owner,{.operation=Op::Execute,.sql="INSERT INTO items VALUES(2)",.transaction=state});
    const auto b=submit(owner,{.operation=Op::Query,.sql="SELECT count(*) FROM items",.transaction=state});
    const auto c=submit(owner,{.operation=Op::Commit,.transaction=state});
    unsigned seen=0;std::string error;const auto end=Owner::Clock::now()+std::chrono::seconds(8);
    while(seen<3 && Owner::Clock::now()<end){assert(owner.poll(error));while(auto result=owner.take(error)){
        assert(!result->error.code);assert(result->id==a || result->id==b || result->id==c);
        if(result->id==b)assert(result->rows && std::get<std::int64_t>((*result->rows)[0][0])==2);++seen;
    }std::this_thread::sleep_for(std::chrono::milliseconds(1));}assert(seen==3);state.reset();idle(owner);
}
static void cancellation_and_shutdown(){
    {
        Owner owner(1,1);
        auto db=open(owner);
        const auto first=submit(owner,{.operation=Op::Query,.sql="SELECT 1",.database=db});
        assert(!wait(owner,first).error.code);
        const auto second=submit(owner,{.operation=Op::Query,.sql="SELECT 2",.database=db});
        assert(second>first);
        std::string error;
        assert(!owner.cancel(first,error));
        assert(!wait(owner,second).error.code);
    }
    for(bool shared : {false, true}){
        auto pool=shared ? std::make_shared<SqliteWorkerQueue::ExecutionPool>(2,8) : nullptr;
        Owner owner(2,8,128*1024*1024,{},2,std::move(pool));
        auto db=open(owner);
        submit(owner,{.operation=Op::Query,.sql="SELECT 1",.database=db});
        submit(owner,{.operation=Op::Open,.filename=":memory:"});
        owner.shutdown();
        assert(db->status().closed && !owner.pending());
    }
    {
        Owner owner;auto id=submit(owner,{.operation=Op::Open,.filename=":memory:"});std::string error;assert(owner.cancel(id,error));
        auto result=wait(owner,id);assert(result.cancelled && !result.pool && result.error.code);idle(owner);
    }
    {
        Owner owner;auto db=open(owner);assert(!statement(owner,db,Op::Execute,"CREATE TABLE items(value INTEGER)").error.code);
        auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));auto state=std::move(begun.transaction);
        auto id=submit(owner,{.operation=Op::Execute,.sql="INSERT INTO items VALUES(7)",.transaction=state});std::string error;assert(owner.cancel(id,error));
        auto result=wait(owner,id);assert(result.cancelled && state->status==DatabaseTransactionState::Status::Done);state.reset();idle(owner);
        auto rows=statement(owner,db,Op::Query,"SELECT count(*) FROM items");assert(rows.rows && std::get<std::int64_t>((*rows.rows)[0][0])==0);
        begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));state=std::move(begun.transaction);
        assert(!transaction(owner,state,Op::Execute,"INSERT INTO items VALUES(9)").error.code);
        auto closed=wait(owner,submit(owner,{.close=true,.database=db}));assert(!closed.error.code && state->status==DatabaseTransactionState::Status::Done);state.reset();
    }
    {
        Owner owner;auto db=open(owner);auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));auto state=std::move(begun.transaction);
        submit(owner,{.operation=Op::Query,.sql="SELECT 1",.transaction=state});owner.shutdown();assert(state->status==DatabaseTransactionState::Status::Done && db->status().closed);state.reset();
    }
}
static void parked_read_and_transaction_lock_failure(){
    const auto file=(std::filesystem::temp_directory_path()/("vj-native-db-"+std::to_string(getpid())+"-"+std::to_string(Owner::Clock::now().time_since_epoch().count())+".sqlite")).string();
    {
        Owner owner;auto opened=wait(owner,submit(owner,{.operation=Op::Open,.filename=file}));assert(opened.pool && !opened.error.code);
        auto db=std::make_shared<DatabaseResource>(std::move(opened.pool));
        assert(!statement(owner,db,Op::Execute,"CREATE TABLE items(value INTEGER)").error.code);
        assert(!statement(owner,db,Op::Query,"SELECT * FROM items").error.code);
        sqlite3* blocker=nullptr;assert(sqlite3_open_v2(file.c_str(),&blocker,SQLITE_OPEN_READWRITE,nullptr)==SQLITE_OK);
        assert(sqlite3_exec(blocker,"BEGIN EXCLUSIVE",nullptr,nullptr,nullptr)==SQLITE_OK);
        auto id=submit(owner,{.operation=Op::Query,.sql="SELECT * FROM items",.database=db});
        std::string error;const auto end=Owner::Clock::now()+std::chrono::seconds(4);
        while(!owner.parked(id) && Owner::Clock::now()<end){assert(owner.drain(error));std::this_thread::sleep_for(std::chrono::milliseconds(1));}
        assert(owner.parked(id));assert(owner.deadline());assert(owner.cancel(id,error));
        assert(owner.advance(error));assert(!owner.deadline());
        assert(sqlite3_exec(blocker,"ROLLBACK",nullptr,nullptr,nullptr)==SQLITE_OK);
        auto result=wait(owner,id);assert(result.cancelled && result.failure==Owner::Failure::Cancelled);idle(owner);
        auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));auto state=std::move(begun.transaction);
        // BEGIN IMMEDIATE has reserved the writer; a second connection
        // cannot acquire an exclusive transaction before the owner settles.
        assert(sqlite3_exec(blocker,"BEGIN EXCLUSIVE",nullptr,nullptr,nullptr)==SQLITE_BUSY);
        auto queried=transaction(owner,state,Op::Query,"SELECT * FROM items");
        assert(!queried.error.code && state->status==DatabaseTransactionState::Status::Active);
        assert(sqlite3_close(blocker)==SQLITE_OK);
        assert(!transaction(owner,state,Op::Rollback).error.code);state.reset();idle(owner);assert(!wait(owner,submit(owner,{.close=true,.database=db})).error.code);
    }
    std::filesystem::remove(file);std::filesystem::remove(file+"-journal");
}
static void sustained_transactions(){
    Owner owner;auto db=open(owner);
    for(unsigned round=0;round<64;++round){
        auto begun=wait(owner,submit(owner,{.operation=Op::Begin,.database=db}));auto state=std::move(begun.transaction);
        assert(!transaction(owner,state,Op::Rollback).error.code);state.reset();idle(owner);
        assert(owner.transaction_entries()<=1); // Bounded lazy catalogue between owner turns.
        std::string error;assert(owner.drain(error));assert(owner.transaction_entries()==0);
    }
}
static void admission_and_failure(){
    std::string error;Owner bounded(1,1,64);assert(!bounded.submit({.operation=Op::Open,.filename=std::string(65,'x')},error) && !bounded.started());
    auto db=open(bounded);const auto first=submit(bounded,{.operation=Op::Query,.sql="SELECT 1",.database=db});
    assert(!bounded.submit({.operation=Op::Query,.sql="SELECT 2",.database=db},error));assert(!wait(bounded,first).error.code);
    assert(!bounded.submit({.operation=Op::Begin,.sql="invalid",.database=db},error));
    bool denied=false;std::thread thread([&]{std::string detail;denied=!bounded.drain(detail) && !bounded.set_wakeup({},detail);});thread.join();assert(denied);
    for(long budget=0;budget<16;++budget){
        Owner owner;auto db=open(owner);std::optional<std::uint64_t> id;fail_after=budget;
        try{id=owner.submit({.operation=Op::Query,.sql="SELECT 1",.database=db},error);}catch(const std::bad_alloc&){}fail_after=-1;
        if(id){auto result=wait(owner,*id);assert(!result.error.code || result.error.code==7);}
        idle(owner);assert(!statement(owner,db,Op::Query,"SELECT 2").error.code);
    }
}
static void completion_batch_delivery_keeps_submission_order() {
    Owner owner(1, 64);
    auto database = open(owner);
    auto begin = wait(owner, submit(owner, {.operation=Op::Begin, .database=database}));
    assert(begin.transaction);
    std::vector<std::uint64_t> ids;
    for (unsigned i = 0; i < 64; ++i) {
        ids.push_back(submit(owner, {.operation=Op::Query, .sql="SELECT 1", .database=database}));
    }
    // The only connection remains reserved. Cancelling in reverse order
    // makes all waiting reads complete before any outcome is consumed.
    std::string error;
    for (auto it = ids.rbegin(); it != ids.rend(); ++it) assert(owner.cancel(*it, error));
    for (const auto id : ids) {
        const auto outcome = owner.take(error);
        assert(outcome && outcome->id == id && outcome->cancelled);
    }
    assert(!owner.take(error));
    assert(!transaction(owner, begin.transaction, Op::Rollback).error.code);
    idle(owner);
}
int main(){completion_batch_delivery_keeps_submission_order();lifecycle();classified_write_and_serialization();cancellation_and_shutdown();parked_read_and_transaction_lock_failure();sustained_transactions();admission_and_failure();std::cout<<"Native database scheduling, transaction retirement and failure gates passed\n";}
