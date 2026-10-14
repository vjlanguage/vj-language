#pragma once

#include "vj/component_collection.hpp"
#include "vj/component_job_runtime.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <chrono>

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
    using Terminal = std::function<void(Id, ComponentTaskStore::FailureKind)>;
private:
    struct CombinedRoots {
        const RootSource* primary;
        const RootSource* supplemental;
        const RootSource* construction;
    };
    static bool enumerate_combined_roots(const void* context, RootSink sink, void* sink_context, std::string& error) {
        const auto& roots = *static_cast<const CombinedRoots*>(context);
        return enumerate_root_sources(roots.primary, sink, sink_context, error) &&
            (!roots.supplemental || enumerate_root_sources(roots.supplemental, sink, sink_context, error)) &&
            (!roots.construction || enumerate_root_sources(roots.construction, sink, sink_context, error));
    }
    ComponentJobRuntime& runtime_;
    HttpEffect http_effect_;
    Terminal terminal_;
    const RootSource* supplemental_roots_ = nullptr;
    std::string terminal_error_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false;
    bool collect(std::string& error){
        auto globals=runtime_.roots()->root_source();
        // Programs without module globals do not materialize a module state.
        // Keep the root chain valid in that case instead of dereferencing an
        // optional owner merely to perform collection.
        auto module=runtime_.module() ? runtime_.module()->root_source(&globals) : globals;
        auto jobs=runtime_.scheduler().root_source(&module);
        ComponentJobScheduler::CollectionLease job_lease(runtime_.scheduler());
        std::unique_ptr<ComponentModuleState::CollectionLease> module_lease;
        if(runtime_.module())module_lease=std::make_unique<ComponentModuleState::CollectionLease>(*runtime_.module());
        auto frozen=ConstructionRoots::freeze(runtime_.roots(),error);
        if(!frozen)return false;
        const auto construction = frozen->root_source();
        const CombinedRoots combined{&jobs,supplemental_roots_,&construction};
        const RootSource all_roots{nullptr,&combined,enumerate_combined_roots};
        return ComponentCollector::collect(*runtime_.heap(),runtime_.tasks().get(),&all_roots,error,runtime_.environments().get());
    }

    bool complete(Id id,const ComponentJobFrames::Boundary& boundary,std::string& error,
        bool& settled,bool in_turn=false,bool* retry_turn=nullptr){
        settled=false;
        if (retry_turn) *retry_turn=false;
        const auto body_owner=runtime_.scheduler().body_for_turn(id,error);
        const auto plan=runtime_.scheduler().plan_for_turn(id,error);
        if(!body_owner || !plan) return false;
        if(boundary.function>=runtime_.program()->functions().size()){
            error="job boundary has no admitted function identity";return false;
        }
        const auto& layout=*plan;
        if(!body_owner){error="job boundary has no executable body";return false;}
        const auto& body=*body_owner;
        if(boundary.instruction>=body.instructions.size() || boundary.instruction>=layout.operations.size()){
            error="job boundary instruction is outside its admitted body";return false;
        }
        const auto& op=body.instructions[boundary.instruction];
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
            op.host_function_ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::HttpServe))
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
        ComponentCostProfile::Scope host_scope(runtime_.cost_profile(), profile_phase, boundary.function);
        if(ComponentJobOperations::requires_allocation(operation)){
            auto completed=in_turn
                ? runtime_.scheduler().complete_allocating_kernel_in_turn(id,error)
                : runtime_.scheduler().complete_allocating_kernel(id,error);
            if(!completed)return false;
            if(*completed==ComponentJobFrames::KernelCompletion::NeedsCollection){
                if(in_turn){error.clear();if(retry_turn)*retry_turn=true;return false;}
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
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST &&
                instruction.host_module_index==vj_http_host_module &&
                instruction.host_function_ordinal==static_cast<std::uint32_t>(VJCompilerHostIdentity::HttpServe)){
                if(!http_effect_){detail="HTTP effect has no replacement coordinator";return false;}
                return http_effect_(id,boundary.function,instruction,admitted,access,detail);
            }
            if(instruction.opcode==VJ_CPP_OPCODE_CALL_HOST &&
                (instruction.host_module_index==variant_runtime_module || instruction.host_module_index==optional_runtime_module))
                return runtime_.aggregate().execute(operation,access,detail);
            if(instruction.opcode==VJ_CPP_OPCODE_HOST_FUNCTION_ID || instruction.opcode==VJ_CPP_OPCODE_CALL_HOST || instruction.opcode==VJ_CPP_OPCODE_CALL_INDIRECT)
                return runtime_.host().complete_job_effect(boundary.function,instruction,admitted,access,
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
            return runtime_.aggregate().execute(operation,access,detail);
        },error,&settled_failure);
        if(!completed && settled_failure!=ComponentTaskStore::FailureKind::None){
            // The scheduler has already settled and released this slot. The
            // terminal owner must still receive the original identity so an
            // HTTP request can be rejected in isolation instead of turning a
            // handler failure into a coordinator failure.
            terminal_error_=error;
            if(terminal_)terminal_(id,settled_failure);
            settled=true;
            return true;
        }
        if(!completed){
            if(error.empty())error="effect completion settled a failed scheduler job";
        }
        return completed;
    }

public:
    ComponentJobPump(ComponentJobRuntime& runtime,HttpEffect http_effect={},Terminal terminal={},const RootSource* supplemental_roots=nullptr)
        :runtime_(runtime),http_effect_(std::move(http_effect)),terminal_(std::move(terminal)),supplemental_roots_(supplemental_roots){}
    ComponentJobPump(const ComponentJobPump&)=delete;
    ComponentJobPump& operator=(const ComponentJobPump&)=delete;
    ~ComponentJobPump(){if(thread_!=std::this_thread::get_id() || busy_)std::terminate();}
    const std::string& terminal_error() const noexcept { return terminal_error_; }

    // Collect at a quiescent product boundary before admitting another root.
    // This keeps stale values from a completed synchronous job out of the
    // next activation's capacity budget.
    bool collect_now(std::string& error) {
        return collect(error);
    }

    bool collect_if_due(std::string& error) {
        if (runtime_.heap()->collection_due(error) || runtime_.tasks()->collection_due(error) ||
            runtime_.environments()->collection_due(error)) return collect(error);
        return error.empty();
    }

    bool pump(std::uint64_t quantum,std::string& error){
        error.clear();
        if(thread_!=std::this_thread::get_id() || busy_ || !quantum){
            error="job pump requires its idle owner thread and positive quantum";return false;
        }
        struct Busy{bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;}} guard(busy_);
        // Native services are producers owned by the same execution domain as
        // the scheduler. Drain them before consuming wake notifications so a
        // completed database/filesystem/timer Task is published before the
        // next job attempts to borrow its result or capability.
        if(!runtime_.host().drain_native(error)){
            if(!error.empty())error="native: "+error;
            return false;
        }
        ComponentJobScheduler::EffectHandler effects=[&](Id effect_id,const ComponentJobFrames::Boundary& boundary,
            std::string& detail,bool& settled,bool& retry){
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
                return false;
            }
            auto id=runtime_.scheduler().pop(error);if(!id){if(!error.empty())error="pop: "+error;return error.empty();}
            for(;;){
                ComponentCostProfile::Scope dispatch_scope(runtime_.cost_profile(), ComponentCostProfile::Phase::Dispatch);
                ComponentCostProfile::FunctionTurn function_turn(runtime_.cost_profile());
                if (runtime_.cost_profile())
                    function_turn.select(runtime_.scheduler().function_for_turn(*id));
                const auto advance_started = std::chrono::steady_clock::now();
                auto step=runtime_.scheduler().advance_with_effect(*id,quantum,effects,error);
                if (vj::runtime::startup_trace_process_enabled()) {
                    vj::runtime::startup_trace_process_event(
                        "cpp.scheduler.advance",
                        std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - advance_started).count());
                }
                if(!step){if(!error.empty())error="advance: "+error;return false;}
                if(!step->boundary){
                    if(step->finished){
                        terminal_error_=error;
                        if(terminal_)terminal_(*id,step->failure);
                        break;
                    }
                    if(step->failure!=ComponentTaskStore::FailureKind::None){
                        // The scheduler's diagnostic describes the rejected
                        // job.  It is not a pump failure: the product
                        // terminal owner may turn a request rejection into a
                        // normal HTTP 500 response and keep serving peers.
                        terminal_error_=error;
                        if(terminal_)terminal_(*id,step->failure);
                        break;
                    }
                    return true;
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
                        case ComponentJobFrames::Action::Continue: break;
                    }
                    if (action!=UINT32_MAX) runtime_.cost_profile()->record_boundary_action(action,boundary.steps,boundary.function);
                }
                if(boundary.action==ComponentJobFrames::Action::Continue)continue;
                if(boundary.action==ComponentJobFrames::Action::Effect){
                    ComponentCostProfile::Scope boundary_scope(runtime_.cost_profile(), ComponentCostProfile::Phase::Boundary);
                    bool settled=false,retry=false;
                    const bool effect_ok=complete(*id,boundary,error,settled,false,&retry);
                    if(!effect_ok)return false;
                    if(!error.empty())return false;
                    if(settled)break;
                    continue;
                }
                if(boundary.action==ComponentJobFrames::Action::Return){
                    if(!runtime_.scheduler().finish(*id,error).has_value())return false;
                    if(terminal_)terminal_(*id,ComponentTaskStore::FailureKind::None);
                }
                break;
            }
        }
    }
};

} // namespace vj::engine::cpp
