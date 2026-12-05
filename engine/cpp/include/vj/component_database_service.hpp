#pragma once
#include "vj/component_database_capabilities.hpp"
#include "vj/component_service_task.hpp"
#include "vj/component_sql_codec.hpp"
#include "vj/component_request_tier_ledger.hpp"
#include "vj/native_database_operations.hpp"
#include "vj/native_worker_sizing.hpp"
#include <chrono>
#include <cstdlib>
#include <cstdio>
#include <map>

namespace vj::engine::cpp {
// Typed standard-library boundary; native producers never own managed operands.
class ComponentDatabaseService final {
public:
    using I=VJCompilerHostIdentity;
    using T=VJCompilerHostType;
    struct Anchors{unsigned database=0,transaction=0,value=0;};
    struct Signature{I identity;unsigned word;};
    struct Binding{unsigned signature,task,completion;std::vector<unsigned> parameters;};
private:
    // Keep the owner-side SQLite write/connection admission rules in SqlitePool;
    // this queue width only prevents short native operations from waiting behind
    // unrelated continuations.  SqlitePool still serializes writers and limits
    // the detached connection pool, so widening the executor cannot bypass
    // transaction or host-effect boundaries.
    // Keep two connections available even when affinity limits execution to
    // one database worker; NativeDatabaseOperations requires at least two.
    static std::size_t database_worker_count() noexcept {
        return bounded_http_worker_count(SqliteWorkerQueue::maximum_worker_count);
    }
    static std::size_t database_connection_count() noexcept {
        return std::max<std::size_t>(2, database_worker_count());
    }
    struct Pending{
        I identity;
        std::unique_ptr<ComponentServiceTask> task;
        std::optional<NativeDatabaseOperations::Outcome> outcome;
        std::unique_ptr<ValueConstruction> result;
        std::uint64_t diagnostic_request = 0;
        bool constructed=false,publication_failed=false,cancellation_requested=false;
        std::uint64_t native_id=0;
    };
    std::shared_ptr<ComponentHeap> heap_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<ConstructionRoots> roots_;
    std::shared_ptr<ComponentTaskStore> tasks_;
    std::unique_ptr<ComponentDatabaseCapabilities> capabilities_;
    std::unique_ptr<ComponentSqlCodec> codec_;
    NativeDatabaseOperations operations_;
    ComponentRequestTierLedger<256>* request_ledger_ = nullptr;
    std::map<I,Binding> bindings_;
    static constexpr std::size_t no_slot_=static_cast<std::size_t>(-1);
    struct PendingSlot {
        std::optional<Pending> entry;
        // Free slots use next as the free-list link. Live slots are in admission order.
        std::size_t next=no_slot_, previous=no_slot_;
    };
    std::vector<PendingSlot> pending_;
    std::vector<std::size_t> completed_;
    std::size_t free_pending_=no_slot_, pending_count_=0;
    std::size_t first_pending_=no_slot_, last_pending_=no_slot_;
    std::size_t close_tasks_=0;
    std::uint64_t cancellation_epoch_=0;
    bool later_completion(std::size_t left,std::size_t right) const noexcept {
        return pending_[left].entry->native_id>pending_[right].entry->native_id;
    }
    void release_pending(std::size_t index) noexcept {
        auto& slot=pending_[index];
        if(slot.previous==no_slot_)first_pending_=slot.next;
        else pending_[slot.previous].next=slot.next;
        if(slot.next==no_slot_)last_pending_=slot.previous;
        else pending_[slot.next].previous=slot.previous;
        slot.entry.reset();
        slot.next=free_pending_;
        free_pending_=index;
        --pending_count_;
    }
    std::array<unsigned,std::size(vj_compiler_host_type_nodes)> words_{};
    std::size_t capacity_,budget_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false,closed_=false;
    ComponentDatabaseService(std::shared_ptr<ComponentHeap> heap,std::shared_ptr<const ComponentReferenceOwner> references,
        std::shared_ptr<ConstructionRoots> roots,std::shared_ptr<ComponentTaskStore> tasks,
        std::unique_ptr<ComponentDatabaseCapabilities> capabilities,std::size_t capacity,std::size_t budget,SqliteStorageConfig storage,
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> shared_pool)
        :heap_(std::move(heap)),references_(std::move(references)),roots_(std::move(roots)),tasks_(std::move(tasks)),
         capabilities_(std::move(capabilities)),operations_(database_worker_count(),capacity,budget,storage,database_connection_count(),std::move(shared_pool)),capacity_(capacity),budget_(budget){}
    unsigned word(T type) const noexcept{return words_[static_cast<unsigned>(type)-1];}
    bool owner(std::string& error) const{
        error.clear();if(thread_!=std::this_thread::get_id() || busy_ || closed_ || !roots_->belongs_to(*references_)){
            error="database service requires its live idle execution/root owner";return false;
        }return true;
    }
    struct Busy{bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;}};
    bool match(unsigned index,T expected,const Anchors& anchors){
        const auto& shapes=*heap_->shapes();const auto& graph=shapes.graph();const auto& actual=graph.nodes()[index];
        const auto* wanted=vj_compiler_host_type_node(expected);if(!wanted)return false;
        bool valid=false;
        switch(wanted->kind){
        case VJCompilerHostTypeKind::String:valid=actual.kind==IR_TYPE_STRING;break;
        case VJCompilerHostTypeKind::Int:valid=actual.kind==IR_TYPE_I64;break;
        case VJCompilerHostTypeKind::Void:valid=actual.kind==IR_TYPE_VOID;break;
        case VJCompilerHostTypeKind::Nominal:{
            const auto anchor=expected==T::DbDatabase?anchors.database:expected==T::DbTransaction?anchors.transaction:0;
            valid=(anchor && graph.identity(index)==std::optional(anchor) &&
                shapes.layouts()[index].resource_kind==static_cast<unsigned>(expected)) ||
                (actual.kind==IR_TYPE_STRUCT && !actual.is_variant && wanted->nominal_name &&
                 actual.name==wanted->nominal_name);break;
        }
        case VJCompilerHostTypeKind::Enum:valid=(expected==T::DbSqlValue && anchors.value &&
            graph.identity(index)==std::optional(anchors.value)) ||
            (expected==T::DbSqlValue && actual.kind==IR_TYPE_STRUCT && actual.is_variant &&
             wanted->nominal_name && actual.name==wanted->nominal_name);break;
        case VJCompilerHostTypeKind::Array:
        case VJCompilerHostTypeKind::Nullable:
        case VJCompilerHostTypeKind::Task:{
            const auto kind=wanted->kind==VJCompilerHostTypeKind::Array?IR_TYPE_ARRAY:wanted->kind==VJCompilerHostTypeKind::Nullable?IR_TYPE_NULLABLE:IR_TYPE_TASK;
            valid=actual.kind==kind && actual.children.size()==1 && (kind!=IR_TYPE_ARRAY || !actual.array_fixed_length) && match(actual.children[0],wanted->child,anchors);break;
        }
        default:break;
        }
        if(!valid)return false;const auto canonical=*graph.identity(index);auto& selected=words_[static_cast<unsigned>(expected)-1];
        if(selected && selected!=canonical)return false;selected=canonical;return true;
    }
    static bool transaction(I identity) noexcept{return identity==I::DbCommit || identity==I::DbRollback || identity==I::DbQueryTransaction ||
        identity==I::DbQueryTransactionOrNull || identity==I::DbExecuteTransaction || identity==I::DbExecuteTransactionOrNull;}
    static bool rows(I identity) noexcept{return identity==I::DbQuery || identity==I::DbQueryOrNull || identity==I::DbQueryTransaction || identity==I::DbQueryTransactionOrNull || identity==I::DbQuerySync;}
    static bool nullable(I identity) noexcept{return identity==I::DbExecuteBatchOrNull || identity==I::DbQueryOrNull || identity==I::DbExecuteOrNull || identity==I::DbQueryTransactionOrNull || identity==I::DbExecuteTransactionOrNull;}
    static NativeDatabaseOperations::Operation operation(I identity) noexcept{
        using O=NativeDatabaseOperations::Operation;
        return identity==I::DbOpen?O::Open:identity==I::DbBegin?O::Begin:identity==I::DbCommit?O::Commit:identity==I::DbRollback?O::Rollback:rows(identity)?O::Query:O::Execute;
    }
    void publication_failed(Pending& pending) noexcept{
        pending.publication_failed=true;pending.result.reset();
        pending.outcome->pool.reset();pending.outcome->transaction.reset();
    }
    bool deliver(Pending& pending,std::string& error){
        if(!pending.task->pending()){pending.outcome.reset();return true;}
        const auto& binding=bindings_.at(pending.identity);auto& outcome=*pending.outcome;
        if(outcome.cancelled){pending.task->cancel();return true;}
        const bool sql_null=nullable(pending.identity) && outcome.failure==NativeDatabaseOperations::Failure::Worker;
        if(pending.publication_failed || (outcome.error.code && !sql_null)){
            const auto message=pending.publication_failed?std::string_view("database result publication failed"):
                outcome.error.message.empty()?std::string_view("native database operation failed"):std::string_view(outcome.error.message);
            return pending.task->reject(message,error);
        }
        if(!pending.result)pending.result=ValueConstruction::create(heap_->shapes(),roots_,binding.completion,error);
        if(!pending.result)return false;
        if(!pending.constructed){
            bool complete=false;
            if(nullable(pending.identity)){
                if(sql_null){const std::uint64_t absent[]{0,0};complete=pending.result->write({},absent,error);}
                else{
                    const auto child=rows(pending.identity)?word(T::DbRows):word(T::Int);
                    auto value=ValueConstruction::create(heap_->shapes(),roots_,child,error);if(!value)return false;
                    if(rows(pending.identity))complete=outcome.rows && codec_->publish_rows(std::move(*outcome.rows),*value,error,budget_);
                    else if(outcome.affected){const std::uint64_t integer[]{std::bit_cast<std::uint64_t>(*outcome.affected)};complete=value->write({},integer,error);}
                    if(complete){const auto layout=component_optional_layout(*heap_->shapes(),binding.completion-1,error);
                        if(layout){const unsigned path[]{layout->child};complete=pending.result->select({},layout->present,error) && pending.result->adopt(path,*value,error);}else complete=false;}
                }
            }else if(pending.identity==I::DbOpen){
                // Keep the effective storage observation at the component
                // database-open boundary. Provider qualification consumes
                // this line to prove that the requested SQLite profile was
                // applied to the current producer's actual pool.
                if(outcome.pool && std::getenv("VJBLOG_SQLITE_DIAGNOSTIC")){
                    for(const auto& storage:outcome.pool->effective_storage()){
                        const auto* policy=sqlite_storage_policy(storage.profile);
                        if(policy)std::fprintf(stderr,
                            "SQLite storage: profile=%s journal=%s synchronous=%d autocheckpoint=%d ephemeral=%d\n",
                            policy->name.data(),storage.journal_mode.c_str(),storage.synchronous,
                            storage.autocheckpoint_pages,int(storage.ephemeral));
                    }
                }
                complete=capabilities_->publish_database(std::move(outcome.pool),*pending.result,error);
            }
            else if(pending.identity==I::DbBegin)complete=capabilities_->publish_transaction(outcome.transaction,*pending.result,error);
            else if(rows(pending.identity))complete=outcome.rows && codec_->publish_rows(std::move(*outcome.rows),*pending.result,error,budget_);
            else if(pending.identity==I::DbClose || pending.identity==I::DbCommit || pending.identity==I::DbRollback)complete=pending.result->write({},std::span<const std::uint64_t>{},error);
            else if(outcome.affected){const std::uint64_t integer[]{std::bit_cast<std::uint64_t>(*outcome.affected)};complete=pending.result->write({},integer,error);}
            if(!complete){const std::string reason=error.empty()?"database result publication failed":error;publication_failed(pending);return pending.task->reject(reason,error);}
            pending.constructed=true;
        }
        return pending.task->fulfill(*pending.result,error);
    }
public:
    ComponentDatabaseService(const ComponentDatabaseService&)=delete;
    ~ComponentDatabaseService(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();close();}
    static std::unique_ptr<ComponentDatabaseService> bind(std::shared_ptr<ComponentHeap> heap,
        std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<ConstructionRoots> roots,
        std::shared_ptr<ComponentTaskStore> tasks,std::unique_ptr<ComponentDatabaseCapabilities> capabilities,
        Anchors anchors,std::span<const Signature> signatures,std::string& error,std::size_t capacity=256,std::size_t budget=128*1024*1024,SqliteStorageConfig storage={},
        std::shared_ptr<SqliteWorkerQueue::ExecutionPool> shared_pool={}){
        error.clear();if(!heap || !references || !roots || !tasks || !capabilities || !capacity || !budget || !sqlite_storage_policy(storage.profile) || storage.busy_timeout_milliseconds<0 ||
            !heap->belongs_to(*references) || !roots->belongs_to(*references) || !tasks->belongs_to(*heap->shapes(),*references)){
            error="database binding requires exact retained heap, Task and root owners";return {};
        }
        auto service=std::unique_ptr<ComponentDatabaseService>(new ComponentDatabaseService(heap,references,roots,tasks,std::move(capabilities),capacity,budget,storage,std::move(shared_pool)));
        const auto& graph=heap->shapes()->graph();
        for(const auto& signature:signatures){
            const auto* contract=vj_compiler_host_contract(signature.identity);
            if(!contract || contract->module!=vj_db_host_module || !signature.word || signature.word>graph.nodes().size() ||
                graph.identity(signature.word-1)!=std::optional(signature.word)){
                error="database signature requires an admitted canonical Host identity";return {};
            }
            const auto& function=graph.nodes()[signature.word-1];
            if(function.kind!=IR_TYPE_FUNCTION || function.children.size()!=contract->arity+1 || !service->match(function.children[0],contract->result,anchors)){
                error="database result signature differs from compiler contract";return {};
            }
            const auto result = function.children[0];
            const auto& result_type = graph.nodes()[result];
            const auto completion = result_type.kind == IR_TYPE_TASK
                ? *graph.identity(result_type.children[0]) : 0;
            Binding binding{signature.word,*graph.identity(result),completion,{}};
            unsigned index=1;
            for(const auto parameter:contract->parameters){
                if(!service->match(function.children[index],parameter,anchors)){error="database parameter signature differs from compiler contract";return {};}
                binding.parameters.push_back(*graph.identity(function.children[index++]));
            }
            if(!service->bindings_.emplace(signature.identity,std::move(binding)).second){error="database Host identity is duplicated";return {};}
        }
        if(signatures.empty() || !service->capabilities_->bind(heap,references,roots,anchors.database,anchors.transaction,error))return {};
        if(service->word(T::DbSqlValues)){
            service->codec_=ComponentSqlCodec::bind(heap,references,roots,anchors.value,service->word(T::DbSqlValues),service->word(T::DbRows),error);if(!service->codec_)return {};
        }
        return service;
    }
    const Binding* binding(I identity) const noexcept{auto it=bindings_.find(identity);return it==bindings_.end()?nullptr:&it->second;}
    std::optional<bool> admission_available(I identity,std::string& error) const{
        if(!owner(error))return {};
        if(!binding(identity)){error="database admission requires its bound host identity";return {};}
        return identity==I::DbClose?close_tasks_<64:pending_count_-close_tasks_<capacity_;
    }
    bool submit(I identity,std::span<const std::span<const std::uint64_t>> arguments,ValueConstruction& output,std::string& error,
            std::uint64_t diagnostic_request=0){
        if(!owner(error))return false;Busy guard(busy_);const auto* selected=binding(identity);
        if(!selected || arguments.size()!=selected->parameters.size() || !output.belongs_to(*heap_->shapes(),*references_,selected->task,*roots_)){
            error="database call requires its admitted operands and private Task output";return false;
        }
        if(identity==I::DbClose?close_tasks_>=64:pending_count_-close_tasks_>=capacity_){error="database Task capacity exhausted";return false;}
        for(unsigned i=0;i<arguments.size();++i)if(arguments[i].size()!=heap_->shapes()->layouts()[selected->parameters[i]-1].words){error="database operand width differs";return false;}
        NativeDatabaseOperations::Input input;input.operation=operation(identity);input.close=identity==I::DbClose;
        const auto reference=[&](unsigned i){return VjValue{VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),arguments[i][0]};};
        if(identity==I::DbOpen){
            auto url=heap_->string(reference(0),error);if(!url)return false;
            if(!url->starts_with("sqlite:") || url->size()==7 || url->find('\0')!=std::string_view::npos){error="database URL requires a nonempty SQLite filename without NUL";return false;}
            input.filename=url->substr(7);
        }else{
            if(transaction(identity)){input.transaction=capabilities_->transaction(reference(0),error);if(!input.transaction){error="database transaction admission for host "+std::to_string(static_cast<unsigned>(identity))+": "+error;return false;}}
            else{input.database=capabilities_->database(reference(0),error);if(!input.database){error="database resource admission for host "+std::to_string(static_cast<unsigned>(identity))+": "+error;return false;}}
            if(identity==I::DbClose && input.database->status().closing){
                error="SQLite database capability is stale or invalid";return false;
            }
            if (identity == I::DbExecuteBatchOrNull) {
                const auto sqls = reference(1);
                const auto parameter_rows = reference(2);
                if (!heap_->validate(selected->parameters[1]-1, sqls, error) ||
                    !heap_->validate(selected->parameters[2]-1, parameter_rows, error)) return false;
                const auto count = heap_->array_count(sqls,error);
                const auto row_count = heap_->array_count(parameter_rows,error);
                if (!count || !row_count || !*count || *count != *row_count ||
                    *count > budget_ / sizeof(SqliteWorkerQueue::WriteStep)) {
                    error = "database batch requires matching nonempty statements and parameter rows within budget";
                    return false;
                }
                std::size_t remaining = budget_ - *count * sizeof(SqliteWorkerQueue::WriteStep);
                input.batch.reserve(*count);
                for (std::size_t i = 0; i < *count; ++i) {
                    const auto sql_item = heap_->array_element(sqls,i,error);
                    const auto row_item = heap_->array_element(parameter_rows,i,error);
                    if (!sql_item || !row_item) return false;
                    const auto item_reference = [&](const auto& item) {
                        return VjValue{VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),item.front()};
                    };
                    const auto sql = heap_->string(item_reference(*sql_item),error);
                    if (!sql || sql->empty() || sql->size() > remaining) {
                        if (error.empty()) error = "database batch statement is empty or exceeds budget";
                        return false;
                    }
                    remaining -= sql->size();
                    auto values = codec_->detach_parameters(item_reference(*row_item),error,remaining);
                    if (!values) return false;
                    remaining -= values->size() * sizeof(SqliteValue);
                    for (const auto& value : *values)
                        if (const auto* text = std::get_if<std::string>(&value)) remaining -= text->size();
                    input.batch.push_back({std::string(*sql),std::move(*values)});
                }
            } else if(arguments.size()==3){
                auto sql=heap_->string_info(reference(1),error);if(!sql || sql->text().size()>budget_){if(error.empty())error="database input budget exhausted";return false;}
                auto parameters=codec_->detach_parameters(reference(2),error,budget_-sql->text().size());if(!parameters)return false;
                // A small slice must not retain a backing larger than its charged bytes.
                if(sql->covers_backing())input.sql={sql->share_data(),sql->text().size()};
                else input.sql=std::string(sql->text());
                input.parameters=std::move(*parameters);
            }
        }
        // Reserve completion storage before the native operation is submitted.
        if(completed_.capacity()<=pending_count_)
            completed_.reserve(pending_count_+std::max(pending_count_,std::size_t{1}));
        auto task=ComponentServiceTask::create(heap_->shapes(),references_,roots_,tasks_,selected->task,error);if(!task)return false;
        Pending staged{identity,std::move(task),{},{},diagnostic_request};
        auto prepared=ValueConstruction::create(heap_->shapes(),roots_,selected->task,error);if(!prepared)return false;
        const std::uint64_t words[]{staged.task->task().payload};if(!prepared->write({},words,error))return false;
        if(free_pending_==no_slot_){
            pending_.emplace_back();
            free_pending_=pending_.size()-1;
        }
        const auto index=free_pending_;
        input.owner_slot=index;
        static_assert(std::is_nothrow_move_constructible_v<Pending>);
        return output.adopt_after({},*prepared,[&](std::string& detail){
            auto id=operations_.submit(std::move(input),detail);if(!id)return false;
            staged.native_id=*id;
            auto& slot=pending_[index];
            free_pending_=slot.next;
            slot.entry.emplace(std::move(staged));
            slot.next=no_slot_;
            slot.previous=last_pending_;
            if(last_pending_==no_slot_)first_pending_=index;
            else pending_[last_pending_].next=index;
            last_pending_=index;
            ++pending_count_;
            if(identity==I::DbClose)++close_tasks_;
            return true;
        },error);
    }
    bool observe_revision(std::uint64_t handle, std::optional<std::int64_t>& token, std::string& error) {
        if (!owner(error)) return false;
        auto database = capabilities_->database({VJ_VALUE_HEAP_HANDLE, heap_->arena_id(), handle}, error);
        if (!database) return false;
        token = database->observe_revision();
        return true;
    }
    // Synchronous read-only effect. This is a distinct language contract from
    // Task-returning queryDatabase: no Task, pending record, wakeup, or frame
    // suspension is created. The owner thread must already hold the live
    // database capability and the SQL must be admitted as read-only.
    bool query_sync(I identity,std::span<const std::span<const std::uint64_t>> arguments,ValueConstruction& output,std::string& error){
        if(identity!=I::DbQuerySync || !owner(error))return false;
        Busy guard(busy_);const auto* selected=binding(identity);
        if(!selected || arguments.size()!=3 || !output.belongs_to(*heap_->shapes(),*references_,selected->task,*roots_)){
            error="synchronous database query requires its admitted rows output";return false;
        }
        for(std::size_t i=0;i<arguments.size();++i)
            if(arguments[i].size()!=heap_->shapes()->layouts()[selected->parameters[i]-1].words){error="database operand width differs";return false;}
        const auto reference=[&](std::size_t i){return VjValue{VJ_VALUE_HEAP_HANDLE,heap_->arena_id(),arguments[i][0]};};
        auto database=capabilities_->database(reference(0),error);if(!database)return false;
        if(database->status().closing){error="SQLite database capability is stale or invalid";return false;}
        auto sql=heap_->string(reference(1),error);if(!sql || sql->size()>budget_){if(error.empty())error="database input budget exhausted";return false;}
        auto parameters=codec_->detach_parameters(reference(2),error,budget_-sql->size());if(!parameters)return false;
        SqliteError native_error;auto lease=database->acquire(native_error);
        if(!lease){error=native_error.message.empty()?"synchronous database query admission failed":native_error.message;return false;}
        bool needs_writer=false;auto rows=lease->query_with_admission(*sql,*parameters,native_error,false,needs_writer);
        if(needs_writer){error="synchronous database query requires a read-only SQL statement";return false;}
        if(!rows){error=native_error.message.empty()?"synchronous database query failed":native_error.message;return false;}
        if(!codec_->publish_rows(std::move(*rows),output,error,budget_)){if(error.empty())error="database result publication failed";return false;}
        return true;
    }
    bool drain(std::string& error,NativeDatabaseOperations::Clock::time_point coordinator_drain_started={},
            HostLoop::DrainContext drain_context={}){
        if(!owner(error))return false;Busy guard(busy_);
        if(coordinator_drain_started==NativeDatabaseOperations::Clock::time_point{} &&
            vj::runtime::runtime_diagnostic_config().http_profile_set)
            coordinator_drain_started=NativeDatabaseOperations::Clock::now();
        // Task publication rejects cancelled scopes. Only a new scope
        // cancellation can change the status of an already pending task.
        const auto cancellation_epoch=tasks_->cancellation_epoch();
        if(cancellation_epoch_!=cancellation_epoch){
            for(auto index=first_pending_;index!=no_slot_;index=pending_[index].next){
                auto& pending=*pending_[index].entry;
                if(pending.cancellation_requested || !pending.task->pending())continue;
                const auto requested=pending.task->cancellation_requested(error);if(!requested)return false;
                if(!*requested)continue;
                if(!pending.outcome && !operations_.cancel(pending.native_id,error))return false;
                pending.task->cancel();pending.cancellation_requested=true;
            }
            cancellation_epoch_=cancellation_epoch;
        }
        if(!operations_.drain(error,coordinator_drain_started,drain_context))return false;
        // The native queue usually yields increasing IDs. A retired transaction
        // may become ready during the drain, and a previous publication may
        // have left outcomes to retry.
        bool ascending = completed_.empty();
        while(auto outcome=operations_.take(error)){
            const auto index=outcome->owner_slot;
            if(index>=pending_.size() || !pending_[index].entry ||
                pending_[index].entry->native_id!=outcome->id)std::terminate();
            auto& pending=*pending_[index].entry;
            if(request_ledger_ && pending.diagnostic_request &&
                outcome->profile_submitted!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_acquired!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_worker_started!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_worker_finished!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_completion_published!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_coordinator_drain_started!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_owner_drain_started!=NativeDatabaseOperations::Clock::time_point{} &&
                outcome->profile_owner_accepted!=NativeDatabaseOperations::Clock::time_point{}){
                const auto ns=[](auto start,auto end)->std::uint64_t{
                    if(end<start)return 0;
                    return static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::nanoseconds>(end-start).count());
                };
                DatabaseDrainOrigin drain_origin=DatabaseDrainOrigin::NonWake;
                if(outcome->profile_drain_origin==HostLoop::DrainOrigin::WakeHandler)
                    drain_origin=DatabaseDrainOrigin::WakeHandler;
                else if(outcome->profile_drain_origin==HostLoop::DrainOrigin::PostHandler)
                    drain_origin=DatabaseDrainOrigin::PostHandler;
                const bool handler_drain=drain_origin!=DatabaseDrainOrigin::NonWake &&
                    outcome->profile_handler_entered!=NativeDatabaseOperations::Clock::time_point{};
                const bool wake_callback_drain=drain_origin==DatabaseDrainOrigin::WakeHandler &&
                    outcome->profile_native_wake_callback_entered!=NativeDatabaseOperations::Clock::time_point{};
                const bool published_after_handler=handler_drain &&
                    outcome->profile_completion_published>outcome->profile_handler_entered;
                const bool published_after_wake_callback=wake_callback_drain &&
                    outcome->profile_completion_published>outcome->profile_native_wake_callback_entered;
                const auto publish_to_handler=handler_drain && !published_after_handler
                    ? ns(outcome->profile_completion_published,outcome->profile_handler_entered):0;
                const auto handler_to_coordinator=handler_drain && !published_after_handler
                    ? ns(outcome->profile_handler_entered,outcome->profile_coordinator_drain_started):0;
                const auto publish_to_boundary=handler_drain?publish_to_handler:
                    ns(outcome->profile_completion_published,outcome->profile_coordinator_drain_started);
                (void)request_ledger_->record_database_profile(pending.diagnostic_request,
                    ns(outcome->profile_submitted,outcome->profile_worker_started),
                    ns(outcome->profile_acquired,outcome->profile_worker_started),
                    ns(outcome->profile_worker_started,outcome->profile_worker_finished),
                    ns(outcome->profile_worker_finished,outcome->profile_completion_published),
                    ns(outcome->profile_completion_published,outcome->profile_coordinator_drain_started),
                    ns(outcome->profile_coordinator_drain_started,outcome->profile_owner_drain_started),
                    ns(outcome->profile_completion_published,outcome->profile_owner_drain_started),
                    ns(outcome->profile_worker_finished,outcome->profile_owner_accepted),drain_origin,
                    published_after_handler,publish_to_boundary,handler_to_coordinator,
                    published_after_wake_callback,
                    wake_callback_drain && !published_after_wake_callback
                        ? ns(outcome->profile_completion_published,outcome->profile_native_wake_callback_entered):0,
                    wake_callback_drain && !published_after_wake_callback
                        ? ns(outcome->profile_native_wake_callback_entered,outcome->profile_handler_entered):0,
                    outcome->profile_native_wake_blocker_type);
            } else if(request_ledger_ && pending.diagnostic_request &&
                vj::runtime::runtime_diagnostic_config().http_profile_set) {
                request_ledger_->mark_transfer_incomplete();
            }
            pending.outcome=std::move(*outcome);
            if (!completed_.empty() && later_completion(completed_.back(),index))
                ascending = false;
            completed_.push_back(index);
        }
        if(!error.empty())return false;
        if (ascending) std::reverse(completed_.begin(), completed_.end());
        else std::sort(completed_.begin(),completed_.end(),[this](auto left,auto right){return later_completion(left,right);});
        while(!completed_.empty()){
            const auto index=completed_.back();
            auto& pending=*pending_[index].entry;
            try{if(!deliver(pending,error))return false;}catch(...){publication_failed(pending);throw;}
            if(pending.identity==I::DbClose)--close_tasks_;
            completed_.pop_back();
            release_pending(index);
        }
        return operations_.advance(error);
    }
    bool cancel(VjValue task,std::string& error){
        if(!owner(error))return false;
        for(auto index=first_pending_;index!=no_slot_;index=pending_[index].next){
            auto& pending=*pending_[index].entry;
            const auto value=pending.task->task();
            if(value.tag!=task.tag || value.auxiliary!=task.auxiliary || value.payload!=task.payload)continue;
            pending.task->cancel();std::string detail;(void)operations_.cancel(pending.native_id,detail);return true;
        }
        error="database Task is absent";return false;
    }
    bool set_wakeup(std::shared_ptr<NativeCompletionWake> wake,std::string& error){return owner(error) && operations_.set_wakeup(std::move(wake),error);}
    bool set_request_tier_ledger(ComponentRequestTierLedger<256>* ledger,std::string& error){
        if(!owner(error))return false;
        request_ledger_=ledger;
        return true;
    }
    bool pending() const noexcept{if(thread_!=std::this_thread::get_id())std::terminate();return pending_count_ || operations_.pending();}
    auto deadline() const noexcept{return operations_.deadline();}
    bool started() const noexcept{return operations_.started();}
    void close() noexcept{
        if(thread_!=std::this_thread::get_id() || busy_)std::terminate();if(closed_)return;closed_=true;
        for(auto index=first_pending_;index!=no_slot_;index=pending_[index].next)
            pending_[index].entry->task->cancel();
        operations_.shutdown();completed_.clear();pending_.clear();close_tasks_=0;pending_count_=0;
        first_pending_=last_pending_=free_pending_=no_slot_;
        std::string error;if(!capabilities_->revoke(error))std::terminate();
    }
};
}
