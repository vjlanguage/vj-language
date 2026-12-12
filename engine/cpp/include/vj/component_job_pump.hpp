#pragma once
#include "vj/thread_identity.hpp"

#include "vj/component_collection.hpp"
#include "vj/component_job_runtime.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>
#include <optional>
#include <utility>

namespace vj::engine::cpp {

// Drives ready scheduler roots without exposing a frame or activation to the
// product layer.  HTTP is the only product-specific effect; the coordinator
// supplies that one handler while all ordinary language, aggregate, global,
// closure, allocation, and native host effects stay here.
class ComponentJobPump final {
public:
    using Id=ComponentJobScheduler::Id;
    using HttpEffect = std::function<bool(Id,std::uint32_t,const VjCppScalarCfgInstruction&,
        const CheckedFunctionTables&,ComponentValueAccess&,std::string&)>;
    using ExternalEffect = std::function<bool(Id,const ComponentJobFrames::Boundary&,
        const VjCppScalarCfgInstruction&,const CheckedFunctionTables&,ComponentValueAccess&,
        std::uint64_t&,std::string&)>;
    struct InlineExternalEffectResult {
        enum class Action { Unhandled, Publish, Throw };
        Action action=Action::Unhandled;
        std::shared_ptr<ComponentOwnedValue> value;
        std::string diagnostic;
    };
    struct ExternalCallbackFailure {
        std::shared_ptr<ComponentOwnedValue> thrown_value;
    };
    using InlineExternalEffect = std::function<bool(Id,const ComponentJobFrames::Boundary&,
        const VjCppScalarCfgInstruction&,const CheckedFunctionTables&,ComponentValueAccess&,
        InlineExternalEffectResult&,std::string&)>;
    using Terminal = std::function<void(Id, ComponentTaskStore::FailureKind)>;
    using TerminalFailure = std::function<void(Id, ComponentTaskStore::FailureKind,
        const std::shared_ptr<ComponentOwnedValue>&)>;
    // A successful call may hand a still-ready root back to its host. Complete
    // describes this pump turn, not terminal completion of a program/service.
    enum class Turn { Complete, Yielded, Waiting, ExternalCallbackThrew,
        ExternalCallbackListenersComplete };
    static Turn idle_turn(bool parked_effects) noexcept {
        return parked_effects ? Turn::Waiting : Turn::Complete;
    }
private:
    struct CombinedRoots {
        const RootSource* primary;
        const RootSource* supplemental;
        const RootSource* construction;
        const RootSource* external_callback_failure;
    };
    static bool enumerate_combined_roots(const void* context, RootSink sink, void* sink_context, std::string& error) {
        const auto& roots = *static_cast<const CombinedRoots*>(context);
        return enumerate_root_sources(roots.primary, sink, sink_context, error) &&
            (!roots.supplemental || enumerate_root_sources(roots.supplemental, sink, sink_context, error)) &&
            (!roots.construction || enumerate_root_sources(roots.construction, sink, sink_context, error)) &&
            (!roots.external_callback_failure || enumerate_root_sources(
                roots.external_callback_failure, sink, sink_context, error));
    }
    static bool enumerate_external_callback_failure(const void* context, RootSink sink,
        void* sink_context,std::string& error) {
        if(!context || !sink){error="external callback failure root requires an owner and sink";return false;}
        const auto& failure=*static_cast<const std::optional<ExternalCallbackFailure>*>(context);
        if(!failure || !failure->thrown_value)return true;
        return ComponentOwnedValue::enumerate(failure->thrown_value.get(),sink,sink_context,error);
    }
    ComponentJobRuntime& runtime_;
    HttpEffect http_effect_;
    Terminal terminal_;
    TerminalFailure terminal_failure_;
    ExternalEffect external_effect_;
    InlineExternalEffect inline_external_effect_;
    const RootSource* supplemental_roots_ = nullptr;
    std::string terminal_error_;
    std::optional<ExternalCallbackFailure> external_callback_failure_;
    bool external_callback_failure_delivered_ = false;
    std::vector<ComponentTaskStore::Scope> external_callback_listener_scopes_;
    std::size_t external_callback_listener_scope_index_ = 0;
    std::uint64_t gc_heap_trigger_count_ = 0;
    std::uint64_t gc_tasks_trigger_count_ = 0;
    std::uint64_t gc_environments_trigger_count_ = 0;
    std::uint64_t gc_allocating_kernel_trigger_count_ = 0;
    const std::thread::id thread_=current_thread_id();
    bool busy_=false;
    bool dispatch_uncaught_exception(const std::shared_ptr<ComponentOwnedValue>& exception,
        std::string& error,std::vector<ComponentTaskStore::Scope>* listener_scopes=nullptr){
        error.clear();
        const auto listeners=runtime_.host().uncaught_exception_listeners();
        if(listeners.empty()){error="uncaughtException has no registered listener";return false;}
        const auto& graph=runtime_.program()->shapes()->graph();
        const auto signature_word=listeners.front().signature;
        if(!signature_word || signature_word>graph.nodes().size()){
            error="uncaughtException listener has no admitted function signature";return false;
        }
        const auto& signature=graph.nodes()[signature_word-1];
        if(signature.kind!=IR_TYPE_FUNCTION || signature.children.size()!=3 ||
            graph.nodes()[signature.children[0]].kind!=IR_TYPE_VOID ||
            graph.nodes()[signature.children[1]].kind!=IR_TYPE_ANY ||
            graph.nodes()[signature.children[2]].kind!=IR_TYPE_STRING || !exception){
            error="uncaughtException listener signature differs from its checked event contract";return false;
        }
        const auto any_word=graph.identity(signature.children[1]);
        const auto origin_word=graph.identity(signature.children[2]);
        if(!any_word || !origin_word){error="uncaughtException event types are not canonical";return false;}
        for(const auto& listener:listeners){
            if(listener.signature!=signature_word){
                error="uncaughtException listeners have different checked event signatures";return false;
            }
        }

        std::optional<VjValue> boxed;
        const bool boxed_ok=exception->borrow([&](std::span<const std::uint64_t> words,
            std::string& detail){
            boxed=runtime_.heap()->make_any(*any_word,exception->type_word(),words,detail);
            return boxed.has_value();
        },error);
        if(!boxed_ok || !boxed)return false;

        auto error_construction=ValueConstruction::create(runtime_.program()->shapes(),
            runtime_.roots(),*any_word,error);
        if(!error_construction)return false;
        const std::uint64_t error_words[]{boxed->payload};
        if(!error_construction->write({},error_words,error))return false;
        auto error_owner=error_construction->seal(error);
        if(!error_owner)return false;

        auto origin=runtime_.heap()->make_string(*origin_word,"uncaughtException",error);
        if(!origin)return false;
        auto origin_construction=ValueConstruction::create(runtime_.program()->shapes(),
            runtime_.roots(),*origin_word,error);
        if(!origin_construction)return false;
        const std::uint64_t origin_words[]{origin->payload};
        if(!origin_construction->write({},origin_words,error))return false;
        auto origin_owner=origin_construction->seal(error);
        if(!origin_owner)return false;

        for(const auto& listener:listeners){
            auto plan=runtime_.scheduler().prepare_callable(listener.callable,
                listener.signature,error);
            if(!plan)return false;
            std::optional<ComponentJobScheduler::RootSubmission> submission;
            const bool submitted=error_owner->borrow([&](std::span<const std::uint64_t> error_arg,
                std::string& detail){
                return origin_owner->borrow([&](std::span<const std::uint64_t> origin_arg,
                    std::string& nested){
                    const std::span<const std::uint64_t> arguments[]{error_arg,origin_arg};
                    submission=runtime_.scheduler().submit_callable(*plan,arguments,nested,
                        runtime_.tiers(),runtime_.operations(),true,
                        ComponentJobScheduler::QueueClass::CurrentStack);
                    return submission.has_value();
                },detail);
            },error);
            if(!submitted){
                if(error.empty())error="could not submit uncaughtException listener";
                return false;
            }
            if(listener_scopes)listener_scopes->push_back(submission->scope);
        }
        return true;
    }
    bool collect(std::string& error){
        // Count/timestamp the actual collection owner boundary, including
        // root admission failures. This is diagnostic evidence, not a GC policy.
        const auto collection_started=std::chrono::steady_clock::now();
        if (vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_event("cpp.component-gc.collect.begin",0.0);
        ComponentCostProfile::Scope collection_scope(runtime_.cost_profile(),ComponentCostProfile::Phase::Collection);
        auto globals=runtime_.roots()->root_source();
        // Programs without module globals do not materialize a module state.
        // Keep the root chain valid in that case instead of dereferencing an
        // optional owner merely to perform collection.
        auto module=runtime_.module() ? runtime_.module()->root_source(&globals) : globals;
        auto jobs=runtime_.scheduler().root_source(&module);
        std::unique_ptr<ComponentJobScheduler::CollectionLease> job_lease;
        try {
            job_lease = std::make_unique<ComponentJobScheduler::CollectionLease>(runtime_.scheduler());
        } catch (const std::exception& exception) {
            error = exception.what();
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_event("cpp.component-gc.collect.failed", 0.0);
            return false;
        } catch (...) {
            error = "component GC job-root admission threw an unknown exception";
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_event("cpp.component-gc.collect.failed", 0.0);
            return false;
        }
        std::unique_ptr<ComponentModuleState::CollectionLease> module_lease;
        if(runtime_.module())module_lease=std::make_unique<ComponentModuleState::CollectionLease>(*runtime_.module());
        auto frozen=ConstructionRoots::freeze(runtime_.roots(),error);
        if(!frozen){
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_event("cpp.component-gc.collect.failed",
                    std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-collection_started).count());
            return false;
        }
        const auto construction = frozen->root_source();
        const RootSource external_callback_failure{nullptr,&external_callback_failure_,
            enumerate_external_callback_failure};
        const CombinedRoots combined{&jobs,supplemental_roots_,&construction,
            &external_callback_failure};
        const RootSource all_roots{nullptr,&combined,enumerate_combined_roots};
        const bool collected=ComponentCollector::collect(*runtime_.heap(),runtime_.tasks().get(),&all_roots,error,runtime_.environments().get());
        if (vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_event(
                collected ? "cpp.component-gc.collect.complete" : "cpp.component-gc.collect.failed",
                std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-collection_started).count());
        return collected;
    }

    void publish_terminal(Id id,ComponentTaskStore::FailureKind failure,const std::string& error,
        const std::shared_ptr<ComponentOwnedValue>& failure_value={}){
        terminal_error_=error;
        if(terminal_)terminal_(id,failure);
        if(terminal_failure_)terminal_failure_(id,failure,failure_value);
    }

    bool complete(Id id,const ComponentJobFrames::Boundary& boundary,std::string& error,
        bool& settled,bool in_turn=false,bool* retry_turn=nullptr,
        const InlineExternalEffectResult* inline_result=nullptr){
        settled=false;
        if (retry_turn) *retry_turn=false;
        const auto plan=runtime_.scheduler().plan_for_turn(id,error);
        if(!plan) return false;
        if(boundary.function>=runtime_.program()->functions().size()){
            error="job boundary has no admitted function identity";return false;
        }
        const auto& layout=*plan;
        const auto& body=*layout.body_owner;
        if(boundary.instruction>=body.instructions.size() || boundary.instruction>=layout.operations.size()){
            error="job boundary instruction is outside its admitted body";return false;
        }
        const auto& op=body.instructions[boundary.instruction];
        const bool captures_environment = op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE ||
            ((op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL || op.opcode==VJ_CPP_OPCODE_STORE_LOCAL) &&
             op.local_slot<layout.shared_locals.size() && layout.shared_locals[op.local_slot]);
        if(captures_environment){
            const bool collection_due=runtime_.environments()->collection_due(error);
            if(!error.empty())return false;
            if(collection_due){
                // Environment storage is allocated by Effect handlers rather
                // than allocating kernels. Defer collection until the exact
                // pending boundary is outside advance_with_effect so the
                // collector can enumerate the live scheduler continuation.
                if(in_turn){
                    if(!retry_turn){error="environment collection requires a scheduler boundary retry";return false;}
                    *retry_turn=true;return false;
                }
                if(!collect(error)){
                    if(!error.empty())error="environment collection: "+error;
                    return false;
                }
            }
        }
        if (runtime_.cost_profile() &&
            (op.opcode==VJ_CPP_OPCODE_CALL_HOST || op.opcode==VJ_CPP_OPCODE_HOST_FUNCTION_ID ||
             op.opcode==VJ_CPP_OPCODE_CALL_INDIRECT))
            runtime_.cost_profile()->record_host(op.host_function_ordinal);
        if(op.opcode==VJ_CPP_OPCODE_LOAD_GLOBAL || op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){
            const bool completed=in_turn
                ? runtime_.scheduler().complete_global_in_turn(id,error)
                : runtime_.scheduler().complete_global(id,error);
            if(!completed && !error.empty())error="global: "+error;
            return completed;
        }
        if(op.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE){
            const bool completed=in_turn
                ? runtime_.scheduler().complete_closure_in_turn(id,error)
                : runtime_.scheduler().complete_closure(id,error);
            if(!completed && !error.empty())error="closure: "+error;
            return completed;
        }
        if((op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL || op.opcode==VJ_CPP_OPCODE_STORE_LOCAL) &&
            op.local_slot<layout.shared_locals.size() && layout.shared_locals[op.local_slot]){
            const bool completed=in_turn
                ? runtime_.scheduler().complete_shared_local_in_turn(id,error)
                : runtime_.scheduler().complete_shared_local(id,error);
            if(!completed && !error.empty())error="shared-local: "+error;
            return completed;
        }

        const auto& operation=layout.operations[boundary.instruction];
        ComponentCostProfile::Phase profile_phase=ComponentCostProfile::Phase::OtherHost;
        if (op.opcode==VJ_CPP_OPCODE_CALL_HOST &&
            op.host_module_index==vj_http_host_module &&
            vj_http_coordinator_operation(op.host_function_ordinal))
            profile_phase=ComponentCostProfile::Phase::HttpOutput;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST && op.host_module_index==vj_db_host_module)
            profile_phase=ComponentCostProfile::Phase::Database;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST && op.host_module_index==vj_json_host_module)
            profile_phase=ComponentCostProfile::Phase::JsonParse;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST &&
            (op.host_module_index==vj_fs_host_module || op.host_module_index==vj_fs_async_host_module))
            profile_phase=ComponentCostProfile::Phase::Filesystem;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST && op.host_module_index==vj_crypto_host_module)
            profile_phase=ComponentCostProfile::Phase::Crypto;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST &&
            (op.host_module_index==vj_string_host_module || op.host_module_index==vj_bytes_host_module ||
             op.host_module_index==vj_url_host_module || op.host_module_index==vj_clock_host_module ||
             op.host_module_index==vj_datetime_host_module || op.host_module_index==vj_stdout_host_module ||
             op.host_module_index==vj_markdown_host_module))
            profile_phase=ComponentCostProfile::Phase::StringHost;
        else if (op.opcode==VJ_CPP_OPCODE_CALL_HOST &&
            (op.host_module_index==variant_runtime_module || op.host_module_index==optional_runtime_module))
            profile_phase=ComponentCostProfile::Phase::Aggregate;
        std::optional<ComponentCostProfile::Scope> host_scope;
        if (auto* profile = runtime_.cost_profile())
            host_scope.emplace(profile, profile_phase, boundary.function);
        if(ComponentJobOperations::requires_allocation(operation)){
            auto completed=in_turn
                ? runtime_.scheduler().complete_allocating_kernel_in_turn(id,error)
                : runtime_.scheduler().complete_allocating_kernel(id,error);
            if(!completed)return false;
            if(*completed==ComponentJobFrames::KernelCompletion::NeedsCollection){
                if(in_turn){error.clear();if(retry_turn)*retry_turn=true;return false;}
                if (vj::runtime::startup_trace_process_enabled()) {
                    vj::runtime::startup_trace_process_event("cpp.component-gc.trigger.allocating-kernel", 0.0);
                    vj::runtime::startup_trace_process_metric(
                        "cpp.component-gc.trigger.allocating-kernel.count", ++gc_allocating_kernel_trigger_count_);
                }
                if(!collect(error))return false;
                completed=runtime_.scheduler().complete_allocating_kernel(id,error);
                if(!completed || *completed!=ComponentJobFrames::KernelCompletion::Completed)return false;
            }
            return true;
        }
        ComponentTaskStore::FailureKind settled_failure=ComponentTaskStore::FailureKind::None;
        const auto complete_effect=[&](auto&& callback,std::string& detail,ComponentTaskStore::FailureKind* failure){
            return in_turn
                ? runtime_.scheduler().complete_effect_in_turn(id,std::forward<decltype(callback)>(callback),detail,failure)
                : runtime_.scheduler().complete_effect(id,std::forward<decltype(callback)>(callback),detail,failure);
        };
        const bool completed=complete_effect([&](const auto& instruction,const auto& admitted,
            auto& access,std::string& detail){
            if(inline_result && inline_result->action==InlineExternalEffectResult::Action::Publish){
                if(!inline_result->value || instruction.result==UINT32_MAX){
                    detail="synchronous external effect has no publishable result";return false;
                }
                return inline_result->value->borrow([&](std::span<const std::uint64_t> words,
                    std::string& publish_error){
                    return access.publish(instruction.result,words,publish_error);
                },detail);
            }
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST &&
                instruction.host_module_index==vj_http_host_module &&
                vj_http_coordinator_operation(instruction.host_function_ordinal)){
                if(!http_effect_){detail="HTTP effect has no replacement coordinator";return false;}
                return http_effect_(id,boundary.function,instruction,admitted,access,detail);
            }
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST &&
                (instruction.host_module_index==variant_runtime_module || instruction.host_module_index==optional_runtime_module))
                return runtime_.aggregate().execute(operation,access,detail,plan);
            if(instruction.opcode==VJ_CPP_OPCODE_HOST_FUNCTION_ID || instruction.opcode==VJ_CPP_OPCODE_CALL_HOST || instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT)
                return runtime_.host().complete_job_effect(boundary.function,instruction,admitted,*plan,access,
                    [&](std::uint32_t value,std::span<const std::uint64_t> words,std::string& publish_error){
                        if (value == UINT32_MAX) {
                            if (!words.empty()) {
                                publish_error = "void host result cannot publish a payload";
                                return false;
                            }
                            return true;
                        }
                        return access.publish(value,words,publish_error);
                    },
                    [&](auto effect,std::string& effect_error){return effect(effect_error);},detail);
            return runtime_.aggregate().execute(operation,access,detail,plan);
        },error,&settled_failure);
        if(!completed && settled_failure!=ComponentTaskStore::FailureKind::None){
            // The scheduler has already settled and released this slot. The
            // terminal owner must still receive the original identity so an
            // HTTP request can be rejected in isolation instead of turning a
            // handler failure into a coordinator failure.
            publish_terminal(id,settled_failure,error);
            settled=true;
            return true;
        }
        if(!completed && runtime_.scheduler().cleanup_requeued(id)){
            error.clear();
            settled=true;
            return true;
        }
        if(!completed){
            if(error.empty())error="effect completion settled a failed scheduler job";
        }
        return completed;
    }

public:
    ComponentJobPump(ComponentJobRuntime& runtime,HttpEffect http_effect={},Terminal terminal={},const RootSource* supplemental_roots=nullptr,
        ExternalEffect external_effect={},TerminalFailure terminal_failure={},
        InlineExternalEffect inline_external_effect={})
        :runtime_(runtime),http_effect_(std::move(http_effect)),terminal_(std::move(terminal)),
         terminal_failure_(std::move(terminal_failure)),external_effect_(std::move(external_effect)),
         inline_external_effect_(std::move(inline_external_effect)),supplemental_roots_(supplemental_roots){}
    ComponentJobPump(const ComponentJobPump&)=delete;
    ComponentJobPump& operator=(const ComponentJobPump&)=delete;
    ~ComponentJobPump(){if(thread_!=current_thread_id() || busy_)std::terminate();}
    const std::string& terminal_error() const noexcept { return terminal_error_; }

    // Collect at a quiescent product boundary before admitting another root.
    // This keeps stale values from a completed synchronous job out of the
    // next activation's capacity budget.
    bool collect_now(std::string& error) {
        return collect(error);
    }

    bool collect_if_due(std::string& error, bool defer_soft_heap_debt = false) {
        const bool heap_due = runtime_.heap()->collection_due(error, defer_soft_heap_debt);
        if (!error.empty()) return false;
        const bool tasks_due = runtime_.tasks()->collection_due(error);
        if (!error.empty()) return false;
        const bool environments_due = runtime_.environments()->collection_due(error);
        if (!error.empty()) return false;
        if (vj::runtime::startup_trace_process_enabled()) {
            if (heap_due) {
                vj::runtime::startup_trace_process_event("cpp.component-gc.trigger.heap", 0.0);
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.debt", runtime_.heap()->allocation_debt());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.strings", runtime_.heap()->string_allocations());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.bytes", runtime_.heap()->bytes_allocations());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.arrays", runtime_.heap()->array_allocations());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.resources", runtime_.heap()->resource_allocations());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.unknown",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::Unknown));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.http-input",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::HttpInput));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.json",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::Json));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.aggregate",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::Aggregate));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.host-result",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::HostResult));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.literal-pool",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::LiteralPool));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.string-runtime",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::StringRuntime));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.aggregate-build",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::AggregateBuild));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.aggregate-update",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::AggregateUpdate));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.origin.aggregate-append",
                    runtime_.heap()->origin_allocations(ComponentHeap::AllocationOrigin::AggregateAppend));
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.aggregate-build.hot-function",
                    runtime_.heap()->aggregate_build_hot_function());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.aggregate-build.hot-count",
                    runtime_.heap()->aggregate_build_hot_count());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.aggregate-append.hot-function",
                    runtime_.heap()->aggregate_append_hot_function());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.aggregate-append.hot-count",
                    runtime_.heap()->aggregate_append_hot_count());
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.heap.count", ++gc_heap_trigger_count_);
            }
            if (tasks_due) {
                vj::runtime::startup_trace_process_event("cpp.component-gc.trigger.tasks", 0.0);
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.tasks.count", ++gc_tasks_trigger_count_);
            }
            if (environments_due) {
                vj::runtime::startup_trace_process_event("cpp.component-gc.trigger.environments", 0.0);
                vj::runtime::startup_trace_process_metric(
                    "cpp.component-gc.trigger.environments.count", ++gc_environments_trigger_count_);
            }
        }
        if (heap_due || tasks_due || environments_due) return collect(error);
        return true;
    }

    std::optional<Turn> pump(std::uint64_t quantum,std::string& error,
                             bool native_already_drained=false,
                             bool(*host_wake_pending)(void*) noexcept=nullptr,
                             void* host_wake_context=nullptr,
                             const std::atomic<bool>* native_yield_signal=nullptr,
                             ExternalEffect external_effect={},
                             InlineExternalEffect inline_external_effect={},
                             std::optional<ComponentTaskStore::Scope> selected_scope={},
                             bool stop_after_external_callback_failure=false){
        error.clear();
        if(!stop_after_external_callback_failure){
            external_callback_failure_.reset();
            external_callback_listener_scopes_.clear();
            external_callback_listener_scope_index_=0;
            external_callback_failure_delivered_=false;
        }else if(!external_callback_failure_ && !external_callback_failure_delivered_){
            external_callback_listener_scopes_.clear();
            external_callback_listener_scope_index_=0;
        }
        if(thread_!=current_thread_id() || busy_ || !quantum){
            error="job pump requires its idle owner thread and positive quantum";return std::nullopt;
        }
        runtime_.service_candidate_work();
        struct Busy{bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;}} guard(busy_);
        // Native services are producers owned by the same execution domain as
        // the scheduler. Drain them before consuming wake notifications so a
        // completed database/filesystem/timer Task is published before the
        // next job attempts to borrow its result or capability.
        if(!native_already_drained && !runtime_.host().drain_native(error)){
            if(!error.empty())error="native: "+error;
            return std::nullopt;
        }
        ComponentJobScheduler::EffectHandler effects=[&](Id effect_id,const ComponentJobFrames::Boundary& boundary,
            std::string& detail,bool& settled,bool& retry){
            const auto& inline_effect=inline_external_effect ? inline_external_effect : inline_external_effect_;
            if(inline_effect){
                InlineExternalEffectResult result;
                const bool inspected=runtime_.scheduler().inspect_effect_in_turn(effect_id,boundary,
                    [&](const auto& instruction,const auto& admitted,auto& access,std::string& inspect_error){
                        return inline_effect(effect_id,boundary,instruction,admitted,access,
                            result,inspect_error);
                    },detail);
                if(!inspected)return false;
                if(result.action==InlineExternalEffectResult::Action::Publish)
                    return complete(effect_id,boundary,detail,settled,true,&retry,&result);
                if(result.action==InlineExternalEffectResult::Action::Throw){
                    if(!result.value){detail="synchronous external effect rejection has no NodeValue";return false;}
                    ComponentTaskStore::Failure failure;
                    failure.kind=ComponentTaskStore::FailureKind::Execution;
                    failure.diagnostic=result.diagnostic.empty()
                        ? "synchronous NodeValue external effect threw" : result.diagnostic;
                    failure.value=result.value;
                    ComponentTaskStore::FailureKind settled_failure=ComponentTaskStore::FailureKind::None;
                    const bool completed=runtime_.scheduler().complete_effect_with_failure_in_turn(
                        effect_id,std::move(failure),detail,&settled_failure);
                    if(settled_failure!=ComponentTaskStore::FailureKind::None){
                        publish_terminal(effect_id,settled_failure,detail,result.value);
                        settled=true;
                        return false;
                    }
                    if(completed){
                        detail.clear();
                        return true;
                    }
                    if(runtime_.scheduler().cleanup_requeued(effect_id)){
                        detail.clear();
                        settled=true;
                        return false;
                    }
                    return false;
                }
            }
            const auto& effect=external_effect ? external_effect : external_effect_;
            if(effect){
                std::uint64_t ticket=0;
                const bool inspected=runtime_.scheduler().inspect_effect_in_turn(effect_id,boundary,
                    [&](const auto& instruction,const auto& admitted,auto& access,std::string& inspect_error){
                        return effect(effect_id,boundary,instruction,admitted,access,ticket,inspect_error);
                    },detail);
                if(!inspected)return false;
                if(ticket)return runtime_.scheduler().park_effect_in_turn(effect_id,boundary,ticket,detail);
            }
            return complete(effect_id,boundary,detail,settled,true,&retry);
        };
        for(;;){
            // A job can settle another Task while it is being advanced.  That
            // settlement queues an internal notification for a waiting parent.
            // Drain notifications before every ready-queue pop so the parent
            // resumes in this pump turn instead of waiting for an unrelated
            // event-loop tick.
            auto admitted=runtime_.scheduler().pump_notifications(error);
            if(!admitted){
                if(!error.empty())error="notifications: "+error;
                return std::nullopt;
            }
            bool propagating_external_callback=stop_after_external_callback_failure &&
                !external_callback_listener_scopes_.empty();
            if(propagating_external_callback){
                while(external_callback_listener_scope_index_<external_callback_listener_scopes_.size() &&
                    !runtime_.scheduler().scope_has_active_jobs(
                        external_callback_listener_scopes_[external_callback_listener_scope_index_]))
                    ++external_callback_listener_scope_index_;
                if(external_callback_listener_scope_index_==external_callback_listener_scopes_.size()){
                    if(external_callback_failure_)return Turn::ExternalCallbackThrew;
                    external_callback_listener_scopes_.clear();
                    external_callback_listener_scope_index_=0;
                    if(external_callback_failure_delivered_){
                        external_callback_failure_delivered_=false;
                        return Turn::ExternalCallbackListenersComplete;
                    }
                    propagating_external_callback=false;
                }
            }
            if(!propagating_external_callback && host_wake_pending && host_wake_pending(host_wake_context) &&
               !runtime_.scheduler().has_current_stack_ready())
                return Turn::Yielded;
            auto id=propagating_external_callback
                ?runtime_.scheduler().pop_next_in_scope(
                    external_callback_listener_scopes_[external_callback_listener_scope_index_],error)
                :selected_scope
                    ?runtime_.scheduler().pop_next_in_scope(*selected_scope,error)
                    :runtime_.scheduler().pop(error);
            if(!id){
                if(!error.empty()){error="pop: "+error;return std::nullopt;}
                if(propagating_external_callback){
                    if(runtime_.scheduler().scope_has_active_jobs(
                        external_callback_listener_scopes_[external_callback_listener_scope_index_]))
                        return Turn::Waiting;
                    ++external_callback_listener_scope_index_;
                    continue;
                }
                if(selected_scope)return runtime_.scheduler().scope_has_active_jobs(*selected_scope)
                    ?Turn::Waiting:Turn::Complete;
                return idle_turn(runtime_.scheduler().has_parked_effects());
            }
            for(;;){
                ComponentCostProfile::Scope dispatch_scope(runtime_.cost_profile(), ComponentCostProfile::Phase::Dispatch);
                ComponentCostProfile::FunctionTurn function_turn(runtime_.cost_profile());
                if (runtime_.cost_profile())
                    function_turn.select(runtime_.scheduler().function_for_turn(*id));
                const bool trace_advance = vj::runtime::startup_trace_process_enabled();
                const auto advance_started = trace_advance
                    ? std::chrono::steady_clock::now()
                    : std::chrono::steady_clock::time_point{};
                auto step=runtime_.scheduler().advance_with_effect(
                    *id,quantum,effects,error,native_yield_signal);
                if (trace_advance) {
                    vj::runtime::startup_trace_process_event(
                        "cpp.scheduler.advance",
                        std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - advance_started).count());
                }
                if(!step){if(!error.empty())error="advance: "+error;return std::nullopt;}
                if(step->external_effect_parked)break;
                if(!step->boundary){
                    if(step->finished || step->failure!=ComponentTaskStore::FailureKind::None){
                        // The scheduler has already settled and retired this
                        // root. Failure remains isolated from its ready peers.
                        if(step->uncaught_exception_handler_failure){
                            error=error.empty()?"uncaughtException listener threw":
                                "uncaughtException listener threw: "+error;
                            terminal_error_=error;
                            return std::nullopt;
                        }
                        if(step->fire_and_forget_callback && step->uncaught_exception){
                            std::vector<ComponentTaskStore::Scope> listener_scopes;
                            if(!dispatch_uncaught_exception(step->uncaught_exception,error,
                                stop_after_external_callback_failure?&listener_scopes:nullptr)){
                                if(error.empty())error="uncaughtException dispatch failed";
                                terminal_error_=error;
                                return std::nullopt;
                            }
                            if(!external_callback_failure_){
                                external_callback_failure_=ExternalCallbackFailure{
                                    step->uncaught_exception};
                                if(stop_after_external_callback_failure){
                                    external_callback_listener_scopes_=std::move(listener_scopes);
                                    external_callback_listener_scope_index_=0;
                                }
                            }
                            break;
                        }
                        if(step->synchronous_root_failure){
                            publish_terminal(*id,step->failure,error,step->uncaught_exception);
                            break;
                        }
                        if(step->uncaught_exception &&
                           !dispatch_uncaught_exception(step->uncaught_exception,error)){
                            if(error.empty())error="uncaughtException dispatch failed";
                            terminal_error_=error;
                            return std::nullopt;
                        }
                        publish_terminal(*id,step->failure,error);
                        break;
                    }
                    if(runtime_.scheduler().cleanup_requeued(*id))break;
                    return Turn::Complete;
                }
                const auto boundary=*step->boundary;
                if (runtime_.cost_profile()) {
                    unsigned action=UINT32_MAX;
                    switch (boundary.action) {
                        case ComponentJobFrames::Action::Yield: action=0; break;
                        case ComponentJobFrames::Action::Await: action=1; break;
                        case ComponentJobFrames::Action::Return: action=2; break;
                        case ComponentJobFrames::Action::Effect: action=3; break;
                        case ComponentJobFrames::Action::ManagedCall:
                        case ComponentJobFrames::Action::IndirectCall: break;
                        case ComponentJobFrames::Action::Continue:
                        case ComponentJobFrames::Action::Raise:
                        case ComponentJobFrames::Action::RunCleanup: break;
                        case ComponentJobFrames::Action::NextTick: action=4; break;
                        case ComponentJobFrames::Action::ExternalCallback: action=5; break;
                    }
                    if (action!=UINT32_MAX) runtime_.cost_profile()->record_boundary_action(action,boundary.steps,boundary.function);
                }
                if(boundary.action==ComponentJobFrames::Action::Yield ||
                   boundary.action==ComponentJobFrames::Action::NextTick ||
                   boundary.action==ComponentJobFrames::Action::ExternalCallback){
                    // The scheduler already queued this exact slot at the
                    // tail. Renewing its allowance here starves host I/O,
                    // disconnects and shutdown even when native quotas work.
                    return Turn::Yielded;
                }
                if(boundary.action==ComponentJobFrames::Action::Continue){
                    if(host_wake_pending && host_wake_pending(host_wake_context)){
                        if(!runtime_.scheduler().yield_to_host(*id,error))return std::nullopt;
                        return Turn::Yielded;
                    }
                    continue;
                }
                if(boundary.action==ComponentJobFrames::Action::Effect){
                    ComponentCostProfile::Scope boundary_scope(runtime_.cost_profile(), ComponentCostProfile::Phase::Boundary);
                    bool settled=false,retry=false;
                    const bool effect_ok=complete(*id,boundary,error,settled,false,&retry);
                    if(!effect_ok)return std::nullopt;
                    if(!error.empty())return std::nullopt;
                    if(settled)break;
                    if(host_wake_pending && host_wake_pending(host_wake_context)){
                        if(!runtime_.scheduler().yield_to_host(*id,error))return std::nullopt;
                        return Turn::Yielded;
                    }
                    continue;
                }
                if(boundary.action==ComponentJobFrames::Action::Return){
                    // The runtime scheduler settles Return in its own turn.
                    // A second finisher here would conceal a protocol breach.
                    error="product scheduler exposed an unsettled Return boundary";
                    return std::nullopt;
                }
                break;
            }
        }
    }
    std::optional<ExternalCallbackFailure> take_external_callback_failure(
        bool preserve_listener_scopes=false) {
        auto failure=std::exchange(external_callback_failure_,{});
        if(failure){
            if(preserve_listener_scopes){
                external_callback_failure_delivered_=true;
            }else{
                external_callback_listener_scopes_.clear();
                external_callback_listener_scope_index_=0;
                external_callback_failure_delivered_=false;
            }
        }
        return failure;
    }
};

} // namespace vj::engine::cpp
