#pragma once
#include "vj/thread_identity.hpp"
#include "vj/component_job_storage.hpp"
#include "vj/component_native_callable.hpp"
#include "vj/component_frame_layout.hpp"
#include "vj/component_reference_owner.hpp"
#include "vj/component_transfer.hpp"
#include "vj/component_call_site.hpp"
#include "vj/checked_component_program.hpp"
#include "vj/component_execution_tiers.hpp"
#include "vj/component_value_access.hpp"
#include "vj/component_job_operations.hpp"
#include "vj/component_module_state.hpp"
#include "vj/component_environment_store.hpp"
#include "vj/component_task_store.hpp"
#include "vj/component_dynamic_cast.hpp"
#include "vj/component_inline_host.hpp"
#include "vj/component_cost_profile.hpp"
#include "vj/component_borrowed_value_workspace.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/component_cleanup_stack.hpp"
#include "vj/runtime/startup_trace_impl.hpp"
#include <exception>
#include "vj/component_value_walk.hpp"
#include "vj/root_source.hpp"
#include <algorithm>
#include <array>
#include <cstring>
#include <functional>
#include <new>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <deque>
namespace vj::engine::cpp {
// Typed job owner for scheduler frames, capture transfer, and result escape.
// ComponentJobScheduler owns these frames for every admitted product job; no
// legacy execution frame or scalar backend is part of this ownership model.
class ComponentJobFrames final {
    friend class ComponentJobScheduler;
public:
    enum class Action { Yield, Effect, ManagedCall, IndirectCall, Await, Return, Continue, Raise, RunCleanup, NextTick, ExternalCallback };
    enum class KernelCompletion { Completed, NeedsCollection };
    enum class ReadyAwait { Pending, Completed, Failed };
    class AsyncPreparation;
    class NativeHandoffSites {
        friend class ComponentJobFrames;
        std::vector<std::vector<std::uint8_t>> sites;
        std::uint64_t refreshed_epoch = UINT64_MAX;
    public:
        NativeHandoffSites() = default;
    };
    struct ManagedCallRequest {
        std::uint32_t direct_site=UINT32_MAX;
        std::uint32_t target_function=UINT32_MAX;
        std::optional<CheckedFunctionId> target_identity;
    };
    struct Boundary {
        Action action;std::uint32_t instruction;std::optional<std::uint32_t> result;
        std::uint64_t steps;std::uint32_t function=UINT32_MAX;
        std::optional<ManagedCallRequest> managed_call;
        std::optional<VjValue> next_tick_callback;
        std::uint32_t next_tick_signature=0;
        bool next_tick_wait=false;
        bool external_completion_await=false;
    };
    class Handle final {
        friend class ComponentJobFrames;
        friend class ComponentJobScheduler;
        ComponentJobStorage::Handle memory_;
        ComponentJobStorage* storage_;
        std::size_t slot_;
        Handle(ComponentJobStorage::Handle memory,ComponentJobStorage* storage,std::size_t slot):memory_(memory),storage_(storage),slot_(slot){}
    public:
        Handle(const Handle&)=default;
        Handle& operator=(const Handle&)=default;
    };
private:
    enum class Phase { Running, Calling, Failed };
    struct Incoming {
        Handle parent;
        std::shared_ptr<const ComponentCallSite> site;
        std::shared_ptr<const ComponentCallTarget> target;
        std::uint64_t epoch;
        const DirectResult* direct_result = nullptr;
        bool forward_through_parent = false;
    };
    struct Waiting {
        VjValue task;std::shared_ptr<ComponentReadyQueue::Token> notification;
        // The suspension site is authenticated once before the notification
        // is published.  Resumption consumes this immutable descriptor rather
        // than rediscovering the body terminator and resume operation through
        // the generic function tables on every completion.
        std::uint32_t await_value=UINT32_MAX;
        std::uint32_t resume_block=UINT32_MAX;
        std::uint32_t resume_instruction=UINT32_MAX;
        std::uint32_t result_value=UINT32_MAX;
        std::uint32_t result_type=VJ_CPP_SCALAR_VOID;
        std::uint32_t result_type_index=0;
        Waiting(VjValue value,std::shared_ptr<ComponentReadyQueue::Token> token,
            std::uint32_t await,std::uint32_t resume,std::uint32_t instruction,
            std::uint32_t result,std::uint32_t type,std::uint32_t type_index)
            :task(value),notification(std::move(token)),await_value(await),resume_block(resume),
             resume_instruction(instruction),result_value(result),result_type(type),result_type_index(type_index){}
        Waiting(const Waiting&)=delete;
        Waiting(Waiting&&)=default;
        ~Waiting(){if(notification){std::string error;if(!notification->cancel(error))std::terminate();}}
    };
    struct Producer {
        Handle frame;VjValue task;std::unique_ptr<ComponentTaskStore::Resolver> resolver;
        std::shared_ptr<ConstructionRoots> roots;std::uint32_t completion_shape;bool settled=false;
        Producer(Handle root,ComponentTaskStore::Publication publication,std::shared_ptr<ConstructionRoots> domain,std::uint32_t shape)
            :frame(root),task(publication.task),resolver(std::move(publication.resolver)),roots(std::move(domain)),completion_shape(shape){}
        Producer(const Producer&)=delete;
        Producer(Producer&&)=default;
        ~Producer(){if(resolver && !settled){std::string error;if(!resolver->cancel(error))std::terminate();}}
    };
    struct Execution {
        struct CleanupCursor final {
            std::uint32_t site_identity=UINT32_MAX,body_function=UINT32_MAX,
                body_block=UINT32_MAX,parent_block=UINT32_MAX;
            std::uint64_t registration=UINT64_MAX;
            std::uint32_t block=UINT32_MAX,instruction=0,predecessor=UINT32_MAX;
            bool entered=false,active=false;
            std::uint32_t saved_block=UINT32_MAX,saved_instruction=0,saved_predecessor=UINT32_MAX;
            bool saved_entered=false,saved_returned=false;
            std::optional<Boundary> saved_pending;
            std::optional<ComponentTaskStore::Failure> saved_failure;
        };
        const CheckedComponentProgram* program;std::uint32_t function,block;
        Execution(const CheckedComponentProgram* owner,std::uint32_t function_id,std::uint32_t entry)
            :program(owner),function(function_id),block(entry) {}
        std::uint32_t predecessor=UINT32_MAX,instruction=0;bool entered=false,returned=false;
        bool tier_decided=false,use_native=false,use_jit=false,use_optimized=false,use_trace=false;
        ComponentNativeFallback native_fallback;
        ComponentNativeCursor native_position() const noexcept {
            return {block,instruction,predecessor,entered ? 1u : 0u};
        }
        // Trace admission is checked when the owner epoch or native cursor
        // changes. This keeps region selection cursor-specific without
        // repeating threshold probes on an unchanged scheduler quantum.
        bool trace_promotion_checked=false;
        bool trace_promotion_native=false;
        std::uint32_t trace_cursor_block=UINT32_MAX;
        std::uint32_t trace_cursor_instruction=UINT32_MAX;
        std::uint64_t tier_epoch=0;
        std::uint64_t function_tier_epoch=0;
        std::optional<Boundary> pending;
        std::optional<ComponentTaskStore::Failure> failure;
        bool allocation_retry=false;
        std::optional<Waiting> waiting;
        // Cleanup registration is owned by the activation and survives an
        // await until the scheduler has joined every registered region.
        ComponentCleanupStack cleanup;
        // Once runtime cleanup execution is wired, this cursor becomes the
        // sole continuation authority for a cleanup body across await.
        std::optional<CleanupCursor> cleanup_cursor;
        std::vector<CleanupCursor> suspended_cleanups;
        // Stable package identity for this activation. The local index remains
        // an execution-image lookup, while the identity authenticates its
        // package owner across frame and tier transitions.
        std::optional<CheckedFunctionId> identity;
        // The body is immutable after the first authenticated entry. Pin it
        // to this activation so scheduler turns do not repeat package-owner
        // lookup across effects or awaits.
        std::shared_ptr<const CheckedFunctionTables> body_owner;
        // The function plan is immutable after admission. Pin it to the
        // activation so each scheduler turn does not repeat the plan gate.
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        // The package/function identity is authenticated once for this
        // immutable activation. Await continuations revisit the same frame;
        // retaining the proof avoids turning every resume into admission.
        mutable bool identity_authenticated=false;
        // The immutable program/function/plan/body/layout relationship is
        // authenticated once per activation. Resumes still validate mutable
        // cursor and lifecycle state, but do not repeat this proof.
        bool contract_authenticated=false;
        // A direct call site is immutable after checked admission. Keep the
        // published native call plan on this activation so hot loops do not
        // repeat the function-plan and call-site publication gates. The cache
        // is activation-local; a new frame or retired generation starts cold.
        std::uint32_t native_call_plan_instruction=UINT32_MAX;
        std::shared_ptr<const CheckedComponentProgram::NativeCallPlan> native_call_plan;
    };
    struct Record {
        ComponentJobStorage::Handle memory;ComponentJobStorage* storage=nullptr;std::shared_ptr<const ComponentFrameLayout> layout;
        Phase phase=Phase::Running;std::uint64_t sequence=0,pending=0;std::optional<Incoming> incoming;std::optional<Execution> execution;
        mutable std::optional<RootLiveSet> cleanup_live;
        std::optional<Producer> producer;
        // Dense by checked value id. Non-null entries alias immutable caller
        // parameter words; the caller frame stays live below this record.
        std::span<const std::uint64_t*> borrowed_values;
    };
    // Both native activation contexts borrow the same checked slots. Keep
    // local-copy authentication and staged publication at one boundary.
    static ComponentNativeHelperStatus transfer_native_local(
        const ComponentOperationPlan& operation,
        const CheckedComponentProgram::FunctionPlan& function,
        const CheckedFunctionTables* body, std::uint32_t instruction,
        ComponentValueAccess& access, std::string& error) {
        const auto index = operation.instruction();
        if (!body || function.body_owner.get() != body ||
            index >= body->instructions.size() || index >= function.operations.size() ||
            &operation != &function.operations[index] || operation.frame() != function.frame.get() ||
            instruction != index) {
            error = "native local copy differs from its active checked operation";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto& op = body->instructions[index];
        if (op.opcode != VJ_CPP_OPCODE_LOAD_LOCAL && op.opcode != VJ_CPP_OPCODE_STORE_LOCAL)
            return ComponentNativeHelperStatus::Handoff;
        if (op.local_slot >= function.shared_locals.size()) {
            error = "native local copy is outside its checked local table";
            return ComponentNativeHelperStatus::Rejected;
        }
        if (function.shared_locals[op.local_slot]) return ComponentNativeHelperStatus::Handoff;
        const ComponentTransfer move{
            op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? op.result : function.local_base + op.local_slot,
            op.opcode == VJ_CPP_OPCODE_LOAD_LOCAL ? function.local_base + op.local_slot : op.left};
        return access.parallel({&move, 1}, error) ? ComponentNativeHelperStatus::Success
            : ComponentNativeHelperStatus::Rejected;
    }
    // Lexical machine borrow of an existing checked child frame. The frame
    // remains the scheduler/root owner across a native yield or handoff.
    struct NativeMachineContext {
        ComponentValueAccess* access = nullptr;
        ComponentJobOperations* operations = nullptr;
        const CheckedFunctionTables* body = nullptr;
        const CheckedComponentProgram::FunctionLayout* layout = nullptr;
        std::string* error = nullptr;
        std::exception_ptr* exception = nullptr;
        std::uint32_t function = UINT32_MAX;
        ComponentCostProfile* profile = nullptr;
        ComponentNativeCursor* cursor = nullptr;
        ComponentJobFrames* frames = nullptr;
        Handle caller;
        std::uint64_t* remaining = nullptr;
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;

        static bool admitted(const NativeMachineContext& context,
            const ComponentOperationPlan* operation) noexcept {
            if (!operation || !context.layout || !context.body ||
                operation->instruction() >= context.layout->operations.size() ||
                operation->instruction() >= context.body->instructions.size()) return false;
            return &context.layout->operations[operation->instruction()] == operation;
        }

        static ComponentNativeHelperStatus synchronous(void* opaque,
            const ComponentOperationPlan* operation) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (context.profile) context.profile->record_native_machine_helper_entry(context.function,false);
                if (!context.access || !context.error || !context.cursor)
                    return ComponentNativeHelperStatus::Rejected;
                if (!admitted(context, operation)) {
                    *context.error = "machine operation is outside its admitted function";
                    return ComponentNativeHelperStatus::Rejected;
                }
                const auto report = [&](ComponentNativeHelperStatus status) {
                    if (status == ComponentNativeHelperStatus::Rejected) {
                        ComponentFrameLayout::diagnostic_diff(operation->frame());
                        *context.error = "[operation_frame=" + std::to_string(reinterpret_cast<std::uintptr_t>(operation->frame())) +
                            ", access_frame=" + std::to_string(reinterpret_cast<std::uintptr_t>(context.access->layout().get())) +
                            ", operation_ranges=" + std::to_string(reinterpret_cast<std::uintptr_t>(operation->frame()->ranges().values.data())) +
                            ", operation_range_shape=" + std::to_string(operation->result() < operation->frame()->ranges().values.size() ? operation->frame()->ranges().values[operation->result()].shape : UINT32_MAX) +
                            ", access_range_shape=" + std::to_string(operation->result() < context.access->layout()->ranges().values.size() ? context.access->layout()->ranges().values[operation->result()].shape : UINT32_MAX) + "] " + *context.error +
                            " [machine_function=" + std::to_string(context.function) +
                            ", operation=" + std::to_string(operation->instruction()) +
                            ", kind=" + std::to_string(static_cast<unsigned>(operation->kind())) +
                            ", result=" + std::to_string(operation->result()) +
                            ", shape=" + std::to_string(operation->result_shape()) + "]";
                    }
                    return status;
                };
                if (operation->kind() == ComponentOperationPlan::Kind::Boundary) {
                    return report(transfer_native_local(*operation, *context.layout, context.body,
                        context.cursor->instruction, *context.access, *context.error));
                }
                if (!context.operations) {
                    if (context.profile) context.profile->record_native_machine_handoff_path(context.function,1);
                    return ComponentNativeHelperStatus::Handoff;
                }
                if (operation->requires_allocation()) {
                    ComponentCostProfile::Scope allocation_scope(context.profile,
                        ComponentJobFrames::allocation_phase(*operation), context.function);
                    ComponentCostProfile::Scope kernel_scope(context.profile,
                        ComponentCostProfile::Phase::NativeKernel, context.function);
                    const auto status=context.operations->execute_bounded_allocation(
                        *operation, *context.access, *context.error,context.plan);
                    if (status==ComponentNativeHelperStatus::Handoff && context.profile)
                        context.profile->record_native_machine_handoff_path(context.function,2);
                    return report(status);
                }
                if (context.operations->supports_borrowed_kernel(*operation)) {
                    ComponentCostProfile::Scope kernel_scope(context.profile,
                        ComponentCostProfile::Phase::NativeKernel, context.function);
                    return report(context.operations->execute_native_admitted(*operation, *context.access, *context.error,context.plan)
                        ? ComponentNativeHelperStatus::Success
                        : ComponentNativeHelperStatus::Rejected);
                }
                // Reference-bearing operations without the bounded helper
                // contract return to the managed frame before publication.
                if (context.profile) context.profile->record_native_machine_handoff_path(context.function,3);
                return ComponentNativeHelperStatus::Handoff;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus synchronous_batch(void* opaque,
            const ComponentOperationPlan* first, std::uint64_t count) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (context.profile)
                    context.profile->record_native_machine_helper_entry(context.function, false);
                if (!first || count == 0 || !context.layout || !context.body ||
                    !context.access || !context.error) {
                    if (context.error) *context.error = "machine operation batch lacks its admitted owner";
                    return ComponentNativeHelperStatus::Rejected;
                }
                const auto& operations = context.layout->operations;
                const auto begin = reinterpret_cast<std::uintptr_t>(operations.data());
                const auto end = begin + operations.size() * sizeof(ComponentOperationPlan);
                const auto address = reinterpret_cast<std::uintptr_t>(first);
                if (operations.empty() || address < begin || address >= end ||
                    (address - begin) % sizeof(ComponentOperationPlan) != 0) {
                    *context.error = "machine operation batch is outside its admitted function";
                    return ComponentNativeHelperStatus::Rejected;
                }
                const auto offset = (address - begin) / sizeof(ComponentOperationPlan);
                if (count > operations.size() - offset || offset > context.body->instructions.size() ||
                    count > context.body->instructions.size() - offset) {
                    *context.error = "machine operation batch exceeds its admitted function";
                    return ComponentNativeHelperStatus::Rejected;
                }
                if (!context.operations) {
                    if (context.profile)
                        context.profile->record_native_machine_handoff_path(context.function, 1);
                    return ComponentNativeHelperStatus::Handoff;
                }
                // Preflight the whole range before publishing any result. A
                // borrowed batch may only run checked, nonallocating kernels;
                // allocation, host effects, and unsupported kernels return to
                // the checked cursor before the first operation executes.
                ComponentCostProfile::Scope kernel_scope(context.profile,
                    ComponentCostProfile::Phase::NativeKernel, context.function);
                for (std::uint64_t index = 0; index < count; ++index) {
                    const auto& operation = operations[offset + index];
                    if (&operation != first + index || operation.function() != context.function ||
                        operation.instruction() != offset + index) {
                        *context.error = "machine operation batch differs from its admitted function";
                        return ComponentNativeHelperStatus::Rejected;
                    }
                    if (operation.kind() == ComponentOperationPlan::Kind::Boundary ||
                        !operation.nonallocating() ||
                        !context.operations->supports_borrowed_kernel(operation)) {
                        if (context.profile)
                            context.profile->record_native_machine_handoff_path(context.function, 3);
                        return ComponentNativeHelperStatus::Handoff;
                    }
                }
                for (std::uint64_t index = 0; index < count; ++index) {
                    if (!context.operations->execute_native_admitted(operations[offset + index],
                            *context.access, *context.error,context.plan)) {
                        *context.error += " [batch_function=" + std::to_string(context.function) +
                            ", instruction=" + std::to_string(offset + index) + "]";
                        return ComponentNativeHelperStatus::Rejected;
                    }
                }
                return ComponentNativeHelperStatus::Success;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus direct(void* opaque,
            std::uint32_t instruction, std::uint32_t target) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.access || !context.remaining || !context.error)
                return ComponentNativeHelperStatus::Handoff;
            try {
                std::uint32_t resolved_target = UINT32_MAX;
                const auto status = context.frames->run_native_direct_call(
                    context.caller, instruction, target, *context.remaining,
                    *context.access, *context.error, resolved_target);
                if (status == ComponentNativeHelperStatus::Activation && context.cursor)
                    context.cursor->instruction = instruction + 1;
                return status;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus indirect(void* opaque,
            std::uint32_t instruction) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.access || !context.error)
                return ComponentNativeHelperStatus::Handoff;
            try {
                const auto status = context.frames->run_native_indirect_call(
                    context.caller, instruction, *context.access, *context.error);
                if (status == ComponentNativeHelperStatus::Activation && context.cursor)
                    context.cursor->instruction = instruction + 1;
                return status;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus closure(void* opaque,
            std::uint32_t instruction) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            if (!context.frames || !context.error || !context.cursor ||
                context.cursor->instruction != instruction) {
                if (context.error) *context.error = "machine closure differs from its current admitted instruction";
                return ComponentNativeHelperStatus::Rejected;
            }
            try {
                return context.frames->complete_native_closure_impl(
                    context.caller, instruction, *context.error);
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus reference(void* opaque,
            std::uint32_t value,std::uint64_t word) noexcept {
            auto& context=*static_cast<NativeMachineContext*>(opaque);
            try {
                if (context.access && context.error &&
                    context.access->publish_reference(value,word,*context.error))
                    return ComponentNativeHelperStatus::Success;
                if (context.error) {
                    *context.error += " [native_reference_function=" + std::to_string(context.function) +
                        ", value=" + std::to_string(value) + "]";
                }
                return ComponentNativeHelperStatus::Rejected;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus parallel(void* opaque,
            const ComponentTransfer* moves, std::uint64_t count) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!context.access || !context.layout || !context.cursor ||
                    context.cursor->block >= context.layout->block_indices.size())
                    return ComponentNativeHelperStatus::Rejected;
                const auto block_index = context.layout->block_indices[context.cursor->block];
                if (block_index >= context.layout->blocks.size())
                    return ComponentNativeHelperStatus::Rejected;
                const auto& incoming = context.layout->blocks[block_index].incoming;
                const auto found = incoming.find(context.cursor->predecessor);
                if (found == incoming.end() || found->second.data() != moves || found->second.size() != count)
                    return ComponentNativeHelperStatus::Rejected;
                static const ComponentAdmittedExecutionKey admitted_key;
                return context.access->parallel_admitted(
                    {moves, static_cast<std::size_t>(count)}, admitted_key, *context.error)
                    ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }


        static ComponentNativeHelperStatus host(void* opaque,
            const ComponentOperationPlan* operation) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (context.profile) context.profile->record_native_machine_helper_entry(context.function,true);
                if (!context.access || !context.error || !context.cursor || !context.frames ||
                    !admitted(context, operation) || operation->instruction() != context.cursor->instruction) {
                    if (context.error) *context.error = "machine host operation is outside its active checked instruction";
                    return ComponentNativeHelperStatus::Rejected;
                }
                if (context.profile) context.profile->record_native_host_call();
                if (operation->kind() == ComponentOperationPlan::Kind::Boundary) {
                    return context.frames->execute_native_inline_host(context.function, *context.layout,
                        *context.body, context.cursor->instruction, *operation, *context.access, *context.error);
                }
                if (!context.operations) {
                    if (context.profile) context.profile->record_native_machine_handoff_path(context.function,1);
                    return ComponentNativeHelperStatus::Handoff;
                }
                ComponentNativeHelperStatus status = ComponentNativeHelperStatus::Handoff;
                if (operation->requires_allocation()) {
                    ComponentCostProfile::Scope allocation_scope(context.profile,
                        ComponentJobFrames::allocation_phase(*operation), context.function);
                    status = context.operations->execute_bounded_allocation(
                        *operation, *context.access, *context.error,context.plan);
                    if (status==ComponentNativeHelperStatus::Handoff && context.profile)
                        context.profile->record_native_machine_handoff_path(context.function,2);
                } else if (context.operations->supports_borrowed_kernel(*operation)) {
                    status = context.operations->execute_native_admitted(*operation, *context.access, *context.error,context.plan)
                        ? ComponentNativeHelperStatus::Success : ComponentNativeHelperStatus::Rejected;
                } else if (context.profile) {
                    context.profile->record_native_machine_handoff_path(context.function,3);
                }
                if (status == ComponentNativeHelperStatus::Success && context.profile)
                    context.profile->record_native_host_completion();
                return status;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

        static ComponentNativeHelperStatus global(void* opaque,
            std::uint32_t instruction) noexcept {
            auto& context = *static_cast<NativeMachineContext*>(opaque);
            try {
                if (!context.frames || !context.cursor || !context.body || !context.layout ||
                    !context.access || !context.error) {
                    if (context.error) *context.error = "machine global operation lacks its admitted owner";
                    return ComponentNativeHelperStatus::Rejected;
                }
                if (!context.frames->module_owner_) {
                    if (context.profile)
                        context.profile->record_native_machine_handoff_path(context.function, 1);
                    return ComponentNativeHelperStatus::Handoff;
                }
                if (context.cursor->instruction != instruction ||
                    instruction >= context.body->instructions.size() ||
                    instruction >= context.layout->operations.size()) {
                    *context.error = "machine global operation differs from its checked cursor";
                    return ComponentNativeHelperStatus::Rejected;
                }
                const auto& operation = context.layout->operations[instruction];
                const auto& checked = context.body->instructions[instruction];
                if (!admitted(context, &operation) || operation.function() != context.function ||
                    operation.instruction() != instruction ||
                    (checked.opcode != VJ_CPP_OPCODE_LOAD_GLOBAL &&
                     checked.opcode != VJ_CPP_OPCODE_STORE_GLOBAL)) {
                    *context.error = "machine global operation differs from its admitted instruction";
                    return ComponentNativeHelperStatus::Rejected;
                }
                return context.frames->module_owner_->execute(checked, *context.access, *context.error)
                    ? ComponentNativeHelperStatus::Success
                    : ComponentNativeHelperStatus::Rejected;
            } catch (...) {
                if (context.exception) *context.exception = std::current_exception();
                return ComponentNativeHelperStatus::Exception;
            }
        }

    };
    const std::thread::id thread_=current_thread_id();
    std::shared_ptr<const CheckedValueLayouts> shapes_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<const CheckedComponentProgram> program_owner_;
    std::shared_ptr<const ComponentExecutionTiers> tiers_owner_;
    std::shared_ptr<ComponentJobOperations> operations_owner_;
    ComponentInlineHost* inline_host_=nullptr;
    ComponentCostProfile* cost_profile_=nullptr;
    static ComponentCostProfile::Phase inline_host_phase(
        std::uint32_t module,std::uint32_t identity) noexcept {
        if(module==vj_http_host_module)
            return vj_http_coordinator_operation(identity)
                ? ComponentCostProfile::Phase::HttpOutput : ComponentCostProfile::Phase::HttpInput;
        if(module==vj_http_router_host_module)return ComponentCostProfile::Phase::HttpInput;
        if(module==vj_db_host_module)return ComponentCostProfile::Phase::Database;
        if(module==vj_fs_host_module || module==vj_fs_async_host_module)
            return ComponentCostProfile::Phase::Filesystem;
        if(module==vj_json_host_module){
            if(identity==static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonStringify) ||
               identity==static_cast<std::uint32_t>(VJCompilerHostIdentity::JsonStringifyValue))
                return ComponentCostProfile::Phase::JsonStringify;
            return ComponentCostProfile::Phase::JsonParse;
        }
        if(module==vj_crypto_host_module)return ComponentCostProfile::Phase::Crypto;
        if(module==vj_string_host_module || module==vj_url_host_module ||
           module==vj_bytes_host_module || module==vj_stdout_host_module ||
           module==vj_clock_host_module || module==vj_datetime_host_module ||
           module==vj_markdown_host_module)return ComponentCostProfile::Phase::StringHost;
        return ComponentCostProfile::Phase::OtherHost;
    }
    // Rooted and borrowed native activations share the existing inline host
    // owner. Unsupported leaves this exact checked instruction uncommitted.
    ComponentNativeHelperStatus execute_native_inline_host(std::uint32_t function,
        const CheckedComponentProgram::FunctionPlan& plan, const CheckedFunctionTables& body,
        std::uint32_t instruction, const ComponentOperationPlan& operation,
        ComponentValueAccess& access, std::string& error) {
        if (plan.body_owner.get() != &body || instruction >= body.instructions.size() ||
            instruction >= plan.operations.size() || &plan.operations[instruction] != &operation ||
            operation.instruction() != instruction || operation.function() != function ||
            operation.frame() != plan.frame.get() || access.layout().get() != plan.frame.get()) {
            error = "native inline host differs from its active checked operation";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto& host_instruction = body.instructions[instruction];
        const bool static_miss = host_instruction.opcode == VJ_CPP_OPCODE_CALL_HOST &&
            !component_inline_host_operation_supported(host_instruction.host_module_index,
                host_instruction.host_function_ordinal, host_instruction.opcode);
        if (inline_host_ && !static_miss) {
            ComponentCostProfile::Scope host_scope(cost_profile_,
                ComponentCostProfile::Phase::NativeHost, function);
            ComponentCostProfile::InlineHostEffect inline_effect(cost_profile_,
                inline_host_phase(host_instruction.host_module_index,host_instruction.host_function_ordinal),
                host_instruction.opcode == VJ_CPP_OPCODE_CALL_HOST
                    ? host_instruction.host_function_ordinal : UINT32_MAX);
            const auto result = inline_host_->try_execute_inline(function, host_instruction, body,
                operation, plan, access, error);
            if (result == ComponentInlineHostResult::Completed) {
                inline_effect.commit();
                if (cost_profile_) {
                    cost_profile_->record_native_host_completion();
                    if (host_instruction.opcode == VJ_CPP_OPCODE_CALL_HOST)
                        cost_profile_->record_host(host_instruction.host_function_ordinal);
                }
                return ComponentNativeHelperStatus::Success;
            }
            if (result == ComponentInlineHostResult::Failed) return ComponentNativeHelperStatus::Rejected;
            error.clear();
        }
        if (cost_profile_) {
            cost_profile_->record_native_host_handoff();
            cost_profile_->record_native_host_handoff_identity(
                host_instruction.host_module_index,host_instruction.host_function_ordinal);
        }
        return ComponentNativeHelperStatus::Handoff;
    }
    static ComponentCostProfile::Phase allocation_phase(const ComponentOperationPlan& operation) noexcept {
        switch(operation.kind()){
        case ComponentOperationPlan::Kind::ArrayBuild:return ComponentCostProfile::Phase::ArrayBuild;
        case ComponentOperationPlan::Kind::Literal:return ComponentCostProfile::Phase::Literal;
        case ComponentOperationPlan::Kind::String:return ComponentCostProfile::Phase::StringHost;
        default:return ComponentCostProfile::Phase::ArrayUpdate; // Includes append.
        }
    }

    std::shared_ptr<ComponentModuleState> module_owner_;
    std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> module_candidate_proof_;
    std::shared_ptr<ComponentEnvironmentStore> environment_owner_;
    std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> environment_candidate_map_;
    // Constructed only by the scheduler while its publication lease is held.
    // It authorizes one root already admitted before a concurrent retirement.
    struct CandidateRootAdmission final {
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> map;
        bool consumed=false;
        explicit CandidateRootAdmission(std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> value)
            :map(std::move(value)){}
        CandidateRootAdmission(const CandidateRootAdmission&)=delete;
        CandidateRootAdmission& operator=(const CandidateRootAdmission&)=delete;
        bool consume(const std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap>& value) noexcept {
            if(consumed || !map || map.get()!=value.get())return false;
            consumed=true;return true;
        }
    };
    std::shared_ptr<ConstructionRoots> environment_roots_;
    std::shared_ptr<ComponentTaskStore> task_owner_;
    std::shared_ptr<ConstructionRoots> roots_owner_;
    ComponentJobStorage storage_;
    // Suspended asynchronous continuations have a separate bounded arena.
    // They can outlive the synchronous request activation that created them;
    // sharing one arena made pending Tasks consume the caller's stack budget
    // and forced an avoidable scheduler-child fallback under load.
    ComponentJobStorage continuation_storage_;
    const std::size_t frame_limit_;
    // Cached admission facts for the native tier.  These are immutable after
    // the host/module bindings are installed; rebuilding the call graph at
    // every borrowed CALL_DIRECT would turn a static proof into runtime work.
    // Eligibility is a property of the authenticated program and its bound
    // host/module owners, not of one request activation. Share the immutable
    // decision cache across reusable jobs so a hot call site is not forced to
    // rebuild the same transitive native proof for every request.
    enum class NativeBudgetOwnership { Borrowed, Independent };
    std::shared_ptr<std::vector<std::uint8_t>> native_direct_eligibility_cache_;
    // A native operation handoff is deterministic for an authenticated
    // function/instruction pair: the native emitter cannot execute that
    // operation and the checked cursor owns its semantics. Retain that
    // negative fact across activations in a direct bitmap so a hot request
    // does not pay the same native-entry/deopt boundary on every invocation.
    // The table is allocated at admission, so the quantum loop remains
    // allocation-free. It never changes the checked fallback or deopt path.
    std::shared_ptr<NativeHandoffSites> native_operation_handoff_sites_;
    // Per-depth storage keeps borrowed alias tables reusable across sequential
    // calls. It is declared before frames_ so active frame spans are destroyed
    // before their backing workspace.
    ComponentBorrowedValueWorkspace borrowed_value_workspace_;
    // Frame records are borrowed by ComponentValueAccess while a native
    // direct call pushes a nested frame. A vector reallocation invalidates the
    // caller's layout reference and causes use-after-reallocation in the
    // nested return path. Deque growth keeps existing records stable while
    // preserving indexed handles and deepest-frame pop semantics.
    std::deque<Record> frames_;
    std::vector<std::uint64_t> traversal_;
    const std::atomic<bool>* native_yield_signal_ = nullptr;
    bool busy_=false,collecting_=false,enumerating_=false;
    struct Busy { bool& flag;explicit Busy(bool& value):flag(value){flag=true;}~Busy(){flag=false;} };
    bool enter(std::string& error,bool allow_busy=false)const{
        if(thread_!=current_thread_id() || (!allow_busy && busy_) || collecting_ || enumerating_){error="typed job frame operation requires its idle owner thread";return false;}return true;
    }
    bool valid(const Handle& handle,std::string& error)const{
        if(handle.slot_>=frames_.size() || !handle.storage_ ||
            frames_[handle.slot_].storage!=handle.storage_ ||
            !handle.storage_->contains(handle.memory_)){
            error="typed job frame handle is stale or foreign";return false;
        }
        return true;
    }
    bool validate_execution_identity(const Execution& execution,std::string& error) const {
        error.clear();
        if (execution.identity_authenticated) return true;
        if (!execution.program) return true;
        const auto& expected = execution.program->function_owner(execution.function);
        if (expected && (!execution.identity || *expected != *execution.identity)) {
            error = "job execution identity differs from its authenticated package owner";
            return false;
        }
        execution.identity_authenticated=true;
        return true;
    }
    const ValueRange* range(const ComponentFrameLayout& layout,std::uint32_t value,std::string& error)const{
        if(value>=layout.ranges().values.size() || layout.ranges().values[value].shape==UINT32_MAX){error="typed job value has no admitted range";return nullptr;}
        return &layout.ranges().values[value];
    }
    bool inline_value(const ComponentFrameLayout& layout,std::span<const std::uint64_t> words,
        std::uint32_t value,std::string& error)const{
        const auto binding=layout.binding_index(value);
        if(binding!=UINT32_MAX && words[layout.storage().binding_offset+binding]){
            error="shared local requires its canonical cell owner";return false;
        }
        return true;
    }
    VjValue reference(IRTypeKind kind,std::uint64_t payload)const noexcept{
        if(kind==IR_TYPE_TASK)return {VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
        if(kind==IR_TYPE_FUNCTION)return {VJ_VALUE_FUNCTION_ID,references_->value_arena,payload};
        return {VJ_VALUE_HEAP_HANDLE,references_->value_arena,payload};
    }
    bool interface_signature_matches(const ComponentCallSite& site,
        const ComponentCallTarget& target, std::uint32_t concrete_type_word) const noexcept {
        if (!site.interface_receiver_ || !site.signature_ || !target.signature_ ||
            site.signature_ > shapes_->graph().nodes().size() ||
            target.signature_ > shapes_->graph().nodes().size() || !concrete_type_word ||
            concrete_type_word > shapes_->graph().nodes().size()) return false;
        const auto& expected = shapes_->graph().nodes()[site.signature_ - 1];
        const auto& actual = shapes_->graph().nodes()[target.signature_ - 1];
        if (expected.kind != IR_TYPE_FUNCTION || actual.kind != IR_TYPE_FUNCTION ||
            expected.variadic || actual.variadic || expected.children.empty() || actual.children.empty())
            return false;
        const auto has_receiver = actual.children.size() == expected.children.size() + 1;
        if (!has_receiver && actual.children.size() != expected.children.size()) return false;
        if (!shapes_->graph().structurally_equivalent(expected.children[0], actual.children[0])) return false;
        if (has_receiver && shapes_->graph().identity(actual.children[1]) !=
            std::optional<std::uint32_t>(concrete_type_word)) return false;
        const auto offset = has_receiver ? std::size_t{1} : std::size_t{0};
        for (std::size_t index = 1; index < expected.children.size(); ++index)
            if (!shapes_->graph().structurally_equivalent(expected.children[index],
                    actual.children[index + offset])) return false;
        return true;
    }
    bool live_roots(const Record& record,const RootLiveSet*& live,std::string& error)const{
        live=nullptr;if(!record.execution || record.phase==Phase::Failed)return true;
        const auto& cursor=*record.execution;
        // An activation pins its immutable function plan at binding (or on
        // its first advance). Root enumeration must consume that same owner;
        // re-entering function_plan() here made every collection and await
        // resume pay the publication gate again. Keep the gate only as a
        // defensive fallback for records created before plan pinning.
        const auto function_owner = cursor.plan
            ? cursor.plan
            : cursor.program->function_plan(cursor.function,error);
        if(!function_owner)return false;
        const auto& function=*function_owner;
        const auto* root_map=cursor.program->root_liveness(cursor.function,error);
        if(!root_map)return false;
        const auto body_owner = cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if (!body_owner || root_map->body_owner.get() != body_owner.get() || function.frame.get() != record.layout.get()) {
            error = "job root map differs from its pinned body and frame"; return false;
        }
        const auto position_roots = [&](std::uint32_t block, std::uint32_t instruction,
                                       std::uint32_t predecessor, bool entered) -> const RootLiveSet* {
            if (block >= function.block_indices.size()) return nullptr;
            const auto index = function.block_indices[block];
            if (index >= root_map->blocks.size() || index >= body_owner->blocks.size()) return nullptr;
            const auto& roots = root_map->blocks[index];
            if (!entered) {
                const auto incoming = std::find_if(roots.incoming.begin(), roots.incoming.end(),
                    [&](const auto& candidate) { return candidate.predecessor == predecessor; });
                if (incoming != roots.incoming.end()) return &incoming->roots;
                return predecessor == UINT32_MAX && !roots.before.empty() ? &roots.before.front() : nullptr;
            }
            const auto first = body_owner->blocks[index].first_instruction;
            if (instruction < first || instruction - first >= roots.before.size()) return nullptr;
            return &roots.before[instruction - first];
        };
        live = position_roots(cursor.block, cursor.instruction, cursor.predecessor, cursor.entered);
        if (!live || live->size() != record.layout->storage().values) {
            error = "job root cursor is outside its admitted frame map"; return false;
        }
        if (cursor.cleanup.empty() && !cursor.cleanup_cursor) return true;
        if (!record.cleanup_live) {
            try { record.cleanup_live.emplace(live->size()); }
            catch (const std::bad_alloc&) { live = nullptr; return true; }
        }
        auto& combined = *record.cleanup_live;
        combined.assign_from(*live);
        bool missing = false;
        cursor.cleanup.for_each_region([&](const auto& region) {
            if (const auto* roots = root_map->cleanup_roots(region.identity)) combined.merge(*roots);
            else missing = true;
        });
        const auto saved_roots = [&](const auto& cleanup) {
            if (const auto* roots = position_roots(cleanup.saved_block, cleanup.saved_instruction,
                    cleanup.saved_predecessor, cleanup.saved_entered)) combined.merge(*roots);
            else missing = true;
            if (cleanup.saved_pending && cleanup.saved_pending->result)
                combined[*cleanup.saved_pending->result] = true;
        };
        for (const auto& cleanup : cursor.suspended_cleanups) saved_roots(cleanup);
        if (cursor.cleanup_cursor) saved_roots(*cursor.cleanup_cursor);
        live = missing ? nullptr : &combined;
        return true;
    }
    bool prune_roots(std::string& error){
        // Validate every cursor before changing any visible initialization state.
        for(const auto& record:frames_){const RootLiveSet* live;if(!live_roots(record,live,error))return false;}
        // A suspended Await retains its checked continuation and may resume
        // through a phi transfer whose source is owned by the pre-suspension
        // cursor. Keep initialized values in this activation until the exact
        // notification is consumed; ordinary liveness pruning resumes after
        // the continuation publishes its result.
        if(std::any_of(frames_.begin(),frames_.end(),[](const auto& record){
            return record.execution && record.execution->waiting.has_value();
        })) return true;
        for(const auto& record:frames_){
            const RootLiveSet* live;if(!live_roots(record,live,error))std::terminate();if(!live)continue;
            if(!record.storage)std::terminate();
            record.storage->with_words(record.memory,[&](auto words){auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*record.layout->storage().component_words);
                for(std::size_t value=0;value<live->size();++value)if(!(*live)[value]){
                    // The map was authenticated against the complete pinned
                    // body/frame before any flags changed. Dead references,
                    // like scalars, are inaccessible after this boundary.
                    flags[value]=0;
                }
            });
        }return true;
    }
public:
    class CollectionLease final {
        ComponentJobFrames& owner_;
    public:
        explicit CollectionLease(ComponentJobFrames& owner):owner_(owner){
            if(owner_.thread_!=current_thread_id() || owner_.busy_ || owner_.collecting_ || owner_.enumerating_)
                throw std::logic_error("typed job collection requires its idle owner thread");
            {Busy guard(owner_.busy_);std::string error;if(!owner_.prune_roots(error))throw std::logic_error(error);}
            owner_.collecting_=true;
        }
        CollectionLease(const CollectionLease&)=delete;
        CollectionLease& operator=(const CollectionLease&)=delete;
        ~CollectionLease(){
            if(owner_.thread_!=current_thread_id() || !owner_.collecting_ || owner_.busy_ || owner_.enumerating_)std::terminate();
            owner_.collecting_=false;
        }
    };
    ComponentJobFrames(std::shared_ptr<const CheckedValueLayouts> shapes,
        std::shared_ptr<const ComponentReferenceOwner> references,std::size_t word_limit,
        std::size_t segment_words,std::size_t frame_limit=65536,ComponentCostProfile* cost_profile=nullptr,
        std::shared_ptr<std::vector<std::uint8_t>> native_eligibility_cache={},
        std::shared_ptr<NativeHandoffSites> native_operation_handoff_sites={})
        :shapes_(std::move(shapes)),references_(std::move(references)),cost_profile_(cost_profile),storage_(word_limit,segment_words,frame_limit),continuation_storage_(word_limit,segment_words,frame_limit),frame_limit_(frame_limit),
         native_direct_eligibility_cache_(std::move(native_eligibility_cache)),native_operation_handoff_sites_(std::move(native_operation_handoff_sites)){
        if(!shapes_ || !references_ || !references_->value_arena || !references_->task_arena || !references_->context || !references_->validate)
            throw std::invalid_argument("typed job frames require retained shape and reference owners");
        if(!native_direct_eligibility_cache_)
            native_direct_eligibility_cache_=std::make_shared<std::vector<std::uint8_t>>();
        if(!native_operation_handoff_sites_)
            native_operation_handoff_sites_=std::make_shared<NativeHandoffSites>();
        // Keep frame metadata lazy. The limit is a safety ceiling, not the
        // normal activation depth; reserving it for every reusable job made
        // the scheduler retain tens of thousands of unused records per job.
    }
    ComponentJobFrames(const ComponentJobFrames&)=delete;
    ComponentJobFrames& operator=(const ComponentJobFrames&)=delete;
    ~ComponentJobFrames(){if(thread_!=current_thread_id() || busy_ || collecting_ || enumerating_)std::terminate();}
    // Equal cache contents are not interchangeable: published eligibility and
    // handoff state belong to the exact retained owners.
    [[nodiscard]] bool shares_native_cache_owners(const ComponentJobFrames& other) const noexcept {
        return native_direct_eligibility_cache_.get()==other.native_direct_eligibility_cache_.get() &&
            native_operation_handoff_sites_.get()==other.native_operation_handoff_sites_.get();
    }
    std::size_t depth()const{if(thread_!=current_thread_id())throw std::logic_error("typed job depth requires its owner thread");return frames_.size();}
    std::size_t retained_words()const {
        if(thread_!=current_thread_id())return SIZE_MAX;
        return storage_.retained_words()+continuation_storage_.retained_words();
    }
    std::size_t retained_record_capacity()const {
        if(thread_!=current_thread_id())return SIZE_MAX;
        return storage_.retained_record_capacity()+continuation_storage_.retained_record_capacity();
    }
    // A scheduler may retain an empty job owner for the next activation. Its
    // shape/storage arenas and immutable domain bindings are reusable once all
    // frame records have been retired; no task or execution state remains.
    bool reusable() const noexcept {
        return thread_==current_thread_id() && !busy_ && !collecting_ &&
            !enumerating_ && frames_.empty();
    }
private:
    std::optional<Handle> push_impl(std::shared_ptr<const ComponentFrameLayout> layout,std::string& error,
        bool overflow=false,bool continuation=false,bool native_call=false){
        if(!layout || layout->owner().get()!=shapes_.get() || frames_.size()==frame_limit_){error="typed job frame requires its admitted layout and available depth";return {};}
        const auto traversal_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        traversal_.resize(std::max(traversal_.size(),layout->storage().traversal_words));
        if (cost_profile_ && traversal_start) {
            const auto end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_frame_traversal_cpu(
                end >= traversal_start ? end - traversal_start : 0);
        }
        auto& arena=continuation?continuation_storage_:storage_;
        const auto retained_before = cost_profile_ && native_call ? arena.retained_words() : 0;
        const auto records_before = cost_profile_ && native_call ? arena.retained_record_capacity() : 0;
        const auto storage_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        auto memory=overflow ? arena.push_overflow_with_freshness(layout->storage().total_words)
                             : arena.push_with_freshness(layout->storage().total_words);
        if (cost_profile_ && native_call) {
            cost_profile_->record_native_call_storage_push(overflow,!memory,
                memory && arena.retained_words() > retained_before,
                arena.retained_record_capacity() > records_before);
        }
        if (cost_profile_ && storage_start) {
            const auto end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_frame_storage_push_cpu(
                end >= storage_start ? end - storage_start : 0);
        }
        if(!memory){error="typed job frame storage capacity exhausted";return {};}
        const auto record_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        arena.with_words(*memory, [&](auto words){
            // Arena blocks may be recycled after a completed activation. The
            // initialization bitmap is the authoritative semantic guard for
            // component payloads: root enumeration and every value access
            // reject an uninitialized slot. Clear only the dynamic guards and
            // bindings here; clearing stale payload words is unnecessary work
            // and cannot make an uninitialized value observable. Staging is
            // written before publication and likewise needs no eager clear.
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*layout->storage().component_words);
            std::fill_n(flags,layout->storage().values,0);
            std::fill_n(words.begin()+layout->storage().binding_offset,layout->storage().binding_words,0);
        });
        frames_.emplace_back(*memory,&arena,std::move(layout),Phase::Running,0,0,
            std::nullopt,std::nullopt,std::nullopt,std::nullopt);
        if (cost_profile_ && record_start) {
            const auto end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_frame_record_cpu(
                end >= record_start ? end - record_start : 0);
        }
        return Handle(*memory,&arena,frames_.size()-1);
    }
    // Cancellation must not silently bypass a registered cleanup region. An
    // empty stack settles immediately; a non-empty stack is handed back to
    // the scheduler for region execution before producer settlement.
    bool begin_cleanup_unwind(std::string& error) {
        for (auto& frame : frames_) {
            if (!frame.execution) continue;
            if (!frame.execution->cleanup.request_cancellation(error)) return false;
            if (frame.execution->cleanup.begin_unwind(error)) {
                error = "cleanup unwind requires scheduler execution before settlement";
                return false;
            }
        }
        return true;
    }
    void retire(const Handle& handle) {
        if (handle.slot_ + 1 != frames_.size() || !handle.storage_->pop_admitted(handle.memory_))
            std::terminate();
        borrowed_value_workspace_.release(handle.slot_);
        frames_.back().borrowed_values = {};
        frames_.pop_back();
    }
public:
    std::optional<Handle> push(std::shared_ptr<const ComponentFrameLayout> layout,std::string& error){
        error.clear();if(!enter(error))return {};Busy guard(busy_);
        if(!frames_.empty() && (frames_.back().phase!=Phase::Running || frames_.back().execution)){error="job growth requires a running deepest frame";return {};}
        return push_impl(std::move(layout),error);
    }
    bool register_cleanup(const Handle& handle, ComponentCleanupStack::Region region,
                         std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& frame=frames_[handle.slot_];
        if(frame.phase!=Phase::Running || !frame.execution){error="cleanup registration requires a running execution frame";return false;}
        return frame.execution->cleanup.register_region(region,error);
    }
    // The checked cursor calls this while advance() already owns the frame's
    // busy guard.  Re-entering the public boundary would reject the exact
    // owner turn that is registering the authenticated region.
    bool register_cleanup_in_turn(const Handle& handle, ComponentCleanupStack::Region region,
                                  std::string& error){
        error.clear();if(!enter(error,true)||!valid(handle,error))return false;
        auto& frame=frames_[handle.slot_];
        if(frame.phase!=Phase::Running || !frame.execution){error="cleanup registration requires a running execution frame";return false;}
        return frame.execution->cleanup.register_region(region,error);
    }
    std::optional<ComponentCleanupStack::Region> begin_cleanup(const Handle& handle,
        std::string& error, std::optional<std::uint32_t> scope_site = std::nullopt){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);
        auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup unwind requires an execution frame";return {};}
        auto& execution = *frame.execution;
        auto& stack = execution.cleanup;
        if (execution.cleanup_cursor) {
            if (!scope_site) { error = "cleanup unwind already has an active checked cursor"; return {}; }
            execution.suspended_cleanups.reserve(execution.suspended_cleanups.size() + 1);
        }
        if (!scope_site && !stack.request_cancellation(error)) return {};
        auto region = scope_site ? stack.begin_scoped_unwind(*scope_site,error) : stack.begin_unwind(error);
        if(!region)return {};
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.cleanup.begin", region->identity);
        if(region->body_function!=frame.execution->function || !frame.execution->body_owner){
            frame.execution->cleanup.abort_remaining(error);
            error="cleanup unwind region does not belong to the active checked function";
            return {};
        }
        const auto& body=*frame.execution->body_owner;
        if(region->parent_block!=UINT32_MAX){
            const auto parent=std::find_if(body.blocks.begin(),body.blocks.end(),
                [&](const auto& block){return block.id==region->parent_block;});
            if(parent==body.blocks.end()){
                frame.execution->cleanup.abort_remaining(error);
                error="cleanup unwind region has no admitted parent block";
                return {};
            }
        }
        const auto found=std::find_if(body.blocks.begin(),body.blocks.end(),
            [&](const auto& block){return block.id==region->body_block;});
        if(found==body.blocks.end()){
            frame.execution->cleanup.abort_remaining(error);
            error="cleanup unwind region has no admitted body block";
            return {};
        }
        if (execution.cleanup_cursor)
            execution.suspended_cleanups.push_back(std::move(*execution.cleanup_cursor));
        execution.cleanup_cursor = Execution::CleanupCursor{
            region->identity,region->body_function,region->body_block,
            region->parent_block,region->registration,region->body_block,0,
            UINT32_MAX,false,true,
            execution.block,execution.instruction,execution.predecessor,execution.entered,
            execution.returned,execution.pending,std::move(execution.failure)};
        execution.failure.reset();
        execution.block=region->body_block;
        execution.instruction=0;
        execution.predecessor=UINT32_MAX;
        execution.entered=false;
        execution.returned=false;
        execution.pending.reset();
        return region;
    }
    std::optional<Execution::CleanupCursor> cleanup_cursor(const Handle& handle,
                                                            std::string& error) const {
        error.clear();
        if(!enter(error)||!valid(handle,error))return {};
        const auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup cursor requires an execution frame";return {};}
        return frame.execution->cleanup_cursor;
    }
    std::optional<ComponentCleanupStack::Region> complete_cleanup(
        const Handle& handle,std::uint32_t expected_identity,
        std::uint64_t expected_registration,std::string& error){
        error.clear();if(!enter(error,true)||!valid(handle,error))return {};
        std::optional<Busy> guard;
        if(!busy_) guard.emplace(busy_);
        auto& frame=frames_[handle.slot_];
        if(!frame.execution){error="cleanup completion requires an execution frame";return {};}
        auto& execution=*frame.execution;
        if(!execution.cleanup_cursor || !execution.cleanup_cursor->active){error="cleanup completion requires an active checked cursor";return {};}
        const auto saved_block=execution.cleanup_cursor->saved_block;
        const auto saved_instruction=execution.cleanup_cursor->saved_instruction;
        const auto saved_predecessor=execution.cleanup_cursor->saved_predecessor;
        const auto saved_entered=execution.cleanup_cursor->saved_entered;
        const auto saved_returned=execution.cleanup_cursor->saved_returned;
        auto saved_pending=execution.cleanup_cursor->saved_pending;
        auto saved_failure=std::move(execution.cleanup_cursor->saved_failure);
        auto next=frame.execution->cleanup.complete_region(expected_identity,expected_registration,error);
        if(!error.empty())return {};
        if(vj::runtime::startup_trace_process_enabled())
            vj::runtime::startup_trace_process_metric("cpp.cleanup.complete", expected_identity);
        if(!next){
            frame.execution->cleanup_cursor.reset();
            if (!execution.suspended_cleanups.empty()) {
                execution.cleanup_cursor = std::move(execution.suspended_cleanups.back());
                execution.suspended_cleanups.pop_back();
            }
            execution.block=saved_block;
            execution.instruction=saved_instruction;
            execution.predecessor=saved_predecessor;
            execution.entered=saved_entered;
            execution.returned=saved_returned;
            execution.pending=std::move(saved_pending);
            execution.failure=std::move(saved_failure);
            return next;
        }
        if(next->body_function!=frame.execution->function || !frame.execution->body_owner){
            frame.execution->cleanup_cursor.reset();
            frame.execution->cleanup.abort_remaining(error);
            error="next cleanup region does not belong to the active checked function";
            return {};
        }
        const auto found=std::find_if(frame.execution->body_owner->blocks.begin(),
            frame.execution->body_owner->blocks.end(),
            [&](const auto& block){return block.id==next->body_block;});
        if(found==frame.execution->body_owner->blocks.end()){
            frame.execution->cleanup_cursor.reset();
            frame.execution->cleanup.abort_remaining(error);
            error="next cleanup region has no admitted body block";
            return {};
        }
        if(next->parent_block!=UINT32_MAX){
            const auto parent=std::find_if(frame.execution->body_owner->blocks.begin(),
                frame.execution->body_owner->blocks.end(),
                [&](const auto& block){return block.id==next->parent_block;});
            if(parent==frame.execution->body_owner->blocks.end()){
                frame.execution->cleanup_cursor.reset();
                frame.execution->cleanup.abort_remaining(error);
                error="next cleanup region has no admitted parent block";
                return {};
            }
        }
        execution.cleanup_cursor=Execution::CleanupCursor{
            next->identity,next->body_function,next->body_block,next->parent_block,
            next->registration,next->body_block,0,UINT32_MAX,false,true,
            saved_block,saved_instruction,saved_predecessor,saved_entered,
            saved_returned,std::move(saved_pending),std::move(saved_failure)};
        execution.block=next->body_block;
        execution.instruction=0;
        execution.predecessor=UINT32_MAX;
        execution.entered=false;
        execution.returned=false;
        execution.pending.reset();
        return next;
    }
    bool pop(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        if(frames_[handle.slot_].incoming || frames_[handle.slot_].phase==Phase::Calling){error="linked call frames require completion or cancellation";return false;}
        if(frames_[handle.slot_].execution &&
           frames_[handle.slot_].execution->cleanup.state()!=ComponentCleanupStack::State::Settled &&
           !frames_[handle.slot_].execution->cleanup.empty()){
            error="typed job retirement requires settled cleanup regions";return false;
        }
        if(handle.slot_+1!=frames_.size()){error="typed job retirement requires its deepest frame";return false;}
        if(handle.slot_==0 && frames_[handle.slot_].producer && !frames_[handle.slot_].producer->settled){if(!frames_[handle.slot_].producer->resolver->cancel(error))return false;frames_[handle.slot_].producer->settled=true;}
        if(!handle.storage_->pop(handle.memory_)){error="typed job frame retirement requires the deepest frame";return false;}
        borrowed_value_workspace_.release(handle.slot_);
        frames_.back().borrowed_values = {};
        frames_.pop_back();
        return true;
    }
    // Drive registered checked cleanup regions to a settled stack before a
    // producer is rejected or cancelled.  The ordinary checked cursor remains
    // the only execution engine; a cleanup Await is returned to the scheduler
    // as an explicit boundary instead of being treated as completed.
    bool drain_cleanup(const Handle& handle,std::uint64_t quantum,std::string& error,
                       bool& awaiting){
        error.clear();awaiting=false;
        if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || !quantum)return false;
        if(frames_.empty())return false;
        for(std::size_t index=0;index<frames_.size();++index){
            if(!frames_[index].execution || frames_[index].execution->cleanup.empty())continue;
            if(index+1!=frames_.size()){
                error="cleanup execution requires the deepest frame";
                return false;
            }
            if(!begin_cleanup(handle,error))return false;
            while(index<frames_.size() && frames_[index].execution &&
                  frames_[index].execution->cleanup_cursor &&
                  frames_[index].execution->cleanup_cursor->active){
                const auto frame_count=frames_.size();
                auto boundary=advance(handle,quantum,error);
                if(!boundary)return false;
                if(frames_.size()!=frame_count || index+1!=frames_.size()){
                    error="cleanup execution cannot retain a child frame across unwind";
                    return false;
                }
                if(boundary->action==Action::Await){
                    awaiting=true;
                    error="cleanup execution reached an Await boundary";
                    return false;
                }
                if(boundary->action!=Action::Continue){
                    error="cleanup execution crossed an unexpected scheduler boundary";
                    return false;
                }
            }
        }
        return true;
    }
    // Cancel a scheduler-owned root without pretending that execution returned
    // or failed. The producer Task is settled exactly once before the frame
    // storage is released by the scheduler.
    bool cancel_producer(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || frames_.empty())return false;
        Busy guard(busy_);
        auto producer_index=std::find_if(frames_.begin(),frames_.end(),[](const auto& frame){return frame.producer.has_value();});
        if(producer_index==frames_.end()){
            // All asynchronous child producers may already have been settled
            // and retired while the owning cleanup frame remains. In that
            // state there is no resolver left for this boundary; only allow
            // the cancellation to continue when no cleanup unwind is still
            // pending.
            if(!begin_cleanup_unwind(error)) return false;
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        auto& producer=producer_index->producer;
        // Failed execution has already aborted its cleanup stack and rejected
        // the producer.  There is no unwind body left to run in this terminal
        // state; permit the scheduler's retirement turn to pop the frame.
        const bool failed_cleanup_is_terminal=std::all_of(frames_.begin(),frames_.end(),[](const auto& frame){
            if(frame.phase!=Phase::Failed)return false;
            if(!frame.execution)return true;
            return frame.execution->cleanup.empty() &&
                (frame.execution->cleanup.state()==ComponentCleanupStack::State::Open ||
                 frame.execution->cleanup.state()==ComponentCleanupStack::State::Failed ||
                 frame.execution->cleanup.state()==ComponentCleanupStack::State::Settled);
        });
        if(failed_cleanup_is_terminal){
            if(!producer->settled){
                if(!producer->resolver->cancel(error))return false;
                producer->settled=true;
            }
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        if(producer->settled){
            // A terminal callback may have settled the producer before the
            // owner retires its frame. Cancellation now only performs the
            // checked cleanup/unwind; it must not attempt a second resolver
            // settlement.
            if(!begin_cleanup_unwind(error)) return false;
            for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
            return true;
        }
        if(!begin_cleanup_unwind(error)) return false;
        if(!producer->resolver->cancel(error))return false;
        producer->settled=true;
        for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
        return true;
    }
    // Read-only cancellation preflight. The scheduler uses this for every
    // frame in a shared scope before mutating any producer or task state.
    bool cleanup_cancellation_ready(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error)||handle.slot_!=0 || frames_.empty())return false;
        Busy guard(busy_);
        const auto& producer=frames_[handle.slot_].producer;
        if(!producer){error="job cancellation requires its root producer";return false;}
        for(const auto& frame:frames_){
            if(!frame.execution)continue;
            const auto state=frame.execution->cleanup.state();
            if(state==ComponentCleanupStack::State::Unwinding ||
               (state==ComponentCleanupStack::State::Open && !frame.execution->cleanup.empty())){
                error="job cancellation requires joined cleanup execution";return false;
            }
            if(state==ComponentCleanupStack::State::Failed){error="job cancellation encountered failed cleanup";return false;}
        }
        return true;
    }
    bool cleanup_retirement_ready(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        for(const auto& frame:frames_){
            if(!frame.execution)continue;
            const auto state=frame.execution->cleanup.state();
            if(state==ComponentCleanupStack::State::Unwinding ||
               (state==ComponentCleanupStack::State::Open && !frame.execution->cleanup.empty()) ||
               (state==ComponentCleanupStack::State::Failed && !frame.execution->cleanup.empty())){
                error="job retirement requires settled cleanup execution";return false;
            }
        }
        return true;
    }
    bool publish(const Handle& handle,std::uint32_t value,std::span<const std::uint64_t> input,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        if(frames_[handle.slot_].phase!=Phase::Running || frames_[handle.slot_].execution){error="publication requires a running frame";return false;}
        const auto& layout=*frames_[handle.slot_].layout;const auto* at=range(layout,value,error);if(!at)return false;
        const auto count=shapes_->layouts()[at->shape].words;if(input.size()!=count){error="typed job publication differs from its admitted shape";return false;}
        bool accepted=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){
            if(!inline_value(layout,words,value,error))return;
            const auto& dimensions=layout.storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(frames_[handle.slot_].layout,references_,
                words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},
                words.subspan(dimensions.binding_offset,dimensions.binding_words));
            accepted=access.publish(value,input,error);
        });return accepted;
    }
private:
    bool shape_compatible(std::uint32_t left,std::uint32_t right,unsigned depth=0) const noexcept {
        if(left==right)return true;
        if(depth>32 || left==UINT32_MAX || right==UINT32_MAX || left>=shapes_->graph().nodes().size() || right>=shapes_->graph().nodes().size())return false;
        const auto& a=shapes_->graph().nodes()[left];const auto& b=shapes_->graph().nodes()[right];
        if(a.kind!=b.kind || a.children.size()!=b.children.size())return false;
        if(a.children.empty())return true;
        for(std::size_t i=0;i<a.children.size();++i)
            if(!shape_compatible(a.children[i],b.children[i],depth+1))return false;
        return true;
    }
    template<bool admitted_parameters = false, class Mapping>
    bool transfer_impl(const Handle& destination,ComponentJobFrames& source_owner,const Handle& source,std::size_t count,Mapping mapping,std::string& error){
        const auto& target=*frames_[destination.slot_].layout;const auto& origin=*source_owner.frames_[source.slot_].layout;
        const auto& source_record=source_owner.frames_[source.slot_];
        if(count>target.storage().values){error="typed job transfer exceeds its destination table";return false;}
        bool accepted=false;
        const auto stage_and_publish=[&](auto output,auto input){
            auto* initialized=reinterpret_cast<unsigned char*>(output.data()+2*target.storage().component_words);
            auto* marked=initialized+target.storage().values;
            // ComponentCallTarget proves uniqueness when it admits its parameters.
            if constexpr (!admitted_parameters) std::fill_n(marked,target.storage().values,0);
            const auto* written=reinterpret_cast<const unsigned char*>(input.data()+2*origin.storage().component_words);
            for(std::size_t i=0;i<count;++i){const auto item=mapping(i);
                const auto* to=range(target,item.destination,error);const auto* from=range(origin,item.source,error);
                if(!to||!from || !inline_value(target,output,item.destination,error) || !source_owner.inline_value(origin,input,item.source,error))return;
                const auto* borrowed=item.source<source_record.borrowed_values.size()
                    ? source_record.borrowed_values[item.source] : nullptr;
                if((!admitted_parameters && marked[item.destination]) || (!borrowed && !written[item.source]) || !shape_compatible(to->shape, from->shape)){
                    error="typed job transfer requires unique destinations and initialized matching shapes";return;
                }
                if constexpr (!admitted_parameters) marked[item.destination]=1;
                const auto words_count=shapes_->layouts()[from->shape].words;
                const auto source_words=borrowed
                    ? std::span<const std::uint64_t>(borrowed,words_count)
                    : input.subspan(from->offset,words_count);
                // A return/argument boundary is a GC root publication point.
                // Do not treat a copied reference word as ownership proof:
                // validate every edge while the source frame is still live,
                // before the child can be retired or collection can run.
                if(shapes_->layouts()[from->shape].contains_references &&
                    !walk_component_value(*shapes_,from->shape,
                        source_words,{},true,source_owner.traversal_,
                        [&](std::uint32_t shape,IRTypeKind kind,std::uint64_t payload){
                            return source_owner.references_->validate(
                                source_owner.references_->context.get(),*shapes_,shape,
                                source_owner.reference(kind,payload),error);
                        },error)) return;
                if constexpr (admitted_parameters) {
                    // Admitted parameters target a fresh, unpublished callee
                    // frame with unique destinations. Keep its initialized
                    // bits clear until every source has been validated, and
                    // copy directly into those hidden slots instead of
                    // staging each word only to copy it a second time.
                    std::copy_n(source_words.begin(),words_count,output.begin()+to->offset);
                } else {
                    std::copy_n(source_words.begin(),words_count,
                        output.begin()+target.storage().component_words+to->offset);
                }
            }
            if constexpr (!admitted_parameters) {
                // Generic transfers can alias or overlap their source ranges,
                // so publish from staging only after every source is ready.
                for(std::size_t i=0;i<count;++i){const auto item=mapping(i);
                    const auto& to=target.ranges().values[item.destination];const auto words_count=shapes_->layouts()[to.shape].words;
                    std::copy_n(output.begin()+target.storage().component_words+to.offset,words_count,output.begin()+to.offset);
                    initialized[item.destination]=1;
                }
            } else {
                for(std::size_t i=0;i<count;++i) initialized[mapping(i).destination]=1;
            }
            accepted=true;
        };
        if(&source_owner==this && destination.storage_==source.storage_ &&
            destination.storage_->contains(destination.memory_) && destination.storage_->contains(source.memory_))
            destination.storage_->with_pair_words(destination.memory_,source.memory_,stage_and_publish);
        else destination.storage_->with_words(destination.memory_,[&](auto output){source.storage_->with_words(source.memory_,[&](auto input){stage_and_publish(output,input);});});
        return accepted;
    }
    bool publish_return_value(const Handle& destination,const Handle& source,
        std::uint32_t destination_value,std::uint32_t source_value,std::string& error,
        bool admitted_direct_result=false){
        auto& destination_record=frames_[destination.slot_];
        auto& source_record=frames_[source.slot_];
        bool accepted=false;
        destination.storage_->with_words(destination.memory_,[&](auto output_words){
            const auto& destination_dimensions=destination_record.layout->storage();
            auto* destination_flags=reinterpret_cast<unsigned char*>(output_words.data()+2*destination_dimensions.component_words);
            ComponentValueAccess output(destination_record.layout,references_,
                output_words.first(destination_dimensions.component_words),
                output_words.subspan(destination_dimensions.component_words,destination_dimensions.component_words),
                {destination_flags,destination_dimensions.values},
                {destination_flags+destination_dimensions.values,destination_dimensions.values},
                output_words.subspan(2*destination_dimensions.component_words+destination_dimensions.flag_words,destination_dimensions.traversal_words),{},
                output_words.subspan(destination_dimensions.binding_offset,destination_dimensions.binding_words));
            source.storage_->with_words(source.memory_,[&](auto input_words){
                const auto& source_dimensions=source_record.layout->storage();
                const auto* source_flags=reinterpret_cast<const unsigned char*>(input_words.data()+2*source_dimensions.component_words);
                ComponentValueAccess input(source_record.layout,references_,
                    input_words.first(source_dimensions.component_words),
                    input_words.subspan(source_dimensions.component_words,source_dimensions.component_words),
                    {const_cast<unsigned char*>(source_flags),source_dimensions.values},
                    {const_cast<unsigned char*>(source_flags)+source_dimensions.values,source_dimensions.values},
                    input_words.subspan(2*source_dimensions.component_words+source_dimensions.flag_words,source_dimensions.traversal_words),{},
                    input_words.subspan(source_dimensions.binding_offset,source_dimensions.binding_words));
                input.borrowed_values_=source_record.borrowed_values;
                const auto words=input.read(source_value,error);
                if(words.empty() && !error.empty())return;
                if (admitted_direct_result) {
                    const auto* source_range=input.range(source_value,error);
                    const auto* destination_range=output.range(destination_value,error);
                    if (!source_range || !destination_range) return;
                    if (source_range->shape == destination_range->shape) {
                        accepted=output.publish_validated(destination_value,*destination_range,words,error);
                        return;
                    }
                }
                accepted=output.publish(destination_value,words,error);
            });
        });
        return accepted;
    }

    // Direct synchronous calls arrive with a frozen call site and a freshly
    // zeroed callee frame. Mature runtimes do not re-run the general public
    // transfer protocol at this boundary: the checked parameter map is the
    // calling convention. Copy the admitted value ranges directly while
    // retaining the defensive initialization, owner, shape, and shared-cell
    // checks needed to keep a corrupt artifact from becoming executable.
    bool transfer_interface_arguments(const Handle& destination, const Handle& source,
        const ComponentCallSite& site, const ComponentCallTarget& target, std::string& error) {
        error.clear();
        if (!site.interface_receiver_ || !operations_owner_ || !operations_owner_->heap_) {
            error = "interface call has no admitted receiver or heap owner";
            return false;
        }
        const auto& destination_record = frames_[destination.slot_];
        const auto& source_record = frames_[source.slot_];
        const auto& to_layout = *destination_record.layout;
        const auto& from_layout = *source_record.layout;
        const auto* receiver_range = range(from_layout, *site.interface_receiver_, error);
        if (!receiver_range || receiver_range->shape >= shapes_->graph().nodes().size() ||
            !checked_type_node_is_interface_nominal(shapes_->graph().nodes()[receiver_range->shape]) ||
            shapes_->layouts()[receiver_range->shape].words != 1) {
            if (error.empty()) error = "interface call receiver has no admitted interface shape";
            return false;
        }
        std::optional<std::uint64_t> receiver_payload;
        source.storage_->with_words(source.memory_, [&](auto input) {
            const auto* flags = reinterpret_cast<const unsigned char*>(
                input.data() + 2 * from_layout.storage().component_words);
            if (!inline_value(from_layout, input, *site.interface_receiver_, error) ||
                (!flags[*site.interface_receiver_] &&
                 (*site.interface_receiver_ >= source_record.borrowed_values.size() ||
                  !source_record.borrowed_values[*site.interface_receiver_]))) {
                if (error.empty()) error = "interface call receiver is uninitialized";
                return;
            }
            const auto* borrowed = *site.interface_receiver_ < source_record.borrowed_values.size()
                ? source_record.borrowed_values[*site.interface_receiver_] : nullptr;
            receiver_payload = borrowed ? borrowed[0] : input[receiver_range->offset];
        });
        if (!receiver_payload) return false;
        const auto receiver_kind = shapes_->graph().nodes()[receiver_range->shape].kind;
        const auto receiver = reference(receiver_kind, *receiver_payload);
        const auto view = operations_owner_->heap_->interface_view(receiver_range->shape, receiver, error);
        if (!view || site.interface_method_index_ >= view->methods.size() ||
            !interface_signature_matches(site, target, view->concrete_type_word)) {
            if (error.empty()) error = "interface method target differs from its boxed receiver";
            return false;
        }
        const auto& expected_signature = shapes_->graph().nodes()[site.signature_ - 1];
        const auto& target_signature = shapes_->graph().nodes()[target.signature_ - 1];
        const bool has_receiver = target_signature.children.size() == expected_signature.children.size() + 1;
        const auto target_parameter_count = expected_signature.children.size() - 1 + (has_receiver ? 1 : 0);
        if (target.parameters_.size() != target_parameter_count ||
            target_parameter_count != site.arguments_.size() + (has_receiver ? 1 : 0)) {
            error = "interface method target has an incomplete formal parameter map";
            return false;
        }
        const auto parameter_destination = [&](std::uint32_t argument) -> std::optional<std::uint32_t> {
            for (const auto parameter : target.parameters_)
                if (parameter.argument == argument) return parameter.destination;
            return {};
        };
        std::optional<std::uint32_t> receiver_destination;
        if (has_receiver) {
            receiver_destination = parameter_destination(0);
            if (!receiver_destination) {
                error = "interface method target omits its receiver parameter";
                return false;
            }
        }
        std::vector<std::uint32_t> argument_destinations;
        argument_destinations.reserve(site.arguments_.size());
        const auto formal_offset = has_receiver ? 1U : 0U;
        for (std::size_t index = 0; index < site.arguments_.size(); ++index) {
            const auto destination_index = parameter_destination(static_cast<std::uint32_t>(index) + formal_offset);
            if (!destination_index) {
                error = "interface method target omits an explicit argument";
                return false;
            }
            argument_destinations.push_back(*destination_index);
        }
        const auto concrete_shape = view->concrete_type_word - 1;
        bool accepted = false;
        const auto validate_and_copy = [&](auto output, auto input) {
            auto* destination_flags = reinterpret_cast<unsigned char*>(
                output.data() + 2 * to_layout.storage().component_words);
            const auto* source_flags = reinterpret_cast<const unsigned char*>(
                input.data() + 2 * from_layout.storage().component_words);
            const auto validate_source = [&](std::uint32_t shape, std::span<const std::uint64_t> words) {
                if (shapes_->layouts()[shape].contains_references &&
                    !walk_component_value(*shapes_, shape, words, {}, true, traversal_,
                        [&](std::uint32_t shape, IRTypeKind kind, std::uint64_t payload) {
                            return references_->validate(references_->context.get(), *shapes_, shape,
                                reference(kind, payload), error);
                        }, error)) return false;
                return true;
            };
            if (receiver_destination) {
                const auto* to = range(to_layout, *receiver_destination, error);
                if (!to || to->shape != concrete_shape || destination_flags[*receiver_destination] ||
                    !inline_value(to_layout, output, *receiver_destination, error) ||
                    view->words.size() != shapes_->layouts()[concrete_shape].words ||
                    !validate_source(concrete_shape, view->words)) {
                    if (error.empty()) error = "interface receiver cannot be copied to the implementation parameter";
                    return;
                }
            }
            for (std::size_t index = 0; index < site.arguments_.size(); ++index) {
                const auto source_value = site.arguments_[index];
                const auto* from = range(from_layout, source_value, error);
                const auto destination_index = argument_destinations[index];
                const auto* to = range(to_layout, destination_index, error);
                if (!from || !to || destination_flags[destination_index] ||
                    !inline_value(from_layout, input, source_value, error) ||
                    !inline_value(to_layout, output, destination_index, error) ||
                    !shapes_->graph().structurally_equivalent(from->shape,
                        expected_signature.children[index + 1]) ||
                    !shapes_->graph().structurally_equivalent(to->shape,
                        target_signature.children[index + formal_offset + 1])) {
                    if (error.empty()) error = "interface method argument differs from its checked formal";
                    return;
                }
                const auto* borrowed = source_value < source_record.borrowed_values.size()
                    ? source_record.borrowed_values[source_value] : nullptr;
                if (!borrowed && source_flags[source_value] == 0) {
                    error = "interface method argument is uninitialized";
                    return;
                }
                const auto words = shapes_->layouts()[from->shape].words;
                const auto source_words = borrowed
                    ? std::span<const std::uint64_t>(borrowed, words)
                    : input.subspan(from->offset, words);
                if (to->shape != from->shape &&
                    !shapes_->graph().structurally_equivalent(to->shape, from->shape)) {
                    error = "interface method argument cannot be copied to its implementation parameter";
                    return;
                }
                if (!validate_source(from->shape, source_words)) return;
            }
            if (receiver_destination)
                std::copy(view->words.begin(), view->words.end(),
                    output.begin() + to_layout.ranges().values[*receiver_destination].offset);
            for (std::size_t index = 0; index < site.arguments_.size(); ++index) {
                const auto source_value = site.arguments_[index];
                const auto& from = from_layout.ranges().values[source_value];
                const auto destination_index = argument_destinations[index];
                const auto& to = to_layout.ranges().values[destination_index];
                const auto* borrowed = source_value < source_record.borrowed_values.size()
                    ? source_record.borrowed_values[source_value] : nullptr;
                const auto words = shapes_->layouts()[from.shape].words;
                const auto source_words = borrowed
                    ? std::span<const std::uint64_t>(borrowed, words)
                    : input.subspan(from.offset, words);
                std::copy(source_words.begin(), source_words.end(), output.begin() + to.offset);
            }
            if (receiver_destination) destination_flags[*receiver_destination] = 1;
            for (const auto destination_index : argument_destinations) destination_flags[destination_index] = 1;
            accepted = true;
        };
        if (destination.storage_ == source.storage_) {
            destination.storage_->with_pair_words(destination.memory_, source.memory_, validate_and_copy);
        } else {
            destination.storage_->with_words(destination.memory_, [&](auto output) {
                source.storage_->with_words(source.memory_, [&](auto input) {
                    validate_and_copy(output, input);
                });
            });
        }
        return accepted;
    }
    bool transfer_admitted_arguments(const Handle& destination,const Handle& source,
        const ComponentCallSite& site,const ComponentCallTarget& target,std::string& error,
        bool authenticated=false,
        const CheckedComponentProgram::NativeCallPlan* admitted_plan=nullptr,
        bool allow_borrow=false){
        error.clear();
        const auto preflight_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        if(!valid(destination,error)||!valid(source,error) || destination.slot_!=frames_.size()-1 ||
            source.slot_+1!=destination.slot_ || frames_[destination.slot_].phase!=Phase::Running)
            return false;
        const auto& to_layout=*frames_[destination.slot_].layout;
        const auto& from_layout=*frames_[source.slot_].layout;
        if(to_layout.owner().get()!=shapes_.get() || from_layout.owner().get()!=shapes_.get()){
            error="admitted argument transfer has a foreign call layout";
            return false;
        }
        if (site.interface_receiver_)
            return transfer_interface_arguments(destination, source, site, target, error);
        // enter_admitted_call has already authenticated the frozen parameter
        // coverage. Avoid allocating a temporary coverage bitmap on that hot
        // native-call path; ordinary dynamic calls retain the full proof.
        if (!authenticated) {
            std::vector<bool> covered(site.arguments_.size(),false);
            for(const auto parameter:target.parameters_){
                if(parameter.argument>=site.arguments_.size()){
                    error="admitted argument transfer names an absent value";
                    return false;
                }
                covered[parameter.argument]=true;
            }
            if(std::any_of(covered.begin(),covered.end(),[](bool value){return !value;})){
                error="admitted argument transfer omits a call argument";
                return false;
            }
        }
        if (cost_profile_ && preflight_start) {
            const auto preflight_end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_parameter_preflight_cpu(
                preflight_end >= preflight_start ? preflight_end - preflight_start : 0);
        }
        // Measure only the authenticated preflight after all fail-closed
        // admission checks above have passed. Invalid attempts return before
        // this point and are not presented as successful-admission CPU.
        const auto admission_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        // A NativeCallPlan is an immutable checked calling convention.  When
        // the target frame is exactly the plan's frame and every move is a
        // single-word, non-reference value in independently validated storage,
        // the
        // generic transfer would repeat the same shape/offset work on every
        // activation.  Keep all initialization and bounds checks, but use
        // the plan's authenticated offsets for this scalar-only subset.
        const bool plan_frame_matches = admitted_plan && admitted_plan->target_plan &&
            admitted_plan->caller_plan &&
            frames_[source.slot_].layout.get() == admitted_plan->caller_plan->frame.get() &&
            target.frame_.get() == admitted_plan->target_plan->frame.get();
        // valid() above already checked both storage handles. Borrowing
        // additionally requires that both frames share the same storage.
        if (authenticated && allow_borrow && plan_frame_matches && admitted_plan->site.get() == &site &&
            admitted_plan->borrowed_parameter_candidate &&
            admitted_plan->parameter_moves.size() == target.parameters_.size() &&
            destination.storage_ == source.storage_) {
            auto& destination_record = frames_[destination.slot_];
            const auto& source_record = frames_[source.slot_];
            std::span<const std::uint64_t*> aliases;
            try {
                aliases = borrowed_value_workspace_.prepare(
                    destination.slot_, to_layout.ranges().values.size(),
                    admitted_plan->parameter_moves.size());
            } catch (const std::bad_alloc&) {
                // Alias metadata allocation is only an optimization. Continue
                // through the ordinary transactional copy on allocation
                // failure.
            }
            if (!aliases.empty()) {
                bool valid_values = true;
                destination.storage_->with_pair_words_admitted(
                    destination.memory_, source.memory_, [&](auto output, auto input) {
                        const auto* source_flags = reinterpret_cast<const unsigned char*>(
                            input.data() + 2 * from_layout.storage().component_words);
                        const auto* destination_flags = reinterpret_cast<const unsigned char*>(
                            output.data() + 2 * to_layout.storage().component_words);
                        for (const auto& move : admitted_plan->parameter_moves) {
                            if (move.source_value >= from_layout.ranges().values.size() ||
                                move.destination >= to_layout.ranges().values.size() ||
                                move.source_offset > from_layout.storage().component_words ||
                                move.words > from_layout.storage().component_words - move.source_offset ||
                                move.destination_offset > to_layout.storage().component_words ||
                                move.words > to_layout.storage().component_words - move.destination_offset ||
                                destination_flags[move.destination] != 0) {
                                valid_values = false;
                                return;
                            }
                            const auto* source_words = move.source_value < source_record.borrowed_values.size()
                                ? source_record.borrowed_values[move.source_value] : nullptr;
                            if (!source_words && source_flags[move.source_value] == 0) {
                                valid_values = false;
                                return;
                            }
                            if (!source_words) source_words = input.data() + move.source_offset;
                            std::string validation_error;
                            bool value_valid = true;
                            const auto leaves = admitted_plan->leaves_for(move);
                            if (move.reference_leaf_map_complete) {
                                if (cost_profile_ && !leaves.empty())
                                    cost_profile_->record_native_parameter_borrowed_leaf_map_value();
                                // The exact plan already flattened immutable
                                // record/scalar shape structure. Reuse that
                                // map instead of walking the type graph on
                                // every borrowed call. Offsets are rebased
                                // because source_words may itself be borrowed
                                // from an ancestor frame.
                                for (const auto& leaf : leaves) {
                                    if (leaf.source_offset < move.source_offset ||
                                        leaf.source_offset - move.source_offset >= move.words ||
                                        leaf.source_shape >= shapes_->graph().nodes().size()) {
                                        validation_error = "borrowed reference leaf is outside its admitted parameter";
                                        value_valid = false;
                                        break;
                                    }
                                    const auto payload = source_words[leaf.source_offset - move.source_offset];
                                    if (leaf.reference) {
                                        if (cost_profile_)
                                            cost_profile_->record_native_parameter_reference_validation();
                                        if (!this->references_->validate_authenticated_leaf(
                                            leaf.kind, *shapes_, leaf.source_shape, this->reference(leaf.kind, payload),
                                            validation_error)) {
                                            value_valid = false;
                                            break;
                                        }
                                    } else if (leaf.kind == IR_TYPE_I1 && payload > 1) {
                                        validation_error = "component Bool payload is invalid";
                                        value_valid = false;
                                        break;
                                    }
                                }
                            } else {
                                value_valid = walk_component_value(*shapes_, move.source_shape,
                                    std::span<const std::uint64_t>(source_words, move.words), {}, true,
                                    this->traversal_, [&](std::uint32_t shape, IRTypeKind kind,
                                        std::uint64_t payload) {
                                        if (cost_profile_)
                                            cost_profile_->record_native_parameter_reference_validation();
                                        return this->references_->validate(this->references_->context.get(),
                                            *shapes_, shape, this->reference(kind, payload), validation_error);
                                    }, validation_error);
                            }
                            if (!value_valid) {
                                valid_values = false;
                                return;
                            }
                            borrowed_value_workspace_.bind(destination.slot_, move.destination, source_words);
                        }
                    });
                if (valid_values) {
                    destination_record.borrowed_values = aliases;
                    if (cost_profile_)
                        cost_profile_->record_native_parameter_borrowed_slots(
                            admitted_plan->parameter_moves.size());
                    return true;
                }
                error.clear();
            }
            borrowed_value_workspace_.release(destination.slot_);
            destination_record.borrowed_values = {};
        }
        const auto& source_record=frames_[source.slot_];
        const bool source_has_borrowed_argument=std::any_of(target.parameters_.begin(),target.parameters_.end(),
            [&](const auto& parameter){
                return parameter.argument<site.arguments_.size() &&
                    site.arguments_[parameter.argument]<source_record.borrowed_values.size() &&
                    source_record.borrowed_values[site.arguments_[parameter.argument]]!=nullptr;
            });
        const bool direct_scalar_transfer = authenticated && !source_has_borrowed_argument && plan_frame_matches &&
            admitted_plan->parameter_moves.size() == target.parameters_.size() &&
            admitted_plan->direct_scalar_transfer_candidate;
        std::uint32_t direct_reject_reason = 0;
        if (authenticated && !direct_scalar_transfer && cost_profile_) {
            // Keep this classification diagnostic-only. The checked transfer
            // below remains the sole fallback and still performs every shape,
            // root, binding, and ownership validation.
            std::uint32_t reason = 1; // missing or mismatched authenticated plan/frame
            if (!admitted_plan || !admitted_plan->target_plan || !admitted_plan->caller_plan) {
                reason = 8; // authenticated plan is incomplete
            } else {
                const bool caller_frame_matches =
                    frames_[source.slot_].layout.get() == admitted_plan->caller_plan->frame.get();
                const bool target_frame_matches =
                    target.frame_.get() == admitted_plan->target_plan->frame.get();
                if (!caller_frame_matches && !target_frame_matches) reason = 11;
                else if (!caller_frame_matches) reason = 9;
                else if (!target_frame_matches) reason = 10;
            }
            if (plan_frame_matches) {
                reason = admitted_plan->parameter_moves.size() != target.parameters_.size() ? 2 : 3;
                if (admitted_plan->parameter_moves.size() == target.parameters_.size()) {
                    reason = 4; // move shape/layout/binding/reference certificate
                    for (const auto& move : admitted_plan->parameter_moves) {
                        const auto source_shape = move.source_value < from_layout.ranges().values.size()
                            ? from_layout.ranges().values[move.source_value].shape : UINT32_MAX;
                        const auto destination_shape = move.destination < to_layout.ranges().values.size()
                            ? to_layout.ranges().values[move.destination].shape : UINT32_MAX;
                        if (move.source_binding != UINT32_MAX || move.destination_binding != UINT32_MAX) {
                            reason = 5; // canonical binding/cell transfer
                            break;
                        }
                        const bool unavailable_shape =
                            move.source_value >= from_layout.ranges().values.size() ||
                            move.destination >= to_layout.ranges().values.size() ||
                            source_shape == UINT32_MAX || destination_shape == UINT32_MAX ||
                            source_shape >= shapes_->layouts().size() || destination_shape >= shapes_->layouts().size();
                        const bool reference_shape = !unavailable_shape &&
                            (shapes_->layouts()[source_shape].contains_references ||
                             shapes_->layouts()[destination_shape].contains_references);
                        if (reference_shape || unavailable_shape) {
                            // Keep reference-bearing and absent-shape causes
                            // distinct: the former is handled by the
                            // transactional owner-copy fast path, while the
                            // latter requires checked fallback.
                            reason = reference_shape ? 16 : 17;
                            break;
                        }
                        if (move.words != 1 ||
                            move.source_offset != from_layout.ranges().values[move.source_value].offset ||
                            move.destination_offset != to_layout.ranges().values[move.destination].offset) {
                            reason = 4;
                            break;
                        }
                    }
                }
            }
            direct_reject_reason = reason;
        }
        if (cost_profile_ && admission_start) {
            const auto admission_end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_parameter_admission_cpu(
                admission_end >= admission_start ? admission_end - admission_start : 0);
        }
        if (direct_scalar_transfer) {
            bool valid_values=true;
            const auto validate_and_copy = [&](auto output, auto input) {
                auto* destination_flags=reinterpret_cast<unsigned char*>(
                    output.data()+2*to_layout.storage().component_words);
                const auto* source_flags=reinterpret_cast<const unsigned char*>(
                    input.data()+2*from_layout.storage().component_words);
                for (const auto& move : admitted_plan->parameter_moves) {
                    if (move.source_value >= from_layout.ranges().values.size() ||
                        move.destination >= to_layout.ranges().values.size() ||
                        source_flags[move.source_value] == 0 ||
                        destination_flags[move.destination] != 0) {
                        valid_values=false; return;
                    }
                }
                for (const auto& move : admitted_plan->parameter_moves) {
                    std::copy_n(input.begin()+move.source_offset,1,
                        output.begin()+move.destination_offset);
                    destination_flags[move.destination]=1;
                }
            };
            if (destination.storage_ == source.storage_) {
                    destination.storage_->with_pair_words_admitted(destination.memory_,source.memory_,validate_and_copy);
            } else {
                destination.storage_->with_words(destination.memory_,[&](auto output) {
                    source.storage_->with_words(source.memory_,[&](auto input) {
                        validate_and_copy(output,input);
                    });
                });
            }
            if (valid_values) {
                if (cost_profile_) cost_profile_->record_native_parameter_direct_copy();
                return true;
            }
            direct_reject_reason = 7; // initialized-state/ownership flags rejected the copy
        }
        if (authenticated && cost_profile_ && direct_reject_reason)
            cost_profile_->record_native_parameter_transfer_reject(direct_reject_reason);
        // Reference-bearing admitted calls can use the existing transactional
        // transfer owner. It validates every reference edge while the source
        // frame is live, stages all words before publication, and updates the
        // destination initialized map atomically. This is deliberately not a
        // raw copy: it preserves the GC/root and ownership contract. If the
        // authenticated map is incomplete or the stronger shape proof does
        // not hold, retain the general validated fallback below.
        const bool has_reference_argument = authenticated && !source_has_borrowed_argument && admitted_plan &&
            admitted_plan->reference_transfer_candidate;
        if (has_reference_argument) {
            // ComponentCallSite and NativeCallPlan are immutable and
            // generation-bound. Admission already proved the complete
            // parameter order, argument indices, destinations, offsets,
            // shapes, and binding absence before publishing the plan. Once
            // both frame owners match, rechecking that immutable mapping on
            // every call only repeats proof work; dynamic initialized bits,
            // storage ownership, reference validation, and transactional
            // publication remain below. A mismatch still falls through to
            // the checked transfer owner.
            const bool reference_plan_complete = authenticated &&
                plan_frame_matches &&
                admitted_plan->site.get() == &site &&
                admitted_plan->parameter_moves.size() == target.parameters_.size();
            if (reference_plan_complete) {
                bool transferred=false;
                std::uint64_t callback_initialized_cpu = 0;
                std::uint64_t callback_validation_cpu = 0;
                std::uint64_t callback_staging_cpu = 0;
                std::uint64_t callback_publication_cpu = 0;
                const auto validate_copy_and_publish_admitted=[&](auto output,auto input) {
                        // Validate all source leaves before touching the
                        // destination payload. The callee's initialized bits
                        // remain clear until every validated range is copied.
                        const auto copy_words=[](auto* destination,const auto* source,
                            std::size_t words) noexcept {
                            if (words != 0)
                                std::memcpy(destination,source,words*sizeof(std::uint64_t));
                        };
                        auto* initialized=reinterpret_cast<unsigned char*>(
                            output.data()+2*to_layout.storage().component_words);
                        const auto* written=reinterpret_cast<const unsigned char*>(
                            input.data()+2*from_layout.storage().component_words);
                        bool references_valid = true;
                        // First validate every dynamic initialized bit before
                        // validating references or touching the destination.
                        // Plan/frame identity above authenticates all slot,
                        // shape, offset, and width bounds once at admission;
                        // repeating those immutable checks on every call was
                        // measurable work in the transfer loop. Only source
                        // initialization varies between activations.
                        const auto initialized_check_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                        for (const auto& move : admitted_plan->parameter_moves) {
                            if (!written[move.source_value]) {
                                references_valid=false;
                                break;
                            }
                        }
                        if (cost_profile_ && initialized_check_start) {
                            const auto initialized_check_end = cost_profile_->diagnostic_clock();
                            callback_initialized_cpu = initialized_check_end >= initialized_check_start
                                ? initialized_check_end - initialized_check_start : 0;
                            cost_profile_->record_native_parameter_initialized_check_cpu(
                                callback_initialized_cpu);
                        }
                        if (references_valid && admitted_plan->reference_leaf_map_complete) {
                            if (cost_profile_) {
                                for (const auto& leaf : admitted_plan->reference_leaves) {
                                    if (cost_profile_) {
                                        cost_profile_->record_native_parameter_reference_leaf();
                                        if (leaf.reference)
                                            cost_profile_->record_native_parameter_reference_validation();
                                    }
                                }
                            }
                            const auto validation_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                            references_valid=this->references_->validate_authenticated_leaves(
                                *shapes_,input,admitted_plan->reference_leaves,error);
                            if (cost_profile_ && validation_start) {
                                const auto validation_end = cost_profile_->diagnostic_clock();
                                const auto validation_cpu = validation_end >= validation_start
                                    ? validation_end - validation_start : 0;
                                callback_validation_cpu += validation_cpu;
                                cost_profile_->record_native_parameter_validation_cpu(validation_cpu);
                            }
                        } else if (references_valid) {
                            // Dynamic-discriminator shapes keep the checked
                            // per-value traversal and its original fallback.
                            for (const auto& move : admitted_plan->parameter_moves) {
                                const auto words_count=move.words;
                                bool move_valid=false;
                                const auto validation_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                                const auto leaves = admitted_plan->leaves_for(move);
                                if (move.reference_leaf_map_complete) {
                                    move_valid=true;
                                    for (const auto& leaf : leaves) {
                                        if (cost_profile_) {
                                            cost_profile_->record_native_parameter_reference_leaf();
                                            if (leaf.reference)
                                                cost_profile_->record_native_parameter_reference_validation();
                                        }
                                        const auto payload=input[leaf.source_offset];
                                        if (leaf.reference && !this->references_->validate_authenticated_leaf(
                                            leaf.kind,*shapes_,leaf.source_shape,
                                            this->reference(leaf.kind,payload),error)) {
                                            move_valid=false;
                                            break;
                                        }
                                        if (!leaf.reference && leaf.kind==IR_TYPE_I1 && payload>1) {
                                            error="component Bool payload is invalid";
                                            move_valid=false;
                                            break;
                                        }
                                    }
                                } else {
                                    move_valid=walk_component_value(*shapes_,move.source_shape,
                                        input.subspan(move.source_offset,words_count),{},true,this->traversal_,
                                        [&](std::uint32_t shape,IRTypeKind kind,std::uint64_t payload){
                                            if (cost_profile_)
                                                cost_profile_->record_native_parameter_reference_validation();
                                            return this->references_->validate(
                                                this->references_->context.get(),*shapes_,shape,
                                                this->reference(kind,payload),error);
                                        },error);
                                }
                                if (cost_profile_ && validation_start) {
                                    const auto validation_end=cost_profile_->diagnostic_clock();
                                    const auto validation_cpu = validation_end>=validation_start
                                        ? validation_end-validation_start : 0;
                                    callback_validation_cpu += validation_cpu;
                                    cost_profile_->record_native_parameter_validation_cpu(validation_cpu);
                                }
                                if (!move_valid) {
                                    references_valid=false;
                                    break;
                                }
                            }
                        }
                        if(!references_valid)return;
                        const auto staging_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                        for (const auto& move : admitted_plan->parameter_moves) {
                            const auto words_count=move.words;
                            if (cost_profile_)
                                cost_profile_->record_native_parameter_copied_words(words_count);
                            copy_words(output.data()+move.destination_offset,
                                input.data()+move.source_offset,words_count);
                        }
                        if (cost_profile_ && staging_start) {
                            const auto staging_end = cost_profile_->diagnostic_clock();
                            callback_staging_cpu = staging_end >= staging_start
                                ? staging_end - staging_start : 0;
                            cost_profile_->record_native_parameter_staging_cpu(callback_staging_cpu);
                        }
                        // Initialized bits are the publication boundary seen
                        // by root enumeration and value access. Publish none
                        // until every validated payload range has been copied.
                        const auto publication_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                        for (const auto& move : admitted_plan->parameter_moves) {
                            initialized[move.destination]=1;
                        }
                        if (cost_profile_ && publication_start) {
                            const auto publication_end = cost_profile_->diagnostic_clock();
                            callback_publication_cpu = publication_end >= publication_start
                                ? publication_end - publication_start : 0;
                            cost_profile_->record_native_parameter_publication_cpu(callback_publication_cpu);
                        }
                        transferred=true;
                };
                std::uint64_t callback_cpu = 0;
                const auto timed_stage_and_publish = [&](auto output, auto input) {
                    const auto callback_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                    validate_copy_and_publish_admitted(output, input);
                    if (cost_profile_ && callback_start) {
                        const auto callback_end = cost_profile_->diagnostic_clock();
                        callback_cpu = callback_end >= callback_start ? callback_end - callback_start : 0;
                        const auto attributed = callback_initialized_cpu + callback_validation_cpu +
                            callback_staging_cpu + callback_publication_cpu;
                        cost_profile_->record_native_parameter_owner_setup_cpu(
                            callback_cpu >= attributed ? callback_cpu - attributed : 0);
                    }
                };
                const auto storage_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                if (destination.storage_ == source.storage_)
                    destination.storage_->with_pair_words_admitted(destination.memory_,source.memory_,timed_stage_and_publish);
                else
                    destination.storage_->with_words(destination.memory_,[&](auto output) {
                        source.storage_->with_words(source.memory_,[&](auto input) {
                            timed_stage_and_publish(output,input);
                        });
                    });
                if (cost_profile_ && storage_start) {
                    const auto storage_end = cost_profile_->diagnostic_clock();
                    const auto storage_cpu = storage_end >= storage_start ? storage_end - storage_start : 0;
                    cost_profile_->record_native_parameter_storage_boundary_cpu(
                        storage_cpu >= callback_cpu ? storage_cpu - callback_cpu : 0);
                }
                if (transferred) {
                    if (cost_profile_) cost_profile_->record_native_parameter_owner_copy();
                    return true;
                }
                error.clear();
                const bool complete_mapping = std::all_of(target.parameters_.begin(),
                    target.parameters_.end(), [&](const auto& parameter) {
                        return parameter.argument < site.arguments_.size();
                    });
                if (complete_mapping) {
                    std::string staged_error;
                    const auto fallback_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
                    const auto transferred = transfer_impl(destination, *this, source,
                        target.parameters_.size(), [&](auto index) {
                            const auto parameter = target.parameters_[index];
                            return ComponentTransfer{parameter.destination, site.arguments_[parameter.argument]};
                        }, staged_error);
                    if (cost_profile_ && fallback_start) {
                        const auto fallback_end = cost_profile_->diagnostic_clock();
                        cost_profile_->record_native_parameter_checked_fallback_cpu(
                            fallback_end >= fallback_start ? fallback_end - fallback_start : 0);
                    }
                    if (transferred) {
                        if (cost_profile_) cost_profile_->record_native_parameter_owner_copy();
                        return true;
                    }
                }
            }
        }
        // Validate every argument before publishing any reference.  A second
        // read-only pass below preserves that atomicity without allocating a
        // temporary vector for the common scalar-only native call.
        const auto fallback_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
        const auto record_fallback_cpu = [&]() {
            if (cost_profile_ && fallback_start) {
                const auto fallback_end = cost_profile_->diagnostic_clock();
                cost_profile_->record_native_parameter_checked_fallback_cpu(
                    fallback_end >= fallback_start ? fallback_end - fallback_start : 0);
            }
        };
        std::size_t reference_argument_count=0;
        bool arguments_valid=true;
        source.storage_->with_words(source.memory_,[&](auto input_words){
            destination.storage_->with_words(destination.memory_,[&](auto output_words){
                const auto* source_flags=reinterpret_cast<const unsigned char*>(
                    input_words.data()+2*from_layout.storage().component_words);
                const auto* destination_flags=reinterpret_cast<const unsigned char*>(
                    output_words.data()+2*to_layout.storage().component_words);
                for(const auto parameter:target.parameters_){
                    if(parameter.destination>=to_layout.ranges().values.size() ||
                       parameter.argument>=site.arguments_.size()){
                        error="admitted argument transfer names an absent value";
                        arguments_valid=false;return;
                    }
                    const auto source_value=site.arguments_[parameter.argument];
                    if(source_value>=from_layout.ranges().values.size()){
                        error="admitted argument transfer names an absent value";
                        arguments_valid=false;return;
                    }
                    const auto& to=to_layout.ranges().values[parameter.destination];
                    const auto& from=from_layout.ranges().values[source_value];
                    const bool source_borrowed=source_value<source_record.borrowed_values.size() &&
                        source_record.borrowed_values[source_value]!=nullptr;
                    if((!source_borrowed && source_flags[source_value]==0) || destination_flags[parameter.destination]!=0 ||
                       to.shape==UINT32_MAX || from.shape==UINT32_MAX ||
                       !(shapes_->graph().structurally_equivalent(to.shape,from.shape) ||
                         shapes_->graph().relocatable_equivalent(to.shape,from.shape))){
                        error="admitted argument transfer has an invalid initialized value";
                        arguments_valid=false;return;
                    }
                    if(shapes_->layouts()[to.shape].contains_references)
                        ++reference_argument_count;
                }
            });
        });
        if(!arguments_valid){record_fallback_cpu();return false;}
        if(reference_argument_count!=0){
            for(const auto parameter:target.parameters_){
                const auto source_value=site.arguments_[parameter.argument];
                const auto& to=to_layout.ranges().values[parameter.destination];
                if(shapes_->layouts()[to.shape].contains_references &&
                   !publish_return_value(destination,source,parameter.destination,source_value,error)){
                    record_fallback_cpu();
                    return false;
                }
            }
        }
        bool accepted=false;
        const auto transfer=[&](auto output,auto input){
            auto* initialized=reinterpret_cast<unsigned char*>(output.data()+2*to_layout.storage().component_words);
            const auto* source_initialized=reinterpret_cast<const unsigned char*>(input.data()+2*from_layout.storage().component_words);
            for(const auto parameter:target.parameters_){
                if(parameter.argument>=site.arguments_.size() || parameter.destination>=to_layout.ranges().values.size()){
                    error="admitted argument transfer names an absent value";return;
                }
                const auto source_value=site.arguments_[parameter.argument];
                if(source_value>=from_layout.ranges().values.size()){
                    error="admitted argument transfer names an absent value";return;
                }
                const auto& to=to_layout.ranges().values[parameter.destination];
                const auto& from=from_layout.ranges().values[source_value];
                if(to.shape==UINT32_MAX || from.shape==UINT32_MAX ||
                    to.shape>=shapes_->layouts().size() || from.shape>=shapes_->layouts().size()){
                    error="admitted argument transfer has an absent shape";return;
                }
                const auto contains_references=shapes_->layouts()[from.shape].contains_references;
                const auto* borrowed=source_value<source_record.borrowed_values.size()
                    ? source_record.borrowed_values[source_value] : nullptr;
                if(!inline_value(to_layout,output,parameter.destination,error) ||
                    !inline_value(from_layout,input,source_value,error) ||
                    (!borrowed && !source_initialized[source_value]) || (initialized[parameter.destination] && !contains_references)){
                    error="admitted argument transfer has an invalid initialized value";return;
                }
                if(!(shapes_->graph().structurally_equivalent(to.shape,from.shape) ||
                      shapes_->graph().relocatable_equivalent(to.shape,from.shape))){
                    error="admitted argument transfer differs from its frozen shape";return;
                }
                const auto words=shapes_->layouts()[to.shape].words;
                if(contains_references) continue;
                // The frozen call site and canonical shape certificate make
                // this an internal word transfer; ownership was established
                // when the value entered the managed domain.
                const auto* source_words=borrowed ? borrowed : input.data()+from.offset;
                if(words)std::memmove(output.data()+to.offset,source_words,words*sizeof(std::uint64_t));
            }
            for(const auto parameter:target.parameters_){
                initialized[parameter.destination]=1;
            }
            accepted=true;
        };
        if(destination.storage_==source.storage_ && destination.storage_->contains(destination.memory_) && destination.storage_->contains(source.memory_))
            destination.storage_->with_pair_words(destination.memory_,source.memory_,transfer);
        else
            destination.storage_->with_words(destination.memory_,[&](auto output){source.storage_->with_words(source.memory_,[&](auto input){transfer(output,input);});});
        if (accepted && cost_profile_)
            cost_profile_->record_native_parameter_validated_copy();
        record_fallback_cpu();
        return accepted;
    }
public:
    bool transfer(const Handle& destination,const Handle& source,std::span<const ComponentTransfer> transfers,std::string& error){
        error.clear();if(!enter(error)||!valid(destination,error)||!valid(source,error))return false;Busy guard(busy_);
        if(frames_[destination.slot_].phase!=Phase::Running || frames_[destination.slot_].execution){error="transfer requires a running destination";return false;}
        return transfer_impl(destination,*this,source,transfers.size(),[&](auto i){return transfers[i];},error);
    }
    // Preparation-only cross-job copy. Both execution owners exclude collection
    // and reentry while all source words are staged before destination publication.
    bool transfer_from(const Handle& destination,ComponentJobFrames& source_owner,const Handle& source,
        std::span<const ComponentTransfer> transfers,std::string& error){
        if(&source_owner==this)return transfer(destination,source,transfers,error);
        error.clear();if(!enter(error)||!source_owner.enter(error)||!valid(destination,error)||!source_owner.valid(source,error))return false;
        if(shapes_.get()!=source_owner.shapes_.get() || references_.get()!=source_owner.references_.get() ||
            frames_[destination.slot_].phase!=Phase::Running || frames_[destination.slot_].execution ||
            source_owner.frames_[source.slot_].phase!=Phase::Running){
            error="cross-job transfer requires an unstarted destination and exact canonical/reference owners";return false;
        }
        Busy destination_guard(busy_),source_guard(source_owner.busy_);
        return transfer_impl(destination,source_owner,source,transfers.size(),[&](auto i){return transfers[i];},error);
    }
private:
    bool install_captures_impl(const Handle& child,const CheckedComponentProgram& program,
        std::uint32_t selected_function,VjValue closure,std::string& error,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> pinned_plan={}){
        if(!closure.payload)return true;
        if(!busy_ || !valid(child,error) || !environment_owner_ || selected_function>=program.functions().size()){
            error="capture installation requires its private exact child owner";return false;
        }
        const auto& execution=frames_[child.slot_].execution;
        if(execution && (execution->program!=&program || execution->function!=selected_function)){
            error="capture installation differs from its bound child";return false;
        }
        const auto selected_plan=execution ? execution->plan :
            (pinned_plan ? std::move(pinned_plan) : program.function_plan(selected_function,error));
        if(!selected_plan || !selected_plan->target || frames_[child.slot_].layout.get()!=selected_plan->frame.get()){
            if(error.empty())error="capture installation requires its private exact child plan";return false;
        }
        const auto& selected_layout=*selected_plan;
        const auto& target=selected_layout.target;
        const bool exact_capture_layout =
            environment_owner_->program()->shapes().get() == target->frame_->owner().get();
        const bool installed=environment_owner_->borrow_closure(closure,[&](const auto& plan,const auto& captures,auto& detail){
            if(plan.target!=selected_function || plan.signature!=target->signature_){detail="closure capture plan differs from selected child";return false;}
            bool accepted=false;child.storage_->with_words(child.memory_,[&](auto words){const auto& dimensions=target->frame_->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                auto bindings=words.subspan(dimensions.binding_offset,dimensions.binding_words);
                ComponentValueAccess access(target->frame_,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},bindings);
                for(std::size_t i=0;i<captures.size();++i){const auto& spec=plan.captures[i];const auto local=selected_layout.local_base+spec.target_local;
                    if(local>=target->frame_->ranges().values.size() ||
                       target->frame_->ranges().values[local].shape==UINT32_MAX ||
                       target->frame_->ranges().values[local].shape+1!=spec.type_word){
                        detail="closure capture destination differs from the materialized target frame";return;
                    }
                    const auto binding=target->frame_->binding_index(local);
                    if(flags[local] || (binding!=UINT32_MAX&&bindings[binding])){detail="capture destination overlaps child parameters";return;}
                    if(spec.shared){
                        if(binding==UINT32_MAX || !environment_owner_->validate_cell(captures[i].cell,spec.type_word,detail))return;
                        bindings[binding]=captures[i].cell.payload;
                    }else if(exact_capture_layout){
                        // The live closure keeps its canonical snapshot rooted
                        // throughout this borrow in the same reference domain.
                        const auto& destination=target->frame_->ranges().values[local];
                        if(!access.publish_validated(local,destination,captures[i].words,detail))return;
                    }else if(!access.publish(local,captures[i].words,detail))return;
                }accepted=true;
            });return accepted;
        },error);
        return installed;
    }
    bool install_prepared_captures_impl(const Handle& child,
        const CheckedComponentProgram& program, std::uint32_t selected_function,
        const ComponentEnvironmentStore::PreparedClosure& prepared,
        std::string& error) {
        if (!busy_ || !valid(child,error) || !environment_owner_ ||
            selected_function >= program.functions().size()) {
            error = "prepared capture installation requires its private exact child owner";
            return false;
        }
        const auto& execution=frames_[child.slot_].execution;
        if(execution && (execution->program!=&program || execution->function!=selected_function)){
            error="prepared capture installation differs from its bound child";return false;
        }
        const auto selected_plan=execution ? execution->plan : program.function_plan(selected_function,error);
        if(!selected_plan || !selected_plan->target || frames_[child.slot_].layout.get()!=selected_plan->frame.get()){
            if(error.empty())error="prepared capture installation requires its private exact child plan";return false;
        }
        const auto& selected_layout = *selected_plan;
        const auto& target = selected_layout.target;
        if (prepared.target != selected_function || prepared.signature != target->signature_) {
            error = "prepared closure capture plan differs from selected child";
            return false;
        }
        bool accepted = false;
        child.storage_->with_words(child.memory_, [&](auto words) {
            const auto& dimensions = target->frame_->storage();
            auto* flags = reinterpret_cast<unsigned char*>(words.data() + 2 * dimensions.component_words);
            auto bindings = words.subspan(dimensions.binding_offset, dimensions.binding_words);
            ComponentValueAccess access(target->frame_, references_,
                words.first(dimensions.component_words),
                words.subspan(dimensions.component_words, dimensions.component_words),
                {flags, dimensions.values},
                {flags + dimensions.values, dimensions.values},
                words.subspan(2 * dimensions.component_words + dimensions.flag_words,
                              dimensions.traversal_words), {}, bindings);
            for (const auto& capture : prepared.captures) {
                const auto local = selected_layout.local_base + capture.target_local;
                if (local >= target->frame_->ranges().values.size() ||
                    target->frame_->ranges().values[local].shape == UINT32_MAX ||
                    target->frame_->ranges().values[local].shape + 1 != capture.type_word) {
                    error = "prepared capture destination differs from materialized target frame";
                    return;
                }
                const auto binding = target->frame_->binding_index(local);
                if (flags[local] || (binding != UINT32_MAX && bindings[binding])) {
                    error = "prepared capture destination overlaps child parameters";
                    return;
                }
                if (capture.shared) {
                    if (binding == UINT32_MAX || !capture.cell.payload) {
                        error = "prepared shared capture has no canonical cell binding";
                        return;
                    }
                    bindings[binding] = capture.cell.payload;
                } else if (capture.snapshot.size() != capture.words ||
                           !access.publish(local, capture.snapshot, error)) {
                    if (error.empty()) error = "prepared capture snapshot publication failed";
                    return;
                }
            }
            accepted = true;
        });
        return accepted;
    }
    struct Invocation {
        std::shared_ptr<const ComponentCallSite> site;
        std::shared_ptr<const ComponentCallTarget> target;
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        std::uint32_t function;
        VjValue closure{};
        VjValue callable{};
        bool native=false;
    };
    std::unique_ptr<AsyncPreparation> prepare_async_child_impl(const Handle& caller,
        std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error,
        const Invocation* resolved=nullptr);
    std::optional<Invocation> select_indirect_impl(const Handle& caller,std::string& error){
        if(!busy_ || !valid(caller,error)){if(error.empty())error="indirect selection requires its guarded owner";return {};}
        std::shared_ptr<const ComponentCallSite> site;std::shared_ptr<const ComponentCallTarget> target;
        std::optional<std::uint32_t> selected;VjValue closure{};
        const auto& record=frames_[caller.slot_];
        if(caller.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::IndirectCall){error="indirect entry requires its pending deepest caller";return {};}
        const auto& cursor=*record.execution;
        if(!cursor.plan){error="indirect selection has no pinned caller plan";return {};}
        const auto& function=*cursor.plan;
        if(cursor.instruction>=function.site_indices.size() || function.site_indices[cursor.instruction]==UINT32_MAX){error="indirect entry has no frozen site";return {};}
        const auto& admitted=cursor.program->indirect_sites()[function.site_indices[cursor.instruction]];site=admitted.site;
        const auto* at=range(*record.layout,admitted.function_value,error);if(!at)return {};
        std::optional<std::uint64_t> payload;caller.storage_->with_words(caller.memory_,[&](auto words){
            const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
            if(!inline_value(*record.layout,words,admitted.function_value,error) || !flags[admitted.function_value] || shapes_->layouts()[at->shape].words!=1)return;
            payload=words[at->offset];
        });
        if(!payload){if(error.empty())error="indirect callable is uninitialized";return {};}
        const VjValue callable{VJ_VALUE_FUNCTION_ID,references_->value_arena,*payload};
        auto callable_shape = at->shape;
        if (site->interface_receiver_) {
            if (ComponentEnvironmentStore::is_closure(*payload) ||
                ComponentNativeCallable::is_native(*payload) ||
                *payload >= cursor.program->functions().size()) {
                error = "interface method does not name an admitted package function";
                return {};
            }
            const auto signature = cursor.program->functions()[*payload].signature;
            if (!signature || signature - 1 >= shapes_->graph().nodes().size() ||
                shapes_->graph().nodes()[signature - 1].kind != IR_TYPE_FUNCTION) {
                error = "interface method target has no admitted implementation signature";
                return {};
            }
            // The source call uses the interface method signature, which omits
            // the implementation receiver. Validate the function reference
            // against its retained executable signature; interface dispatch
            // below checks the contract and binds the boxed concrete receiver.
            callable_shape = signature - 1;
        }
        if(!references_->validate(references_->context.get(),*shapes_,callable_shape,callable,error))return {};
        std::optional<std::uint32_t> interface_concrete_type_word;
        if (site->interface_receiver_) {
            if (!operations_owner_ || !operations_owner_->heap_ ||
                ComponentEnvironmentStore::is_closure(*payload) ||
                ComponentNativeCallable::is_native(*payload)) {
                error = "interface method does not name an admitted package function";
                return {};
            }
            const auto* receiver_range = range(*record.layout, *site->interface_receiver_, error);
            if (!receiver_range || receiver_range->shape >= shapes_->graph().nodes().size() ||
                !checked_type_node_is_interface_nominal(shapes_->graph().nodes()[receiver_range->shape]) ||
                shapes_->layouts()[receiver_range->shape].words != 1) {
                if (error.empty()) error = "interface dispatch receiver has no admitted interface shape";
                return {};
            }
            std::optional<std::uint64_t> receiver_payload;
            caller.storage_->with_words(caller.memory_, [&](auto words) {
                const auto* flags = reinterpret_cast<const unsigned char*>(
                    words.data() + 2 * record.layout->storage().component_words);
                if (!inline_value(*record.layout, words, *site->interface_receiver_, error) ||
                    (!flags[*site->interface_receiver_] &&
                     (*site->interface_receiver_ >= record.borrowed_values.size() ||
                      !record.borrowed_values[*site->interface_receiver_]))) {
                    if (error.empty()) error = "interface dispatch receiver is uninitialized";
                    return;
                }
                const auto* borrowed = *site->interface_receiver_ < record.borrowed_values.size()
                    ? record.borrowed_values[*site->interface_receiver_] : nullptr;
                receiver_payload = borrowed ? borrowed[0] : words[receiver_range->offset];
            });
            if (!receiver_payload) return {};
            const auto receiver_kind = shapes_->graph().nodes()[receiver_range->shape].kind;
            const auto view = operations_owner_->heap_->interface_view(receiver_range->shape,
                reference(receiver_kind, *receiver_payload), error);
            if (!view || site->interface_method_index_ >= view->methods.size() ||
                view->methods[site->interface_method_index_] != *payload) {
                if (error.empty()) error = "interface method value differs from its boxed method table";
                return {};
            }
            interface_concrete_type_word = view->concrete_type_word;
        }
        if(ComponentEnvironmentStore::is_closure(*payload)){
            if(!environment_owner_ || !environment_owner_->borrow_closure(callable,[&](const auto& plan,const auto&,auto& detail){
                if(!plan.signature || !site->signature_ || !shapes_->graph().structurally_equivalent(plan.signature-1,site->signature_-1)){detail="indirect closure signature differs";return false;}
                if (cursor.program->linked_program()) {
                    if (!plan.target_identity || !cursor.program->function_matches_owner(
                            plan.target, *plan.target_identity)) {
                        detail="indirect closure target has no authenticated package-local owner"; return false;
                    }
                }
                selected=plan.target; return true;
            },error))return {};
            closure=callable;
        }else if(ComponentNativeCallable::is_native(*payload)){
            const auto native=ComponentNativeCallable::lookup(*program_owner_,*payload,error);
            if(!native)return {};
            if(native->signature!=site->signature_){error="native callable differs from frozen indirect caller signature";return {};}
            return Invocation{std::move(site),{}, {},UINT32_MAX,{},callable,true};
        }else{
            if(*payload>=cursor.program->functions().size() || cursor.program->functions()[*payload].closure_code){error="plain callable has no valid uncaptured body";return {};}
            if (cursor.program->linked_program()) {
                const auto identity = cursor.program->function_owner(
                    static_cast<std::uint32_t>(*payload));
                if (!identity || !cursor.program->function_matches_owner(
                        static_cast<std::uint32_t>(*payload), *identity)) {
                    error="plain callable has no authenticated package-local owner"; return {};
                }
            }
            selected=static_cast<std::uint32_t>(*payload);
        }
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> plan;
        if(environment_candidate_map_)
            plan=environment_candidate_map_->function_plan(*cursor.program,*selected);
        else {
            if (!cursor.program->ensure_function_plan(*selected,error)) return {};
            plan=cursor.program->function_plan(*selected,error);
        }
        if (!plan) return {};
        target=plan->target;
        if (!target) { error = "indirect target has no frozen call plan"; return {}; }
        if (site->interface_receiver_ &&
            !interface_signature_matches(*site, *target, *interface_concrete_type_word)) {
            error = "interface implementation signature differs from its checked method";
            return {};
        }
        return Invocation{std::move(site),std::move(target),std::move(plan),*selected,closure,callable,false};
    }
    std::optional<Handle> enter_call_impl(const Handle& caller,std::shared_ptr<const ComponentCallSite> site,std::string& error,
        std::shared_ptr<const ComponentCallTarget> selected={},std::optional<std::uint32_t> indirect_target={},VjValue closure={},bool admitted_static=false,bool overflow=false,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> preauthenticated_plan={},
        const CheckedComponentProgram::NativeCallPlan* native_call_plan=nullptr){
        error.clear();if(!enter(error)||!valid(caller,error))return {};Busy guard(busy_);
        auto target=selected?selected:(site?site->target_:nullptr);
        // An admitted native call already carries the immutable signature
        // proof from the checked call plan.  Repeating structural graph
        // equivalence here was the dominant avoidable cost in nativeCall.
        // Keep the dynamic owner check below; only the expensive graph walk
        // is elided for the authenticated path.
        const bool signature_matches = admitted_static || (site && site->interface_receiver_) ? true :
            (site && target && site->signature_ && target->signature_ &&
             site->signature_ <= shapes_->graph().nodes().size() && target->signature_ <= shapes_->graph().nodes().size() &&
             shapes_->graph().structurally_equivalent(site->signature_-1, target->signature_-1));
        const bool target_owner_matches = target && target->frame_ &&
            target->frame_->owner().get()==shapes_.get();
        const bool invalid_deepest = caller.slot_+1!=frames_.size() || frames_[caller.slot_].phase!=Phase::Running ||
            frames_[caller.slot_].sequence==UINT64_MAX || !site || !target || target->asynchronous_ ||
            !target_owner_matches || (!admitted_static && (site->caller_.get()!=frames_[caller.slot_].layout.get() ||
            !signature_matches || (!indirect_target && site->target_ && site->target_.get()!=target.get())));
        if(invalid_deepest){
            error="call requires a running deepest caller and its admitted synchronous target";
            if (site && target) {
                error += " [caller=" + std::to_string(site->caller_.get()==frames_[caller.slot_].layout.get()) +
                    ",owner=" + std::to_string(target->frame_->owner().get()==shapes_.get()) +
                    ",sig=" + std::to_string(signature_matches) +
                    ",target=" + std::to_string(!site->target_ || site->target_.get()==target.get()) +
                    ",deepest=" + std::to_string(caller.slot_ + 1 == frames_.size()) +
                    ",phase=" + std::to_string(static_cast<unsigned>(frames_[caller.slot_].phase)) +
                    ",incoming=" + std::to_string(frames_[caller.slot_].incoming.has_value()) +
                    ",execution=" + std::to_string(frames_[caller.slot_].execution.has_value()) +
                    ",sequence_max=" + std::to_string(frames_[caller.slot_].sequence == UINT64_MAX) +
                    ",async=" + std::to_string(target->asynchronous()) + "]";
            }
            return {};
        }
        std::optional<Execution> execution;
        std::shared_ptr<const CheckedFunctionTables> authenticated_direct_body;
        if(const auto& cursor=frames_[caller.slot_].execution){
            if(!cursor->plan){error="call has no pinned caller plan";return {};}
            const auto& function=*cursor->plan;
            if(indirect_target){
                const auto target_plan=environment_candidate_map_
                    ? environment_candidate_map_->function_plan(*cursor->program,*indirect_target)
                    : cursor->program->function_plan(*indirect_target,error);
                if(cursor->returned || !cursor->pending || cursor->pending->action!=Action::IndirectCall ||
                    cursor->instruction>=function.site_indices.size() || function.site_indices[cursor->instruction]==UINT32_MAX ||
                    *indirect_target>=cursor->program->functions().size() ||
                    cursor->program->indirect_sites()[function.site_indices[cursor->instruction]].site.get()!=site.get() ||
                    !target_plan || target_plan->target.get()!=target.get()){
                    error="indirect call differs from its pending admitted target";return {};
                }
                const auto target_body=environment_candidate_map_ && target_plan
                    ? target_plan->body_owner : cursor->program->executable_body(*indirect_target);
                if(!target_body){error="indirect call target has no executable body";return {};}
                execution.emplace(Execution{cursor->program,*indirect_target,target_body->descriptor.entry_block});
            }else{
            if(cursor->returned || !cursor->pending ||
                cursor->pending->action!=Action::ManagedCall ||
                cursor->instruction>=function.site_indices.size() || function.site_indices[cursor->instruction]==UINT32_MAX ||
                function.site_indices[cursor->instruction]>=cursor->program->direct_sites().size()){error="call is not the cursor's pending admitted direct call";return {};}
            // The native caller already carries the immutable direct-site,
            // caller-plan, caller-body, and target-body proof.  Reuse that
            // exact generation-bound target when every identity matches;
            // otherwise retain the ordinary catalog lookup below.  This
            // removes repeated direct-site/target resolution from the hot
            // admitted-call path without weakening the dynamic pending-call
            // or frame-owner checks that follow.
            bool authenticated_direct_plan = admitted_static && native_call_plan &&
                native_call_plan->site.get()==site.get() &&
                native_call_plan->caller==cursor->function &&
                native_call_plan->instruction==cursor->instruction &&
                native_call_plan->caller_plan.get()==cursor->plan.get() &&
                native_call_plan->caller_body.get()==cursor->body_owner.get() &&
                native_call_plan->target<cursor->program->functions().size() &&
                native_call_plan->target_body &&
                native_call_plan->target_plan &&
                !cursor->program->functions()[native_call_plan->target].closure_code &&
                native_call_plan->target_plan->target.get()==target.get() &&
                cursor->program->is_current_function_plan(native_call_plan->target,*native_call_plan->target_plan);
            if (authenticated_direct_plan) {
                auto current_body=cursor->program->executable_body(native_call_plan->target);
                authenticated_direct_plan = current_body.get() == native_call_plan->target_body.get();
                if (authenticated_direct_plan) authenticated_direct_body=std::move(current_body);
            }
            if (authenticated_direct_plan) {
                const auto& authenticated_body=*native_call_plan->target_body;
                if (authenticated_body.descriptor.asynchronous ||
                    !cursor->program->is_current_function_plan(native_call_plan->target,*native_call_plan->target_plan)) {
                    error="authenticated direct call plan is stale";return {};
                }
                execution.emplace(Execution{cursor->program,native_call_plan->target,
                    native_call_plan->target_body->descriptor.entry_block});
            } else {
            const auto direct_index=function.site_indices[cursor->instruction];
            const auto& admitted=cursor->program->direct_sites()[direct_index];
            const auto resolved_target=admitted.resolved_target;
            const auto target_plan=environment_candidate_map_
                ? environment_candidate_map_->function_plan(*cursor->program,resolved_target)
                : cursor->program->function_plan(resolved_target,error);
            if(resolved_target==UINT32_MAX || resolved_target>=cursor->program->functions().size() ||
                admitted.site.get()!=site.get() ||
                !target_plan || target_plan->target.get()!=target.get() ||
                cursor->program->functions()[resolved_target].closure_code){error="call target differs from its executable body";return {};}
                const auto target_body=environment_candidate_map_ && target_plan
                    ? target_plan->body_owner : cursor->program->executable_body(resolved_target);
                if(!target_body){error="direct call target has no executable body";return {};}
                execution.emplace(Execution{cursor->program,resolved_target,target_body->descriptor.entry_block});
            }
            }
        }
        if (!execution) { error="call has no authenticated child execution"; return {}; }
        const auto* plan_program = execution->program;
        if (!plan_program) { error="call target has no owning program"; return {}; }
        const auto generation_plan=environment_candidate_map_
            ? environment_candidate_map_->function_plan(*plan_program,execution->function) : nullptr;
        auto child_body = generation_plan ? generation_plan->body_owner : std::move(authenticated_direct_body);
        if (!child_body && !generation_plan) child_body=plan_program->executable_body(execution->function);
        if (!child_body) { error="call target has no executable body"; return {}; }
        const auto plan_matches_body = [&](const auto& plan, const auto& body) {
            return plan && plan->frame && plan->body_owner && body &&
                plan->body_owner.get() == body.get() &&
                plan->frame->ranges().values.size() ==
                    static_cast<std::size_t>(body->descriptor.value_count) + body->descriptor.local_count;
        };
        if (!generation_plan && target->frame_->ranges().values.size() !=
            static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count) {
            plan_program->invalidate_function_plan_if_body_shape_mismatch(
                execution->function,
                static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count);
        }
        // Read the plan through the synchronized snapshot API.  Direct reads
        // of functions()[].executable can observe a plan replacement between
        // body publication and call admission, which was the source of the
        // non-convergent plan/body failure.  One retry is enough because each
        // retry is tied to a new immutable body identity; repeated failure is
        // reported with both identities instead of looping.
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> admitted_plan =
            std::move(preauthenticated_plan);
        bool native_shape_proof = false;
        if(generation_plan){
            if(!plan_matches_body(generation_plan,child_body) || target.get()!=generation_plan->target.get()){
                error="indirect candidate call differs from its pinned generation";return {};
            }
            admitted_plan=generation_plan;
        } else if (admitted_static && admitted_plan) {
            // NativeCallPlan is published from the same checked program and
            // body generation that authenticated this call. Reuse that
            // immutable proof, but retain the body/shape check at the frame
            // boundary so a retired generation can only fall back.
            const auto& caller_cursor = frames_[caller.slot_].execution;
            const auto caller_body = caller_cursor && caller_cursor->body_owner
                ? caller_cursor->body_owner
                : (caller_cursor ? plan_program->executable_body(caller_cursor->function) : nullptr);
            // This is intentionally stricter than target body/frame identity:
            // two call sites may share a target while carrying different
            // parameter maps.  Only the exact authenticated site, caller
            // cursor and generation may skip the repeated immutable proof.
            native_shape_proof = native_call_plan &&
                native_call_plan->site.get() == site.get() &&
                native_call_plan->target == execution->function &&
                native_call_plan->target_plan.get() == admitted_plan.get() &&
                native_call_plan->target_body.get() == child_body.get() &&
                admitted_plan->body_owner.get() == child_body.get() &&
                target->frame_.get() == admitted_plan->frame.get() &&
                caller_cursor &&
                native_call_plan->caller == caller_cursor->function &&
                native_call_plan->instruction == caller_cursor->instruction &&
                native_call_plan->caller_plan &&
                caller_cursor->plan.get() == native_call_plan->caller_plan.get() &&
                native_call_plan->caller_body.get() == caller_body.get();
            if (!native_shape_proof && !plan_matches_body(admitted_plan, child_body)) {
                error="admitted native call plan no longer matches its executable body";
                return {};
            }
            // Keep the O(1) frame-size invariant below even for the fast path;
            // malformed or stale package data must still fail closed.
            if (target->frame_->ranges().values.size() !=
                static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count) {
                error="admitted native call target frame/body shape mismatch";
                return {};
            }
            if (native_shape_proof) {
                child_body = admitted_plan->body_owner;
            }
        } else {
            for (unsigned attempt = 0; attempt != 2; ++attempt) {
                if (!plan_program->ensure_function_plan(execution->function, error)) return {};
                admitted_plan = plan_program->function_plan(execution->function, error);
                if (plan_matches_body(admitted_plan, child_body)) break;
                child_body = plan_program->executable_body(execution->function);
                if (!child_body || !plan_matches_body(admitted_plan, child_body)) {
                    if (child_body)
                        plan_program->invalidate_function_plan_if_body_shape_mismatch(
                            execution->function,
                    static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count);
                    if (attempt == 0) continue;
                    error = "call target plan did not converge on its body shape (plan=" +
                        std::to_string(admitted_plan && admitted_plan->frame ? admitted_plan->frame->ranges().values.size() : 0) +
                        ", body=" + std::to_string(child_body ? child_body->descriptor.value_count : 0) +
                        ", body_locals=" + std::to_string(child_body ? child_body->descriptor.local_count : 0) +
                        ", plan_body_values=" + std::to_string(admitted_plan && admitted_plan->body_owner ? admitted_plan->body_owner->descriptor.value_count : 0) +
                        ", plan_body_locals=" + std::to_string(admitted_plan && admitted_plan->body_owner ? admitted_plan->body_owner->descriptor.local_count : 0) +
                        ", same_body=" + std::to_string(admitted_plan && admitted_plan->body_owner && child_body && admitted_plan->body_owner.get() == child_body.get()) +
                        ", owner=" + std::to_string(admitted_plan && admitted_plan->body_owner ? 1 : 0) + ")";
                    return {};
                }
            }
        }
        if (!native_shape_proof && !plan_matches_body(admitted_plan, child_body)) {
            error = "call target plan/body snapshot is not admissible";
            return {};
        }
        child_body = admitted_plan->body_owner;
        if (!native_shape_proof && target->frame_->ranges().values.size() !=
            static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count) {
            target = ComponentCallTarget::freeze(admitted_plan->frame, target->signature_,
                target->parameters_, error);
            if (!target) return {};
        }
        if (!native_shape_proof && target->frame_->ranges().values.size() !=
            static_cast<std::size_t>(child_body->descriptor.value_count) + child_body->descriptor.local_count) {
            error = "call target frame/body shape mismatch (function=" + std::to_string(execution->function) +
                ", frame_values=" + std::to_string(target->frame_->ranges().values.size()) +
                ", body_values=" + std::to_string(child_body->descriptor.value_count) + ")";
            return {};
        }
        const auto frame_setup_start = cost_profile_ && admitted_static
            ? cost_profile_->diagnostic_clock() : 0;
        auto child=push_impl(target->frame_,error,overflow,false,admitted_static);
        if(!child && !overflow){
            const auto primary_error=error;
            error.clear();
            child=push_impl(target->frame_,error,true,false,admitted_static);
            if(!child && error.empty()) error=primary_error;
        }
        if (cost_profile_ && frame_setup_start) {
            const auto frame_setup_end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_frame_setup_cpu(
                frame_setup_end >= frame_setup_start ? frame_setup_end - frame_setup_start : 0);
        }
        if(!child)return {};
        std::uint64_t publication_start = 0;
        std::uint64_t capture_publication_start = 0;
        try {
            const auto transfer_start = cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
            const bool transferred = transfer_admitted_arguments(*child,caller,*site,*target,error,
                admitted_static,native_call_plan,
                admitted_static && native_call_plan && !indirect_target && closure.payload == 0);
            if (cost_profile_ && transfer_start) {
                const auto transfer_end = cost_profile_->diagnostic_clock();
                cost_profile_->record_native_parameter_transfer_cpu(
                    transfer_end >= transfer_start ? transfer_end - transfer_start : 0);
            } else if (cost_profile_ && cost_profile_->sampling_phase_times()) {
                cost_profile_->request_tier_ledger().record_transfer(0);
            }
            if(!transferred){retire(*child);return {};}
            publication_start = cost_profile_ && admitted_static
                ? cost_profile_->diagnostic_clock() : 0;
            capture_publication_start = publication_start;
            if(closure.payload && !install_captures_impl(*child,*execution->program,*indirect_target,closure,error,admitted_plan)){retire(*child);return {};}
            if (cost_profile_ && capture_publication_start) {
                const auto capture_publication_end = cost_profile_->diagnostic_clock();
                cost_profile_->record_native_call_capture_publication_cpu(
                    capture_publication_end >= capture_publication_start
                        ? capture_publication_end - capture_publication_start : 0);
            }

        }catch(...){retire(*child);throw;}
        const auto identity_publication_start = cost_profile_ && admitted_static
            ? cost_profile_->diagnostic_clock() : 0;
        auto& parent=frames_[caller.slot_];const auto epoch=++parent.sequence;
        frames_.back().execution.emplace(std::move(*execution));
        frames_.back().execution->plan = admitted_plan;
        frames_.back().execution->body_owner = child_body;
        if (frames_.back().execution && frames_.back().execution->program->linked_program()) {
            auto& child_execution = *frames_.back().execution;
            child_execution.identity = child_execution.program->function_owner(
                child_execution.function);
            if (!child_execution.identity) {
                error="child execution lacks an authenticated package function owner";
                retire(*child);return {};
            }
        }
        if (cost_profile_ && identity_publication_start) {
            const auto identity_publication_end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_identity_publication_cpu(
                identity_publication_end >= identity_publication_start
                    ? identity_publication_end - identity_publication_start : 0);
        }
        const auto parent_publication_start = cost_profile_ && admitted_static
            ? cost_profile_->diagnostic_clock() : 0;
        if(site->receiver_)caller.storage_->with_words(caller.memory_,[&](auto words){auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*site->caller_->storage().component_words);flags[*site->receiver_]=0;});
        frames_.back().incoming.emplace(Incoming{caller,std::move(site),std::move(target),epoch});parent.pending=epoch;parent.phase=Phase::Calling;
        if (cost_profile_ && parent_publication_start) {
            const auto parent_publication_end = cost_profile_->diagnostic_clock();
            cost_profile_->record_native_call_parent_publication_cpu(
                parent_publication_end >= parent_publication_start
                    ? parent_publication_end - parent_publication_start : 0);
        }
        if (cost_profile_ && publication_start) {
            const auto publication_end = cost_profile_->diagnostic_clock();
            // This second timer covers transfer completion through
            // Incoming/parent publication and remains diagnostic-only.
            cost_profile_->record_native_call_publication_cpu(
                publication_end >= publication_start ? publication_end - publication_start : 0);
        }
        return child;
    }
public:
    std::optional<Handle> enter_call(const Handle& caller,std::shared_ptr<const ComponentCallSite> site,std::string& error,
        std::shared_ptr<const ComponentCallTarget> selected={}){
        return enter_call_impl(caller,std::move(site),error,std::move(selected));
    }
    // The checked program has already authenticated this direct site, target,
    // signature, and frame owner.  Product execution may reuse that immutable
    // proof and retain only dynamic caller/phase checks at the hot boundary.
    std::optional<Handle> enter_admitted_call(const Handle& caller,
        std::shared_ptr<const ComponentCallSite> site,
        std::shared_ptr<const ComponentCallTarget> target,std::string& error,
        std::optional<std::uint32_t> indirect_target={},VjValue closure={},bool overflow=false,
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> admitted_plan={},
        const CheckedComponentProgram::NativeCallPlan* native_call_plan=nullptr){
        return enter_call_impl(caller,std::move(site),error,std::move(target),indirect_target,
            std::move(closure),true,overflow,std::move(admitted_plan),native_call_plan);
    }
    // Publish an asynchronous child Task and keep the child frame in this
    // owner. This preserves the Task producer/completion contract while
    // removing a second scheduler slot and job object.
    std::optional<Handle> enter_admitted_fused_async_call(const Handle& caller,
        std::shared_ptr<const ComponentCallSite> site,
        std::shared_ptr<const ComponentCallTarget> target,
        std::shared_ptr<ConstructionRoots> roots,std::string& error,
        const Invocation* resolved_invocation=nullptr,bool direct_delivery=false){
        error.clear();
        if(!enter(error)||!valid(caller,error)||!site||!target||!roots||!task_owner_||
            !roots->belongs_to(*references_)){return {};}
        if(caller.slot_+1!=frames_.size() || frames_[caller.slot_].phase!=Phase::Running ||
            !frames_[caller.slot_].execution || frames_[caller.slot_].execution->returned ||
            !frames_[caller.slot_].execution->pending ||
            (frames_[caller.slot_].execution->pending->action!=Action::Effect &&
             frames_[caller.slot_].execution->pending->action!=Action::IndirectCall) ||
            target->frame_->owner().get()!=shapes_.get() || !target->asynchronous_ ||
            (resolved_invocation && frames_[caller.slot_].execution->pending->action!=Action::IndirectCall) ||
            (!resolved_invocation && frames_[caller.slot_].execution->pending->action!=Action::Effect)){
            error="fused async entry requires its pending exact asynchronous call";return {};
        }
        auto& parent=frames_[caller.slot_];
        auto& cursor=*parent.execution;
        if(!cursor.plan){error="fused async entry has no pinned caller plan";return {};}
        const auto& function=*cursor.plan;
        std::uint32_t selected_function=UINT32_MAX; VjValue closure{};
        if(resolved_invocation){
            if(resolved_invocation->native || !resolved_invocation->target ||
                resolved_invocation->site.get()!=site.get() || resolved_invocation->target.get()!=target.get() ||
                resolved_invocation->function>=cursor.program->functions().size()){
                error="fused async indirect target differs from its admitted body";return {};
            }
            selected_function=resolved_invocation->function;closure=resolved_invocation->closure;
        }else{
            if(cursor.instruction>=function.site_indices.size() || function.site_indices[cursor.instruction]==UINT32_MAX){
                error="fused async entry has no admitted direct site";return {};
            }
            const auto direct_index=function.site_indices[cursor.instruction];
            if(direct_index>=cursor.program->direct_sites().size()){
                error="fused async entry direct site is outside its published table";return {};
            }
            const auto resolved=cursor.program->direct_sites()[direct_index].resolved_target;
            const auto target_plan=environment_candidate_map_
                ? environment_candidate_map_->function_plan(*cursor.program,resolved)
                : cursor.program->function_plan(resolved,error);
            if(resolved==UINT32_MAX || resolved>=cursor.program->functions().size() ||
                !target_plan || target_plan->target.get()!=target.get() ||
                cursor.program->direct_sites()[direct_index].site.get()!=site.get() ||
                cursor.program->functions()[resolved].closure_code){
                if(error.empty())error="fused async entry target differs from its admitted body";
                return {};
            }
            selected_function=resolved;
        }
        // Attribute the full fused async activation cost (Task publication,
        // child storage, parameter transfer, execution binding, and producer
        // installation) separately from the checked instruction loop.  This
        // scope is diagnostic-only; it is inactive on the ordinary path.
        std::optional<ComponentCostProfile::Scope> fused_call_scope;
        if (cost_profile_)
            fused_call_scope.emplace(cost_profile_, ComponentCostProfile::Phase::Call,
                selected_function);
        const auto find_direct_result = [&](const Execution& awaiting) -> const DirectResult* {
            if (!awaiting.plan || awaiting.cleanup_cursor) return nullptr;
            const auto& results = awaiting.plan->direct_results;
            const auto found = std::lower_bound(results.begin(), results.end(), awaiting.instruction,
                [](const auto& result, auto instruction) { return result.call < instruction; });
            if (found == results.end() || found->call != awaiting.instruction ||
                shapes_->graph().identity(target->completion_shape_) != std::optional(found->completion_type))
                return nullptr;
            return &*found;
        };
        const DirectResult* direct = direct_delivery ? find_direct_result(cursor) : nullptr;
        bool forward_through_parent = false;
        if (!direct && direct_delivery && !cursor.cleanup_cursor && cursor.cleanup.empty() &&
            parent.incoming && !parent.incoming->target->asynchronous() && site->receiver_ &&
            shapes_->graph().identity(parent.incoming->target->result_shape_) ==
                shapes_->graph().identity(target->result_shape_)) {
            const auto& issuer = frames_[parent.incoming->parent.slot_];
            // The synchronous wrapper may prepare arguments or read captures.
            // Its exact tail return must only forward the produced Task.
            const auto& body = *function.body_owner;
            const bool tail_return = std::any_of(body.blocks.begin(), body.blocks.end(), [&](const auto& block) {
                const auto& term = block.terminator;
                return block.instruction_count && cursor.instruction + 1 ==
                    block.first_instruction + block.instruction_count &&
                    term.kind == VJ_CPP_TERMINATOR_RETURN && term.result_type == VJ_CPP_SCALAR_TASK &&
                    term.value == *site->receiver_;
            });
            if (tail_return && issuer.execution && issuer.phase == Phase::Calling &&
                issuer.pending == parent.incoming->epoch) {
                direct = find_direct_result(*issuer.execution);
                forward_through_parent = direct != nullptr;
            }
        }
        std::optional<ComponentTaskStore::Publication> publication;
        struct PendingGuard {
            std::optional<ComponentTaskStore::Publication>& publication;
            ~PendingGuard(){if(publication && publication->resolver){std::string detail;if(!publication->resolver->cancel(detail))std::terminate();}}
        } pending_guard{publication};
        const ValueRange* receiver=nullptr;
        if (!direct) {
            const auto task_identity=shapes_->graph().identity(target->result_shape_);
            if(!task_identity){error="fused async target has no canonical Task shape";return {};}
            publication=task_owner_->pending(*task_identity,error);
            if(!publication)return {};
            if(site->receiver_){
                receiver=range(*parent.layout,*site->receiver_,error);
                if(!receiver || shapes_->layouts()[receiver->shape].words!=1){
                    if(error.empty())error="fused async Task receiver is not a one-word value";
                    return {};
                }
                if(!task_owner_->validate(receiver->shape,publication->task,error))return {};
            }
        }
        // Keep the common path in the caller's activation arena.  A pending
        // continuation is detached only when that arena is genuinely full;
        // this preserves the cheap same-arena transfer while preventing a
        // burst of suspended Tasks from consuming the synchronous budget.
        auto child=push_impl(target->frame_,error,false,false);
        if(!child){
            const auto primary_error=error;
            error.clear();
            child=push_impl(target->frame_,error,false,true);
            if(!child && error.empty())
                error=primary_error.empty() ? "typed job continuation storage capacity exhausted" : primary_error;
        }
        if(!child)return {};
        if(!transfer_impl<true>(*child,*this,caller,target->parameters_.size(),[&](auto i){
            const auto formal=target->parameters_[i];
            return ComponentTransfer{formal.destination,site->arguments_[formal.argument]};
        },error)){retire(*child);return {};}
        if(!bind_execution_impl(*child,program_owner_,selected_function,error,tiers_owner_,bool(closure.payload),environment_candidate_map_)){retire(*child);return {};}
        if(closure.payload){Busy capture_guard(busy_);if(!install_captures_impl(*child,*program_owner_,selected_function,closure,error)){retire(*child);return {};}}
        auto& child_record=frames_[child->slot_];
        if (direct) {
            const auto epoch = ++parent.sequence;
            child_record.incoming.emplace(Incoming{caller, std::move(site), std::move(target), epoch, direct, forward_through_parent});
            parent.pending = epoch;
            parent.phase = Phase::Calling;
            return child;
        }
        const auto task=publication->task;
        child_record.producer.emplace(*child,std::move(*publication),std::move(roots),target->completion_shape_);
        if(site->receiver_){
            if(!receiver){retire(*child);return {};}
            caller.storage_->with_words(caller.memory_,[&](auto words){
                words[receiver->offset]=task.payload;
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*parent.layout->storage().component_words);
                flags[*site->receiver_]=1;
            });
        }
        ++cursor.instruction;cursor.pending.reset();++parent.sequence;
        return child;
    }
    std::optional<Handle> enter_indirect_call(const Handle& caller,std::string& error){
        error.clear();if(!enter(error)||!valid(caller,error))return {};
        std::optional<Invocation> selected;
        {Busy guard(busy_);selected=select_indirect_impl(caller,error);}
        if(!selected)return {};
        if(selected->native){
            error="native indirect callable must use the scheduler host-effect path";
            return {};
        }
        return enter_call_impl(caller,std::move(selected->site),error,std::move(selected->target),selected->function,selected->closure);
    }
    bool finish_call(const Handle& child,std::optional<std::uint32_t> returned,std::string& error){
        error.clear();if(!enter(error)||!valid(child,error))return false;Busy guard(busy_);
        auto& record=frames_[child.slot_];
        if(child.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.incoming){error="completion requires a running deepest callee";return false;}
        if(record.execution && (!record.execution->returned || !record.execution->pending || record.execution->pending->action!=Action::Return || record.execution->pending->result!=returned)){
            error="call completion requires its executed Return terminator";return false;
        }
        const auto& edge=*record.incoming;const auto parent=edge.parent;
        if(!valid(parent,error)||parent.slot_+1!=child.slot_ || frames_[parent.slot_].phase!=Phase::Calling || frames_[parent.slot_].pending!=edge.epoch){error="call completion issuer is invalid";return false;}
        if (const auto* direct = edge.direct_result) {
            auto recipient = parent;
            if (edge.forward_through_parent) {
                const auto& wrapper = frames_[parent.slot_].incoming;
                if (!wrapper || !valid(wrapper->parent, error) || wrapper->parent.slot_ + 1 != parent.slot_ ||
                    frames_[wrapper->parent.slot_].phase != Phase::Calling ||
                    frames_[wrapper->parent.slot_].pending != wrapper->epoch) {
                    error = "forwarded result has no live awaiting issuer";
                    return false;
                }
                recipient = wrapper->parent;
            }
            auto& issuer = frames_[recipient.slot_];
            auto& cursor = *issuer.execution;
            const bool has_result = direct->destination != UINT32_MAX;
            if (has_result != returned.has_value()) {
                error = "direct continuation result differs from the admitted carrier";
                return false;
            }
            if (returned && !publish_return_value(recipient, child, direct->destination, *returned, error, true))
                return false;
            const auto body = cursor.body_owner ? cursor.body_owner : cursor.plan->body_owner;
            if (!body) { error = "direct continuation has no admitted body"; return false; }
            resume_after_checked_await(cursor, *cursor.plan, *body,
                direct->resume_block, direct->resume_instruction);
            const bool retire_wrapper = edge.forward_through_parent;
            retire(child);
            if (retire_wrapper) retire(parent);
            issuer.phase = Phase::Running;
            issuer.pending = 0;
            if (cost_profile_) cost_profile_->record_async_direct_result_completion();
            return true;
        }
        const bool unit=shapes_->graph().nodes()[edge.target->result_shape_].kind==IR_TYPE_VOID;
        if(unit==returned.has_value()){error="call completion carrier differs from its result";return false;}
        if(returned){
            const auto* at=range(*record.layout,*returned,error);if(!at)return false;
            if(!shapes_->graph().structurally_equivalent(at->shape,edge.target->result_shape_)){error="call result shape differs";return false;}
            bool initialized=false;child.storage_->with_words(child.memory_,[&](auto words){
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
                const bool borrowed=*returned<record.borrowed_values.size() && record.borrowed_values[*returned];
                initialized=borrowed || flags[*returned]!=0;
            });
            if(!initialized){error="call result is uninitialized";return false;}
            if(edge.site->receiver_){
                const auto* destination=range(*frames_[parent.slot_].layout,*edge.site->receiver_,error);
                if(!destination || !shapes_->graph().structurally_equivalent(
                    destination->shape,edge.target->result_shape_)){
                    error="call receiver shape differs from admitted result";return false;
                }
                const auto& source_shape=shapes_->layouts()[at->shape];
                const auto* destination_range=destination;
                const auto& destination_shape=shapes_->layouts()[destination_range->shape];
                const auto source_binding=record.layout->binding_index(*returned);
                const auto destination_binding=frames_[parent.slot_].layout->binding_index(*edge.site->receiver_);
                const bool boolean_scalar=shapes_->graph().nodes()[at->shape].kind==IR_TYPE_I1;
                const bool borrowed_result=*returned<record.borrowed_values.size() &&
                    record.borrowed_values[*returned]!=nullptr;
                bool published=false;
                // Native scalar returns are already shape-authenticated and
                // have no managed references or bindings. Copy the single
                // word while both frames are in the same storage arena;
                // retain the general publication path for every other shape
                // and for any cross-storage boundary.
                if(source_shape.kind==ValueLayoutKind::Scalar && source_shape.words==1 &&
                   destination_shape.kind==ValueLayoutKind::Scalar && destination_shape.words==1 &&
                   source_binding==UINT32_MAX && destination_binding==UINT32_MAX && !boolean_scalar &&
                   !borrowed_result &&
                   parent.storage_==child.storage_ &&
                   parent.storage_->contains(parent.memory_) && parent.storage_->contains(child.memory_)){
                    parent.storage_->with_pair_words(parent.memory_,child.memory_,[&](auto output,auto input){
                        auto* destination_flags=reinterpret_cast<unsigned char*>(
                            output.data()+2*frames_[parent.slot_].layout->storage().component_words);
                        const auto* source_flags=reinterpret_cast<const unsigned char*>(
                            input.data()+2*record.layout->storage().component_words);
                        if(destination_flags[*edge.site->receiver_]!=0 || source_flags[*returned]==0){
                            error="scalar call return has an invalid initialized state";
                            return;
                        }
                        output[destination_range->offset]=input[at->offset];
                        destination_flags[*edge.site->receiver_]=1;
                        published=true;
                    });
                } else {
                    published=publish_return_value(parent,child,*edge.site->receiver_,*returned,error);
                }
                if(!published) return false;
            }
        }
        retire(child);auto& resumed=frames_[parent.slot_];resumed.phase=Phase::Running;resumed.pending=0;
        if(resumed.execution){++resumed.execution->instruction;resumed.execution->pending.reset();}return true;
    }
    bool cancel_call(const Handle& child,std::string& error,bool allow_busy=false){
        error.clear();if(!enter(error,allow_busy)||!valid(child,error))return false;
        std::optional<Busy> guard;
        if(!busy_)guard.emplace(busy_);
        if(!frames_[child.slot_].incoming){error="cancellation requires an incoming call";return false;}
        for(std::size_t i=child.slot_;i<frames_.size();++i){
            const auto& edge=frames_[i].incoming;if(!edge)continue;
            if(!valid(edge->parent,error)||edge->parent.slot_+1!=i || (frames_[edge->parent.slot_].phase!=Phase::Calling && frames_[edge->parent.slot_].phase!=Phase::Failed) || frames_[edge->parent.slot_].pending!=edge->epoch){error="cancelled call issuer is invalid";return false;}
        }
        while(frames_.size()>child.slot_){const auto slot=frames_.size()-1;
            if(auto& producer=frames_.back().producer){
                if(!producer->settled && !producer->resolver->cancel(error))return false;
                producer->settled=true;
            }
            if(const auto& edge=frames_.back().incoming){auto& parent=frames_[edge->parent.slot_];parent.phase=Phase::Failed;parent.pending=0;}
            retire(Handle(frames_.back().memory,frames_.back().storage,slot));
        }return true;
    }
    // Cancel and retire a deepest asynchronous child before its caller's
    // cleanup can become the active frame.  Producer children own a Task
    // publication just like the root producer, but their resolver is scoped
    // to the child frame and must be settled before that frame is retired.
    bool cancel_producer_child(const Handle& child,std::string& error,bool allow_busy=false){
        error.clear();if(!enter(error,allow_busy)||!valid(child,error))return false;
        std::optional<Busy> guard;
        if(!busy_)guard.emplace(busy_);
        if(child.slot_+1!=frames_.size() || !frames_[child.slot_].producer){
            error="producer child cancellation requires the deepest producer frame";return false;
        }
        auto& producer=frames_[child.slot_].producer;
        if(producer->settled){error="producer child cancellation requires an unsettled producer";return false;}
        if(!producer->resolver->cancel(error))return false;
        producer->settled=true;
        if(const auto& edge=frames_[child.slot_].incoming){
            if(!valid(edge->parent,error) || edge->parent.slot_+1!=child.slot_ ||
               frames_[edge->parent.slot_].phase!=Phase::Calling ||
               frames_[edge->parent.slot_].pending!=edge->epoch){
                return false;
            }
            auto& parent=frames_[edge->parent.slot_];
            parent.phase=Phase::Failed;
            parent.pending=0;
        }
        retire(child);
        return true;
    }
    template<class Use> bool with_value(const Handle& handle,std::uint32_t value,Use&& use,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        const auto& record=frames_[handle.slot_];const auto& layout=*record.layout;const auto* at=range(layout,value,error);if(!at)return false;
        bool accepted=false;handle.storage_->with_words(handle.memory_,[&](auto words){
            if(!inline_value(layout,words,value,error))return;
            const auto* initialized=reinterpret_cast<const unsigned char*>(words.data()+2*layout.storage().component_words);
            const auto word_count=shapes_->layouts()[at->shape].words;
            const auto* borrowed=value<record.borrowed_values.size()?record.borrowed_values[value]:nullptr;
            if(!borrowed && !initialized[value]){error="typed job value is uninitialized";return;}
            accepted=use(borrowed?std::span<const std::uint64_t>(borrowed,word_count):
                std::span<const std::uint64_t>(words).subspan(at->offset,word_count));
        });return accepted;
    }
    template<class Use> bool with_canonical_value(const Handle& handle,std::uint32_t value,Use&& use,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        const auto& record=frames_[handle.slot_];bool accepted=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            accepted=access.with_value(value,std::forward<Use>(use),error);
        });return accepted;
    }
private:
    bool bind_execution_impl(const Handle& handle,std::shared_ptr<const CheckedComponentProgram> program,std::uint32_t function,std::string& error,std::shared_ptr<const ComponentExecutionTiers> tiers={},bool prepared_closure=false,
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> inherited_generation={},
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> scheduler_root_plan={}){
        error.clear();
        // Binding a frame only needs its immutable function plan.  The call
        // site catalog is published at the first admitted call/closure
        // instruction; constructing it here makes every root pay for calls
        // it may never execute.
        if (!program) return false;
        std::shared_ptr<const CheckedComponentProgram::FunctionPlan> admitted_plan;
        const bool has_scheduler_root_plan=static_cast<bool>(scheduler_root_plan);
        if(has_scheduler_root_plan){
            admitted_plan=std::move(scheduler_root_plan);
            // Root arguments have already been published into this exact
            // frame. A candidate map may authenticate that plan, but must
            // never substitute another plan with merely equivalent storage.
            if(inherited_generation &&
               !inherited_generation->authorizes_function_plan(*program,function,admitted_plan.get())){
                error="scheduler root plan differs from its candidate generation";return false;
            }
        }else if(inherited_generation){
            admitted_plan=inherited_generation->function_plan(*program,function);
            if(!admitted_plan){error="inherited candidate generation has no target plan";return false;}
        }else{
            if(!program->ensure_function_plan(function,error))return false;
            admitted_plan=program->function_plan(function,error);
        }
        if (!admitted_plan) return false;
        if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        // The frame and plan were admitted as one immutable generation. Pin
        // that exact body for this activation; a later package publication may
        // replace the program's current generation, but it must not rewrite an
        // already admitted frame underneath the scheduler.
        const auto bound_body=admitted_plan->body_owner;
        // A deferred publication may replace an unstarted root plan between
        // the caller's push() and this bind. If storage shape is identical and
        // no execution has started, retarget the empty record to the admitted
        // immutable layout; a different shape remains a hard admission error.
        if (!has_scheduler_root_plan && record.layout && admitted_plan->frame && !record.execution &&
            record.layout->ranges().values.size() == admitted_plan->frame->ranges().values.size() &&
            record.layout->storage().total_words == admitted_plan->frame->storage().total_words)
            record.layout = admitted_plan->frame;
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || record.incoming || record.execution || !program || !bound_body ||
            function>=program->functions().size() || admitted_plan->frame.get()!=record.layout.get() || (program->functions()[function].closure_code && !prepared_closure) ||
            (program_owner_ && program_owner_.get()!=program.get()) || (tiers && tiers->program().get()!=program.get()) ||
            (program_owner_ && tiers && tiers_owner_.get()!=tiers.get())){
            error="execution binding requires its unbound exact admitted root body";
            if (program && admitted_plan)
                error += " (function=" + std::to_string(function) + ", frame_values=" +
                    std::to_string(record.layout ? record.layout->ranges().values.size() : 0) +
                    ", plan_values=" + std::to_string(admitted_plan->frame ?
                        admitted_plan->frame->ranges().values.size() : 0) +
                    ", body_values=" + std::to_string(bound_body ? bound_body->descriptor.value_count : 0) +
                    ", plan_body=" + std::to_string(reinterpret_cast<std::uintptr_t>(admitted_plan->body_owner.get())) +
                    ", current_body=" + std::to_string(reinterpret_cast<std::uintptr_t>(bound_body.get())) + ")";
            return false;
        }
        const bool claimed_owner = !program_owner_;
        if(claimed_owner){program_owner_=std::move(program);tiers_owner_=std::move(tiers);}
        // The native eligibility table is immutable in shape after the
        // execution owner is bound.  Materialize it at admission time while
        // allocation is still allowed; the quantum loop must remain
        // allocation-free, including under the scheduler's OOM probe.
        if (!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            if (!native_direct_eligibility_cache_)
                native_direct_eligibility_cache_=std::make_shared<std::vector<std::uint8_t>>();
            native_direct_eligibility_cache_->assign(program_owner_->functions().size(),0);
        }
        if (claimed_owner) {
            auto& handoffs = *native_operation_handoff_sites_;
            const auto epoch = program_owner_->candidate_retry_epoch();
            if (epoch == UINT64_MAX || handoffs.refreshed_epoch != epoch) {
                const auto function_count = program_owner_->functions().size();
                if (handoffs.sites.size() != function_count)
                    handoffs.sites.assign(function_count, {});
                for (std::size_t index = 0; index < function_count; ++index) {
                    const auto candidate = program_owner_->current_function_plan(index);
                    auto& sites = handoffs.sites[index];
                    if (candidate && candidate->body_owner &&
                        sites.size() != candidate->body_owner->instructions.size())
                        sites.assign(candidate->body_owner->instructions.size(), 0);
                }
                // The next admission refreshes again if publication changed
                // during the scan.
                handoffs.refreshed_epoch = epoch;
            }
        }
        record.execution.emplace(Execution{program_owner_.get(),function,0});
        if (program_owner_->linked_program())
            record.execution->identity = program_owner_->function_owner(function);
        if (program_owner_->linked_program() && !record.execution->identity) {
            record.execution.reset();
            if (claimed_owner) { program_owner_.reset(); tiers_owner_.reset(); }
            error="execution binding lacks an authenticated package function owner";return false;
        }
        record.execution->identity_authenticated=true;
        record.execution->block=bound_body->descriptor.entry_block;
        record.execution->plan=admitted_plan;
        return true;
    }
public:
    bool bind_execution(const Handle& handle,std::shared_ptr<const CheckedComponentProgram> program,std::uint32_t function,std::string& error,std::shared_ptr<const ComponentExecutionTiers> tiers={}){
        return bind_execution_impl(handle,std::move(program),function,error,std::move(tiers));
    }
    bool bind_operations(std::shared_ptr<ComponentJobOperations> operations,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(operations_owner_){
            if(operations_owner_.get()==operations.get())return true;
            error="job kernel binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || operations_owner_ || frames_.size()!=1 || frames_.back().phase!=Phase::Running || !frames_.back().execution ||
            frames_.back().execution->entered || frames_.back().execution->pending || !operations || !operations->matches(*program_owner_,*references_)){
            error="job kernel binding requires its unstarted exact program and heap";return false;
        }
        operations_owner_=std::move(operations);return true;
    }
    bool bind_inline_host(ComponentInlineHost* host,std::string& error){
        error.clear();if(!enter(error) || !host || inline_host_){
            if(host && inline_host_==host)return true;
            if(error.empty())error="job inline host binding requires one live owner";return false;
        }
        inline_host_=host;
        // A missing inline host is a transient admission condition, not a
        // semantic rejection. Clear only that state so a later binding can
        // retry the authenticated proof; permanent rejection facts remain
        // cached for the checked generation.
        if (native_direct_eligibility_cache_)
            for (auto& state : *native_direct_eligibility_cache_)
                if (state == 3) state = 0;
        return true;
    }
    std::unique_ptr<AsyncPreparation> prepare_async_child(const Handle& caller,
        std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error){
        return prepare_async_child_impl(caller,std::move(roots),word_limit,segment_words,error);
    }
    bool bind_producer(const Handle& handle,ComponentTaskStore::Publication&& publication,std::shared_ptr<ConstructionRoots> roots,std::string& error,
        bool allow_synchronous_completion=false,std::uint32_t synchronous_task_shape=UINT32_MAX){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(record.producer || !task_owner_ || frames_.size()!=1 || handle.slot_!=0 || record.phase!=Phase::Running || !record.execution ||
            record.execution->entered || record.execution->pending || !roots || !roots->belongs_to(*references_) || !publication.resolver ||
            !publication.resolver->belongs_to(*task_owner_,publication.task)){error="producer binding requires its unstarted root and exact Task publication";return false;}
        if(!record.execution->plan || !record.execution->plan->target){
            error="producer binding has no pinned target plan";return false;
        }
        const auto& target=*record.execution->plan->target;
        const auto expected_task_shape=target.asynchronous()?target.result_shape_:synchronous_task_shape;
        if((!target.asynchronous() && !allow_synchronous_completion) ||
            (target.asynchronous() && allow_synchronous_completion) || expected_task_shape==UINT32_MAX ||
            !task_owner_->validate(expected_task_shape,publication.task,error)){
            if(error.empty())error="producer Task differs from its admitted result contract";return false;
        }
        if(task_owner_->state(publication.task,error)!=ComponentTaskStore::State::Pending){if(error.empty())error="producer Task must be pending";return false;}
        record.producer.emplace(handle,std::move(publication),std::move(roots),target.completion_shape_);return true;
    }
    bool returned_root(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        const auto& record=frames_[handle.slot_];
        if(frames_.size()!=1 || handle.slot_!=0 || record.phase!=Phase::Running || !record.execution ||
            !record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Return){
            error="job completion requires its actual returned root";return false;
        }
        return true;
    }
    bool complete_producer(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        auto& producer=record.producer;
        if(!producer || producer->settled || !valid(producer->frame,error) || handle.slot_+1!=frames_.size() ||
            record.phase!=Phase::Running || !record.execution || !record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Return){error="producer settlement requires its actual returned frame";return false;}
        try{
            auto result=ValueConstruction::create(shapes_,producer->roots,*shapes_->graph().identity(producer->completion_shape),error);
            if(!result){record.phase=Phase::Failed;return false;}
            bool written=false;handle.storage_->with_words(handle.memory_,[&](auto words){
                const auto returned=record.execution->pending->result;
                if(!returned){if(shapes_->graph().nodes()[producer->completion_shape].kind!=IR_TYPE_VOID){error="producer lacks its declared result";return;}written=result->write({},std::span<const std::uint64_t>{},error);return;}
                const auto& at=record.layout->ranges().values[*returned];
                if(!shapes_->graph().structurally_equivalent(at.shape,producer->completion_shape)){error="producer result canonical shape differs";return;}
                const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
                if(!flags[*returned]){error="producer result is uninitialized";return;}
                written=result->write({},std::span<const std::uint64_t>(words).subspan(at.offset,shapes_->layouts()[at.shape].words),error);
            });
            if(!written || !producer->resolver->fulfill(*result,error)){record.phase=Phase::Failed;return false;}
            producer->settled=true;return true;
        }catch(...){record.phase=Phase::Failed;throw;}
    }
    bool read_returned(const Handle& handle,std::uint32_t result_shape,std::vector<std::uint64_t>& output,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(frames_.size()!=1 || handle.slot_!=0 || record.phase!=Phase::Running || !record.execution ||
            !record.execution->returned || !record.execution->pending || record.execution->pending->action!=Action::Return){
            error="synchronous result requires its actual returned root";return false;
        }
        const auto canonical=result_shape && shapes_->graph().identity(result_shape-1)==std::optional(result_shape)
            ? std::optional<std::uint32_t>{result_shape-1} : std::nullopt;
        if(!canonical || *canonical>=shapes_->layouts().size()){error="synchronous result shape is not canonical";return false;}
        const auto& expected=shapes_->layouts()[*canonical];
        if(shapes_->graph().nodes()[*canonical].kind==IR_TYPE_VOID){output.clear();return true;}
        const auto returned=record.execution->pending->result;
        if(!returned || *returned>=record.layout->ranges().values.size()){error="synchronous result lacks its declared value";return false;}
        const auto& at=record.layout->ranges().values[*returned];
        if(!shapes_->graph().equivalent(at.shape,*canonical) || expected.words!=shapes_->layouts()[at.shape].words){error="synchronous result shape differs from its declaration";return false;}
        output.resize(expected.words);
        bool copied=false;
        handle.storage_->with_words(handle.memory_,[&](auto words){
            const auto* flags=reinterpret_cast<const unsigned char*>(words.data()+2*record.layout->storage().component_words);
            if(!flags[*returned]){error="synchronous result is uninitialized";return;}
            std::copy_n(words.begin()+at.offset,expected.words,output.begin());copied=true;
        });
        return copied;
    }
private:
    bool reject_failed_producer_impl(const Handle& handle,std::string* diagnostic,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& producer=frames_[handle.slot_].producer;
        if(!producer || producer->settled || handle.slot_!=0 || !valid(producer->frame,error) ||
            std::none_of(frames_.begin(),frames_.end(),[](const auto& frame){return frame.phase==Phase::Failed;})){
            error="producer rejection requires its actual failed execution and unsettled root";return false;
        }
        bool cleanup_failed_terminal=false;
        for(const auto& frame:frames_){
            if(!frame.execution) continue;
            if(frame.execution->cleanup.state()==ComponentCleanupStack::State::Failed){
                if(!frame.execution->cleanup.empty()){
                    error="failed cleanup still owns pending regions";
                    return false;
                }
                cleanup_failed_terminal=true;
            }
        }
        if(!cleanup_failed_terminal && !begin_cleanup_unwind(error)) return false;
        auto& cursor = frames_[handle.slot_].execution;
        const bool rejected=cursor && cursor->failure
            ? producer->resolver->reject_failure(std::move(*cursor->failure), error)
            : diagnostic?producer->resolver->reject_owned(std::move(*diagnostic),error):producer->resolver->reject_out_of_memory(error);
        if(!rejected)return false;producer->settled=true;
        for(auto& frame:frames_){frame.phase=Phase::Failed;if(frame.execution)frame.execution->waiting.reset();}
        return true;
    }
    void raise_failure(Execution& cursor, ComponentTaskStore::Failure failure) {
        cursor.waiting.reset();
        cursor.returned = false;
        cursor.failure = std::move(failure);
        cursor.pending = Boundary{Action::Raise, cursor.instruction, {}, 0, cursor.function};
    }
    bool receive_rejection(Execution& cursor, VjValue task, std::string& error) {
        auto failure = task_owner_->rejection(task, error);
        if (!failure) return false;
        if (failure->kind == ComponentTaskStore::FailureKind::OutOfMemory) {
            error = "Task producer ran out of memory";
            return false;
        }
        raise_failure(cursor, std::move(*failure));
        return true;
    }
    bool capture_failure(Execution& cursor, ComponentValueAccess& access, std::uint32_t source,
                         std::string& error) {
        const auto* range = access.range(source, error);
        if (!range) return false;
        const auto* heap = operations_owner_ ? operations_owner_->heap_.get() : nullptr;
        return access.with_value(source, [&](const auto& value) {
            auto shape = range->shape;
            auto words = value.words();
            while (true) {
                const auto& node = shapes_->graph().nodes()[shape];
                if (node.kind == IR_TYPE_ANY) {
                    if (!heap) { error = "throwing Any requires its reference owner"; return false; }
                    auto box = heap->any_view(shape, reference(IR_TYPE_ANY, words.front()), error);
                    if (!box) return false;
                    shape = box->dynamic_type_word - 1;
                    words = box->words;
                    continue;
                }
                if (node.kind != IR_TYPE_NULLABLE && node.kind != IR_TYPE_UNION) break;
                const auto alternative = component_alternative(node, words.front(), error);
                if (!alternative) return false;
                if (*alternative == UINT32_MAX) break;
                const auto offset = shapes_->layouts()[shape].child_offsets[*alternative];
                shape = *shapes_->graph().identity(node.children[*alternative]) - 1;
                words = words.subspan(offset, shapes_->layouts()[shape].words);
            }
            ComponentTaskStore::Failure failure;
            failure.diagnostic = "language throw";
            if (heap && shapes_->graph().nodes()[shape].kind == IR_TYPE_STRING) {
                const auto text = heap->string(reference(IR_TYPE_STRING, words.front()), error);
                if (!text) return false;
                failure.diagnostic = *text;
            }
            failure.value.reset(new ComponentOwnedValue(shapes_, references_, shape, words));
            cursor.failure = std::move(failure);
            return true;
        }, error);
    }
    bool matches_catch_type(std::uint32_t expected, std::uint32_t dynamic) const {
        const auto& graph = shapes_->graph();
        const auto& node = graph.nodes()[expected];
        if (graph.structurally_equivalent(expected, dynamic) || node.kind == IR_TYPE_ANY) return true;
        if (node.kind == IR_TYPE_ARRAY && !node.array_fixed_length && node.children.size() == 1 &&
            graph.nodes()[node.children.front()].kind == IR_TYPE_ANY &&
            graph.nodes()[dynamic].kind == IR_TYPE_ARRAY) return true;
        if (node.kind == IR_TYPE_NULLABLE && graph.nodes()[dynamic].kind == IR_TYPE_NULL) return true;
        if (node.kind != IR_TYPE_UNION && node.kind != IR_TYPE_NULLABLE) return false;
        return std::any_of(node.children.begin(), node.children.end(),
            [&](auto child) { return matches_catch_type(child, dynamic); });
    }
    bool matches_failure(const ComponentTaskStore::Failure& failure,
                         const VjCppScalarCfgTerminator& clause) const {
        const auto& graph = shapes_->graph();
        const auto expected = clause.result_type_index - 1;
        if (clause.value) return clause.value == 1 && !failure.value;
        if (failure.value) return matches_catch_type(expected, failure.value->shape_);
        const auto nodes = graph.nodes();
        const auto diagnostic = std::find_if(nodes.begin(), nodes.end(), [](const auto& node) {
            return node.kind == IR_TYPE_STRING;
        });
        return diagnostic != nodes.end() && matches_catch_type(expected,
            static_cast<std::uint32_t>(diagnostic - nodes.begin()));
    }
    bool publish_catch(Execution& cursor, ComponentValueAccess& access,
                       const VjCppScalarCfgInstruction& instruction, std::string& error) {
        const auto* destination = access.range(instruction.result, error);
        if (!destination || !cursor.failure) { error = "catch has no admitted failure payload"; return false; }
        auto& failure = *cursor.failure;
        auto* heap = operations_owner_ ? operations_owner_->heap_.get() : nullptr;
        const auto& graph = shapes_->graph();
        const auto publish = [&](std::uint32_t dynamic, std::span<const std::uint64_t> words) {
            if (graph.structurally_equivalent(destination->shape, dynamic))
                return access.publish(instruction.result, words, error);
            std::vector<std::uint64_t> converted(shapes_->layouts()[destination->shape].words);
            const auto encode = [&](auto&& self, std::uint32_t expected, std::span<std::uint64_t> output) -> bool {
                if (graph.structurally_equivalent(expected, dynamic)) {
                    std::copy(words.begin(), words.end(), output.begin());
                    return true;
                }
                const auto& node = graph.nodes()[expected];
                if (node.kind == IR_TYPE_ANY && heap) {
                    auto box = heap->make_any(*graph.identity(expected), *graph.identity(dynamic), words, error);
                    if (!box) return false;
                    output.front() = box->payload;
                    return true;
                }
                if (node.kind == IR_TYPE_ARRAY && !node.array_fixed_length && node.children.size() == 1 &&
                    graph.nodes()[node.children.front()].kind == IR_TYPE_ANY &&
                    graph.nodes()[dynamic].kind == IR_TYPE_ARRAY && heap) {
                    std::vector<std::uint64_t> array;
                    if (!cast_dynamic_value(*heap, dynamic, words, expected, array, error) ||
                        array.size() != output.size()) return false;
                    std::copy(array.begin(), array.end(), output.begin());
                    return true;
                }
                if (node.kind == IR_TYPE_NULLABLE && graph.nodes()[dynamic].kind == IR_TYPE_NULL) return true;
                if (node.kind == IR_TYPE_UNION || node.kind == IR_TYPE_NULLABLE) {
                    for (std::size_t index = 0; index < node.children.size(); ++index) {
                        const auto child = node.children[index];
                        if (!matches_catch_type(child, dynamic)) continue;
                        output.front() = node.kind == IR_TYPE_NULLABLE ? 1 : index;
                        return self(self, child, output.subspan(shapes_->layouts()[expected].child_offsets[index],
                            shapes_->layouts()[child].words));
                    }
                }
                error = "caught value differs from its admitted binding type";
                return false;
            };
            return encode(encode, destination->shape, converted) && access.publish(instruction.result, converted, error);
        };
        bool published = false;
        if (failure.value) {
            published = failure.value->borrow([&](auto words, std::string&) {
                return publish(failure.value->shape_, words);
            }, error);
        } else if (heap) {
            const auto diagnostic_root = static_cast<std::uint32_t>(instruction.immediate);
            auto diagnostic = heap->make_string(diagnostic_root, failure.diagnostic, error);
            published = diagnostic && publish(diagnostic_root - 1, std::span(&diagnostic->payload, 1));
        } else {
            error = "Task diagnostic catch requires its reference owner";
        }
        if (published) cursor.failure.reset();
        return published;
    }
public:
    bool reject_failed_producer(const Handle& handle,std::string diagnostic,std::string& error){return reject_failed_producer_impl(handle,&diagnostic,error);}
    bool reject_failed_producer_out_of_memory(const Handle& handle,std::string& error){return reject_failed_producer_impl(handle,nullptr,error);}
    bool bind_tasks(std::shared_ptr<ComponentTaskStore> tasks,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(task_owner_){
            if(task_owner_.get()==tasks.get())return true;
            error="Task binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || task_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !tasks || !tasks->belongs_to(*shapes_,*references_)){error="Task binding requires its unstarted exact job";return false;}
        task_owner_=std::move(tasks);return true;
    }
    bool bind_roots(std::shared_ptr<ConstructionRoots> roots,std::string& error){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(roots_owner_){
            if(roots_owner_.get()==roots.get())return true;
            error="construction-root binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered ||
            frames_.back().execution->pending || !roots || !roots->belongs_to(*references_)){
            error="construction-root binding requires an unstarted exact job";return false;
        }
        roots_owner_=std::move(roots);return true;
    }
    std::shared_ptr<ComponentReadyQueue::Token> issue_await(const Handle& handle,ComponentReadyQueue& queue,std::string& error,
        ComponentReadyQueue::Route route=ComponentReadyQueue::Route()){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
            !record.execution->pending || record.execution->pending->action!=Action::Await || record.execution->waiting){error="Await issue requires its deepest unissued suspension";return {};}
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) return {};
        if (tiers_owner_ && cursor.identity && !tiers_owner_->validate_function_identity(
                cursor.function, *cursor.identity, error)) return {};
        if(!cursor.plan){error="Await issue has no pinned function plan";return {};}
        const auto& function=*cursor.plan;
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="Await issue has no executable body";return {};}
        const auto& body=*body_owner;
        const auto& block=body.blocks[function.block_indices[cursor.block]];const auto& term=block.terminator;
        if(term.kind!=VJ_CPP_TERMINATOR_SUSPEND || cursor.instruction!=block.first_instruction+block.instruction_count || cursor.pending->instruction!=cursor.instruction){error="Await issue differs from its admitted terminator";return {};}
        std::shared_ptr<ComponentReadyQueue::Token> notification;
        const auto& frame_layout = function.frame;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=frame_layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(frame_layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            std::uint64_t payload;if(!access.scalar(term.value,payload,error)){record.phase=Phase::Failed;return;}
            const VjValue task{VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
            if(!task_owner_->validate(record.layout->ranges().values[term.value].shape,task,error)){record.phase=Phase::Failed;return;}
            auto token=queue.token(error,route);if(!token)return;
            if(!task_owner_->watch(task,token,error)){record.phase=Phase::Failed;return;}
            const auto& resume=body.blocks[function.block_indices[term.first_block]];
            const auto& operation=body.instructions[resume.first_instruction];
            cursor.waiting.emplace(task,std::move(token),term.value,term.first_block,
                resume.first_instruction,operation.result,operation.result_type,term.result_type_index);
            notification=cursor.waiting->notification;
        });}catch(...){record.phase=Phase::Failed;throw;}return notification;
    }
private:
    void resume_after_checked_await(Execution& cursor, const CheckedComponentProgram::FunctionPlan& function,
        const CheckedFunctionTables& body, std::uint32_t resume_block, std::uint32_t resume_instruction) {
        if (cost_profile_) cost_profile_->record_trace_async_resume_observation(cursor.function,
            tiers_owner_ ? tiers_owner_->diagnostic_owner_id() : 0);
        if (tiers_owner_) {
            tiers_owner_->observe_async_continuation(cursor.function, resume_block,
                resume_instruction, body.instructions.size(),
                &ComponentCostProfile::record_tier_promotion_event_callback, cost_profile_);
            if (cursor.block < function.block_indices.size() && resume_block < function.block_indices.size()) {
                const auto source = function.block_indices[cursor.block];
                const auto target = function.block_indices[resume_block];
                if (source < body.blocks.size() && target < body.blocks.size() &&
                    function.cfg_feedback.observes_resume(body.blocks[source], source, resume_block))
                    tiers_owner_->observe_backedge(cursor.function,
                        &ComponentCostProfile::record_tier_promotion_event_callback, cost_profile_);
            }
        }
        cursor.predecessor = cursor.block;
        cursor.block = resume_block;
        cursor.instruction = resume_instruction + 1;
        cursor.entered = true;
        cursor.pending.reset();
    }

public:
    // A Task can already be fulfilled when an async child completed in the
    // same scheduler turn. Resume directly in that case; returning through
    // Waiting would manufacture a notification and a second scheduler turn
    // for a continuation that has no external suspension.
    ReadyAwait complete_ready_await(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return ReadyAwait::Failed;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
            !record.execution->pending || record.execution->pending->action!=Action::Await){error="ready Await requires its deepest unissued suspension";return ReadyAwait::Failed;}
        auto& cursor=*record.execution;
        if (!validate_execution_identity(cursor,error)) {
            record.phase=Phase::Failed;
            return ReadyAwait::Failed;
        }
        if(!cursor.plan){error="ready Await has no pinned function plan";record.phase=Phase::Failed;return ReadyAwait::Failed;}
        const auto& function = *cursor.plan;
        const auto body_owner = cursor.body_owner ? cursor.body_owner :
            cursor.program->executable_body(cursor.function);
        if(!body_owner){error="ready Await has no executable body";record.phase=Phase::Failed;return ReadyAwait::Failed;}
        // The scheduler probes this before issuing the notification.  With
        // no descriptor there is nothing to complete inline yet; let the
        // normal issue path authenticate and publish the suspension.
        if(!cursor.waiting)return ReadyAwait::Pending;
        if(cursor.waiting->await_value==UINT32_MAX ||
            cursor.waiting->resume_block==UINT32_MAX || cursor.waiting->resume_instruction==UINT32_MAX ||
            (cursor.waiting->result_type!=VJ_CPP_SCALAR_VOID && cursor.waiting->result_value==UINT32_MAX)){
            error="ready Await has no authenticated continuation descriptor";record.phase=Phase::Failed;return ReadyAwait::Failed;
        }
        const auto& waiting=*cursor.waiting;
        if(cursor.pending->instruction!=cursor.instruction){error="ready Await differs from its admitted terminator";record.phase=Phase::Failed;return ReadyAwait::Failed;}
        ReadyAwait ready=ReadyAwait::Pending;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            std::uint64_t payload;if(!access.scalar(waiting.await_value,payload,error)){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            const VjValue task{VJ_VALUE_TASK_HANDLE,references_->task_arena,payload};
            if(!task_owner_->validate(record.layout->ranges().values[waiting.await_value].shape,task,error)){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            const auto state=task_owner_->state(task,error);if(!state){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            if(!state){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            if(*state==ComponentTaskStore::State::Pending){ready=ReadyAwait::Pending;return;}
            if(*state!=ComponentTaskStore::State::Fulfilled){
                if(*state==ComponentTaskStore::State::Rejected){
                    if(receive_rejection(cursor,task,error)){ready=ReadyAwait::Completed;return;}
                }
                else error="awaited Task was cancelled";
                record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;
            }
            const bool completed=task_owner_->borrow_result_with_shape(task,[&](std::uint32_t shape,auto result,std::string& detail){
                if(waiting.result_type==VJ_CPP_SCALAR_VOID){if(!result.empty()){detail="Void Await received a payload";return false;}return true;}
                if(!waiting.result_type_index || !shapes_->graph().structurally_equivalent(record.layout->ranges().values[waiting.result_value].shape,waiting.result_type_index-1)){detail="Await destination canonical shape differs";return false;}
                const auto& destination=record.layout->ranges().values[waiting.result_value];
                if(shape==destination.shape)
                    return access.publish_validated(waiting.result_value,destination,result,detail);
                return access.publish(waiting.result_value,result,detail);
            },error);
            if(!completed){record.phase=Phase::Failed;ready=ReadyAwait::Failed;return;}
            resume_after_checked_await(cursor, function, *body_owner,
                waiting.resume_block, waiting.resume_instruction);
            ready=ReadyAwait::Completed;
        });}catch(...){record.phase=Phase::Failed;throw;}
        return ready;
    }
    bool complete_await(const Handle& handle,const std::shared_ptr<ComponentReadyQueue::Token>& notification,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !record.execution->pending ||
            record.execution->pending->action!=Action::Await || !record.execution->waiting || !notification ||
            record.execution->waiting->notification.get()!=notification.get() || !notification->taken()){
            error="Await completion requires its exact dequeued notification";return false;
        }
        auto& cursor=*record.execution;
        const auto fail_await=[&](){
            if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
                std::string cleanup_error;
                (void)cursor.cleanup.abort_remaining(cleanup_error);
                cursor.cleanup_cursor.reset();
            }
            cursor.waiting.reset();
            // A failed Await is terminal for this continuation.  Leaving the
            // old Await pending would make the scheduler reject the next
            // advance before it can settle the producer or finish cleanup.
            cursor.pending.reset();
            record.phase=Phase::Failed;
        };
        if (!validate_execution_identity(cursor,error)) {
            fail_await();
            return false;
        }
        if(!cursor.plan){error="Await completion has no pinned function plan";fail_await();return false;}
        if (!cursor.waiting || cursor.waiting->await_value==UINT32_MAX ||
            cursor.waiting->resume_block==UINT32_MAX || cursor.waiting->resume_instruction==UINT32_MAX ||
            (cursor.waiting->result_type!=VJ_CPP_SCALAR_VOID && cursor.waiting->result_value==UINT32_MAX)) {
            error="Await completion has no authenticated continuation descriptor";
            fail_await();
            return false;
        }
        const auto& waiting=*cursor.waiting;
        if (cursor.pending->instruction!=cursor.instruction) {
            error="Await completion differs from its admitted terminator";
            fail_await();
            return false;
        }
        try{
            const auto state=task_owner_->state(waiting.task,error);if(!state){fail_await();return false;}
            if(*state==ComponentTaskStore::State::Pending){error="Await completion Task is still pending";return false;}
            if(*state!=ComponentTaskStore::State::Fulfilled){
                if(*state==ComponentTaskStore::State::Rejected){
                    if(receive_rejection(cursor,waiting.task,error))return true;
                }
                else error="awaited Task was cancelled";
                fail_await();return false;
            }
            bool completed=false;
            handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
                completed=task_owner_->borrow_result_with_shape(waiting.task,[&](std::uint32_t shape,auto result,std::string& detail){
                    if(waiting.result_type==VJ_CPP_SCALAR_VOID){if(!result.empty()){detail="Void Await received a payload";return false;}return true;}
                    if(!waiting.result_type_index || !shapes_->graph().structurally_equivalent(record.layout->ranges().values[waiting.result_value].shape,waiting.result_type_index-1)){detail="Await destination canonical shape differs";return false;}
                    const auto& destination=record.layout->ranges().values[waiting.result_value];
                    if(shape==destination.shape)
                        return access.publish_validated(waiting.result_value,destination,result,detail);
                    return access.publish(waiting.result_value,result,detail);
                },error);
            });
            if(!completed){fail_await();return false;}
            const auto body_owner = cursor.body_owner ? cursor.body_owner :
                cursor.program->executable_body(cursor.function);
            if (!body_owner) {
                error = "Await completion has no retained executable body";
                fail_await();
                return false;
            }
            const auto resume_block=waiting.resume_block;
            const auto resume_instruction=waiting.resume_instruction;
            resume_after_checked_await(cursor, *cursor.plan, *body_owner,
                resume_block, resume_instruction);
            cursor.waiting.reset();
            return true;
        }catch(...){record.phase=Phase::Failed;throw;}
    }
    bool cancel_await(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !record.execution->pending ||
            record.execution->pending->action!=Action::Await || !record.execution->waiting){error="Await cancellation requires its issued suspension";return false;}
        record.execution->waiting.reset();record.execution->pending.reset();record.phase=Phase::Failed;return true;
    }
    bool bind_module_state(std::shared_ptr<ComponentModuleState> state,std::string& error,
        std::shared_ptr<const CheckedOptimizedGeneration::ModuleProof> candidate_proof={}){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(module_owner_){
            if(module_owner_.get()==state.get())return true;
            error="module binding cannot replace its retained owner";return false;
        }
        if(!program_owner_ || module_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !state || (!state->matches(*program_owner_,*references_) &&
                (!candidate_proof || !state->accepts_candidate(*program_owner_,*references_,*candidate_proof,error)))){
            if(error.empty())error="module binding requires its unstarted authenticated job";return false;}
        module_owner_=std::move(state);module_candidate_proof_=std::move(candidate_proof);return true;
    }
private:
    bool bind_environments_impl(std::shared_ptr<ComponentEnvironmentStore> environments,
        std::shared_ptr<ConstructionRoots> roots,std::string& error,
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> candidate_map,
        const ComponentJobFrames* admitted_parent,CandidateRootAdmission* admitted_root=nullptr){
        error.clear();if(!enter(error))return false;Busy guard(busy_);
        if(environment_owner_){
            if(environment_owner_.get()==environments.get() && environment_roots_.get()==roots.get())return true;
            error="environment binding cannot replace its retained owners";return false;
        }
        if(!program_owner_ || environment_owner_ || frames_.size()!=1 || !frames_.back().execution ||
            frames_.back().phase!=Phase::Running || frames_.back().execution->entered || frames_.back().execution->pending ||
            !environments || !roots || !roots->idle() ||
            (!environments->belongs_to(*program_owner_,*references_,*roots) &&
                (!candidate_map || candidate_map->candidate()!=program_owner_.get() || !candidate_map->original() ||
                 !(admitted_parent ? admitted_parent->thread_==current_thread_id() && admitted_parent->busy_ &&
                     admitted_parent->program_owner_.get()==program_owner_.get() && admitted_parent->environment_owner_.get()==environments.get() &&
                     admitted_parent->environment_roots_.get()==roots.get() && admitted_parent->environment_candidate_map_.get()==candidate_map.get()
                     : admitted_root ? admitted_root->consume(candidate_map) : candidate_map->current()) ||
                 !environments->belongs_to(*candidate_map->original(),*references_,*roots)))){
            error="environment binding requires its unstarted exact job";return false;
        }
        if(environments->program().get()==program_owner_.get())candidate_map.reset();
        environment_owner_=std::move(environments);environment_roots_=std::move(roots);
        environment_candidate_map_=std::move(candidate_map);return true;
    }
public:
    bool bind_environments(std::shared_ptr<ComponentEnvironmentStore> environments,
        std::shared_ptr<ConstructionRoots> roots,std::string& error,
        std::shared_ptr<const CheckedOptimizedGeneration::ClosureMap> candidate_map={}){
        return bind_environments_impl(std::move(environments),std::move(roots),error,std::move(candidate_map),nullptr);
    }
    // Internal closure publication used by both the scheduler Effect owner
    // and the native baseline helper. The caller owns the busy guard; this
    // function deliberately does not re-enter the job or create a second
    // guard while native code is borrowing the same frame.
    bool complete_closure_impl(const Handle& handle,std::string& error){
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size()){error="closure completion frame is not deepest";return false;}
        if(record.phase!=Phase::Running){error="closure completion frame is not running";return false;}
        if(!record.execution){error="closure completion frame has no execution";return false;}
        if(record.execution->returned){error="closure completion frame already returned";return false;}
        if(!record.execution->pending){error="closure completion has no pending effect";return false;}
        if(record.execution->pending->action!=Action::Effect){error="closure completion pending action is not Effect";return false;}
        if(!environment_owner_){error="closure completion has no environment owner";return false;}
        auto& cursor=*record.execution;
        if (cursor.program != program_owner_.get()) {
            error="allocating completion crossed its authenticated program owner";
            return {};
        }
        if (!cursor.plan || !cursor.body_owner) { error="closure completion has no pinned execution generation"; return false; }
        const auto& function=*cursor.plan;
        if (record.layout.get() != function.frame.get()) {
            error="allocating completion crossed its canonical frame layout";
            return {};
        }
        const auto body_owner=cursor.body_owner;
        if(!body_owner){error="closure completion has no pinned executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction ||
            instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_MAKE_CLOSURE){
            error="pending Effect is not an admitted closure creation";return false;
        }
        const auto site=function.site_indices[cursor.instruction];
        if(site>=cursor.program->closure_sites().size()){error="closure creation has no frozen capture plan";return false;}
        const auto& plan=cursor.program->closure_sites()[site];const auto& op=instructions[cursor.instruction];bool completed=false;
        std::size_t storage_site=site;
        if(environment_candidate_map_){
            const auto mapped=environment_candidate_map_->original_site(*cursor.program,site,function);
            if(!mapped){error="candidate closure creation has no mapping for its pinned plan";return false;}
            storage_site=*mapped;
        }
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            auto bindings=words.subspan(dimensions.binding_offset,dimensions.binding_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},bindings);
            access.borrowed_values_ = record.borrowed_values;
            for(const auto& capture:plan.captures){
                if(!capture.shared)continue;const auto local=function.local_base+capture.source_local;
                const auto binding=record.layout->binding_index(local);
                if(binding==UINT32_MAX){error="shared capture has no frozen binding (function="+
                    std::to_string(cursor.function)+", local="+std::to_string(local)+
                    ", localBase="+std::to_string(function.local_base)+
                    ", values="+std::to_string(record.layout->ranges().values.size())+
                    ", bindings="+std::to_string(record.layout->storage().binding_words)+")";return;}
                if(bindings[binding])continue;
                auto cell=environment_owner_->cell(capture.type_word,error);if(!cell)return;
                if(!access.with_value(local,[&](const auto& value){return environment_owner_->assign(*cell,value,error);},error))return;
                bindings[binding]=cell->payload;flags[local]=0;
            }
            auto closure=environment_owner_->build_closure(storage_site,[&](auto& writer,auto& detail){
                for(const auto& capture:plan.captures){
                    const auto local=function.local_base+capture.source_local;
                    const auto binding=record.layout->binding_index(local);
                    const auto payload=binding==UINT32_MAX?0:bindings[binding];
                    if(payload){const VjValue cell{VJ_VALUE_HEAP_HANDLE,environment_owner_->cell_arena(),payload};
                        if(!(capture.shared?writer.share(cell,detail):writer.copy_cell(cell,detail)))return false;
                    }else{
                        if(capture.shared){detail="shared capture promotion did not publish its binding";return false;}
                        if(!access.with_value(local,[&](const auto& value){return writer.copy(value,detail);},detail))return false;
                    }
                }
                return true;
            },error);
            if(!closure)return;const std::uint64_t payload[]{closure->payload};
            if(!access.publish(op.result,payload,error))return;
            ++cursor.instruction;cursor.pending.reset();completed=true;
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(!completed)record.phase=Phase::Failed;return completed;
    }
    // Native closure publication must enter the same exact Effect boundary as
    // checked execution before reusing the existing capture/root owner. Native
    // code has not yielded to the scheduler, so it supplies the authenticated
    // instruction identity and the helper publishes only this local boundary.
    ComponentNativeHelperStatus complete_native_closure_impl(
        const Handle& handle,std::uint32_t instruction,std::string& error){
        error.clear();
        if(handle.slot_>=frames_.size() || handle.slot_+1!=frames_.size() ||
            frames_[handle.slot_].phase!=Phase::Running || !frames_[handle.slot_].execution){
            error="native closure requires its exact deepest running frame";
            return ComponentNativeHelperStatus::Rejected;
        }
        auto& execution=*frames_[handle.slot_].execution;
        const auto body_owner=execution.body_owner ? execution.body_owner :
            (execution.program ? execution.program->executable_body(execution.function) : nullptr);
        if(!execution.program || !body_owner || !execution.plan || instruction>=body_owner->instructions.size() ||
            instruction>=execution.plan->operations.size() ||
            body_owner->instructions[instruction].opcode!=VJ_CPP_OPCODE_MAKE_CLOSURE ||
            execution.plan->operations[instruction].instruction()!=instruction){
            error="native closure instruction is outside its pinned checked plan";
            return ComponentNativeHelperStatus::Rejected;
        }
        if(!environment_owner_) return ComponentNativeHelperStatus::Handoff;
        // Environment allocations are collected only after the scheduler has
        // exposed this exact instruction as an Effect boundary. Native code
        // cannot collect in-place: its temporary machine state is not part of
        // the scheduler root set. Hand the still-uncommitted closure operation
        // to checked execution so the pump can collect and retry it safely.
        if(environment_owner_->collection_due(error))
            return error.empty() ? ComponentNativeHelperStatus::Handoff
                                 : ComponentNativeHelperStatus::Rejected;
        if(!error.empty()) return ComponentNativeHelperStatus::Rejected;
        // Checked execution publishes the lazy closure/call-site shape before
        // entering the Effect owner. Native execution must cross that same
        // publication boundary before the capture plan can be consumed.
        if(!execution.program->ensure_call_site(execution.function,instruction,error))
            return ComponentNativeHelperStatus::Rejected;
        if(execution.pending){
            error="native closure cannot replace an existing checked boundary";
            return ComponentNativeHelperStatus::Rejected;
        }
        const auto& operation=body_owner->instructions[instruction];
        execution.instruction=instruction;
        execution.pending=Boundary{Action::Effect,instruction,
            operation.result_type==VJ_CPP_SCALAR_VOID || operation.result==UINT32_MAX
                ? std::optional<std::uint32_t>{}
                : std::optional<std::uint32_t>(operation.result),
            0,execution.function,{}};
        return complete_closure_impl(handle,error)
            ? ComponentNativeHelperStatus::Success
            : ComponentNativeHelperStatus::Rejected;
    }
    bool complete_closure(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        return complete_closure_impl(handle,error);
    }
    bool complete_shared_local(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !environment_owner_){
            error="shared local completion requires its deepest pending Effect";return false;
        }
        auto& cursor=*record.execution;
        if(!cursor.plan){error="shared local completion has no pinned function plan";return false;}
        const auto& function=*cursor.plan;
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="shared local completion has no executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction){
            error="shared local Effect has no exact admitted instruction";return false;
        }
        const auto& op=instructions[cursor.instruction];
        if((op.opcode!=VJ_CPP_OPCODE_LOAD_LOCAL && op.opcode!=VJ_CPP_OPCODE_STORE_LOCAL) ||
            op.local_slot>=function.shared_locals.size() || !function.shared_locals[op.local_slot]){
            error="pending Effect is not an admitted shared local transfer";return false;
        }
        const auto local=function.local_base+op.local_slot;
        const auto binding=record.layout->binding_index(local);
        if(binding==UINT32_MAX){error="shared local has no frozen binding slot";return false;}
        const auto type=*shapes_->graph().identity(record.layout->ranges().values[local].shape);
        bool completed=false;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            auto& payload=words[dimensions.binding_offset+binding];
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            VjValue cell{VJ_VALUE_HEAP_HANDLE,environment_owner_->cell_arena(),payload};
            if(payload){if(!environment_owner_->validate_cell(cell,type,error))return;}
            else{
                auto created=environment_owner_->cell(type,error);if(!created)return;cell=*created;
                if(op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL && !access.with_value(local,[&](const auto& value){return environment_owner_->assign(cell,value,error);},error))return;
            }
            if(op.opcode==VJ_CPP_OPCODE_STORE_LOCAL){
                if(!access.with_value(op.left,[&](const auto& value){return environment_owner_->assign(cell,value,error);},error))return;
            }else{
                if(!environment_owner_->borrow_cell(cell,[&](auto input,auto& detail){return access.publish(op.result,input,detail);},error))return;
            }
            payload=cell.payload;flags[local]=0;completed=true;
            ++cursor.instruction;cursor.pending.reset();
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(!completed)record.phase=Phase::Failed;return completed;
    }
    bool complete_global_effect(const Handle& handle,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !module_owner_){error="global completion requires its deepest pending Effect";return false;}
        auto& cursor=*record.execution;
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="global completion has no executable body";return false;}
        const auto& instructions=body_owner->instructions;
        if(cursor.instruction>=instructions.size() || cursor.pending->instruction!=cursor.instruction ||
            (instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL && instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_STORE_GLOBAL)){
            error="pending Effect is not an admitted global transfer";return false;
        }
        bool completed=false;
        try{handle.storage_->with_words(handle.memory_,[&](auto words){const auto& dimensions=record.layout->storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(record.layout,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            completed=module_owner_->execute(instructions[cursor.instruction],access,error);
            if(completed){++cursor.instruction;cursor.pending.reset();}else record.phase=Phase::Failed;
        });}catch(...){record.phase=Phase::Failed;throw;}return completed;
    }
    std::optional<KernelCompletion> complete_allocating_kernel(const Handle& handle,std::string& error,bool collection_boundary=true){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || record.execution->returned ||
            !record.execution->pending || record.execution->pending->action!=Action::Effect || !operations_owner_){
            error="allocating completion requires its deepest pending Effect";return {};
        }
        auto& cursor=*record.execution;
        if(!cursor.plan){error="allocating completion has no pinned function plan";return {};}
        const auto& function=*cursor.plan;
        if(cursor.instruction>=function.operations.size() || cursor.pending->instruction!=cursor.instruction ||
            !ComponentJobOperations::allocating_kernel(function.operations[cursor.instruction])){
            error="pending Effect is not an admitted allocating kernel";return {};
        }
        const auto& candidate=function.operations[cursor.instruction];
        const auto* canonical_operation=operations_owner_->canonical_operation(
            candidate.function(),candidate.instruction(),function);
        if(!canonical_operation || canonical_operation->function()!=candidate.function() ||
            canonical_operation->instruction()!=candidate.instruction()){
            error="allocating completion has no canonical operation owner";
            return {};
        }
        const auto& operation=*canonical_operation;const auto& layout=*function.frame;
        // Attribute pending allocation at its owning completion boundary. This
        // includes capacity checks and retry requests, not only successful work.
        std::optional<ComponentCostProfile::Scope> allocation_scope;
        if (auto* profile = cost_profile_)
            allocation_scope.emplace(profile, allocation_phase(operation),cursor.function);
        std::optional<KernelCompletion> result;
        try{handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
            const auto& dimensions=layout.storage();auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            const auto demand=operations_owner_->allocation_entries(operation,access,error,&function);
            if(!demand){record.phase=Phase::Failed;return;}
            const auto available=operations_owner_->heap_->available_entries(error);
            if(!available){record.phase=Phase::Failed;return;}
            if(*demand>*available){
                if(cursor.allocation_retry){error="allocating kernel capacity exhausted after its collection retry";record.phase=Phase::Failed;return;}
                // An inline scheduler turn can only yield a collection request.
                // Consume the retry budget when the quiescent pump takes that
                // request, rather than on both sides of the same handoff.
                if(collection_boundary)cursor.allocation_retry=true;
                result=KernelCompletion::NeedsCollection;return;
            }
            if(!operations_owner_->execute(operation,access,error,true,cursor.plan)){record.phase=Phase::Failed;return;}
            ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;result=KernelCompletion::Completed;
        });}catch(...){record.phase=Phase::Failed;throw;}
        return result;
    }

    // Native direct-call admission is deliberately narrower than general
    // execution. It accepts the current function body when its instructions
    // are executable by the native baseline emitter. A direct callee is its
    // own admission decision: synchronous native callees are recursively
    // proved; async edges, effectful boundaries and mutable shared locals
    // remain scheduler-owned.
    bool native_direct_call_eligible(std::uint32_t function,std::string& error,
        bool* transient_context=nullptr) const {
        std::uint32_t rejection_reason=0;
        const auto reject_eligibility=[&](std::uint32_t reason,std::uint32_t culprit,bool transient=false){
            if(rejection_reason==0){
                rejection_reason=reason;
                if(cost_profile_ && transient)
                    cost_profile_->record_native_direct_eligibility_transient_reject();
                if(cost_profile_ && !transient){
                    cost_profile_->record_native_direct_eligibility_reject(reason);
                    cost_profile_->record_native_direct_eligibility_target(reason,culprit);
                    cost_profile_->record_native_direct_eligibility_root(reason,function);
                }
            }
            return false;
        };
        if (!program_owner_ || function >= program_owner_->functions().size()) return reject_eligibility(1,function);
        std::vector<std::uint8_t> state(program_owner_->functions().size(),0);
        std::function<bool(std::uint32_t)> visit = [&](std::uint32_t index) -> bool {
            if (index >= state.size()) return reject_eligibility(2,index);
            if (state[index] == 1) return reject_eligibility(3,index);
            if (state[index] == 2) return true;
            // Native admission consumes the immutable call-site catalog at the
            // callback boundary. Managed calls remain scheduler-owned; async
            // calls are admitted only as explicit fused activation boundaries.
            std::string plan_error;
            const auto plan=program_owner_->function_plan(index,plan_error);
            if (!plan) {
                error = std::move(plan_error);
                return reject_eligibility(4,index);
            }
            state[index] = 1;
            const auto& layout = *plan;
            // An asynchronous function may still have a native prefix. Its
            // suspend terminator and asynchronous direct calls are explicit
            // scheduler boundaries in the native ABI; only the managed body
            // after that boundary remains outside this proof.
            if (!layout.target || index >= program_owner_->functions().size()) {
                state[index] = 0; return reject_eligibility(4,index);
            }
            if (std::any_of(layout.shared_locals.begin(),layout.shared_locals.end(),[](std::uint8_t value){return value!=0;})) {
                state[index] = 0; return reject_eligibility(5,index);
            }
            const auto body_owner = program_owner_->executable_body(index);
            if(!body_owner){state[index]=0;return reject_eligibility(4,index);}
            const auto& body = *body_owner;
            std::unordered_map<std::uint32_t,std::size_t> block_indices;
            block_indices.reserve(body.blocks.size());
            for (std::size_t block_index=0;block_index<body.blocks.size();++block_index) {
                if (!block_indices.emplace(body.blocks[block_index].id,block_index).second) {
                    state[index]=0; return reject_eligibility(6,index);
                }
            }
            std::unordered_set<std::uint32_t> visiting_blocks,visited_blocks;
            std::function<bool(std::uint32_t)> visit_block = [&](std::uint32_t block_id) -> bool {
                if (visited_blocks.contains(block_id)) return true;
                // A back edge is an ordinary synchronous loop. It is not a
                // scheduler boundary; the first visit already authenticates
                // the loop body and its terminator before execution.
                if (visiting_blocks.contains(block_id)) return true;
                visiting_blocks.insert(block_id);
                const auto found=block_indices.find(block_id);
                if (found==block_indices.end()) return reject_eligibility(7,index);
                const auto& block=body.blocks[found->second];
                const auto begin=static_cast<std::size_t>(block.first_instruction);
                const auto end=begin+block.instruction_count;
                if (end>body.instructions.size() || end>layout.operations.size()) return reject_eligibility(8,index);
                for (std::size_t instruction_index=begin;instruction_index<end;++instruction_index) {
                    const auto& instruction=body.instructions[instruction_index];
                // Admission must use the same instruction capability set as
                // the native linear emitter.  A boundary or undecodable
                // instruction cannot be executed by the caller-owned
                // activation; rejecting it here prevents the emitter from
                // running a prefix and repeating that work in a managed
                // child frame.
                if (instruction_index >= layout.native_instructions.size()) {
                    state[index]=0; return reject_eligibility(8,index);
                }
                const auto native_kind = layout.native_instructions[instruction_index].kind;
                const bool runtime_boundary_opcode =
                    instruction.opcode == VJ_CPP_OPCODE_PHI ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_HOST ||
                    instruction.opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                    instruction.opcode == VJ_CPP_OPCODE_MAKE_CLOSURE ||
                    instruction.opcode == VJ_CPP_OPCODE_RECORD_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_ARRAY_PRIMITIVE ||
                    instruction.opcode == VJ_CPP_OPCODE_STRING_CONSTANT ||
                    instruction.opcode == VJ_CPP_OPCODE_NEGATE_INT ||
                    instruction.opcode == VJ_CPP_OPCODE_NOT_BOOL ||
                    instruction.opcode == VJ_CPP_OPCODE_NEGATE_FLOAT;
                if ((native_kind == CheckedComponentProgram::NativeInstruction::Kind::Invalid &&
                     !runtime_boundary_opcode) ||
                    (native_kind == CheckedComponentProgram::NativeInstruction::Kind::Boundary &&
                     !runtime_boundary_opcode)) {
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index]=0; return reject_eligibility(9,index);
                }
                // The native helper ABI can execute nonallocating scalar plans
                // and capacity-checked allocations while retaining the
                // caller-owned checked activation. Reference-bearing results
                // are admitted only through that bounded publication helper.
                const auto& operation = layout.operations[instruction_index];
                if (operation.kind() != ComponentOperationPlan::Kind::Boundary &&
                    (!operations_owner_ || !operations_owner_->supports_borrowed_kernel(operation))) {
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index]=0; return reject_eligibility(14,index);
                }
                switch (instruction.opcode) {
                case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
                case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_FUNCTION_ID:
                case VJ_CPP_OPCODE_PHI:
                case VJ_CPP_OPCODE_LOAD_LOCAL: case VJ_CPP_OPCODE_STORE_LOCAL:
                case VJ_CPP_OPCODE_LOAD_GLOBAL: case VJ_CPP_OPCODE_STORE_GLOBAL:
                    if((instruction.opcode==VJ_CPP_OPCODE_LOAD_GLOBAL ||
                        instruction.opcode==VJ_CPP_OPCODE_STORE_GLOBAL) && !module_owner_){
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_ADD_INT: case VJ_CPP_OPCODE_SUBTRACT_INT:
                case VJ_CPP_OPCODE_MULTIPLY_INT: case VJ_CPP_OPCODE_LESS_THAN_INT:
                case VJ_CPP_OPCODE_EQUAL_INT: case VJ_CPP_OPCODE_EQUAL_BOOL:
                case VJ_CPP_OPCODE_NEGATE_INT: case VJ_CPP_OPCODE_NOT_BOOL:
                case VJ_CPP_OPCODE_ADD_FLOAT: case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                case VJ_CPP_OPCODE_MULTIPLY_FLOAT: case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                case VJ_CPP_OPCODE_EQUAL_FLOAT:
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    break;
                case VJ_CPP_OPCODE_CALL_HOST:
                    // Only the exact leaf kernel contract can execute in this
                    // borrowed activation. The frame's authenticated inline
                    // host owner is the second half of that proof: it either
                    // completes the synchronous operation while this checked
                    // root remains registered, or returns Unsupported and the
                    // native emitter hands the same cursor back to the
                    // scheduler. Without that owner, preserve the old
                    // eligibility rejection.
                    if (!inline_host_) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        if (transient_context) *transient_context=true;
                        state[index]=0; return reject_eligibility(13,index);
                    }
                    break;
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE: {
                    // The immutable operation plan is the typed proof for
                    // aggregate reads, lengths, and nonallocating string
                    // operations. The helper checks capacity before
                    // publication and returns Handoff without advancing the
                    // checked cursor, preserving ordinary deoptimization.
                    if (!operations_owner_ ||
                        !operations_owner_->supports_borrowed_kernel(layout.operations[instruction_index])) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(10,index);
                    }
                    break;
                case VJ_CPP_OPCODE_STRING_CONSTANT:
                    // Reference-producing literal plans have already failed
                    // the borrowed capability check above.
                    break;
                }
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                    // The native closure helper publishes through the same
                    // environment owner and frozen capture plan as the
                    // checked Effect path.  It is safe to admit only after
                    // that owner is bound; invocation of the resulting
                    // closure still remains a separate managed call edge.
                    if(!environment_owner_ || instruction_index>=layout.site_indices.size() ||
                        layout.site_indices[instruction_index]==UINT32_MAX ||
                        layout.site_indices[instruction_index]>=program_owner_->closure_sites().size()){
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                    // The native indirect helper authenticates the call site,
                    // resolves the callable identity, and preserves managed
                    // or async scheduler boundaries on Unsupported/Handoff.
                    // Admission therefore requires the same immutable call
                    // site proof before the native entry can be selected.
                    if(!program_owner_->ensure_call_site(index,
                        static_cast<std::uint32_t>(instruction_index),error)){
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT:
                    // The call site is an authenticated scheduler boundary.
                    // Native direct dispatch validates the target and then
                    // either continues through a checked child, fuses an
                    // async activation, or returns Handoff at the exact
                    // cursor. The caller therefore does not need to inherit
                    // the callee's whole-body eligibility proof.
                    // Materialize the immutable call-site row before reading
                    // its resolved target.  Direct-site publication is lazy
                    // on source/program lanes; inspecting the row first
                    // would reject an authenticated site as reason=11 and
                    // permanently keep that edge in checked execution.
                    if (!program_owner_->ensure_call_site(index,
                        static_cast<std::uint32_t>(instruction_index), error)) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    if (instruction_index >= layout.site_indices.size() ||
                        layout.site_indices[instruction_index] == UINT32_MAX ||
                        layout.site_indices[instruction_index] >= program_owner_->direct_sites().size()) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    if (program_owner_->direct_sites()[layout.site_indices[instruction_index]].resolved_target == UINT32_MAX) {
                        if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                        state[index]=0; return reject_eligibility(11,index);
                    }
                    break;
                default:
                    if(cost_profile_) cost_profile_->record_native_direct_eligibility_opcode(instruction.opcode);
                    state[index] = 0; return reject_eligibility(12,index);
                }
                }
                const auto& terminator=block.terminator;
                bool successor_ok=true;
                switch (terminator.kind) {
                case VJ_CPP_TERMINATOR_RETURN: break;
                case VJ_CPP_TERMINATOR_BRANCH:
                    successor_ok=visit_block(terminator.first_block); break;
                case VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH:
                    successor_ok=visit_block(terminator.first_block) && visit_block(terminator.second_block); break;
                case VJ_CPP_TERMINATOR_SUSPEND:
                    successor_ok=layout.target->asynchronous(); break;
                case VJ_CPP_TERMINATOR_FAILURE:
                    successor_ok=false; break;
                default: successor_ok=false; break;
                }
                visiting_blocks.erase(block_id);
                if (!successor_ok) return reject_eligibility(12,index);
                visited_blocks.insert(block_id);
                return true;
            };
            if (!visit_block(body.descriptor.entry_block)) { state[index]=0; return reject_eligibility(13,index); }
            state[index] = 2;
            // Publish successful proofs for every synchronously reachable
            // native callee. Native execution may enter those callees from
            // the borrowed activation without another allocation-capable
            // admission boundary.
            if (native_direct_eligibility_cache_ &&
                index < native_direct_eligibility_cache_->size())
                (*native_direct_eligibility_cache_)[index] = 1;
            return true;
        };
        if (!visit(function)) {
            error.clear();
            return false;
        }
        return true;
    }

    std::uint8_t admit_native_direct_call(std::uint32_t target) {
        if (!native_direct_eligibility_cache_ ||
            target >= native_direct_eligibility_cache_->size()) return 0;
        auto& eligibility = (*native_direct_eligibility_cache_)[target];
        if (eligibility == 3 && inline_host_) {
            // A host owner may be bound after a context-dependent rejection.
            eligibility = 0;
        }
        if (eligibility == 0) {
            std::string eligibility_error;
            bool transient_context = false;
            bool eligible = false;
            try {
                eligible = native_direct_call_eligible(
                    target, eligibility_error, &transient_context);
            } catch (const std::bad_alloc&) {
                // Tier admission is optional. Do not turn memory pressure in
                // the proof builder into a language-level call failure. Cache
                // this generation as managed-only to avoid retrying an
                // allocation-heavy proof at every invocation.
                if (cost_profile_)
                    cost_profile_->record_native_direct_eligibility_transient_reject();
                eligibility = 4;
                return eligibility;
            } catch (const std::length_error&) {
                if (cost_profile_)
                    cost_profile_->record_native_direct_eligibility_transient_reject();
                eligibility = 4;
                return eligibility;
            }
            // State 3 suppresses repeated proof work for a context-dependent
            // rejection until bind_inline_host() makes the proof possible;
            // state 4 preserves managed dispatch after proof-resource failure.
            eligibility = transient_context ? 3 : (eligible ? 1 : 2);
        }
        return eligibility;
    }


    // Execute a structurally pure synchronous body through its published
    // machine entry. The body may contain ordinary branches and authenticated
    // PHI transfers, but it cannot cross a host, allocation, reference,
    // closure, or nested-call boundary. Admit its checked frame before machine entry so every partial
    // exit retains the same slots, roots and resumable cursor.
    std::optional<ComponentNativeHelperStatus> run_native_machine_call(const Handle& caller,
        std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,std::string& error,
        NativeBudgetOwnership budget_ownership,
        std::shared_ptr<const CheckedComponentProgram::NativeCallPlan> authenticated_plan = {}) {
        const auto unsupported = [&](std::uint32_t reason = 0) -> std::optional<ComponentNativeHelperStatus> {
            if (cost_profile_) cost_profile_->record_native_machine_reject(reason);
            error.clear(); return std::nullopt;
        };
        if (!tiers_owner_ || target >= program_owner_->functions().size() ||
            caller.slot_ >= frames_.size() || !frames_[caller.slot_].execution)
            return unsupported(1);
        if (!authenticated_plan && !program_owner_->ensure_function_plan(target, error))
            return ComponentNativeHelperStatus::Rejected;
        const bool plan_authenticated=static_cast<bool>(authenticated_plan);
        const auto& caller_execution = *frames_[caller.slot_].execution;
        if (!caller_execution.plan) return unsupported(2);
        const CheckedComponentProgram::DirectSite* site_record = nullptr;
        std::shared_ptr<const ComponentCallSite> authenticated_site;
        if (plan_authenticated) {
            if (authenticated_plan->caller != caller_execution.function ||
                authenticated_plan->instruction != instruction ||
                authenticated_plan->target != target || !authenticated_plan->site ||
                authenticated_plan->caller_plan.get() != caller_execution.plan.get())
                return unsupported(2);
            authenticated_site = authenticated_plan->site;
        } else {
            const auto& caller_layout = *caller_execution.plan;
            if (instruction >= caller_layout.site_indices.size()) return unsupported(2);
            const auto site_index = caller_layout.site_indices[instruction];
            if (site_index == UINT32_MAX || site_index >= program_owner_->direct_sites().size()) return unsupported(2);
            site_record = &program_owner_->direct_sites()[site_index];
        }
        const auto native_plan = plan_authenticated ? std::move(authenticated_plan) :
            program_owner_->native_call_plan(caller_execution.function,instruction,error);
        if (!native_plan) return unsupported(3);
        if (native_plan->caller_plan.get()!=caller_execution.plan.get()) return unsupported(2);
        if (plan_authenticated && (!native_plan->caller_body || !native_plan->target_body))
            return unsupported(4);
        const auto resolved_target = plan_authenticated ? native_plan->target : site_record->resolved_target;
        const auto target_plan = native_plan->target_plan;
        if (resolved_target == UINT32_MAX || !target_plan || !target_plan->target ||
            (!plan_authenticated && resolved_target != target && site_record->target != target) ||
            !native_plan->activation_candidate ||
            (native_plan->parameter_moves.empty() &&
             !target_plan->target->parameters().empty()))
            return unsupported(3);
        const auto& target_layout = *target_plan;
        const auto body_ptr = plan_authenticated ? native_plan->target_body :
            program_owner_->executable_body(target);
        if (!body_ptr || target_plan->body_owner.get()!=body_ptr.get()) return unsupported(4);
        const auto& body = *body_ptr;
        if (body.descriptor.asynchronous || body.blocks.empty())
            return unsupported(4);
        // Keep the machine-entry cutover limited to operations that cannot
        // allocate, publish references, or suspend.  Those operations can use
        // the same authenticated typed activation without entering the
        // scheduler; all other effects remain explicit call boundaries.
        if (!plan_authenticated) for (const auto& operation : body.instructions) {
            switch (operation.opcode) {
            case VJ_CPP_OPCODE_BOOL_CONSTANT: case VJ_CPP_OPCODE_INT_CONSTANT:
            case VJ_CPP_OPCODE_FLOAT_CONSTANT: case VJ_CPP_OPCODE_LOAD_LOCAL:
            case VJ_CPP_OPCODE_STORE_LOCAL: case VJ_CPP_OPCODE_PHI:
            case VJ_CPP_OPCODE_FUNCTION_ID:
            case VJ_CPP_OPCODE_LOAD_GLOBAL: case VJ_CPP_OPCODE_STORE_GLOBAL:
            case VJ_CPP_OPCODE_ADD_INT:
            case VJ_CPP_OPCODE_SUBTRACT_INT: case VJ_CPP_OPCODE_MULTIPLY_INT:
            case VJ_CPP_OPCODE_LESS_THAN_INT: case VJ_CPP_OPCODE_EQUAL_INT:
            case VJ_CPP_OPCODE_EQUAL_BOOL: case VJ_CPP_OPCODE_ADD_FLOAT:
            case VJ_CPP_OPCODE_SUBTRACT_FLOAT: case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
            case VJ_CPP_OPCODE_DIVIDE_FLOAT: case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
            case VJ_CPP_OPCODE_EQUAL_FLOAT: case VJ_CPP_OPCODE_NEGATE_INT:
            case VJ_CPP_OPCODE_NEGATE_FLOAT: case VJ_CPP_OPCODE_NOT_BOOL:
                break;
            case VJ_CPP_OPCODE_RECORD_PRIMITIVE: case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
            case VJ_CPP_OPCODE_STRING_CONSTANT: case VJ_CPP_OPCODE_CALL_HOST:
                break;
            case VJ_CPP_OPCODE_CALL_DIRECT:
                // The admission proof recursively authenticates synchronous
                // scalar callees. The native callback below executes that
                // callee with the same checked frame and remaining budget.
                break;
            case VJ_CPP_OPCODE_CALL_INDIRECT:
            case VJ_CPP_OPCODE_MAKE_CLOSURE:
                // These callbacks retain the checked root and preserve the
                // scheduler boundary on Handoff/Activation. Their immutable
                // call-site and capture proofs were established by admission.
                break;
            default:
                if (cost_profile_) {
                    cost_profile_->record_native_machine_reject(5);
                    cost_profile_->record_native_machine_reject_opcode(operation.opcode);
                }
                error.clear(); return std::nullopt;
            }
        }
        // Use the same callee feedback owner as a rooted activation. A cold
        // ordinary callee first enters its checked frame; packaged AOT is
        // already available after initialization.
        if (!tiers_owner_->native_for_progress(target,true)) return unsupported(6);
        if (tiers_owner_->jit_candidate(target)) (void)tiers_owner_->schedule_jit(target);
        const auto entry_block=body.descriptor.entry_block;
        const auto entry_block_index=entry_block < target_layout.block_indices.size()
            ? target_layout.block_indices[entry_block] : UINT32_MAX;
        const auto entry_instruction=entry_block_index < target_layout.blocks.size()
            ? target_layout.blocks[entry_block_index].first_non_phi : UINT32_MAX;
        const bool use_trace=entry_instruction != UINT32_MAX &&
            tiers_owner_->promote_trace_for_cursor(target,entry_block,entry_instruction);
        const bool use_optimized=tiers_owner_->promote_optimized_for_invocation(target);
        const bool use_jit=!use_optimized && tiers_owner_->promote_jit_for_invocation(target);
        const auto* native_code=use_optimized ? tiers_owner_->native_optimized_dispatch() :
            (use_jit ? tiers_owner_->jit_dispatch(target) : tiers_owner_->native_baseline_dispatch());
        if (!native_code) return unsupported(7);
        // A published catalog is shared by the program, but individual entry
        // versions may still be lazy.  Compile the exact target before
        // allocating a child frame; an unavailable entry must take the
        // ordinary checked fallback and cannot fail a live request.
        bool target_compiled = false;
        try {
            target_compiled = native_code->ensure_compiled(target,error);
        } catch (const std::bad_alloc&) {
            // Native compilation is optional at this boundary. No machine
            // instruction has run, so an allocation-limit failure resumes
            // the authenticated checked call without changing its cursor.
        }
        if (!target_compiled) return unsupported(7);
        const auto selected_tier=use_optimized ? ComponentCostProfile::RootedNativeTier::Optimized :
            (use_jit ? ComponentCostProfile::RootedNativeTier::Jit : ComponentCostProfile::RootedNativeTier::Baseline);
        const auto caller_body_owner = plan_authenticated ? native_plan->caller_body :
            program_owner_->executable_body(caller_execution.function);
        if(!caller_body_owner) return unsupported(8);
        const auto& caller_body = *caller_body_owner;
        if (instruction >= caller_body.instructions.size()) return unsupported(8);
        const auto& call = caller_body.instructions[instruction];
        auto& parent_execution=*frames_[caller.slot_].execution;
        // Native dispatch may arrive with a borrowed cursor that has already
        // advanced past this call.  The managed child admission contract is
        // keyed by the exact pending direct instruction, so publish the
        // current call before entering the authenticated child frame.
        parent_execution.instruction=instruction;
        parent_execution.pending=Boundary{Action::ManagedCall,instruction,
            call.result_type==VJ_CPP_SCALAR_VOID ? std::optional<std::uint32_t>{} :
                std::optional<std::uint32_t>(call.result),0,parent_execution.function,{}};
        const auto idle=[&](auto&& operation) {
            const bool was_busy=busy_;busy_=false;
            try { auto result=operation();busy_=was_busy;return result; }
            catch (...) {busy_=was_busy;throw;}
        };
        // The checked native plan already authenticated this exact direct
        // site, target, signature and frame owner. Reuse that proof at the
        // machine boundary; enter_admitted_call keeps the dynamic deepest
        // caller/phase checks while avoiding a second static admission pass.
        const auto admitted_site = plan_authenticated ? authenticated_site : site_record->site;
        const auto child=idle([&]{return enter_admitted_call(caller,admitted_site,target_layout.target,error,
            {},{},false,native_plan->target_plan,native_plan.get());});
        if(!child){
            if (cost_profile_) cost_profile_->record_native_machine_failure(error);
            parent_execution.pending.reset();
            return unsupported(9);
        }
        auto& child_record=frames_[child->slot_];
        auto& execution=*child_record.execution;
        execution.plan=target_plan;
        execution.body_owner=body_ptr;
        execution.tier_decided=true;
        // A recoverable borrowed exit keeps this same activation. Preserve
        // its selected tier so rooted continuation does not treat published
        // native code as a fresh cold invocation.
        execution.use_native=true;
        execution.use_jit=use_jit;
        execution.use_optimized=use_optimized;
        execution.use_trace=use_trace;
        (void)tiers_owner_->promote_native_for_invocation(target,false,
            &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_);
        if(!validate_execution_identity(execution,error)) {
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        std::exception_ptr machine_exception;
        ComponentNativeCursor cursor{execution.block,execution.instruction,execution.predecessor,execution.entered?1u:0u};
        const auto entry_budget=remaining;
        ComponentNativeControl control{remaining};
        control.yield_requested=native_yield_signal_;
        control.count_native_opcode_attempts = cost_profile_ != nullptr;
        bool accepted=false;
        child->storage_->with_words(child->memory_,[&](auto words){
            const auto& dimensions=target_layout.frame->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(child_record.layout,references_,words.first(dimensions.component_words),
                words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),
                {},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = child_record.borrowed_values;
            NativeMachineContext machine_context{
                &access,operations_owner_.get(),&body,&target_layout,&error,&machine_exception,
                target,cost_profile_,nullptr,this,*child,&control.remaining,target_plan};
            machine_context.cursor = &cursor;
            const ComponentNativeFrame::PublishReference publish_reference = &NativeMachineContext::reference;
            const ComponentNativeFrame::DirectCall direct_call = &NativeMachineContext::direct;
            const ComponentNativeFrame::IndirectCall indirect_call = &NativeMachineContext::indirect;
            const ComponentNativeFrame::ClosureOperation closure_operation = &NativeMachineContext::closure;
            ComponentNativeFrame frame{
                words.data(),flags,words.data()+dimensions.component_words,
                flags+dimensions.values,dimensions.component_words,dimensions.values,
                &machine_context,publish_reference,&NativeMachineContext::parallel,&NativeMachineContext::synchronous,
                &NativeMachineContext::synchronous_batch,&NativeMachineContext::host,direct_call,indirect_call,
                closure_operation,&NativeMachineContext::global};
            frame.borrowed_values = child_record.borrowed_values.empty()
                ? nullptr : child_record.borrowed_values.data();
            frame.observe_backedge=+[](void* raw,std::uint32_t source,std::uint32_t target) noexcept -> bool {
                auto& context=*static_cast<NativeMachineContext*>(raw);
                if(!context.frames || !context.layout || source>=context.layout->block_indices.size() ||
                   target>=context.layout->block_indices.size()) return false;
                const auto source_index=context.layout->block_indices[source];
                const auto target_index=context.layout->block_indices[target];
                if(source_index>=context.body->blocks.size() || target_index>=context.body->blocks.size() ||
                   target_index>source_index) return false;
                if(context.frames->tiers_owner_)
                    context.frames->tiers_owner_->observe_backedge(context.function,
                        &ComponentCostProfile::record_tier_promotion_event_callback,context.frames->cost_profile_);
                const auto* wake=context.frames->native_yield_signal_;
                return wake && wake->load(std::memory_order_acquire);
            };
            if (cost_profile_) {
                if (budget_ownership == NativeBudgetOwnership::Independent) {
                    cost_profile_->record_native_run(target);
                    if(!use_trace)cost_profile_->record_rooted_native_entry(selected_tier,target);
                } else if(!use_trace) {
                    cost_profile_->record_borrowed_native_entry(selected_tier,target);
                }
                frame.trace_attempt=+[](void* raw) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_attempt(context.function);
                };
                frame.trace_exit=+[](void* raw,ComponentNativeExit exit) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_exit(context.function, exit);
                };
                frame.trace_completed=+[](void* raw,std::uint64_t count) noexcept {
                    auto& context=*static_cast<NativeMachineContext*>(raw);
                    context.profile->record_native_trace_completion(count,context.function);
                };
            }
            const auto child_cpu_start=cost_profile_ ? cost_profile_->diagnostic_clock() : 0;
            if(cost_profile_ && use_trace && use_optimized)
                cost_profile_->record_trace_over_optimized_dispatch_selection(target);
            accepted=native_code->run(target,frame,cursor,control,error,
                use_trace ? ComponentNativeEntryTier::Trace
                    : ((use_optimized || use_jit) ? ComponentNativeEntryTier::Optimized
                                                 : ComponentNativeEntryTier::Baseline),*execution.plan);
            if(cost_profile_){
                cost_profile_->record_native_opcode_attempts(control.non_trace_opcode_attempt_count(),target,
                    selected_tier,false,budget_ownership!=NativeBudgetOwnership::Independent);
                cost_profile_->record_native_opcode_attempts(control.trace_opcode_attempts,target,
                    selected_tier,true,budget_ownership!=NativeBudgetOwnership::Independent);
                cost_profile_->record_native_opcode_completions(
                    control.non_trace_opcode_completion_count(),target,selected_tier,false,
                    budget_ownership!=NativeBudgetOwnership::Independent);
                const auto child_cpu_end=cost_profile_->diagnostic_clock();
                if(child_cpu_end>=child_cpu_start)
                    cost_profile_->record_native_call_child(target,child_cpu_end-child_cpu_start);
            }
        });
        if(control.remaining>entry_budget){
            error="native callee increased its checked-work budget";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        remaining=control.remaining;
        const auto consumed=entry_budget-remaining;
        if (cost_profile_) {
            if (budget_ownership == NativeBudgetOwnership::Independent) {
                cost_profile_->record_native_instructions(consumed,target);
                if(!use_trace)cost_profile_->record_rooted_native_instructions(selected_tier,consumed,target);
            } else if(!use_trace) {
                cost_profile_->record_borrowed_native_instructions(selected_tier,consumed,target);
            }
        }
        tiers_owner_->observe_execution(target,consumed,false,
            &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_);
        execution.block=cursor.block;execution.instruction=cursor.instruction;
        execution.predecessor=cursor.predecessor;execution.entered=cursor.entered!=0;
        if (control.exit == ComponentNativeExit::Continue &&
            child_record.phase == Phase::Calling && execution.pending &&
            frames_.back().incoming && frames_.back().incoming->direct_result)
            execution.instruction = execution.pending->instruction;
        if(machine_exception){child_record.phase=Phase::Failed;std::rethrow_exception(machine_exception);}
        if(!accepted){
            error += " [native_function=" + std::to_string(target) +
                ", instruction=" + std::to_string(cursor.instruction) +
                ", block=" + std::to_string(cursor.block) + "]";
            if (cursor.instruction < body.instructions.size()) {
                const auto& failed = body.instructions[cursor.instruction];
                error += " [native_opcode=" + std::to_string(failed.opcode) +
                    ", result=" + std::to_string(failed.result) +
                    ", left=" + std::to_string(failed.left) + "]";
            }
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        if (cost_profile_) {
            const auto opcode = cursor.instruction < body.instructions.size()
                ? body.instructions[cursor.instruction].opcode : UINT32_MAX;
            cost_profile_->record_native_machine_exit(target,
                static_cast<std::uint32_t>(control.exit), control.reserved, opcode);
            if (control.exit == ComponentNativeExit::Handoff &&
                control.reserved == static_cast<std::uint32_t>(ComponentNativeHandoffReason::Operation) &&
                cursor.instruction < target_layout.operations.size())
                cost_profile_->record_native_machine_handoff_kind(target,
                    static_cast<std::uint32_t>(target_layout.operations[cursor.instruction].kind()));
        }
        if(control.exit==ComponentNativeExit::Continue)
            return ComponentNativeHelperStatus::CallActivation;
        if(control.exit==ComponentNativeExit::Handoff &&
            (control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch) ||
             control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::BaselineUnavailable))){
            if(cost_profile_)cost_profile_->record_deoptimization();
            execution.native_fallback.deoptimize();
            execution.use_native=execution.use_jit=execution.use_optimized=execution.use_trace=false;
        }
        if(control.exit==ComponentNativeExit::Yield || control.exit==ComponentNativeExit::Handoff)
            return ComponentNativeHelperStatus::CallActivation;
        if(control.exit!=ComponentNativeExit::Return || cursor.block>=target_layout.block_indices.size()){
            if(error.empty())error="native callee did not produce a recoverable boundary";
            error += " [native_function=" + std::to_string(target) +
                ", instruction=" + std::to_string(cursor.instruction) +
                ", exit=" + std::to_string(static_cast<std::uint32_t>(control.exit)) + "]";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        const auto block_index=target_layout.block_indices[cursor.block];
        if(block_index>=body.blocks.size() || body.blocks[block_index].terminator.kind!=VJ_CPP_TERMINATOR_RETURN){
            error="native callee returned outside its checked Return";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        const auto returned=body.blocks[block_index].terminator.value;
        const auto result=body.descriptor.result_type==VJ_CPP_SCALAR_VOID ?
            std::optional<std::uint32_t>{} : std::optional<std::uint32_t>(returned);
        execution.returned=true;
        execution.pending=Boundary{Action::Return,execution.instruction,result,consumed,target,{}};
        if(!idle([&]{return finish_call(*child,result,error);})){
            error += " [native_return_function=" + std::to_string(target) +
                ", value=" + std::to_string(returned) + "]";
            child_record.phase=Phase::Failed;return ComponentNativeHelperStatus::Rejected;
        }
        if(cost_profile_)cost_profile_->record_native_machine_call_completion();
        return ComponentNativeHelperStatus::Success;
    }

    bool has_direct_async_result(const Execution& cursor,std::uint32_t instruction,
        const std::shared_ptr<const ComponentCallTarget>& target) const {
        if(!cursor.plan || !target)return false;
        const auto& results=cursor.plan->direct_results;
        const auto found=std::lower_bound(results.begin(),results.end(),instruction,
            [](const auto& result,auto call){return result.call<call;});
        return found!=results.end() && found->call==instruction &&
            shapes_->graph().identity(target->completion_shape_)==std::optional(found->completion_type);
    }

    ComponentNativeHelperStatus run_native_indirect_call(const Handle& caller,std::uint32_t instruction,
        ComponentValueAccess& caller_access,std::string& error) {
        error.clear();
        const auto fallback = [&](std::uint32_t reason) {
            if (cost_profile_) cost_profile_->record_native_indirect_fallback_reason(reason);
            error.clear();
            return ComponentNativeHelperStatus::Handoff;
        };
        if (caller.slot_ >= frames_.size() || !frames_[caller.slot_].execution) return fallback(4);
        auto& cursor=*frames_[caller.slot_].execution;
        cursor.instruction=instruction;
        const auto caller_body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!caller_body_owner)return fallback(5);
        const auto& caller_body=*caller_body_owner;
        if(instruction>=caller_body.instructions.size())return fallback(5);
        // The native path may reach this call before any checked execution.
        // Publish its lazy site at the same boundary as typed/direct calls;
        // selection requires that site's authenticated signature and frame.
        if(!cursor.program->ensure_call_site(cursor.function,instruction,error))
            return ComponentNativeHelperStatus::Rejected;
        cursor.pending=Boundary{Action::IndirectCall,instruction,
            caller_body.instructions[instruction].result_type==VJ_CPP_SCALAR_VOID
                ? std::optional<std::uint32_t>{}
                : std::optional<std::uint32_t>(caller_body.instructions[instruction].result),0,cursor.function};
        // Selection borrows this boundary until a synchronous child owns it.
        // Inline Success/Handoff and exceptions must leave no pending marker
        // that could reject a later advance or closure publication. The
        // caller's Execution remains stable when the deque gains a child.
        struct SelectionBoundary {
            Execution* owner;
            ~SelectionBoundary(){if(owner)owner->pending.reset();}
        } selection_boundary{&cursor};
        std::optional<Invocation> selected;
        selected=select_indirect_impl(caller,error);
        if (!selected) {
            if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(0);
            if(cost_profile_ && !error.empty())cost_profile_->record_native_indirect_failure(error);
            error.clear();return ComponentNativeHelperStatus::Handoff;
        }
        if (selected->native) {
            // A native callable is an authenticated host identity, not a
            // language frame. Route it through the same inline host contract
            // as a direct CALL_HOST so indirect function values do not create
            // a scheduler boundary. Async or allocating hosts return
            // Unsupported and retain the ordinary effect owner.
            if (!inline_host_) return fallback(0);
            ComponentCostProfile::InlineHostEffect inline_effect(cost_profile_,
                ComponentCostProfile::Phase::OtherHost);
            const auto result = inline_host_->try_execute_inline(
                cursor.function, caller_body.instructions[instruction], caller_body,
                cursor.plan->operations[instruction], *cursor.plan,
                caller_access, error);
            if (result == ComponentInlineHostResult::Completed) {
                inline_effect.commit();
                return ComponentNativeHelperStatus::Success;
            }
            if (result == ComponentInlineHostResult::Unsupported || result == ComponentInlineHostResult::Raised)
                return fallback(0);
            return ComponentNativeHelperStatus::Rejected;
        }
        if (!selected->target) return fallback(0);
        if(selected->target->asynchronous()){
            if(!roots_owner_ || !task_owner_){if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(1);error.clear();return ComponentNativeHelperStatus::Handoff;}
            const bool was_busy_after_selection=busy_;busy_=false;
            std::optional<Handle> child;
            try {
                child=enter_admitted_fused_async_call(caller,selected->site,selected->target,
                    roots_owner_,error,&*selected,true);
            } catch (...) { busy_=was_busy_after_selection; throw; }
            busy_=was_busy_after_selection;
            if(child){
                if (frames_[child->slot_].incoming) {
                    // The incoming direct-result edge owns the pending caller
                    // until the child transfers its result.
                    selection_boundary.owner=nullptr;
                } else {
                    cursor.instruction=instruction+1;
                }
                return ComponentNativeHelperStatus::Activation;
            }
            if(cost_profile_)cost_profile_->record_native_indirect_fallback_reason(2);
            error.clear();return ComponentNativeHelperStatus::Handoff;
        }
        // A synchronous indirect target belongs to the same job. Push
        // its authenticated managed frame without returning through the
        // scheduler queue; the enclosing advance turn will continue from the
        // new deepest frame and finish_call will resume this caller.
        const bool was_busy=busy_;busy_=false;
        std::optional<Handle> child;
        try {
            // Selection already authenticated the indirect site's signature,
            // package owner, closure target, and checked function plan. Reuse
            // that immutable proof at the frame boundary so synchronous
            // closure calls do not repeat the generic structural-admission
            // path on every invocation. enter_call_impl still verifies the
            // live body/shape, exact pending site, capture destinations, and
            // owner; any mismatch remains a typed-slot fallback.
            if (!selected->plan) {
                busy_=was_busy;
                error.clear();
                return fallback(3);
            }
            child=enter_admitted_call(caller,selected->site,selected->target,error,
                selected->function,selected->closure,false,selected->plan);
        } catch (...) { busy_=was_busy; throw; }
        busy_=was_busy;
        if(child){
            cursor.instruction=instruction;
            selection_boundary.owner=nullptr;
            return ComponentNativeHelperStatus::CallActivation;
        }
        return fallback(3);
    }

    ComponentCostProfile::RootedNativeTier select_borrowed_native_tier(std::uint32_t target) {
        if (tiers_owner_->jit_candidate(target)) (void)tiers_owner_->schedule_jit(target);
        (void)tiers_owner_->promote_trace_for_invocation(target);
        if (tiers_owner_->promote_optimized_for_invocation(target))
            return ComponentCostProfile::RootedNativeTier::Optimized;
        if (tiers_owner_->promote_jit_for_invocation(target) || tiers_owner_->jit_dispatch(target))
            return ComponentCostProfile::RootedNativeTier::Jit;
        return ComponentCostProfile::RootedNativeTier::Baseline;
    }

    ComponentNativeHelperStatus run_native_direct_call(const Handle& caller,std::uint32_t instruction,
        std::uint32_t target,std::uint64_t& remaining,ComponentValueAccess& access,std::string& error,
        std::uint32_t& resolved_target) {
        error.clear();resolved_target=UINT32_MAX;
        const auto reject = [&](std::uint32_t reason) {
            if(cost_profile_) cost_profile_->record_native_direct_reject(reason);
            return ComponentNativeHelperStatus::Handoff;
        };
        if (caller.slot_ >= frames_.size() || !caller.storage_ || !caller.storage_->contains(caller.memory_) ||
            caller.slot_ + 1 != frames_.size() || !frames_[caller.slot_].execution) return reject(1);
        auto& record = frames_[caller.slot_];
        auto& cursor = *record.execution;
        const auto caller_body_owner=cursor.body_owner ? cursor.body_owner : program_owner_->executable_body(cursor.function);
        if(!caller_body_owner || !cursor.plan)return reject(9);
        const auto& caller_body=*caller_body_owner;
        if (instruction>=caller_body.instructions.size()) return reject(9);
        const auto& call=caller_body.instructions[instruction];
        // Emitted code carries the checked body's logical symbol, which can
        // be external to this component's slot numbering. Authenticate it
        // before publishing the site, then demand only the resolved plan.
        if (call.opcode!=VJ_CPP_OPCODE_CALL_DIRECT || call.target_function!=target)
            return reject(7);
        const auto& function = *cursor.plan;
        // A published checked plan already carries the authenticated site
        // index. Reusing that immutable site avoids re-entering the lazy
        // catalog publication path on every native direct call. If the index
        // is absent or the site is not fully published, retain the original
        // materialization path and then re-read the plan.
        auto site_index = instruction < function.site_indices.size()
            ? function.site_indices[instruction] : UINT32_MAX;
        bool published_site = site_index != UINT32_MAX &&
            site_index < program_owner_->direct_sites().size() &&
            program_owner_->direct_sites()[site_index].site &&
            program_owner_->direct_sites()[site_index].resolved_target != UINT32_MAX;
        if (!published_site) {
            if (!program_owner_->ensure_call_site(cursor.function,instruction,error))
                return reject(6);
            const auto& refreshed = *cursor.plan;
            site_index = instruction < refreshed.site_indices.size()
                ? refreshed.site_indices[instruction] : UINT32_MAX;
            published_site = site_index != UINT32_MAX &&
                site_index < program_owner_->direct_sites().size() &&
                program_owner_->direct_sites()[site_index].site &&
                program_owner_->direct_sites()[site_index].resolved_target != UINT32_MAX;
        }
        if (!published_site) return reject(6);
        const auto& direct_site=program_owner_->direct_sites()[site_index];
        // Publication authenticated the package relocation. Never treat the
        // source body's logical symbol as a component frame index.
        if (direct_site.resolved_target == UINT32_MAX)
            return reject(7);
        target=direct_site.resolved_target;
        resolved_target=target;
        if (target>=program_owner_->functions().size()) return reject(2);
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Asynchronous) {
            cursor.instruction = instruction;
            if(cost_profile_)cost_profile_->record_direct_dispatch_class(2);
            // Async activation still needs its target frame plan before the
            // scheduler takes ownership. Synchronous calls obtain the same
            // authenticated target plan from native_call_plan below, so do
            // not repeat this gate on the hot direct-call path.
            const auto target_plan=program_owner_->function_plan(target,error);
            if (!target_plan || !target_plan->target) return reject(2);
            if(!roots_owner_ || !task_owner_)return reject(3);
            // Share the caller's activation only when this call is the exact
            // value consumed by its next Await. Other async calls must return
            // their pending Task while the caller continues in its own slot.
            if(!has_direct_async_result(cursor,instruction,target_plan->target))return reject(10);
            cursor.pending=Boundary{Action::Effect,instruction,
                call.result_type==VJ_CPP_SCALAR_VOID?std::optional<std::uint32_t>{}:std::optional<std::uint32_t>(call.result),0,cursor.function};
            const bool was_busy=busy_;busy_=false;
            std::optional<Handle> child;
            try {
                child=enter_admitted_fused_async_call(caller,direct_site.site,
                    target_plan->target,roots_owner_,error,nullptr,true);
            } catch (...) { busy_=was_busy; throw; }
            busy_=was_busy;
            if(child){
                cursor.instruction=instruction+1;
                return ComponentNativeHelperStatus::Activation;
            }
            cursor.pending.reset();error.clear();return reject(3);
        }
        std::uint32_t managed_reason=2;
        std::shared_ptr<const CheckedComponentProgram::NativeCallPlan> native_plan;
        if (cursor.native_call_plan_instruction == instruction && cursor.native_call_plan &&
            cursor.native_call_plan->caller == cursor.function &&
            cursor.native_call_plan->target == target) {
            native_plan = cursor.native_call_plan;
        } else {
            native_plan = program_owner_->native_call_plan(cursor.function,instruction,error,
                cursor.plan,site_index);
            if (native_plan) {
                cursor.native_call_plan_instruction = instruction;
                cursor.native_call_plan = native_plan;
            }
        }
        if (!native_plan) return reject(3);
        // A call-plan cache is activation-local, but body publication can
        // replace an executable generation without changing its frame shape.
        // Never apply parameter moves or scalar-leaf facts from an older
        // generation to the current body. Invalidate and re-authenticate the
        // cache entry; a mismatch remains a checked fallback, never a guess.
        const auto current_caller_body = cursor.body_owner ? cursor.body_owner :
            program_owner_->executable_body(cursor.function);
        const auto current_target_body = program_owner_->executable_body(target);
        const bool plan_generation_matches = current_caller_body && current_target_body &&
            native_plan->caller_plan && native_plan->target_plan &&
            native_plan->caller_plan.get() == cursor.plan.get() &&
            program_owner_->is_current_function_plan(target,*native_plan->target_plan) &&
            native_plan->caller_plan->body_owner.get() == current_caller_body.get() &&
            native_plan->target_plan->body_owner.get() == current_target_body.get();
        if (!plan_generation_matches) {
            cursor.native_call_plan_instruction = UINT32_MAX;
            cursor.native_call_plan.reset();
            native_plan = program_owner_->native_call_plan(cursor.function,instruction,error,
                cursor.plan,site_index);
            if (!native_plan) return reject(3);
            if (!current_caller_body || !current_target_body || !native_plan->caller_plan ||
                !native_plan->target_plan ||
                native_plan->caller_plan.get() != cursor.plan.get() ||
                !program_owner_->is_current_function_plan(target,*native_plan->target_plan) ||
                native_plan->caller_plan->body_owner.get() != current_caller_body.get() ||
                native_plan->target_plan->body_owner.get() != current_target_body.get())
                return reject(3);
            cursor.native_call_plan_instruction = instruction;
            cursor.native_call_plan = native_plan;
        }
        if(cost_profile_)cost_profile_->record_direct_dispatch_class(native_plan->activation_candidate?1:0);
        if (const auto& leaf = native_plan->string_prefix_leaf; leaf && operations_owner_ &&
            remaining >= leaf->instruction + 1 &&
            program_owner_->is_current_function_plan(cursor.function, *cursor.plan)) {
            const auto borrowed_tier = select_borrowed_native_tier(target);
            bool completed = false;
            {
                ComponentCostProfile::Scope kernel_scope(cost_profile_,
                    ComponentCostProfile::Phase::NativeKernel, target);
                completed = operations_owner_->execute_string_prefix_leaf(
                    *native_plan, access, call.result, error);
            }
            if (completed) {
                const auto steps = leaf->instruction + 1;
                remaining -= steps;
                if (cost_profile_) {
                    cost_profile_->record_borrowed_native_entry(borrowed_tier, target);
                    cost_profile_->record_native_opcode_attempts(steps, target, borrowed_tier, false, true);
                    cost_profile_->record_native_opcode_completions(steps, target, borrowed_tier, false, true);
                    cost_profile_->record_borrowed_native_instructions(borrowed_tier, steps, target);
                }
                tiers_owner_->observe_execution(target, steps, false,
                    &ComponentCostProfile::record_tier_promotion_event_callback, cost_profile_);
                return ComponentNativeHelperStatus::Success;
            }
            error.clear();
        }
        cursor.instruction = instruction;
        if (native_plan->activation_candidate && !native_plan->scalar_leaf_candidate) {
            if (!native_direct_eligibility_cache_ || target>=native_direct_eligibility_cache_->size()) return reject(3);
            const auto eligibility = admit_native_direct_call(target);
            if (eligibility==1) {
                managed_reason=3;
                if (const auto machine_call=run_native_machine_call(caller,instruction,target,remaining,error,
                    NativeBudgetOwnership::Borrowed,native_plan))
                    return *machine_call;
            }
        }
        // A scalar leaf with one authenticated constant or parameter-load
        // instruction has no frame-local roots, host effects, suspension, or
        // control-flow continuation. Complete this narrow case directly in
        // the caller's checked frame; every other callee keeps the ordinary
        // native child frame and deoptimization boundary below.
        const auto target_body_owner = native_plan->target_body
            ? native_plan->target_body
            : program_owner_->executable_body(target);
        if (native_plan->scalar_leaf_candidate && target_body_owner &&
            remaining >= target_body_owner->instructions.size()) {
            // Select the callee's published tier, not the caller's entry
            // flags. A scalar leaf executes inside the caller frame, so its
            // tier is otherwise invisible to the aggregate accounting and
            // JIT/optimized borrowed work is mislabeled as baseline.
            const auto borrowed_tier = select_borrowed_native_tier(target);
            if (cost_profile_)
                cost_profile_->record_borrowed_native_entry(borrowed_tier, target);
            // The authenticated plan already pins the exact checked target
            // body for this generation. Reuse it here; unauthenticated
            // callers retain the canonical lookup before admission.
            const auto* target_body=target_body_owner.get();
            const bool shape_candidate=call.result!=UINT32_MAX &&
                call.result<record.layout->ranges().values.size() &&
                call.result_type!=VJ_CPP_SCALAR_VOID &&
                call.result_type!=VJ_CPP_SCALAR_STRING &&
                call.result_type!=VJ_CPP_SCALAR_HANDLE && target_body &&
                target_body->descriptor.result_type==call.result_type &&
                target_body->instructions.size()>=1 && target_body->instructions.size()<=8 &&
                target_body->blocks.front().terminator.kind==VJ_CPP_TERMINATOR_RETURN &&
                target_body->blocks.front().instruction_count==target_body->instructions.size() &&
                target_body->blocks.front().first_instruction==0 &&
                target_body->blocks.front().terminator.value==target_body->instructions.back().result;
            if (shape_candidate) {
                const auto& destination=record.layout->ranges().values[call.result];
                const auto& destination_shape=shapes_->layouts()[destination.shape];
                if (destination_shape.kind==ValueLayoutKind::Scalar && destination_shape.words==1) {
                    bool published=false;
                    caller.storage_->with_words_admitted(caller.memory_,[&](auto words) {
                        const auto& dimensions=record.layout->storage();
                        auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                        ComponentValueAccess access(record.layout,references_,
                            words.first(dimensions.component_words),
                            words.subspan(dimensions.component_words,dimensions.component_words),
                            {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                            words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},
                            words.subspan(dimensions.binding_offset,dimensions.binding_words));
                        access.borrowed_values_ = record.borrowed_values;
                        const auto target_value_count=native_plan->target_plan->frame->ranges().values.size();
                        // Scalar-leaf admission is deliberately bounded to a
                        // tiny, nonallocating body. Keep its temporary SSA
                        // values on the stack for the common case; retain a
                        // vector spill for an unusually large admitted frame.
                        // This changes allocation policy only: slot identity,
                        // initialized checks and publication remain identical.
                        constexpr std::size_t inline_value_capacity=16;
                        std::array<std::uint64_t,inline_value_capacity> inline_values{};
                        std::array<std::uint8_t,inline_value_capacity> inline_initialized{};
                        std::array<const std::uint64_t*,inline_value_capacity> borrowed_values{};
                        std::vector<std::uint64_t> spilled_values;
                        std::vector<std::uint8_t> spilled_initialized;
                        std::span<std::uint64_t> values;
                        std::span<std::uint8_t> initialized;
                        if (target_value_count <= inline_value_capacity) {
                            values = std::span<std::uint64_t>(inline_values.data(),target_value_count);
                            initialized = std::span<std::uint8_t>(inline_initialized.data(),target_value_count);
                        } else {
                            spilled_values.assign(target_value_count,0);
                            spilled_initialized.assign(target_value_count,0);
                            values = std::span<std::uint64_t>(spilled_values.data(),spilled_values.size());
                            initialized = std::span<std::uint8_t>(spilled_initialized.data(),spilled_initialized.size());
                        }
                        const auto source_for_target_value = [&](std::uint32_t target_value,
                            std::uint64_t& result) -> bool {
                            if (target_value>=values.size() || !initialized[target_value]) {
                                error="native scalar leaf operand is not initialized";
                                return false;
                            }
                            if (target_value < borrowed_values.size() && borrowed_values[target_value]) {
                                result = *borrowed_values[target_value];
                                return true;
                            }
                            result=values[target_value]; return true;
                        };
                        const bool borrow_parameters = native_plan->scalar_leaf_borrow_candidate &&
                            target_value_count <= inline_value_capacity;
                        for (const auto& move : native_plan->parameter_moves) {
                            if (move.destination>=values.size() ||
                                move.source_value>=record.layout->ranges().values.size()) {
                                error="native scalar leaf parameter move is outside its admitted frame";
                                return;
                            }
                            const auto& source_range=record.layout->ranges().values[move.source_value];
                            std::uint64_t validated_word = 0;
                            if (!access.scalar_admitted(move.source_value,source_range,
                                    validated_word,error)) return;
                            if (borrow_parameters) {
                                // The caller storage lock remains held for the
                                // complete scalar-leaf evaluation. Admission
                                // proves this word is an initialized scalar,
                                // and proves the callee never redefines the
                                // borrowed parameter slot.
                                if (source_range.offset >= words.size()) {
                                    error="native scalar leaf borrowed parameter is outside its caller storage";
                                    return;
                                }
                                borrowed_values[move.destination] = words.data()+source_range.offset;
                            } else {
                                values[move.destination] = validated_word;
                            }
                            initialized[move.destination]=1;
                        }
                        bool computed = true;
                        for (const auto& instruction : target_body->instructions) {
                        if (cost_profile_)
                            cost_profile_->record_native_opcode_attempts(1,target,borrowed_tier,false,true);
                        std::uint64_t word=0;
                        const auto read_operand = [&](std::uint32_t operand, std::uint64_t& result) -> bool {
                            return source_for_target_value(operand,result);
                        };
                        switch (instruction.opcode) {
                        case VJ_CPP_OPCODE_LOAD_LOCAL: {
                            if (!read_operand(native_plan->target_plan->local_base+instruction.local_slot,word)) return;
                            break;
                        }
                        case VJ_CPP_OPCODE_BOOL_CONSTANT:
                        case VJ_CPP_OPCODE_INT_CONSTANT:
                        case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                            word=static_cast<std::uint64_t>(instruction.immediate);
                            break;
                        case VJ_CPP_OPCODE_NEGATE_INT:
                            computed=read_operand(instruction.left,word);
                            if (computed) word=std::uint64_t{0}-word;
                            break;
                        case VJ_CPP_OPCODE_NOT_BOOL:
                            computed=read_operand(instruction.left,word);
                            if (computed) word=word==0;
                            break;
                        case VJ_CPP_OPCODE_NEGATE_FLOAT:
                            computed=read_operand(instruction.left,word);
                            if (computed) word=std::bit_cast<std::uint64_t>(-
                                std::bit_cast<double>(word));
                            break;
                        case VJ_CPP_OPCODE_INT_TO_FLOAT:
                            computed=read_operand(instruction.left,word);
                            if (computed) word=std::bit_cast<std::uint64_t>(static_cast<double>(
                                std::bit_cast<std::int64_t>(word)));
                            break;
                        case VJ_CPP_OPCODE_ADD_INT:
                        case VJ_CPP_OPCODE_SUBTRACT_INT:
                        case VJ_CPP_OPCODE_MULTIPLY_INT:
                        case VJ_CPP_OPCODE_LESS_THAN_INT:
                        case VJ_CPP_OPCODE_EQUAL_INT:
                        case VJ_CPP_OPCODE_EQUAL_BOOL:
                        case VJ_CPP_OPCODE_ADD_FLOAT:
                        case VJ_CPP_OPCODE_SUBTRACT_FLOAT:
                        case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                        case VJ_CPP_OPCODE_DIVIDE_FLOAT:
                        case VJ_CPP_OPCODE_LESS_THAN_FLOAT:
                        case VJ_CPP_OPCODE_EQUAL_FLOAT: {
                            std::uint64_t left=0,right=0;
                            computed=read_operand(instruction.left,left) &&
                                read_operand(instruction.right,right);
                            if (computed) {
                                if (instruction.opcode==VJ_CPP_OPCODE_ADD_INT) word=left+right;
                                else if (instruction.opcode==VJ_CPP_OPCODE_SUBTRACT_INT) word=left-right;
                                else if (instruction.opcode==VJ_CPP_OPCODE_MULTIPLY_INT) word=left*right;
                                else if (instruction.opcode==VJ_CPP_OPCODE_LESS_THAN_INT)
                                    word=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);
                                else if (instruction.opcode==VJ_CPP_OPCODE_EQUAL_INT ||
                                         instruction.opcode==VJ_CPP_OPCODE_EQUAL_BOOL) word=left==right;
                                else if (instruction.opcode==VJ_CPP_OPCODE_ADD_FLOAT)
                                    word=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));
                                else if (instruction.opcode==VJ_CPP_OPCODE_SUBTRACT_FLOAT)
                                    word=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));
                                else if (instruction.opcode==VJ_CPP_OPCODE_MULTIPLY_FLOAT)
                                    word=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));
                                else if (instruction.opcode==VJ_CPP_OPCODE_DIVIDE_FLOAT)
                                    word=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));
                                else if (instruction.opcode==VJ_CPP_OPCODE_LESS_THAN_FLOAT)
                                    word=std::bit_cast<double>(left)<std::bit_cast<double>(right);
                                else word=std::bit_cast<double>(left)==std::bit_cast<double>(right);
                            }
                            break;
                        }
                        default:
                            computed=false;
                            error="native scalar leaf opcode is not admitted";
                            break;
                        }
                        if (!computed || instruction.result>=values.size()) return;
                        values[instruction.result]=word;
                        initialized[instruction.result]=1;
                        if (cost_profile_)
                            cost_profile_->record_native_opcode_completions(
                                1,target,borrowed_tier,false,true);
                        }
                        const auto result_value=target_body->blocks.front().terminator.value;
                        if (result_value>=values.size() || !initialized[result_value]) {
                            error="native scalar leaf result is not initialized";
                            return;
                        }
                        published=access.publish_scalar_admitted(call.result,destination,values[result_value],error);
                    });
                    if (published) {
                        // Scheduler work is charged per checked instruction,
                        // including instructions executed inside a borrowed
                        // scalar leaf. Charging only the helper entry made a
                        // caller with two three-instruction callees report
                        // six units instead of the ten units actually run.
                        remaining -= target_body->instructions.size();
                        if (cost_profile_) {
                            cost_profile_->record_native_scalar_leaf_completion();
                            cost_profile_->record_borrowed_native_instructions(
                                borrowed_tier, target_body->instructions.size(), target);
                            // The rooted native span owns this shared budget
                            // delta; the leaf completion is an overlapping view.
                        }
                        tiers_owner_->observe_execution(target, target_body->instructions.size(),false,
                            &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_);
                        return ComponentNativeHelperStatus::Success;
                    }
                    error.clear();
                }
            }
        }
        // A synchronous callee that is not eligible for borrowed native
        // execution can still be entered directly into the same job. This is
        // the mature-runtime deoptimization boundary: publish the exact
        // checked call site, push one authenticated managed frame, and let the
        // current turn continue at the new deepest frame. Returning Handoff
        // here would make the scheduler rediscover the same call and pay a
        // second dispatch boundary on every invocation.
        if (direct_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Synchronous &&
            direct_site.site &&
            target < program_owner_->functions().size() && native_plan &&
            native_plan->target_plan && native_plan->target_plan->target) {
            // This is the managed deoptimization boundary: the native
            // activation has authenticated the call site but cannot execute
            // the callee in its borrowed ABI. Publish the boundary before
            // entering the managed child so diagnostics distinguish a real
            // deoptimization from an asynchronous JIT compilation failure.
            if (cost_profile_) cost_profile_->record_deoptimization();
            if (vj::runtime::startup_trace_process_enabled())
                vj::runtime::startup_trace_process_metric("cpp.component-tier.deoptimized", target);
            cursor.pending = Boundary{Action::ManagedCall, instruction,
                call.result_type == VJ_CPP_SCALAR_VOID
                    ? std::optional<std::uint32_t>{}
                    : std::optional<std::uint32_t>(call.result), 0, cursor.function};
            const bool was_busy = busy_;
            busy_ = false;
            std::optional<Handle> child;
            try {
                // The native call plan already authenticated this exact
                // synchronous site, target, and immutable target body. Reuse
                // its target plan at the managed deoptimization boundary so
                // direct calls do not repeat generic signature admission on
                // every unsupported native activation. The admitted entry
                // still checks the live cursor, body/shape, owner, and frame
                // capture invariants; any mismatch falls back below.
                child = enter_admitted_call(caller, direct_site.site,
                    native_plan->target_plan->target,
                    error, {}, {}, false, native_plan->target_plan, native_plan.get());
            } catch (...) {
                busy_ = was_busy;
                throw;
            }
            busy_ = was_busy;
            if (child) {
                cursor.instruction = instruction;
                return ComponentNativeHelperStatus::CallActivation;
            }
            if (cost_profile_ && !error.empty())
                cost_profile_->record_native_linear_failure(error);
            cursor.pending.reset();
            error.clear();
        }
        if (cost_profile_)
            cost_profile_->record_native_managed_frame_reason(managed_reason);
        if (cost_profile_)
            cost_profile_->record_native_direct_handoff_target(target);
        error.clear();
        return reject(10);
    }

    std::optional<Boundary> advance(const Handle& handle,std::uint64_t quantum,std::string& error,
        const std::atomic<bool>* yield_requested=nullptr){
        error.clear();if(!enter(error)||!valid(handle,error))return {};Busy guard(busy_);auto& record=frames_[handle.slot_];
        struct YieldSignalScope final {
            ComponentJobFrames& owner;
            const std::atomic<bool>* previous;
            YieldSignalScope(ComponentJobFrames& value,const std::atomic<bool>* signal) noexcept
                :owner(value),previous(value.native_yield_signal_){owner.native_yield_signal_=signal;}
            ~YieldSignalScope(){owner.native_yield_signal_=previous;}
        } yield_scope(*this,yield_requested);
        const bool resumed_completion = record.execution && record.execution->pending &&
            ((record.execution->returned && record.execution->pending->action==Action::Return) ||
             record.execution->pending->action==Action::Raise);
        if(handle.slot_+1!=frames_.size() ||
           (record.phase!=Phase::Running && !(record.phase==Phase::Failed && record.execution &&
               record.execution->cleanup_cursor && record.execution->cleanup_cursor->active)) ||
           !record.execution || ((!resumed_completion) && (record.execution->returned || record.execution->pending)) || !quantum){error="execution advance requires its running deepest cursor and a quantum";return {};}
        if (resumed_completion) {
            auto boundary=*record.execution->pending;
            boundary.steps=0;
            return boundary;
        }
        auto& cursor=*record.execution;
        if (cursor.native_fallback.awaiting_checked_progress())
            (void)cursor.native_fallback.resume_after_checked_progress(cursor.native_position());
        bool checked_attempt_recorded=false;
        if (!cursor.contract_authenticated) {
            if (!validate_execution_identity(cursor,error)) return {};
            // Function plans are the immutable execution contract. Call-site
            // catalogs are a separate publication boundary and must stay lazy:
            // entering a function that never reaches a call must not construct
            // every direct/indirect site in that body. The concrete call cases
            // below publish their site immediately before consuming it.
            if (cursor.function >= cursor.program->functions().size()) {
                error = "execution advance has no admitted function plan";
                return {};
            }
            if (cursor.program != program_owner_.get()) {
                error = "execution advance crossed its authenticated program owner";
                return {};
            }
            auto expected_plan = cursor.plan;
            if (!expected_plan) {
                if (!program_owner_->ensure_function_plan(cursor.function,error)) return {};
                expected_plan = program_owner_->function_plan(cursor.function,error);
                if (!expected_plan) {
                    error = "execution advance has no admitted function plan";
                    return {};
                }
                cursor.plan = expected_plan;
            }
            if (record.layout.get() != expected_plan->frame.get()) {
                error="execution advance crossed its canonical frame layout";
                return {};
            }
            const auto expected_body = cursor.body_owner ? cursor.body_owner : expected_plan->body_owner;
            if (!expected_body) { error="execution advance has no pinned executable body"; return {}; }
            if (!cursor.body_owner) cursor.body_owner = expected_body;
            if (!expected_plan->body_owner || expected_plan->body_owner.get() != cursor.body_owner.get()) {
                error="execution plan/body owner differs after activation binding";
                return {};
            }
            cursor.contract_authenticated=true;
        }
        const auto& function=*cursor.plan;
        const auto& body=*cursor.body_owner;
        // A resumed cursor may be executing a callee after a native/managed
        // boundary while the frame record still carries the caller's cached
        // layout.  The checked operation table is owned by this cursor plan;
        // bind value access to that exact immutable frame owner.
        const auto& layout=*function.frame;std::optional<Boundary> output;const auto budget=quantum;
        bool entry_feedback_sampled=false;
        if(!native_direct_eligibility_cache_ ||
            native_direct_eligibility_cache_->size()!=program_owner_->functions().size()) {
            error="execution eligibility table was not materialized at admission";
            return {};
        }
        if (!cursor.native_fallback.blocked() && !cursor.tier_decided) {
            cursor.tier_decided = true;
            cursor.use_native = tiers_owner_ &&
                (tiers_owner_->published_initializer_baseline(cursor.function,body) ||
                 tiers_owner_->promote_native_for_invocation(cursor.function, true,
                     &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_));
            entry_feedback_sampled = tiers_owner_ != nullptr;
        } else if (!cursor.native_fallback.blocked() && tiers_owner_ && !cursor.use_native) {
            // Resume the same words/flags/cursor at an existing scheduler
            // boundary. Borrowed callee eligibility does not gate this frame.
            cursor.use_native = tiers_owner_->published_initializer_baseline(cursor.function,body) ||
                tiers_owner_->native_for_progress(cursor.function);
        }
        if (tiers_owner_) {
            if (tiers_owner_->jit_candidate(cursor.function))
                (void)tiers_owner_->schedule_jit(cursor.function, {}, cursor.plan.get());
            auto trace_instruction = cursor.instruction;
            if (!cursor.entered && cursor.block < function.block_indices.size()) {
                const auto block_index = function.block_indices[cursor.block];
                if (block_index < function.blocks.size())
                    trace_instruction = function.blocks[block_index].first_non_phi;
            }
            const auto epoch = tiers_owner_->publication_epoch();
            const auto function_tier_epoch = tiers_owner_->function_tier_epoch(cursor.function);
            const bool trace_selection_changed =
                !cursor.trace_promotion_checked ||
                cursor.tier_epoch != epoch ||
                cursor.function_tier_epoch != function_tier_epoch ||
                cursor.trace_promotion_native != cursor.use_native ||
                cursor.trace_cursor_block != cursor.block ||
                cursor.trace_cursor_instruction != trace_instruction;
            if (cursor.tier_epoch != epoch || cursor.function_tier_epoch != function_tier_epoch ||
                cursor.trace_promotion_native != cursor.use_native) {
                cursor.use_optimized = cursor.use_native &&
                    tiers_owner_->has(ComponentExecutionTiers::Kind::NativeOptimized) &&
                    tiers_owner_->promote_optimized_for_invocation(cursor.function);
                cursor.use_jit = cursor.use_native && !cursor.use_optimized &&
                    tiers_owner_->promote_jit_for_invocation(cursor.function);
                cursor.tier_epoch = epoch;
                cursor.function_tier_epoch = function_tier_epoch;
            }
            if (trace_selection_changed) {
                cursor.use_trace = cursor.use_native &&
                    tiers_owner_->promote_trace_for_cursor(
                        cursor.function,cursor.block,trace_instruction);
                cursor.trace_promotion_checked = true;
                cursor.trace_promotion_native = cursor.use_native;
                cursor.trace_cursor_block = cursor.block;
                cursor.trace_cursor_instruction = trace_instruction;
            }
        }
        if (cursor.use_native && tiers_owner_ && tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)) {
            // Reserve only the small reusable segment.  Do not preallocate the
            // largest transitive child frame: multiplying that requirement by
            // every retained job turns the activation pool into a process-sized
            // heap cache.  A direct call that needs more space is rejected by
            // can_push_without_growth() and takes the managed fallback.
            (void)storage_.prepare_nested_segment();
        }
        std::optional<ComponentCostProfile::Scope> frame_storage_scope;
        if (auto* profile = cost_profile_)
            frame_storage_scope.emplace(profile, ComponentCostProfile::Phase::FrameStorageExecution,cursor.function);
        std::optional<ComponentCostProfile::Scope> native_frame_scope;
        bool retry_optimized_after_trace_budget = false;
        std::optional<ComponentCostProfile::Scope> checked_loop_scope;
        // `valid(handle)` above authenticated owner, generation and deepest
        // frame before this synchronous borrow.  The admitted variant keeps
        // that proof as the boundary contract and avoids repeating the same
        // metadata lookup on every scheduler quantum; nested calls still
        // retain the borrow-depth and lifetime checks.
        try { handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*layout.storage().component_words);
            const auto& dimensions=layout.storage();
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            static const ComponentAdmittedExecutionKey admitted_key;
            const auto read=[&](std::uint32_t value,std::uint64_t& bits){return access.scalar(value,bits,error);};
            const auto write=[&](std::uint32_t value,std::uint64_t bits,bool reference_value=false){return reference_value?access.publish_reference(value,bits,error):access.publish_scalar(value,bits,error);};
            const auto append_transfer_context=[&](std::span<const ComponentTransfer> moves){
                error += " [phiBlock=" + std::to_string(cursor.block) +
                    ", predecessor=" + std::to_string(cursor.predecessor) + ", transfers=";
                for(std::size_t i=0;i<moves.size();++i){
                    if(i)error += ",";
                    error += std::to_string(moves[i].destination) + "<-" + std::to_string(moves[i].source);
                }
                error += "]";
            };
            const auto parallel=[&](std::span<const ComponentTransfer> moves){
                if(access.parallel(moves,error))return true;
                append_transfer_context(moves);
                return false;
            };
            const auto parallel_admitted=[&](std::span<const ComponentTransfer> moves){
                if(access.parallel_admitted(moves,admitted_key,error))return true;
                append_transfer_context(moves);
                return false;
            };
            const auto stop=[&](Action action,std::optional<std::uint32_t> result={},std::optional<ManagedCallRequest> managed_call={}){
                Boundary boundary{action,cursor.instruction,result,budget-quantum,cursor.function,std::move(managed_call)};
                if(action==Action::Await && cursor.block<function.block_indices.size()){
                    const auto block_index=function.block_indices[cursor.block];
                    boundary.external_completion_await=block_index<body.blocks.size() &&
                        body.blocks[block_index].terminator.second_block==1;
                }
                output=std::move(boundary);
                cursor.pending=output;
            };
            const auto fail=[&]{
                if (!error.empty()) {
                    error += " [function=" + std::to_string(cursor.function) +
                        ", instruction=" + std::to_string(cursor.instruction) +
                        ", bodyValues=" + std::to_string(body.descriptor.value_count) +
                        ", frameValues=" + std::to_string(layout.ranges().values.size()) + "]";
                    if (cursor.instruction < body.instructions.size()) {
                        const auto& failed = body.instructions[cursor.instruction];
                        error += " [opcode=" + std::to_string(failed.opcode) +
                            ", result=" + std::to_string(failed.result) +
                            ", left=" + std::to_string(failed.left) +
                            ", right=" + std::to_string(failed.right) + "]";
                    }
                }
                if(cursor.cleanup_cursor && cursor.cleanup_cursor->active){
                    std::string cleanup_error;
                    (void)cursor.cleanup.abort_remaining(cleanup_error);
                    cursor.cleanup_cursor.reset();
                }
                record.phase=Phase::Failed;
                output.reset();
            };
            const auto branch=[&](std::uint32_t block){
                // A native return is an untrusted cursor boundary until the
                // checked dispatcher validates it.  Never index the block
                // catalog before proving both cursor and target identities;
                // malformed/deoptimized state must fall back, not crash.
                if (cursor.block >= function.block_indices.size() ||
                    block >= function.block_indices.size()) {
                    error = "execution branch cursor is outside its admitted CFG";
                    return false;
                }
                // Backedge feedback is advisory only and never bypasses trace
                // proof or checked fallback.
                if (tiers_owner_) {
                    const auto current_index = function.block_indices[cursor.block];
                    const auto target_index = function.block_indices[block];
                    if (current_index >= function.blocks.size() || target_index >= function.blocks.size()) {
                        error = "execution branch index is outside its admitted CFG";
                        return false;
                    }
                    if (function.cfg_feedback.observes(body.blocks[current_index], current_index, block))
                        tiers_owner_->observe_backedge(cursor.function,
                            &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_);
                }
                cursor.predecessor=cursor.block;cursor.block=block;cursor.entered=false;
                return true;
            };
            auto native_span = [&] {
                const auto native_entry_instruction = cursor.instruction;
                const auto span_budget = quantum;
                if(!cursor.native_fallback.blocked() && cursor.use_native && tiers_owner_ && tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)){
                    native_frame_scope.emplace(cost_profile_,ComponentCostProfile::Phase::NativeFrameExecution,cursor.function);
                    const bool known_native_operation_handoff =
                        native_operation_handoff_sites_ && cursor.function < native_operation_handoff_sites_->sites.size() &&
                        native_entry_instruction < native_operation_handoff_sites_->sites.at(cursor.function).size() &&
                        native_operation_handoff_sites_->sites.at(cursor.function)[native_entry_instruction] != 0 &&
                        // A published trace owns the entry decision for this
                        // immutable function.  The old operation-handoff cache
                        // may describe a host-effect boundary at the first
                        // instruction, but consulting it here would prevent the
                        // trace version from being entered at all.  The trace
                        // emitter still stops at that boundary and returns the
                        // same checked cursor, so this does not bypass host,
                        // cancellation, roots, or deoptimization contracts.
                        !(tiers_owner_ && tiers_owner_->trace_for(cursor.function));
                    if (known_native_operation_handoff) {
                        // This exact site already returned Operation without
                        // native progress in an earlier activation.  Resume the
                        // checked cursor directly; the site cache is advisory and
                        // is never used to bypass checked execution.
                        cursor.native_fallback.handoff(cursor.native_position());
                    }
                }
                if(!cursor.native_fallback.blocked() && cursor.use_native && tiers_owner_ && tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)){
                    if(cost_profile_)cost_profile_->record_native_run(cursor.function);
                    ComponentNativeCursor native_cursor=cursor.native_position();
                    ComponentNativeControl control{quantum};
                    control.yield_requested=yield_requested;
                    control.count_native_opcode_attempts = cost_profile_ != nullptr;
                    std::optional<ComponentCostProfile::Scope> native_prepare_scope;
                    if(cost_profile_) native_prepare_scope.emplace(cost_profile_,ComponentCostProfile::Phase::NativePrepare,cursor.function);
                    struct NativeContext {
                        Record& record;ComponentNativeCursor& cursor;std::string& error;
                        ComponentValueAccess& access;ComponentJobOperations* operations;
                        ComponentModuleState* module;
                        ComponentCostProfile* profile;
                        ComponentJobFrames* owner;Handle caller;ComponentNativeControl& control;
                        decltype(write)& writer;decltype(parallel_admitted)& mover;std::exception_ptr exception;
                        std::uint32_t direct_instruction=UINT32_MAX, direct_target=UINT32_MAX;
                        static ComponentNativeHelperStatus reference(void* opaque,std::uint32_t value,std::uint64_t bits)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try{
                                if(context.writer(value,bits,true)) return ComponentNativeHelperStatus::Success;
                                context.error += " [rooted_reference=" + std::to_string(value) +
                                    ", instruction=" + std::to_string(context.cursor.instruction) + "]";
                                return ComponentNativeHelperStatus::Rejected;
                            }
                            catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                        }
                        static ComponentNativeHelperStatus parallel(void* opaque,const ComponentTransfer* moves,std::uint64_t count)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try{
                                const auto& execution=*context.record.execution;
                                if (!execution.plan) { context.error="native helper execution has no pinned function plan"; return ComponentNativeHelperStatus::Rejected; }
                                const auto& function=*execution.plan;
                                if(context.cursor.block>=function.block_indices.size()){context.error="native phi block differs from its catalog";return ComponentNativeHelperStatus::Rejected;}
                                const auto& incoming=function.blocks[function.block_indices[context.cursor.block]].incoming;
                                const auto found=incoming.find(context.cursor.predecessor);
                                if(found==incoming.end() || found->second.data()!=moves || found->second.size()!=count){context.error="native phi map differs from its admitted edge";return ComponentNativeHelperStatus::Rejected;}
                                return context.mover({moves,static_cast<std::size_t>(count)})?ComponentNativeHelperStatus::Success:ComponentNativeHelperStatus::Rejected;
                            }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                        }
                        static ComponentNativeHelperStatus synchronous(void* opaque,const ComponentOperationPlan* operation)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try{
                                const auto& execution=*context.record.execution;
                                if (!execution.plan) { context.error="native helper execution has no pinned function plan"; return ComponentNativeHelperStatus::Rejected; }
                                const auto& operations=execution.plan->operations;
                                // The native emitter passes an operation pointer
                                // from this authenticated function table. The
                                // public checked boundary has already validated
                                // function and instruction identity; repeating
                                // those pointer checks for every helper call made
                                // the internal ABI pay scheduler-level costs.
                                if(!operation || operation->instruction()>=operations.size()){context.error="native helper plan is absent or outside its admitted function";return ComponentNativeHelperStatus::Rejected;}
                                const auto report = [&](ComponentNativeHelperStatus status) {
                                    if (status == ComponentNativeHelperStatus::Rejected)
                                        context.error += " [rooted_operation=" + std::to_string(operation->instruction()) + "]";
                                    return status;
                                };
                                if (operation->kind() == ComponentOperationPlan::Kind::Boundary) {
                                    return report(transfer_native_local(*operation, *execution.plan,
                                        execution.body_owner.get(), context.cursor.instruction,
                                        context.access, context.error));
                                }
                                if(!context.operations)return ComponentNativeHelperStatus::Handoff;
                                if(operation->kind()==ComponentOperationPlan::Kind::String &&
                                   ComponentStringContract::baseline_safe(operation->string_identity())){
                                    // These string kernels have a bounded,
                                    // authenticated demand and a dedicated
                                    // checked publication path.  Keep the
                                    // native frame borrowed, but avoid routing
                                    // them through the generic allocation
                                    // owner; exhaustion still returns Handoff
                                    // before any publication.
                                    ComponentCostProfile::Scope allocation_scope(context.profile,
                                        ComponentJobFrames::allocation_phase(*operation),execution.function);
                                    ComponentCostProfile::Scope kernel_scope(context.profile,
                                        ComponentCostProfile::Phase::NativeKernel,execution.function);
                                    return report(context.operations->execute_baseline_safe(*operation,context.access,context.error,execution.plan));
                                }
                                if(operation->requires_allocation()){
                                    // No collection can run with native operand views
                                    // alive. Capacity decline leaves this instruction
                                    // uncommitted for the existing scheduler retry.
                                    ComponentCostProfile::Scope allocation_scope(context.profile,
                                        ComponentJobFrames::allocation_phase(*operation),execution.function);
                                    ComponentCostProfile::Scope kernel_scope(context.profile,
                                        ComponentCostProfile::Phase::NativeKernel,execution.function);
                                    return report(context.operations->execute_bounded_allocation(*operation,context.access,context.error,execution.plan));
                                }
                                if(operation->nonallocating()) {
                                    ComponentCostProfile::Scope kernel_scope(context.profile,
                                        ComponentCostProfile::Phase::NativeKernel,execution.function);
                                    return report(context.operations->execute(
                                        *operation, context.access, context.error, false, execution.plan)
                                        ? ComponentNativeHelperStatus::Success
                                        : ComponentNativeHelperStatus::Rejected);
                                }
                                // Boundary plans keep their ordinary host/effect
                                // protocol; they are not checked kernel operations.
                                return ComponentNativeHelperStatus::Handoff;
                            }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                        }
                        static ComponentNativeHelperStatus host(void* opaque,const ComponentOperationPlan* operation)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try{
                                const auto& execution=*context.record.execution;
                                if (!execution.plan) { context.error="native helper execution has no pinned function plan"; return ComponentNativeHelperStatus::Rejected; }
                                const auto& function=*execution.plan;
                                const auto body_owner=execution.body_owner;
                                if(!body_owner){context.error="native host operation has no executable body";return ComponentNativeHelperStatus::Rejected;}
                                const auto& body=*body_owner;
                                if(!operation || operation->instruction()>=function.operations.size() ||
                                    operation->instruction()>=body.instructions.size()){
                                    context.error="native host operation is absent or outside its admitted function";
                                    return ComponentNativeHelperStatus::Rejected;
                                }
                                if(context.profile)context.profile->record_native_host_call();
                                // Checked language-runtime and aggregate operations are already
                                // represented by an immutable operation plan. Execute them through
                                // the existing typed kernel while the native frame is borrowed;
                                // crossing the scheduler here only adds a continuation boundary.
                                if(context.operations && operation->kind()!=ComponentOperationPlan::Kind::Boundary){
                                    // This frame owns a durable cursor and checked
                                    // roots. Use the same publication contract as
                                    // rooted synchronous/batch operations, including
                                    // reference-bearing values and capacity-bounded
                                    // allocation. Borrowed callees retain their
                                    // separate leaf capability proof.
                                    const auto status=synchronous(opaque,operation);
                                    if(status==ComponentNativeHelperStatus::Success && context.profile)
                                        context.profile->record_native_host_completion();
                                    return status;
                                }
                                const auto status=context.owner->execute_native_inline_host(execution.function, function,
                                    body, context.cursor.instruction, *operation, context.access, context.error);
                                if(status==ComponentNativeHelperStatus::Rejected)
                                    context.error += " [rooted_host_instruction=" + std::to_string(operation->instruction()) + "]";
                                return status;
                            }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                        }
                        static ComponentNativeHelperStatus direct(void* opaque,std::uint32_t instruction,std::uint32_t target)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try {
                                if (context.profile) context.profile->record_native_direct_call();
                                ComponentCostProfile::Scope call_scope(context.profile,
                                    ComponentCostProfile::Phase::NativeCall,
                                    context.record.execution ? context.record.execution->function : UINT32_MAX);
                                context.direct_instruction=instruction;
                                const auto status=context.owner->run_native_direct_call(context.caller,instruction,target,
                                    context.control.remaining,context.access,context.error,context.direct_target);
                                if(status==ComponentNativeHelperStatus::Rejected)
                                    context.error += " [rooted_direct_instruction=" + std::to_string(instruction) +
                                        ", target=" + std::to_string(context.direct_target) + "]";
                                if (status==ComponentNativeHelperStatus::Success) {
                                    if (context.profile) context.profile->record_native_direct_completion(context.direct_target);
                                } else if(status==ComponentNativeHelperStatus::Activation){
                                    context.cursor.instruction=instruction+1;
                                    if(context.profile){
                                        context.profile->record_async_fused_entry();
                                        context.profile->record_async_fused_target(context.direct_target);
                                    }
                                } else if(status==ComponentNativeHelperStatus::CallActivation){
                                    if (context.profile) context.profile->record_native_managed_frame_activation(context.direct_target);
                                } else if(status==ComponentNativeHelperStatus::Handoff){
                                    if (context.profile) context.profile->record_native_direct_fallback();
                                }
                                return status;
                            } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                        }
                        static ComponentNativeHelperStatus indirect(void* opaque,std::uint32_t instruction)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try {
                                ComponentCostProfile::Scope call_scope(context.profile,
                                    ComponentCostProfile::Phase::NativeCall,
                                    context.record.execution ? context.record.execution->function : UINT32_MAX);
                                const auto status=context.owner->run_native_indirect_call(
                                    context.caller,instruction,context.access,context.error);
                                if(status==ComponentNativeHelperStatus::Rejected)
                                    context.error += " [rooted_indirect_instruction=" + std::to_string(instruction) + "]";
                                if(status==ComponentNativeHelperStatus::Activation)
                                    context.cursor.instruction=instruction+1;
                                if(context.profile){
                                    if(status==ComponentNativeHelperStatus::Activation)context.profile->record_native_indirect_activation();
                                    else if(status==ComponentNativeHelperStatus::CallActivation)context.profile->record_native_indirect_frame_activation();
                                    else if(status==ComponentNativeHelperStatus::Handoff){
                                        context.profile->record_native_indirect_fallback();
                                        context.profile->record_native_indirect_fallback_reason(7);
                                    }
                                }
                                return status;
                            } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                        }
                        static ComponentNativeHelperStatus closure(void* opaque,std::uint32_t instruction)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try {
                                if(context.cursor.instruction!=instruction){
                                    context.error="native closure differs from its current admitted instruction";
                                    return ComponentNativeHelperStatus::Rejected;
                                }
                                const auto status=context.owner->complete_native_closure_impl(
                                    context.caller,instruction,context.error);
                                if(status==ComponentNativeHelperStatus::Rejected)
                                    context.error += " [rooted_closure_instruction=" + std::to_string(instruction) + "]";
                                return status;
                            } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                        }
                        static ComponentNativeHelperStatus global(void* opaque,std::uint32_t instruction)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try {
                                if(!context.module)return ComponentNativeHelperStatus::Handoff;
                                const auto body_owner=context.record.execution->body_owner;
                                if(!body_owner){context.error="native global operation has no executable body";return ComponentNativeHelperStatus::Rejected;}
                                const auto& body=*body_owner;
                                if(instruction>=body.instructions.size()){
                                    context.error="native global operation is outside its admitted function";
                                    return ComponentNativeHelperStatus::Rejected;
                                }
                                if(context.module->execute_native_admitted(body.instructions[instruction],context.access,context.error))
                                    return ComponentNativeHelperStatus::Success;
                                context.error += " [rooted_global_instruction=" + std::to_string(instruction) + "]";
                                return ComponentNativeHelperStatus::Rejected;
                            } catch (...) { context.exception=std::current_exception(); return ComponentNativeHelperStatus::Exception; }
                        }
                        static ComponentNativeHelperStatus synchronous_batch(void* opaque,const ComponentOperationPlan* first,std::uint64_t count)noexcept{
                            auto& context=*static_cast<NativeContext*>(opaque);
                            try{
                                const auto& execution=*context.record.execution;
                                if (!execution.plan) { context.error="native helper execution has no pinned function plan"; return ComponentNativeHelperStatus::Rejected; }
                                const auto& operations=execution.plan->operations;
                                const auto begin=reinterpret_cast<std::uintptr_t>(operations.data());
                                const auto end=begin+operations.size()*sizeof(ComponentOperationPlan);
                                const auto at=reinterpret_cast<std::uintptr_t>(first);
                                if(!first || !count || at<begin || at>end || (at-begin)%sizeof(ComponentOperationPlan)!=0 ||
                                    count>operations.size()-(at-begin)/sizeof(ComponentOperationPlan)){
                                    context.error="native operation batch differs from its admitted function";return ComponentNativeHelperStatus::Rejected;
                                }
                                const auto offset=(at-begin)/sizeof(ComponentOperationPlan);
                                if(!context.operations)return ComponentNativeHelperStatus::Handoff;
                                for(std::uint64_t i=0;i<count;++i){
                                    const auto& operation=operations[offset+i];
                                    if(operation.function()!=execution.function || !operation.nonallocating()){
                                        context.error="native operation batch crosses its admitted execution boundary";return ComponentNativeHelperStatus::Rejected;
                                    }
                                    const bool ok=context.operations->execute_native_admitted(operation,context.access,context.error,execution.plan);
                                    if(!ok){
                                        context.error += " [rooted_batch_instruction=" + std::to_string(offset+i) + "]";
                                        return ComponentNativeHelperStatus::Rejected;
                                    }
                                }
                                return ComponentNativeHelperStatus::Success;
                            }catch(...){context.exception=std::current_exception();return ComponentNativeHelperStatus::Exception;}
                        }
                    } context{record,native_cursor,error,access,operations_owner_.get(),module_owner_.get(),cost_profile_,this,handle,control,write,parallel_admitted,{}};
                    ComponentNativeFrame frame{words.data(),flags,words.data()+layout.storage().component_words,flags+layout.storage().values,
                        layout.ranges().words,layout.storage().values,&context,NativeContext::reference,NativeContext::parallel,
                        NativeContext::synchronous,NativeContext::synchronous_batch,NativeContext::host,NativeContext::direct,
                        NativeContext::indirect,NativeContext::closure,NativeContext::global};
                    frame.borrowed_values = record.borrowed_values.empty()
                        ? nullptr : record.borrowed_values.data();
                    frame.observe_backedge=+[](void* raw,std::uint32_t source,std::uint32_t target) noexcept -> bool {
                        auto& context=*static_cast<NativeContext*>(raw);
                        if(!context.record.execution || !context.record.execution->plan ||
                           source>=context.record.execution->plan->block_indices.size() ||
                           target>=context.record.execution->plan->block_indices.size()) return false;
                        const auto source_index=context.record.execution->plan->block_indices[source];
                        const auto target_index=context.record.execution->plan->block_indices[target];
                        if(source_index>=context.record.execution->plan->blocks.size() ||
                           target_index>=context.record.execution->plan->blocks.size() || target_index>source_index) return false;
                        if(context.owner->tiers_owner_)
                            context.owner->tiers_owner_->observe_backedge(context.record.execution->function,
                                &ComponentCostProfile::record_tier_promotion_event_callback,context.owner->cost_profile_);
                        return context.control.should_yield_on_backedge();
                    };
                    if (cost_profile_) {
                        frame.trace_attempt=+[](void* raw) noexcept {
                            auto& context=*static_cast<NativeContext*>(raw);
                            context.profile->record_native_trace_attempt(context.record.execution->function);
                        };
                        frame.trace_exit=+[](void* raw,ComponentNativeExit exit) noexcept {
                            auto& context=*static_cast<NativeContext*>(raw);
                            context.profile->record_native_trace_exit(context.record.execution->function, exit);
                        };
                        frame.trace_completed=+[](void* raw,std::uint64_t count) noexcept {
                            auto& context=*static_cast<NativeContext*>(raw);
                            context.profile->record_native_trace_completion(count,context.record.execution->function);
                        };
                    }
                    const auto* native_code = cursor.use_optimized ? tiers_owner_->native_optimized_dispatch() :
                        (cursor.use_jit ? tiers_owner_->jit_dispatch(cursor.function) : tiers_owner_->native_baseline_dispatch());
                    bool native_entry_ready = false;
                    if (native_code) {
                        try {
                            native_entry_ready = native_code->ensure_compiled(cursor.function,error);
                        } catch (const std::bad_alloc&) {
                            // Candidate executable memory is optional. The
                            // checked cursor is still at the original
                            // instruction because native entry has not begun.
                        }
                    }
                    if (!native_code) {
                        // Retirement may win after the eligibility check. Nothing
                        // has executed: resume the same checked cursor and budget.
                        cursor.use_native = false;
                        cursor.use_jit = false;
                        cursor.use_optimized = false;
                        cursor.use_trace = false;
                    } else if (!native_entry_ready) {
                        if (cost_profile_) cost_profile_->record_deoptimization();
                        error.clear();
                        cursor.native_fallback.deoptimize();
                        cursor.use_native = false;
                        cursor.use_jit = false;
                        cursor.use_optimized = false;
                        cursor.use_trace = false;
                    } else {
                    const auto selected_tier=cursor.use_optimized ? ComponentCostProfile::RootedNativeTier::Optimized :
                            (cursor.use_jit ? ComponentCostProfile::RootedNativeTier::Jit :
                             ComponentCostProfile::RootedNativeTier::Baseline);
                        if (cost_profile_ && !cursor.use_trace)
                            cost_profile_->record_rooted_native_entry(selected_tier,cursor.function);
                        native_prepare_scope.reset();
                        bool accepted=false;
                        {
                            ComponentCostProfile::Scope native_scope(cost_profile_,ComponentCostProfile::Phase::Native,cursor.function);
                            if(cost_profile_ && cursor.use_trace && cursor.use_optimized)
                                cost_profile_->record_trace_over_optimized_dispatch_selection(cursor.function);
                            accepted=native_code->run(cursor.function,frame,native_cursor,control,error,
                                cursor.use_trace ? ComponentNativeEntryTier::Trace
                                    : ((cursor.use_optimized || cursor.use_jit) ? ComponentNativeEntryTier::Optimized
                                                                                 : ComponentNativeEntryTier::Baseline),*cursor.plan);
                        }
                        if(cost_profile_) {
                            cost_profile_->record_native_opcode_attempts(control.non_trace_opcode_attempt_count(),
                                cursor.function,selected_tier,false);
                            cost_profile_->record_native_opcode_attempts(control.trace_opcode_attempts,
                                cursor.function,selected_tier,true);
                            cost_profile_->record_native_opcode_completions(
                                control.non_trace_opcode_completion_count(),cursor.function,selected_tier,false,false);
                            cost_profile_->record_native_instructions(span_budget-control.remaining,cursor.function);
                        }
                        if(cost_profile_ && !cursor.use_trace)
                            cost_profile_->record_rooted_native_instructions(selected_tier,span_budget-control.remaining,cursor.function);
                        if(context.exception)std::rethrow_exception(context.exception);
                        cursor.block=native_cursor.block;
                        cursor.instruction=native_cursor.instruction;
                        cursor.predecessor=native_cursor.predecessor;
                        cursor.entered=native_cursor.entered!=0;
                        // The native activation exits past the call, but a direct
                        // result has yet to be delivered to the checked caller.
                        if (control.exit == ComponentNativeExit::Continue &&
                            record.phase == Phase::Calling && cursor.pending &&
                            frames_.back().incoming && frames_.back().incoming->direct_result)
                            cursor.instruction = cursor.pending->instruction;
                        quantum=control.remaining;
                        if(!accepted){fail();return;}
                        if(control.exit==ComponentNativeExit::Continue){
                            // A synchronous indirect call pushed a managed child
                            // frame into this job. Let the scheduler re-enter the
                            // deepest frame without publishing a ready boundary.
                            output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                            return;
                        }
                        if(control.exit==ComponentNativeExit::Yield){output=Boundary{Action::Yield,cursor.instruction,{},budget-quantum,cursor.function};return;}
                        if(control.exit==ComponentNativeExit::Return || control.exit==ComponentNativeExit::Await){
                            if(cursor.block>=function.block_indices.size()){
                                error="native terminal exit has no admitted block";fail();return;
                            }
                            const auto terminal_index = function.block_indices[cursor.block];
                            if (terminal_index >= body.blocks.size()) {
                                error="native terminal block identity is outside its admitted CFG";fail();return;
                            }
                            const auto& terminal=body.blocks[terminal_index].terminator;
                            if(control.exit==ComponentNativeExit::Return){
                                if(terminal.kind!=VJ_CPP_TERMINATOR_RETURN){
                                    // A native terminal is advisory until the
                                    // checked CFG confirms the same terminator.
                                    // Treat a mismatch as deoptimization and
                                    // resume the authenticated checked cursor;
                                    // never turn a recoverable tier boundary into
                                    // a product 500 response.
                                    if (cost_profile_) cost_profile_->record_deoptimization();
                                    cursor.native_fallback.deoptimize();
                                    cursor.use_native = false;
                                    cursor.use_jit = false;
                                    cursor.use_optimized = false;
                                    cursor.use_trace = false;
                                    control.exit = ComponentNativeExit::Handoff;
                                    control.reserved = static_cast<std::uint32_t>(ComponentNativeHandoffReason::Terminator);
                                } else {
                                    const auto result=terminal.result_type==VJ_CPP_SCALAR_VOID
                                        ? std::optional<std::uint32_t>{} : std::optional<std::uint32_t>(terminal.value);
                                    if(result && (*result>=layout.ranges().values.size() || !flags[*result])){
                                        error="native return exit has an uninitialized result";fail();return;
                                    }
                                    cursor.returned=true;
                                    if (cursor.cleanup_cursor && cursor.cleanup_cursor->active) {
                                        const auto identity=cursor.cleanup_cursor->site_identity;
                                        const auto registration=cursor.cleanup_cursor->registration;
                                        (void)complete_cleanup(handle,identity,registration,error);
                                        if(!error.empty()){fail();return;}
                                        output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                                        return;
                                    }
                                    stop(Action::Return,result);
                                    return;
                                }
                            }else{
                                if(terminal.kind!=VJ_CPP_TERMINATOR_SUSPEND){
                                    if (cost_profile_) cost_profile_->record_deoptimization();
                                    cursor.native_fallback.deoptimize();
                                    cursor.use_native = false;
                                    cursor.use_jit = false;
                                    cursor.use_optimized = false;
                                    cursor.use_trace = false;
                                    control.exit = ComponentNativeExit::Handoff;
                                    control.reserved = static_cast<std::uint32_t>(ComponentNativeHandoffReason::Terminator);
                                } else {
                                    stop(Action::Await);
                                    return;
                                }
                            }
                        }
                        if(control.exit==ComponentNativeExit::Handoff && cost_profile_){
                            cost_profile_->record_native_handoff();
                            cost_profile_->record_native_handoff_reason(control.reserved);
                            if (control.reserved == static_cast<std::uint32_t>(ComponentNativeHandoffReason::Operation))
                                if (native_operation_handoff_sites_ && cursor.function < native_operation_handoff_sites_->sites.size() &&
                                    cursor.instruction < native_operation_handoff_sites_->sites.at(cursor.function).size())
                                    native_operation_handoff_sites_->sites.at(cursor.function)[cursor.instruction] = 1;
                            if(cursor.instruction<body.instructions.size()){
                                cost_profile_->record_native_handoff_opcode(body.instructions[cursor.instruction].opcode);
                                if(body.instructions[cursor.instruction].opcode==VJ_CPP_OPCODE_CALL_DIRECT)
                                    cost_profile_->record_native_direct_handoff_target(
                                        context.direct_instruction==cursor.instruction?context.direct_target:UINT32_MAX);
                            }
                        }
                        if(control.exit==ComponentNativeExit::Uninitialized){
                            // An advisory native prefix can reach a checked value
                            // before its initialization proof is available on a
                            // platform-specific lowering path.  This is a
                            // deoptimization boundary, not a product error: the
                            // authenticated cursor is still authoritative and
                            // must resume through the checked loop at the same
                            // instruction.  Preserve the existing root, host
                            // effect, cancellation, and value validation rules.
                            if (cost_profile_) cost_profile_->record_deoptimization();
                            error.clear();
                            cursor.native_fallback.deoptimize();
                            cursor.use_native = false;
                            cursor.use_jit = false;
                            cursor.use_optimized = false;
                            cursor.use_trace = false;
                            control.exit = ComponentNativeExit::Handoff;
                            control.reserved = static_cast<std::uint32_t>(ComponentNativeHandoffReason::Terminator);
                        }
                        if(control.exit!=ComponentNativeExit::Handoff){
                            if(error.empty()) error="native cursor or helper rejected execution";
                            error += " [native_exit=" + std::to_string(static_cast<std::uint32_t>(control.exit)) +
                                ", reason=" + std::to_string(control.reserved) +
                                ", trace=" + std::to_string(cursor.use_trace) +
                                ", jit=" + std::to_string(cursor.use_jit) + "]";
                            fail();return;
                        }
                        if (cursor.use_trace && cursor.use_optimized && quantum &&
                            control.reserved == static_cast<std::uint32_t>(ComponentNativeHandoffReason::TraceBudget)) {
                            // The trace suffix has not started. Continue the same
                            // checked cursor and quantum in ordinary optimized code.
                            cursor.use_trace = false;
                            cursor.trace_promotion_checked = false;
                            retry_optimized_after_trace_budget = true;
                            return;
                        }
                        if(control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::PlanMismatch) ||
                           control.reserved==static_cast<std::uint32_t>(ComponentNativeHandoffReason::BaselineUnavailable)){
                            if(cost_profile_)cost_profile_->record_deoptimization();
                            cursor.native_fallback.deoptimize();
                            cursor.use_native=cursor.use_jit=cursor.use_optimized=cursor.use_trace=false;
                        }else cursor.native_fallback.handoff(cursor.native_position());
                        // Resume the one checked loop at the uncommitted instruction.
                        // It owns scalar fallback, lazy call-site admission and every
                        // Effect/Call/Await boundary, so native prefixes are not replayed.
                    }
                }
            };
            while(quantum){
                if (cursor.native_fallback.awaiting_checked_progress())
                    (void)cursor.native_fallback.resume_after_checked_progress(cursor.native_position());
                if (!cursor.native_fallback.blocked() && cursor.use_native && tiers_owner_ &&
                    tiers_owner_->has(ComponentExecutionTiers::Kind::NativeBaseline)) {
                    checked_loop_scope.reset();
                    native_span();
                    native_frame_scope.reset();
                    if (output || record.phase==Phase::Failed) return;
                    if (!quantum) break;
                    if (retry_optimized_after_trace_budget) {
                        retry_optimized_after_trace_budget = false;
                        continue;
                    }
                }
                if (!checked_loop_scope)
                    checked_loop_scope.emplace(cost_profile_,ComponentCostProfile::Phase::CheckedLoopExecution,cursor.function);
                --quantum;
                if(cost_profile_)cost_profile_->record_checked_loop_step(cursor.function);
                if (cursor.block >= function.block_indices.size()) {
                    error = "execution cursor block is outside its admitted CFG";
                    fail();
                    return;
                }
                const auto index = function.block_indices[cursor.block];
                if (index >= body.blocks.size() || index >= function.blocks.size()) {
                    error = "execution cursor block index is outside its admitted CFG";
                    fail();
                    return;
                }
                const auto& block=body.blocks[index];
                if(!cursor.entered){const auto& plan=function.blocks[index];if(!plan.incoming.empty()){
                    const auto found=plan.incoming.find(cursor.predecessor);if(found==plan.incoming.end()){error="cursor phi predecessor is absent";fail();return;}
                    if(!parallel_admitted(found->second)){fail();return;}}
                    cursor.instruction=plan.first_non_phi;cursor.entered=true;
                }
                if(cursor.instruction==block.first_instruction+block.instruction_count){const auto& term=block.terminator;
                    if(term.kind==VJ_CPP_TERMINATOR_BRANCH || term.kind==VJ_CPP_TERMINATOR_TRY){
                        if(!branch(term.first_block)){fail();return;}
                        continue;
                    }
                    if(term.kind==VJ_CPP_TERMINATOR_CONDITIONAL_BRANCH){
                        std::uint64_t condition;
                        if(!read(term.value,condition)){fail();return;}
                        if(!branch(condition?term.first_block:term.second_block)){fail();return;}
                        continue;
                    }
                    if(term.kind==VJ_CPP_TERMINATOR_SUSPEND){stop(Action::Await);return;}
                    if(term.kind==VJ_CPP_TERMINATOR_FAILURE){
                        if (!capture_failure(cursor, access, term.value, error)) { fail(); return; }
                        stop(Action::Raise);
                        return;
                    }
                    if (term.kind == VJ_CPP_TERMINATOR_CATCH_MATCH) {
                        if (!cursor.failure) { error = "catch dispatch has no admitted failure"; fail(); return; }
                        if (!branch(matches_failure(*cursor.failure, term) ? term.first_block : term.second_block)) {
                            fail(); return;
                        }
                        continue;
                    }
                    if (term.kind == VJ_CPP_TERMINATOR_RETHROW) {
                        if (!cursor.failure) { error = "rethrow has no admitted failure"; fail(); return; }
                        stop(Action::Raise); return;
                    }
                    auto returned=term.result_type==VJ_CPP_SCALAR_VOID?std::optional<std::uint32_t>{}:std::optional(term.value);
                    if(returned && !flags[*returned]){error="cursor Return input is uninitialized";fail();return;}
                    cursor.returned=true;
                    if (cursor.cleanup_cursor && cursor.cleanup_cursor->active &&
                        term.kind != VJ_CPP_TERMINATOR_RETURN_FROM_CLEANUP) {
                        const auto identity=cursor.cleanup_cursor->site_identity;
                        const auto registration=cursor.cleanup_cursor->registration;
                        (void)complete_cleanup(handle,identity,registration,error);
                        if(!error.empty()){fail();return;}
                        output=Boundary{Action::Continue,cursor.instruction,{},budget-quantum,cursor.function};
                        return;
                    }
                    stop(Action::Return,returned);return;
                }
                if (cursor.instruction >= body.instructions.size() ||
                    cursor.instruction >= function.operations.size()) {
                    error = "execution cursor instruction is outside its admitted function";
                    fail();
                    return;
                }
                const auto& op=body.instructions[cursor.instruction];
                const auto& operation=function.operations[cursor.instruction];
                if(operations_owner_ && (operation.function()!=cursor.function ||
                    operation.instruction()!=cursor.instruction)){
                    error="execution has no canonical operation owner";
                    fail();return;
                }
                if(cost_profile_) {
                    if (!checked_attempt_recorded) {
                        cost_profile_->record_checked_attempt(cursor.function);
                        checked_attempt_recorded=true;
                    }
                    cost_profile_->record_checked_dispatch_step(cursor.function);
                    cost_profile_->record_checked_dispatch_opcode(cursor.function,op.opcode);
                    if(op.opcode==VJ_CPP_OPCODE_CALL_HOST)
                        cost_profile_->record_checked_host(op.host_module_index,op.host_function_ordinal);
                }
                if(op.opcode==VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK ||
                   op.opcode==VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT ||
                   op.opcode==VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK){
                    const bool await_callback=op.opcode==VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT;
                    const bool external_callback=op.opcode==VJ_CPP_OPCODE_EVENT_LOOP_EXTERNAL_CALLBACK;
                    const auto* callback_range=access.range(op.left,error);
                    std::uint64_t callback_payload=0;
                    if(op.result==UINT32_MAX ||
                       op.result_type!=(await_callback?VJ_CPP_SCALAR_TASK:VJ_CPP_SCALAR_BOOL) || op.right ||
                       op.immediate ||
                       op.call_argument_count || op.first_call_argument || !callback_range ||
                       callback_range->shape>=function.frame->owner()->graph().nodes().size() ||
                       function.frame->owner()->graph().nodes()[callback_range->shape].kind!=IR_TYPE_FUNCTION ||
                       function.frame->owner()->layouts()[callback_range->shape].words!=1 ||
                       !read(op.left,callback_payload)){
                        if(error.empty())error="event-loop callback enqueue has an invalid checked callback instruction";
                        fail();return;
                    }
                    const auto signature=function.frame->owner()->graph().identity(callback_range->shape);
                    if(!signature){error="event-loop callback has no canonical checked signature";fail();return;}
                    if(!await_callback){
                        const std::uint64_t enqueued=1;
                        if(!access.publish(op.result,std::span<const std::uint64_t>(&enqueued,1),error)){
                            fail();return;
                        }
                    }
                    const auto instruction=cursor.instruction;
                    Boundary boundary{external_callback?Action::ExternalCallback:Action::NextTick,
                        instruction,op.result,budget-quantum,cursor.function};
                    boundary.next_tick_callback=access.reference(IR_TYPE_FUNCTION,callback_payload);
                    boundary.next_tick_signature=*signature;
                    boundary.next_tick_wait=await_callback;
                    if(await_callback)cursor.pending=boundary;
                    else ++cursor.instruction;
                    output=std::move(boundary);
                    return;
                }
                if(operations_owner_ && operation.nonallocating()){
                    if(!operations_owner_->execute_admitted(operation,access,error,cursor.plan)){fail();return;}
                    ++cursor.instruction;continue;
                }
                if (registers_checked_cleanup(op.opcode)) {
                    if (op.immediate < 0 || static_cast<std::uint64_t>(op.immediate) > UINT32_MAX ||
                        op.reserved2 == UINT32_MAX) {
                        error = "checked cleanup registration has invalid admitted block identity";
                        fail(); return;
                    }
                    const auto body_block = static_cast<std::uint32_t>(op.immediate);
                    const auto body_found = std::find_if(body.blocks.begin(), body.blocks.end(),
                        [&](const auto& candidate) { return candidate.id == body_block; });
                    const auto parent_found = std::find_if(body.blocks.begin(), body.blocks.end(),
                        [&](const auto& candidate) { return candidate.id == op.reserved2; });
                    if (body_found == body.blocks.end() || parent_found == body.blocks.end()) {
                        error = "checked cleanup registration refers to an unadmitted block";
                        fail(); return;
                    }
                    const auto scoped = op.opcode == VJ_CPP_OPCODE_REGISTER_SCOPE_CLEANUP;
                    if (!register_cleanup_in_turn(handle, ComponentCleanupStack::Region{
                            op.reserved, cursor.function, body_block, op.reserved2, false, UINT64_MAX, scoped, op.right}, error)) {
                        fail(); return;
                    }
                    if(vj::runtime::startup_trace_process_enabled())
                        vj::runtime::startup_trace_process_metric("cpp.cleanup.register", op.reserved);
                    ++cursor.instruction;
                    continue;
                }
                if (op.opcode == VJ_CPP_OPCODE_CATCH_VALUE) {
                    if (!publish_catch(cursor, access, op, error)) { fail(); return; }
                    ++cursor.instruction;
                    continue;
                }
                if (op.opcode == VJ_CPP_OPCODE_RUN_CLEANUP) {
                    stop(Action::RunCleanup);
                    return;
                }
                // Inline host implementations own host-call boundaries, not
                // arbitrary checked operations. Direct calls have an
                // authenticated identity and can skip a permanent capability
                // miss; indirect calls still require a dynamic probe because
                // their effective host identity is resolved at runtime.
                const bool inline_host_candidate = inline_host_ &&
                    (op.opcode == VJ_CPP_OPCODE_CALL_INDIRECT ||
                     (op.opcode == VJ_CPP_OPCODE_CALL_HOST &&
                      component_inline_host_operation_supported(
                          op.host_module_index, op.host_function_ordinal, op.opcode)));
                if (inline_host_candidate) {
                    ComponentCostProfile::InlineHostEffect inline_effect(cost_profile_,
                        inline_host_phase(op.host_module_index,op.host_function_ordinal),
                        op.opcode==VJ_CPP_OPCODE_CALL_HOST ? op.host_function_ordinal : UINT32_MAX);
                    const auto inline_result=inline_host_->try_execute_inline(
                        cursor.function,op,body,operation,*cursor.plan,access,error);
                    if (inline_result==ComponentInlineHostResult::Raised){
                        auto diagnostic = std::move(error);
                        error.clear();
                        raise_failure(cursor, {ComponentTaskStore::FailureKind::Execution, std::move(diagnostic), {}});
                        stop(Action::Raise);return;
                    }
                    if (inline_result==ComponentInlineHostResult::Failed){
                        fail();return;
                    }
                    if (inline_result==ComponentInlineHostResult::Completed){
                        inline_effect.commit();
                        if(cost_profile_ && op.opcode==VJ_CPP_OPCODE_CALL_HOST)
                            cost_profile_->record_host(op.host_function_ordinal);
                        ++cursor.instruction;continue;
                    }
                }
                std::uint64_t left=0,right=0,value=0;bool reference_value=false;
                switch(op.opcode){
                case VJ_CPP_OPCODE_BOOL_CONSTANT:case VJ_CPP_OPCODE_INT_CONSTANT:case VJ_CPP_OPCODE_FLOAT_CONSTANT:
                case VJ_CPP_OPCODE_FUNCTION_ID:
                    value=std::bit_cast<std::uint64_t>(op.immediate);reference_value=op.opcode==VJ_CPP_OPCODE_FUNCTION_ID;break;
                case VJ_CPP_OPCODE_LOAD_LOCAL:case VJ_CPP_OPCODE_STORE_LOCAL:{
                    if(op.local_slot>=function.shared_locals.size()){
                        error="checked local slot is outside its shared-local table (function="+
                            std::to_string(cursor.function)+", instruction="+std::to_string(cursor.instruction)+
                            ", local="+std::to_string(op.local_slot)+", shared="+
                            std::to_string(function.shared_locals.size())+")";fail();return;
                    }
                    if(function.shared_locals[op.local_slot]){stop(Action::Effect,op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?std::optional(op.result):std::nullopt);return;}
                    const ComponentTransfer move{op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?op.result:function.local_base+op.local_slot,op.opcode==VJ_CPP_OPCODE_LOAD_LOCAL?function.local_base+op.local_slot:op.left};
                    const bool local_transfer_admitted = cursor.instruction < function.local_transfer_admitted.size() &&
                        function.local_transfer_admitted[cursor.instruction];
                    if (local_transfer_admitted) {
                        const auto& ranges = layout.ranges().values;
                        if (move.destination >= ranges.size() || move.source >= ranges.size()) {
                            error = "admitted local transfer is outside its checked frame";
                            fail();return;
                        }
                        const auto& destination_range = ranges[move.destination];
                        const auto& source_range = ranges[move.source];
                        const auto words = layout.owner()->layouts()[source_range.shape].words;
                        if (!access.transfer_local_admitted(move.destination, destination_range,
                            move.source, source_range, words, error)) { fail(); return; }
                    } else if (!parallel({&move,1})) { fail(); return; }
                    ++cursor.instruction;continue;}
                case VJ_CPP_OPCODE_ADD_INT:case VJ_CPP_OPCODE_SUBTRACT_INT:case VJ_CPP_OPCODE_MULTIPLY_INT:case VJ_CPP_OPCODE_LESS_THAN_INT:case VJ_CPP_OPCODE_EQUAL_INT:case VJ_CPP_OPCODE_EQUAL_BOOL:
                    if(!read(op.left,left)||!read(op.right,right)){fail();return;}
                    if(op.opcode==VJ_CPP_OPCODE_ADD_INT)value=left+right;else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_INT)value=left-right;else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_INT)value=left*right;
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_INT)value=std::bit_cast<std::int64_t>(left)<std::bit_cast<std::int64_t>(right);else value=left==right;break;
                case VJ_CPP_OPCODE_ADD_FLOAT:case VJ_CPP_OPCODE_SUBTRACT_FLOAT:case VJ_CPP_OPCODE_MULTIPLY_FLOAT:
                case VJ_CPP_OPCODE_DIVIDE_FLOAT:case VJ_CPP_OPCODE_LESS_THAN_FLOAT:case VJ_CPP_OPCODE_EQUAL_FLOAT:
                    if(!read(op.left,left)||!read(op.right,right)){fail();return;}
                    if(op.opcode==VJ_CPP_OPCODE_ADD_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)+std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_SUBTRACT_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)-std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_MULTIPLY_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)*std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_DIVIDE_FLOAT)value=std::bit_cast<std::uint64_t>(std::bit_cast<double>(left)/std::bit_cast<double>(right));
                    else if(op.opcode==VJ_CPP_OPCODE_LESS_THAN_FLOAT)value=std::bit_cast<double>(left)<std::bit_cast<double>(right);
                    else value=std::bit_cast<double>(left)==std::bit_cast<double>(right);break;
                case VJ_CPP_OPCODE_NEGATE_INT:case VJ_CPP_OPCODE_NOT_BOOL:
                    if(!read(op.left,left)){fail();return;}value=op.opcode==VJ_CPP_OPCODE_NEGATE_INT?std::uint64_t{0}-left:left==0;break;
                case VJ_CPP_OPCODE_TASK_CLOSE: {
                    if (!task_owner_) { error="Task close requires its bound Task owner"; fail(); return; }
                    if (!read(op.left,left)) { fail(); return; }
                    const auto closed=task_owner_->close({VJ_VALUE_TASK_HANDLE,task_owner_->arena_id(),left},error);
                    if (!closed) { fail(); return; }
                    value=*closed; break;
                }
                case VJ_CPP_OPCODE_TASK_IS_READY: {
                    if (!task_owner_) { error="Task readiness requires its bound Task owner"; fail(); return; }
                    if (!read(op.left,left)) { fail(); return; }
                    const auto ready=task_owner_->is_ready({VJ_VALUE_TASK_HANDLE,task_owner_->arena_id(),left},error);
                    if (!ready) { fail(); return; }
                    value=*ready; break;
                }
                case VJ_CPP_OPCODE_NEGATE_FLOAT:
                    if(!read(op.left,left)){fail();return;}value=std::bit_cast<std::uint64_t>(-std::bit_cast<double>(left));break;
                case VJ_CPP_OPCODE_INT_TO_FLOAT:
                    if(!read(op.left,left)){fail();return;}
                    value=std::bit_cast<std::uint64_t>(static_cast<double>(std::bit_cast<std::int64_t>(left)));
                    break;
                case VJ_CPP_OPCODE_CALL_DIRECT:{
                    // The frozen direct-site table is already authenticated at
                    // package publication. CALL_DIRECT must not re-enter the
                    // lazy call-site builder on every invocation.
                    if(cursor.instruction>=function.site_indices.size()){error="cursor direct-call site is outside its admitted index";fail();return;}
                    const auto site_index=function.site_indices[cursor.instruction];
                    if(site_index==UINT32_MAX || site_index>=cursor.program->direct_sites().size()){
                        error="cursor direct-call site has no frozen target";fail();return;
                    }
                    const auto site=static_cast<std::uint32_t>(site_index);
                    if(cursor.program->direct_sites()[site].resolved_target==UINT32_MAX &&
                        !cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){
                        fail();return;
                    }
                    const auto resolved_target = cursor.program->direct_sites()[site].resolved_target;
                    if (resolved_target == UINT32_MAX) {
                        error="cursor direct-call site has no resolved target";fail();return;
                    }
                    const auto& published_site=cursor.program->direct_sites()[site];
                    bool checked_native_call_attempted = false;
                    std::uint8_t checked_native_eligibility = 0;
                    // Source-lazy targets intentionally publish an unbound
                    // call site until invocation. Dispatch class is the
                    // authenticated async fact; dereferencing the optional
                    // target object would turn a valid deferred call into a
                    // null-pointer failure.
                    if (published_site.dispatch_class == CheckedComponentProgram::DirectDispatchClass::Synchronous &&
                        tiers_owner_ && tiers_owner_->native_for_progress(resolved_target,true) &&
                        native_direct_eligibility_cache_ && resolved_target < native_direct_eligibility_cache_->size()) {
                        checked_native_call_attempted = true;
                        // A checked async entry can reach a synchronous callee
                        // before a native caller has populated its admission
                        // cache. Prove the callee here with the same complete
                        // program/runtime owners; rejection preserves the
                        // ordinary managed-call fallback.
                        checked_native_eligibility = admit_native_direct_call(resolved_target);
                        if (checked_native_eligibility == 1) {
                            const auto target_body = cursor.program->executable_body(resolved_target);
                            // A checked caller may borrow the machine callee
                            // only when this quantum can finish that bounded
                            // body. Otherwise the native entry would create
                            // a child that immediately yields, adding a
                            // managed activation without removing checked
                            // work; the original managed boundary is cheaper
                            // and preserves the established continuation path.
                    if (!target_body) {
                        if (checked_native_call_attempted && cost_profile_)
                            cost_profile_->record_checked_native_call_fallback(
                                CheckedNativeCallFallbackReason::TargetUnavailable,cursor.function);
                    } else if (target_body->instructions.size() > quantum) {
                        if (checked_native_call_attempted && cost_profile_)
                            cost_profile_->record_checked_native_call_fallback(
                                CheckedNativeCallFallbackReason::QuantumTooSmall,cursor.function);
                                // Budget is a transient scheduler condition,
                                // not an eligibility proof. Leave the cache
                                // unchanged so a later native caller can
                                // retry with a larger quantum.
                            } else {
                                const auto caller_function = cursor.function;
                                const auto call_instruction = cursor.instruction;
                                const auto native_call = run_native_machine_call(
                                    handle, call_instruction, resolved_target, quantum, error,
                                    NativeBudgetOwnership::Independent);
                                if (native_call) {
                                    if (*native_call == ComponentNativeHelperStatus::Success) {
                                    // finish_call committed the result and
                                    // advanced the parent cursor. Resume the
                                    // same checked activation without replaying
                                    // the direct call.
                                        output = Boundary{Action::Continue, call_instruction,
                                            {}, budget - quantum, caller_function};
                                        return;
                                    }
                                    if (*native_call == ComponentNativeHelperStatus::CallActivation) {
                                    // The child retained the authenticated
                                    // incoming edge but yielded before its
                                    // return. Let the scheduler resume that
                                    // deepest frame without replaying CALL_DIRECT.
                                        output = Boundary{Action::Continue, call_instruction,
                                            {}, budget - quantum, caller_function};
                                        return;
                                    }
                                    fail();
                                    return;
                                }
                                error.clear();
                                if (checked_native_call_attempted && cost_profile_)
                                    cost_profile_->record_checked_native_call_fallback(
                                        CheckedNativeCallFallbackReason::NativeMachineUnavailable,cursor.function);
                            }
                        }
                    }
                    if (checked_native_call_attempted && cost_profile_ &&
                        checked_native_eligibility != 1) {
                        const auto reason = checked_native_eligibility == 3
                            ? CheckedNativeCallFallbackReason::ContextUnavailable
                            : (checked_native_eligibility == 4
                                ? CheckedNativeCallFallbackReason::AdmissionResourceFailure
                                : CheckedNativeCallFallbackReason::EligibilityRejected);
                        cost_profile_->record_checked_native_call_fallback(reason,cursor.function);
                    }
                    stop(published_site.dispatch_class==CheckedComponentProgram::DirectDispatchClass::Asynchronous
                        ? Action::Effect : Action::ManagedCall,
                        op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result),
                        ManagedCallRequest{site,resolved_target,published_site.target_identity});return;}
                case VJ_CPP_OPCODE_RECORD_PRIMITIVE:case VJ_CPP_OPCODE_ARRAY_PRIMITIVE:
                    if(op.immediate==4){
                        if(operation.operands().size()!=1 ||
                            !access.copy(op.result,operation.operands().front().value,error)){
                            fail();return;
                        }
                        ++cursor.instruction;continue;
                    }
                    stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                case VJ_CPP_OPCODE_CALL_INDIRECT:
                    if (!cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){fail();return;}
                    stop(Action::IndirectCall,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                case VJ_CPP_OPCODE_MAKE_CLOSURE:
                    if (!cursor.program->ensure_call_site(cursor.function,cursor.instruction,error)){fail();return;}
                    stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID?std::nullopt:std::optional(op.result));return;
                default:stop(Action::Effect,op.result_type==VJ_CPP_SCALAR_VOID || op.result==UINT32_MAX?std::nullopt:std::optional(op.result));return;
                }
                if(!write(op.result,value,reference_value)){fail();return;}++cursor.instruction;
            }
            checked_loop_scope.reset();
            output=Boundary{Action::Yield,cursor.instruction,{},budget,cursor.function};
        }); }catch(...){record.phase=Phase::Failed;throw;}
        if(output && tiers_owner_)tiers_owner_->observe_execution(output->function,output->steps,entry_feedback_sampled,
            &ComponentCostProfile::record_tier_promotion_event_callback,cost_profile_);
        return output;
    }

    // Complete one admitted Effect without manufacturing a legacy activation.
    // The callback receives the exact source instruction, its immutable body
    // table and one lexical value borrow. It cannot re-enter this job, retain
    // the borrow, collect, schedule, or invoke source code. Cursor advancement
    // is committed only after the callback reports success.
    // Native managed calls need a non-destructive probe for effects:
    // Unsupported means "return to the normal scheduler boundary", while a
    // failed effect must poison the child. Reusing complete_effect would turn
    // a capability miss into a permanent frame failure.
    template<class Complete>
    std::optional<bool> try_complete_inline_effect(const Handle& handle,Complete&& complete,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="inline effect completion requires its exact deepest boundary";return false;
        }
        auto& cursor=*record.execution;
        if(!cursor.plan){error="inline effect has no pinned function plan";record.phase=Phase::Failed;return false;}
        const auto& function=*cursor.plan;
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="inline effect has no executable body";record.phase=Phase::Failed;return false;}
        const auto& body=*body_owner;
        if(cursor.instruction>=body.instructions.size() || cursor.instruction>=function.operations.size()){
            error="inline effect cursor is outside its admitted tables";record.phase=Phase::Failed;return false;
        }
        ComponentInlineHostResult result=ComponentInlineHostResult::Unsupported;
        try{handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
            const auto& dimensions=function.frame->storage();
            auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
            ComponentValueAccess access(function.frame,references_,words.first(dimensions.component_words),
                words.subspan(dimensions.component_words,dimensions.component_words),
                {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                words.subspan(2*dimensions.component_words+dimensions.flag_words,dimensions.traversal_words),{},
                words.subspan(dimensions.binding_offset,dimensions.binding_words));
            access.borrowed_values_ = record.borrowed_values;
            result=std::forward<Complete>(complete)(cursor.function,body.instructions[cursor.instruction],body,access,error);
        });}catch(...){record.phase=Phase::Failed;throw;}
        if(result==ComponentInlineHostResult::Unsupported || result==ComponentInlineHostResult::Raised){error.clear();return std::nullopt;}
        if(result==ComponentInlineHostResult::Failed){record.phase=Phase::Failed;return false;}
        ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;return true;
    }

    template<class Inspect>
    bool inspect_effect(const Handle& handle,Inspect&& inspect,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="effect inspection requires its exact deepest pending job boundary";return false;
        }
        auto& cursor=*record.execution;
        if(!cursor.plan){error="effect inspection has no pinned function plan";return false;}
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="effect inspection has no executable body";return false;}
        const auto& body=*body_owner;
        if(cursor.instruction>=body.instructions.size() || cursor.instruction>=cursor.plan->operations.size()){
            error="effect inspection cursor is outside its admitted instruction tables";return false;
        }
        try{
            bool inspected=false;
            handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
                const auto& dimensions=cursor.plan->frame->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(cursor.plan->frame,references_,
                    words.first(dimensions.component_words),
                    words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                    words.subspan(2*dimensions.component_words+dimensions.flag_words,
                        dimensions.traversal_words),{},
                    words.subspan(dimensions.binding_offset,dimensions.binding_words));
                access.borrowed_values_=record.borrowed_values;
                inspected=std::forward<Inspect>(inspect)(body.instructions[cursor.instruction],
                    body,access,error);
            });
            if(!inspected){
                record.phase=Phase::Failed;
                if(error.empty())error="external effect inspection was rejected";
            }
            return inspected;
        }catch(...){record.phase=Phase::Failed;throw;}
    }

    template<class Complete>
    bool complete_effect(const Handle& handle,Complete&& complete,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="effect completion requires its exact deepest pending job boundary";return false;
        }
        auto& cursor=*record.execution;
        if(!cursor.plan){error="effect completion has no pinned function plan";record.phase=Phase::Failed;return false;}
        const auto& function=*cursor.plan;
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner){error="effect completion has no executable body";record.phase=Phase::Failed;return false;}
        const auto& body=*body_owner;
        if(cursor.instruction>=body.instructions.size() || cursor.instruction>=function.operations.size()){
            error="effect completion cursor is outside its admitted instruction tables";record.phase=Phase::Failed;return false;
        }
        bool completed=false;
        try{
            handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
                const auto& dimensions=function.frame->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(function.frame,references_,
                    words.first(dimensions.component_words),
                    words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},
                    {flags+dimensions.values,dimensions.values},
                    words.subspan(2*dimensions.component_words+dimensions.flag_words,
                        dimensions.traversal_words),{},
                    words.subspan(dimensions.binding_offset,dimensions.binding_words));
                access.borrowed_values_ = record.borrowed_values;
                completed=std::forward<Complete>(complete)(body.instructions[cursor.instruction],body,access,error);
            });
        }catch(...){record.phase=Phase::Failed;throw;}
        if(!completed){record.phase=Phase::Failed;return false;}
        ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;return true;
    }
    bool complete_effect_with_failure(const Handle& handle,ComponentTaskStore::Failure failure,
        std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::Effect ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="effect failure requires its exact deepest pending job boundary";return false;
        }
        if(!failure.value || !failure.value->belongs_to(*shapes_,*references_,failure.value->type_word())){
            error="effect failure value has a foreign owner or checked shape";record.phase=Phase::Failed;return false;
        }
        raise_failure(*record.execution,std::move(failure));
        return true;
    }
    bool complete_next_tick(const Handle& handle,VjValue callback_task,std::string& error){
        error.clear();if(!enter(error)||!valid(handle,error))return false;Busy guard(busy_);
        auto& record=frames_[handle.slot_];
        if(handle.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution ||
            record.execution->returned || !record.execution->pending ||
            record.execution->pending->action!=Action::NextTick ||
            !record.execution->pending->next_tick_wait ||
            record.execution->pending->instruction!=record.execution->instruction){
            error="nextTick Task completion requires its exact deepest pending boundary";return false;
        }
        auto& cursor=*record.execution;
        if(!cursor.plan || !task_owner_){error="nextTick Task completion has no pinned plan or Task owner";record.phase=Phase::Failed;return false;}
        const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
        if(!body_owner || cursor.instruction>=body_owner->instructions.size() ||
            cursor.instruction>=cursor.plan->operations.size()){
            error="nextTick Task completion has no exact checked instruction";record.phase=Phase::Failed;return false;
        }
        const auto& op=body_owner->instructions[cursor.instruction];
        if(op.opcode!=VJ_CPP_OPCODE_EVENT_LOOP_NEXT_TICK_AWAIT || op.result==UINT32_MAX ||
            op.result_type!=VJ_CPP_SCALAR_TASK || !cursor.pending->result ||
            *cursor.pending->result!=op.result){
            error="nextTick Task completion differs from its checked result register";record.phase=Phase::Failed;return false;
        }
        bool completed=false;
        try{
            handle.storage_->with_words_admitted(handle.memory_,[&](auto words){
                const auto& dimensions=cursor.plan->frame->storage();
                auto* flags=reinterpret_cast<unsigned char*>(words.data()+2*dimensions.component_words);
                ComponentValueAccess access(cursor.plan->frame,references_,
                    words.first(dimensions.component_words),
                    words.subspan(dimensions.component_words,dimensions.component_words),
                    {flags,dimensions.values},{flags+dimensions.values,dimensions.values},
                    words.subspan(2*dimensions.component_words+dimensions.flag_words,
                        dimensions.traversal_words),{},
                    words.subspan(dimensions.binding_offset,dimensions.binding_words));
                access.borrowed_values_=record.borrowed_values;
                const auto* destination=access.range(op.result,error);
                if(!destination || destination->shape>=shapes_->graph().nodes().size() ||
                    shapes_->graph().nodes()[destination->shape].kind!=IR_TYPE_TASK ||
                    !task_owner_->validate(destination->shape,callback_task,error)){
                    if(error.empty())error="nextTick callback Task differs from Task<void> result";
                    return;
                }
                if(!access.publish(op.result,std::span<const std::uint64_t>(&callback_task.payload,1),error))return;
                completed=true;
            });
        }catch(...){record.phase=Phase::Failed;throw;}
        if(!completed){record.phase=Phase::Failed;return false;}
        ++cursor.instruction;cursor.pending.reset();cursor.allocation_retry=false;return true;
    }
    RootSource root_source(const RootSource* parent=nullptr)noexcept{return {parent,this,enumerate};}
    static bool enumerate(const void* context,RootSink sink,void* sink_context,std::string& error){
        error.clear();
        if(!context||!sink){error="typed job roots require an owner and sink";return false;}
        auto& job=*static_cast<ComponentJobFrames*>(const_cast<void*>(context));if(job.thread_!=current_thread_id() || job.busy_ || job.enumerating_){error="typed job root enumeration requires its permitted owner scope";return false;}Busy guard(job.enumerating_);
        for (const auto& frame : job.frames_)
            if(frame.producer && !sink(sink_context,std::span(&frame.producer->task,1),error))return false;
        for(const auto& frame : job.frames_){
            if(!frame.storage){error="job root frame has no storage owner";return false;}
            if (frame.execution) {
                const auto visit_failure = [&](const std::optional<ComponentTaskStore::Failure>& failure) {
                    return !failure || !failure->value ||
                        ComponentOwnedValue::enumerate(failure->value.get(), sink, sink_context, error);
                };
                if (!visit_failure(frame.execution->failure) ||
                    (frame.execution->cleanup_cursor &&
                    !visit_failure(frame.execution->cleanup_cursor->saved_failure))) return false;
                for (const auto& cleanup : frame.execution->suspended_cleanups)
                    if (!visit_failure(cleanup.saved_failure)) return false;
            }
            bool accepted=true;
            frame.storage->with_words(frame.memory,[&](auto words){
            const auto& layout=*frame.layout;
            for(auto payload:words.subspan(layout.storage().binding_offset,layout.storage().binding_words))if(payload){
                if(!job.environment_owner_){error="bound job local has no environment owner";accepted=false;return;}
                const VjValue cell{VJ_VALUE_HEAP_HANDLE,job.environment_owner_->cell_arena(),payload};
                if(!sink(sink_context,{&cell,1},error)){accepted=false;return;}
            }
            const auto* initialized=reinterpret_cast<const unsigned char*>(words.data()+2*layout.storage().component_words);
            for(std::size_t value=0;value<layout.storage().values;++value){
                const auto at=layout.ranges().values[value];
                if(at.shape==UINT32_MAX)continue;
                if(at.shape>=job.shapes_->layouts().size()){
                    error="typed job root has an invalid admitted value shape";
                    accepted=false;return;
                }
                if(!job.shapes_->layouts()[at.shape].contains_references)continue;
                const auto* borrowed=value<frame.borrowed_values.size()?frame.borrowed_values[value]:nullptr;
                if(!borrowed&&!initialized[value])continue;
                const auto value_words=borrowed
                    ? std::span<const std::uint64_t>(borrowed,job.shapes_->layouts()[at.shape].words)
                    : std::span<const std::uint64_t>(words).subspan(at.offset,job.shapes_->layouts()[at.shape].words);
                if(!walk_component_value(*job.shapes_,at.shape,value_words,{},true,job.traversal_,
                    [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){const auto reference=job.reference(kind,payload);return sink(sink_context,{&reference,1},error);},error)){accepted=false;return;}
            }
            });
            if(!accepted || !error.empty())return false;
        }
        return true;
    }
};
// Unpublished child ownership. No execution or parent publication API is exposed
// before scheduler admission. Abandoning preparation cancels its output Task.
class ComponentJobFrames::AsyncPreparation final {
    friend class ComponentJobFrames;
    friend class ComponentJobScheduler;
    std::unique_ptr<ComponentJobFrames> child_;
    Handle caller_,root_;
    std::uint32_t function_,instruction_;
    std::uint64_t sequence_;
    std::shared_ptr<const ComponentCallSite> site_;
    std::uint32_t result_shape_;
    VjValue task_;
    bool indirect_;
    std::uint64_t callable_payload_;
    AsyncPreparation(std::unique_ptr<ComponentJobFrames> child,Handle caller,Handle root,
        std::uint32_t function,std::uint32_t instruction,std::uint64_t sequence,
        std::shared_ptr<const ComponentCallSite> site,std::uint32_t result_shape,VjValue task,bool indirect,std::uint64_t callable_payload)
        :child_(std::move(child)),caller_(caller),root_(root),function_(function),instruction_(instruction),
         sequence_(sequence),site_(std::move(site)),result_shape_(result_shape),task_(task),indirect_(indirect),callable_payload_(callable_payload){}
public:
    AsyncPreparation(const AsyncPreparation&)=delete;
    AsyncPreparation& operator=(const AsyncPreparation&)=delete;
    VjValue task() const noexcept{return task_;}
    std::uint32_t result_shape() const noexcept{return result_shape_;}
    RootSource root_source(const RootSource* next=nullptr)const{return child_->root_source(next);}
    CollectionLease freeze(){return CollectionLease(*child_);}
};
inline std::unique_ptr<ComponentJobFrames::AsyncPreparation> ComponentJobFrames::prepare_async_child_impl(
    const Handle& caller,std::shared_ptr<ConstructionRoots> roots,std::size_t word_limit,std::size_t segment_words,std::string& error,const Invocation* resolved){
    error.clear();if(!enter(error)||!valid(caller,error))return {};Busy guard(busy_);
    auto& record=frames_[caller.slot_];
    if(caller.slot_+1!=frames_.size() || record.phase!=Phase::Running || !record.execution || !task_owner_ ||
        !roots || !roots->belongs_to(*references_)){
        error="async preparation requires its deepest running caller and exact idle Task/root owners";return {};
    }
    const auto& cursor=*record.execution;
    if(!cursor.plan){error="async preparation has no pinned caller plan";return {};}
    const auto& function=*cursor.plan;
    const auto body_owner=cursor.body_owner ? cursor.body_owner : cursor.program->executable_body(cursor.function);
    if(!body_owner){error="async preparation has no executable body";return {};}
    const auto& body=*body_owner;
    if(cursor.returned || !cursor.pending || cursor.pending->instruction!=cursor.instruction || cursor.instruction>=body.instructions.size()){
        error="async preparation requires its actual pending call";return {};
    }
    const bool indirect=cursor.pending->action==Action::IndirectCall;
    std::optional<Invocation> selected;
    if(indirect){
        selected=resolved?std::optional<Invocation>(*resolved):select_indirect_impl(caller,error);if(!selected)return {};
        if(selected->native || !selected->target){
            error="native indirect callable cannot enter an asynchronous language child";
            return {};
        }
        const auto target_plan=environment_candidate_map_
            ? environment_candidate_map_->function_plan(*cursor.program,selected->function)
            : cursor.program->function_plan(selected->function,error);
        if(selected->function>=cursor.program->functions().size() || cursor.instruction>=function.site_indices.size() ||
            function.site_indices[cursor.instruction]==UINT32_MAX ||
            cursor.program->indirect_sites()[function.site_indices[cursor.instruction]].site.get()!=selected->site.get() ||
            !target_plan || target_plan->target.get()!=selected->target.get()){
            error="resolved async invocation differs from its pending site";return {};
        }
    }
    else{
        if(cursor.pending->action!=Action::Effect || body.instructions[cursor.instruction].opcode!=VJ_CPP_OPCODE_CALL_DIRECT ||
            cursor.instruction>=function.site_indices.size() || function.site_indices[cursor.instruction]==UINT32_MAX){
            error="async preparation has no frozen direct call";return {};
        }
        const auto& admitted=cursor.program->direct_sites()[function.site_indices[cursor.instruction]];
        if(!environment_candidate_map_ && !cursor.program->ensure_function_plan(admitted.target,error)) return {};
        if(cursor.program->functions()[admitted.target].closure_code){error="direct async target requires capture authority";return {};}
        auto plan=environment_candidate_map_
            ? environment_candidate_map_->function_plan(*cursor.program,admitted.target)
            : cursor.program->function_plan(admitted.target,error);
        if(!plan)return {};
        selected=Invocation{admitted.site,plan->target,std::move(plan),admitted.target,{},{},false};
    }
    const auto& target=selected->target;
    const bool async_signature_matches = selected->site && selected->site->signature_ && target->signature_ &&
        selected->site->signature_ <= shapes_->graph().nodes().size() && target->signature_ <= shapes_->graph().nodes().size() &&
        shapes_->graph().structurally_equivalent(selected->site->signature_-1, target->signature_-1);
    if(!target->asynchronous_ || selected->site->caller_.get()!=record.layout.get() || !async_signature_matches ||
        (selected->site->target_ && selected->site->target_.get()!=target.get())){
        error="async preparation requires its exact admitted asynchronous target";return {};
    }
    const auto task_shape=target->result_shape_;
    // An attached child executes in the parent's exact checked generation.
    // Preserve its native admission and handoff cache owners as well as the
    // value and reference owners; scheduler reuse must not mix these domains.
    auto child=std::make_unique<ComponentJobFrames>(shapes_,references_,word_limit,segment_words,
        frame_limit_,cost_profile_,native_direct_eligibility_cache_,native_operation_handoff_sites_);
    auto root=child->push(target->frame_,error);if(!root)return {};
    {Busy child_guard(child->busy_);
        if(!child->transfer_impl<true>(*root,*this,caller,target->parameters_.size(),[&](auto i){
            const auto formal=target->parameters_[i];return ComponentTransfer{formal.destination,selected->site->arguments_[formal.argument]};
        },error))return {};
    }
    if(!child->bind_execution_impl(*root,program_owner_,selected->function,error,tiers_owner_,bool(selected->closure.payload),environment_candidate_map_) ||
        !child->bind_tasks(task_owner_,error) ||
        !child->bind_roots(roots,error) ||
        (operations_owner_ && !child->bind_operations(operations_owner_,error)) ||
        (inline_host_ && !child->bind_inline_host(inline_host_,error)) ||
        (module_owner_ && !child->bind_module_state(module_owner_,error,module_candidate_proof_)) ||
        (environment_owner_ && !child->bind_environments_impl(environment_owner_,environment_roots_,error,environment_candidate_map_,this)))return {};
    {Busy child_guard(child->busy_);
        if(!child->install_captures_impl(*root,*program_owner_,selected->function,selected->closure,error))return {};
    }
    auto publication=task_owner_->pending(*shapes_->graph().identity(task_shape),error);if(!publication)return {};
    struct PendingGuard {
        ComponentTaskStore::Publication& publication;
        ~PendingGuard(){if(publication.resolver){std::string detail;if(!publication.resolver->cancel(detail))std::terminate();}}
    } pending_guard{*publication};
    const auto task=publication->task;
    if(!child->bind_producer(*root,std::move(*publication),std::move(roots),error))return {};
    return std::unique_ptr<AsyncPreparation>(new AsyncPreparation(std::move(child),caller,*root,cursor.function,
        cursor.instruction,record.sequence,selected->site,*shapes_->graph().identity(task_shape),task,indirect,selected->callable.payload));
}
} // namespace vj::engine::cpp
