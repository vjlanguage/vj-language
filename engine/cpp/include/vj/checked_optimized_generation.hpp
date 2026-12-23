#pragma once

#include "vj/checked_storage_unit_capture.hpp"
#include "vj/checked_type_graph_codec.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/component_candidate_memory.hpp"
#include "vj/component_candidate_cancellation.hpp"
#include <algorithm>
#include <chrono>
#include <exception>
#include <memory_resource>
#include <optional>
#include <string_view>
#include <thread>
#include <unordered_map>

namespace vj::engine::cpp {

// Derive a complete checked generation without changing the original owner.
// Publication and lifetime of the result belong to the caller. In particular,
// a runtime must not install this component in an existing frame or scheduler
// until its other program-bound owners have admitted the exact generation.
class CheckedOptimizedGeneration final {
public:
    static constexpr std::size_t maximum_functions=65536;
    struct DerivationPhases final {
        double source_validation_ms=-1;
        double capture_ms=-1;
        CheckedStorageUnitCapture::Phases capture;
        double canonical_link_ms=-1;
        double canonical_link_owner_selection_ms=-1;
        double canonical_link_metadata_ms=-1;
        double canonical_link_initialization_ms=-1;
        double canonical_link_relocations_ms=-1;
        double canonical_link_publication_ms=-1;
        double canonical_link_closure_ms=-1;
        double canonical_link_initial_admission_ms=-1;
        double canonical_link_function_admission_ms=-1;
        double canonical_link_linked_publication_ms=-1;
        double canonical_link_metadata_host_ms=-1;
        double canonical_link_capture_layout_ms=-1;
        double canonical_link_body_admission_ms=-1;
        double canonical_link_anchor_admission_ms=-1;
        double canonical_link_aggregate_host_ms=-1;
        double canonical_link_type_transfer_ms=-1;
        double canonical_link_type_transfer_state_ms=-1;
        double canonical_link_type_transfer_setup_ms=-1;
        double canonical_link_type_transfer_constraints_ms=-1;
        double canonical_link_type_transfer_resolution_ms=-1;
        double canonical_link_type_transfer_materialize_ms=-1;
        double optimized_republish_ms=-1;
        double optimized_publish_pass_ms=-1;
        double optimized_initial_admission_ms=-1;
        double optimized_rewrite_pass_ms=-1;
        double optimized_recheck_ms=-1;
        double optimized_recheck_metadata_host_ms=-1;
        double optimized_recheck_functions_ms=-1;
        double optimized_recheck_cloned_rows_ms=-1;
        double optimized_recheck_rebuilt_rows_ms=-1;
        double optimized_recheck_capture_layout_ms=-1;
        double optimized_recheck_bodies_ms=-1;
        double optimized_recheck_anchors_ms=-1;
        double optimized_recheck_aggregate_host_ms=-1;
        double optimized_recheck_type_transfer_ms=-1;
        double optimized_metadata_rebuild_ms=-1;
        double optimized_baseline_republish_ms=-1;
        double freeze_ms=-1;
        double binding_validation_ms=-1;
        double final_source_validation_ms=-1;

        static void record_canonical_link_phase(void* context,const char* phase,double duration_ms) noexcept {
            auto* output=static_cast<DerivationPhases*>(context);
            if(!output || !phase)return;
            double* target=nullptr;
            const std::string_view name{phase};
            if(name=="artifact.complete-unit.storage-link.owner-selection")target=&output->canonical_link_owner_selection_ms;
            else if(name=="artifact.complete-unit.storage-link.metadata")target=&output->canonical_link_metadata_ms;
            else if(name=="artifact.complete-unit.storage-link.initialization")target=&output->canonical_link_initialization_ms;
            else if(name=="artifact.complete-unit.storage-link.relocations")target=&output->canonical_link_relocations_ms;
            else if(name=="artifact.complete-unit.storage-link.publication")target=&output->canonical_link_publication_ms;
            else if(name=="cpp.admission.link-closure")target=&output->canonical_link_closure_ms;
            else if(name=="cpp.admission.initial")target=&output->canonical_link_initial_admission_ms;
            else if(name=="cpp.admission.functions")target=&output->canonical_link_function_admission_ms;
            else if(name=="cpp.admission.linked-publication")target=&output->canonical_link_linked_publication_ms;
            else if(name=="cpp.admission.metadata-host")target=&output->canonical_link_metadata_host_ms;
            else if(name=="cpp.admission.capture-layout")target=&output->canonical_link_capture_layout_ms;
            else if(name=="cpp.admission.bodies")target=&output->canonical_link_body_admission_ms;
            else if(name=="cpp.admission.anchors")target=&output->canonical_link_anchor_admission_ms;
            else if(name=="cpp.admission.aggregate-host")target=&output->canonical_link_aggregate_host_ms;
            else if(name=="cpp.admission.type-transfer")target=&output->canonical_link_type_transfer_ms;
            else if(name=="cpp.type-transfer.state")target=&output->canonical_link_type_transfer_state_ms;
            else if(name=="cpp.type-transfer.constraint-setup")target=&output->canonical_link_type_transfer_setup_ms;
            else if(name=="cpp.type-transfer.constraints")target=&output->canonical_link_type_transfer_constraints_ms;
            else if(name=="cpp.type-transfer.resolution")target=&output->canonical_link_type_transfer_resolution_ms;
            else if(name=="cpp.type-transfer.materialize")target=&output->canonical_link_type_transfer_materialize_ms;
            if(target){if(*target<0)*target=0;*target+=duration_ms;}
        }
    };
    struct ClosureMapPhases final {
        double plan_validation_ms=-1;
        double binding_validation_ms=-1;
        double candidate_closure_plans_ms=-1;
        double candidate_site_admission_ms=-1;
        double candidate_caller_index_ms=-1;
        double original_site_materialization_ms=-1;
        double source_target_index_ms=-1;
        double owner_pinning_ms=-1;
        double site_matching_ms=-1;
    };
private:
    struct DerivationTimer final {
        using Clock=std::chrono::steady_clock;
        double* output=nullptr;
        Clock::time_point started{};
        explicit DerivationTimer(double* value) noexcept
            :output(value),started(output?Clock::now():Clock::time_point{}) {}
        ~DerivationTimer(){
            if(output)*output=std::chrono::duration<double,std::milli>(Clock::now()-started).count();
        }
    };
    // The publication lease permits only atomic reads. A plan identity is
    // insufficient if a deferred body has committed without retiring that
    // plan yet; require the exact certificate body as well.
    [[nodiscard]] static bool current_plan_and_body(const CheckedComponentProgram& owner,
        std::uint32_t function,const CheckedComponentProgram::FunctionPlan* plan) noexcept {
        if(!plan || function>=owner.functions_.size() || !owner.functions_[function].certificate ||
           !owner.is_current_function_plan(function,*plan))return false;
        const auto body=std::atomic_load_explicit(&owner.functions_[function].certificate->body,std::memory_order_acquire);
        return body && plan->body_owner.get()==body.get();
    }
    [[nodiscard]] static bool closure_site_instruction_is_active(const CheckedComponentProgram& owner,
        std::size_t index,const std::shared_ptr<const CheckedFunctionTables>& body) noexcept {
        if(!body || index>=owner.closure_sites().size())return false;
        const auto& site=owner.closure_sites()[index];
        if(site.caller>=owner.functions_.size() || site.instruction>=body->instructions.size())return false;
        return body->instructions[site.instruction].opcode==VJ_CPP_OPCODE_MAKE_CLOSURE;
    }
    [[nodiscard]] static bool closure_site_matches_body(const CheckedComponentProgram& owner,
        std::size_t index,const std::shared_ptr<const CheckedFunctionTables>& body) noexcept {
        if(!closure_site_instruction_is_active(owner,index,body))return false;
        const auto& site=owner.closure_sites()[index];
        const auto& instruction=body->instructions[site.instruction];
        const auto& function=owner.functions_[site.caller];
        return instruction.target_function==site.target && function.site_indices &&
            site.instruction<function.site_indices->by_instruction.size() &&
            function.site_indices->by_instruction[site.instruction]==index;
    }
    [[nodiscard]] static bool source_materialization_matches_private_job(
        const CheckedComponentProgram& component,std::uint32_t function,
        const CheckedFunctionTables* expected) {
        if(!expected || !component.source())return false;
        const CheckedSourceProgram* leaf=component.source().get();
        auto local=function;
        if(!leaf->lowering_context()){
            if(const auto location=leaf->locate_storage_function(function)){
                leaf=location->source->program.get();local=location->local;
            }
        }
        const auto& base=leaf->source_unit_base();
        if(!base || local>=base->deferred.size() || !base->deferred[local])return false;
        try {
            const auto materialized=leaf->published_materialization(local);
            if(materialized.body.get()!=expected || !materialized.origin)return false;
            const auto job=leaf->published_private_body_result(local);
            return job && materialized.origin->matches(*job);
        } catch (...) {
            return false;
        }
    }
public:
    // Native function values encode a host ordinal and are validated against
    // the program's host catalogue. Shared-runtime candidates must retain
    // the complete catalogue, including entries reachable through values.
    [[nodiscard]] static bool identical_host_catalogs(
        const CheckedComponentProgram& original, const CheckedComponentProgram& candidate,
        std::string& error) {
        error.clear();
        if (!original.source() || !candidate.source()) {
            error = "optimized generation has no host catalogue owner"; return false;
        }
        const auto& left=original.source()->owned_tables();
        const auto& right=candidate.source()->owned_tables();
        if (left.host_signatures_!=right.host_signatures_ || left.host_nominals_!=right.host_nominals_) {
            error = "optimized generation has different host catalogue identities"; return false;
        }
        return true;
    }
    // Identical physical global routes are necessary before a component can
    // address an existing module store. This does not grant that authority:
    // program and shape ownership, initialization and publication must still
    // be authenticated at the runtime boundary.
    [[nodiscard]] static bool identical_global_bindings(
        const CheckedComponentProgram& original, const CheckedComponentProgram& candidate,
        std::string& error) {
        error.clear();
        if (!original.source() || !candidate.source()) {
            error = "optimized generation has no global binding owner";
            return false;
        }
        const auto& left = original.source()->owned_tables();
        const auto& right = candidate.source()->owned_tables();
        if (left.globals_.size() != right.globals_.size() ||
            left.global_bindings_.size() != left.globals_.size() ||
            right.global_bindings_.size() != right.globals_.size() ||
            left.global_bindings_ != right.global_bindings_ ||
            !original.source()->same_global_types(*candidate.source())) {
            error = "optimized generation has different or unauthenticated global bindings";
            return false;
        }
        const auto& left_initialization=original.source()->module_initialization();
        const auto& right_initialization=candidate.source()->module_initialization();
        if (static_cast<bool>(left_initialization)!=static_cast<bool>(right_initialization) ||
            (left_initialization &&
             (left_initialization->root()!=right_initialization->root() ||
              left_initialization->entry()!=right_initialization->entry() ||
              !left_initialization->includes(*right_initialization,error) ||
              !right_initialization->includes(*left_initialization,error)))) {
            if (error.empty()) error="optimized generation has different module initialization authority";
            return false;
        }
        return true;
    }

    // An exact row match is a necessary condition for sharing function-valued
    // references. It does not establish global, closure, or frame compatibility.
    [[nodiscard]] static bool identical_function_bindings(
        const CheckedComponentProgram& original, const CheckedComponentProgram& candidate,
        std::string& error) {
        error.clear();
        const auto left = original.functions();
        const auto right = candidate.functions();
        if (!original.source() || !candidate.source() || left.size() != right.size() ||
            original.source()->entry_function() != candidate.source()->entry_function() ||
            !std::ranges::equal(original.source()->initializers_view(), candidate.source()->initializers_view())) {
            error = "optimized generation has different function routing";
            return false;
        }
        for (std::size_t i = 0; i < left.size(); ++i) {
            const auto& a = left[i];
            const auto& b = right[i];
            if (!a.owner || !b.owner || *a.owner != *b.owner || !a.certificate || !b.certificate ||
                a.signature != b.signature || a.completion != b.completion ||
                a.certificate->asynchronous != b.certificate->asynchronous ||
                static_cast<bool>(a.closure_code) != static_cast<bool>(b.closure_code)) {
                error = "optimized generation has different or unauthenticated function bindings";
                return false;
            }
        }
        return true;
    }

    // This is one prerequisite for sharing a runtime heap, not permission to
    // publish a generation: function identities, globals, closures, host
    // effects, roots, and frame ownership still require separate admission.
    // Compare complete encoded graphs rather than guessing from equal widths.
    [[nodiscard]] static bool identical_value_layouts(
        const CheckedComponentProgram& original, const CheckedComponentProgram& candidate,
        std::string& error) {
        return CheckedValueLayouts::identical(*original.shapes(), *candidate.shapes(), error);
    }

    class ModuleProof final {
        friend class CheckedOptimizedGeneration;
        std::shared_ptr<const CheckedComponentProgram> original_, candidate_;
        std::weak_ptr<const void> module_;
        // Only the bound module's execution thread verifies this proof.
        mutable std::uint64_t verified_original_body_epoch_=UINT64_MAX;
        mutable std::uint64_t verified_candidate_body_epoch_=UINT64_MAX;
        ModuleProof(std::shared_ptr<const CheckedComponentProgram> original,
            std::shared_ptr<const CheckedComponentProgram> candidate,std::weak_ptr<const void> module)
            :original_(std::move(original)),candidate_(std::move(candidate)),module_(std::move(module)) {}
        [[nodiscard]] static std::shared_ptr<const ModuleProof> create(
            std::shared_ptr<const CheckedComponentProgram> original,
            std::shared_ptr<const CheckedComponentProgram> candidate,
            std::weak_ptr<const void> module,
            std::shared_ptr<ComponentCandidateMemory> memory) {
            void* storage = memory
                ? memory->allocate(sizeof(ModuleProof), alignof(ModuleProof))
                : ::operator new(sizeof(ModuleProof), std::align_val_t{alignof(ModuleProof)});
            auto* proof = ::new (storage) ModuleProof(
                std::move(original), std::move(candidate), std::move(module));
            const auto destroy = [memory](const ModuleProof* value) noexcept {
                auto* mutable_value = const_cast<ModuleProof*>(value);
                std::destroy_at(mutable_value);
                if (memory) memory->deallocate(mutable_value, sizeof(ModuleProof), alignof(ModuleProof));
                else ::operator delete(mutable_value, std::align_val_t{alignof(ModuleProof)});
            };
            return std::shared_ptr<const ModuleProof>(
                proof, destroy, ComponentCandidateAllocator<std::byte>(std::move(memory)));
        }
    public:
        ModuleProof(const ModuleProof&)=delete;
        ModuleProof& operator=(const ModuleProof&)=delete;
    };
    class ClosureMap final {
        friend class CheckedOptimizedGeneration;
        static constexpr std::size_t no_original_site=std::numeric_limits<std::size_t>::max();
        // Declared first so the resource survives all retained owners and
        // vectors, including while old frames pin this proof.
        std::shared_ptr<ComponentCandidateMemory> memory_;
        std::shared_ptr<const CheckedComponentProgram> original_,candidate_;
        std::pmr::vector<std::size_t> original_sites_;
        std::pmr::vector<std::weak_ptr<const CheckedFunctionTables>> candidate_bodies_;
        std::pmr::vector<std::weak_ptr<const CheckedFunctionTables>> original_bodies_;
        std::uint64_t original_plan_epoch_=UINT64_MAX,candidate_plan_epoch_=UINT64_MAX;
        std::size_t original_site_count_=0,candidate_site_count_=0;
        explicit ClosureMap(std::shared_ptr<ComponentCandidateMemory> memory)
            :memory_(std::move(memory)),
             original_sites_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             candidate_bodies_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             original_bodies_(memory_ ? memory_.get() : std::pmr::new_delete_resource()) {}
        [[nodiscard]] static std::shared_ptr<ClosureMap> create(
            std::shared_ptr<ComponentCandidateMemory> memory) {
            void* storage = memory
                ? memory->allocate(sizeof(ClosureMap), alignof(ClosureMap))
                : ::operator new(sizeof(ClosureMap), std::align_val_t{alignof(ClosureMap)});
            auto* value = ::new (storage) ClosureMap(memory);
            const auto destroy = [memory](ClosureMap* object) noexcept {
                std::destroy_at(object);
                if (memory) memory->deallocate(object, sizeof(ClosureMap), alignof(ClosureMap));
                else ::operator delete(object, std::align_val_t{alignof(ClosureMap)});
            };
            return std::shared_ptr<ClosureMap>(
                value, destroy, ComponentCandidateAllocator<std::byte>(std::move(memory)));
        }
    public:
        enum class FunctionPlanFailureReason : std::uint8_t {
            None, WrongCandidate, FunctionOutOfRange, Materialization,
            CandidateQuota, Allocation, Unauthorized
        };
        struct FunctionPlanFailure final {
            FunctionPlanFailureReason reason=FunctionPlanFailureReason::None;
            std::uint32_t function=UINT32_MAX;
            std::size_t requestedBytes=0,reservedBytes=0,limitBytes=0;
        };
        // A live frame must belong to the checked body admitted by this map.
        // Site numbers are meaningful only in their own checked program.
        [[nodiscard]] std::optional<std::size_t> original_site(
            const CheckedComponentProgram& candidate,std::size_t site,
            const CheckedComponentProgram::FunctionPlan& plan) const noexcept {
            if(candidate_.get()!=&candidate || site>=original_sites_.size() ||
                site>=candidate_bodies_.size() ||
                original_sites_[site]==no_original_site) return {};
            const auto body=candidate_bodies_[site].lock();
            if(!body || plan.body_owner.get()!=body.get() ||
               !closure_site_matches_body(candidate,site,body) ||
               candidate.closure_sites()[site].instruction>=plan.site_indices.size() ||
               plan.site_indices[candidate.closure_sites()[site].instruction]!=site)return {};
            return original_sites_[site];
        }
        [[nodiscard]] const CheckedComponentProgram* original() const noexcept {return original_.get();}
        [[nodiscard]] const CheckedComponentProgram* candidate() const noexcept {return candidate_.get();}
        [[nodiscard]] std::uint64_t original_plan_invalidation_epoch() const noexcept {
            return original_plan_epoch_;
        }
        [[nodiscard]] std::shared_ptr<const CheckedComponentProgram::FunctionPlan> function_plan(
            const CheckedComponentProgram& candidate,std::uint32_t function) const noexcept {
            return function_plan(candidate,function,nullptr);
        }
        [[nodiscard]] std::shared_ptr<const CheckedComponentProgram::FunctionPlan> function_plan(
            const CheckedComponentProgram& candidate,std::uint32_t function,
            FunctionPlanFailure* failure) const noexcept {
            if(failure)*failure={};
            if(candidate_.get()!=&candidate){
                if(failure)failure->reason=FunctionPlanFailureReason::WrongCandidate;
                return {};
            }
            if(function>=candidate_->functions().size()){
                if(failure){failure->reason=FunctionPlanFailureReason::FunctionOutOfRange;failure->function=function;}
                return {};
            }
            try {
                std::string error;
                auto plan=candidate.function_plan(function,error);
                if(!plan){
                    if(failure){failure->reason=FunctionPlanFailureReason::Materialization;failure->function=function;}
                    return {};
                }
                if(!authorizes_function_plan(candidate,function,plan.get())){
                    if(failure){failure->reason=FunctionPlanFailureReason::Unauthorized;failure->function=function;}
                    return {};
                }
                return plan;
            } catch (const ComponentCandidateMemory::LimitExceeded& exceeded) {
                if(failure){
                    failure->reason=FunctionPlanFailureReason::CandidateQuota;
                    failure->function=exceeded.function_index()==UINT32_MAX?function:exceeded.function_index();
                    failure->requestedBytes=exceeded.requested_bytes();
                    failure->reservedBytes=exceeded.reserved_bytes();
                    failure->limitBytes=exceeded.limit_bytes();
                }
                return {};
            } catch (const std::bad_alloc&) {
                if(failure){failure->reason=FunctionPlanFailureReason::Allocation;failure->function=function;}
                return {};
            } catch (...) {
                if(failure){failure->reason=FunctionPlanFailureReason::Materialization;failure->function=function;}
                return {};
            }
        }
        [[nodiscard]] bool authorizes_function_plan(const CheckedComponentProgram& candidate,
            std::uint32_t function,const CheckedComponentProgram::FunctionPlan* plan) const noexcept {
            return candidate_.get()==&candidate && plan && function<candidate_->functions().size() &&
                current_plan_and_body(candidate,function,plan);
        }
        // This is only a snapshot check. Publication must synchronize it
        // with invalidation; existing frames may still use their pinned plan.
        [[nodiscard]] bool current_exact() const noexcept {
            if(original_sites_.size()!=candidate_bodies_.size() || original_sites_.size()!=original_bodies_.size() ||
               candidate_bodies_.size()!=candidate_site_count_)return false;
            if(original_->closure_sites().size()!=original_site_count_ ||
               candidate_->closure_sites().size()!=candidate_site_count_)return false;
            for(std::size_t i=0;i<original_sites_.size();++i){
                const auto candidate_body=candidate_bodies_[i].lock();
                if(!candidate_body || candidate_->executable_body(candidate_->closure_sites()[i].caller).get()!=candidate_body.get())return false;
                if(original_sites_[i]==no_original_site){
                    if(!original_bodies_[i].expired() ||
                       closure_site_instruction_is_active(*candidate_,i,candidate_body))return false;
                    continue;
                }
                if(!closure_site_matches_body(*candidate_,i,candidate_body) ||
                   original_sites_[i]>=original_->closure_sites().size())return false;
                const auto original_body=original_bodies_[i].lock();
                if(!original_body || !closure_site_matches_body(*original_,original_sites_[i],original_body) ||
                   original_->executable_body(original_->closure_sites()[original_sites_[i]].caller).get()!=original_body.get())return false;
            }
            return true;
        }
        [[nodiscard]] bool unchanged() const noexcept {
            return original_plan_epoch_!=UINT64_MAX && candidate_plan_epoch_!=UINT64_MAX &&
                original_->candidate_plan_invalidation_epoch()==original_plan_epoch_ &&
                candidate_->candidate_plan_invalidation_epoch()==candidate_plan_epoch_ &&
                original_->closure_sites().size()==original_site_count_ &&
                candidate_->closure_sites().size()==candidate_site_count_;
        }
        [[nodiscard]] bool current() const noexcept { return unchanged() && current_exact(); }
    };
    // Short owner-side commit guard. It protects only exact plan identities;
    // host/module authentication, cancellation and scheduler publication are
    // still required and must not run builders while these locks are held.
    class PlanPublicationLease final {
        friend class CheckedOptimizedGeneration;
        std::shared_ptr<const ClosureMap> map_;
        std::unique_lock<std::mutex> original_lock_,candidate_lock_;
        const std::thread::id thread_=std::this_thread::get_id();
        explicit PlanPublicationLease(std::shared_ptr<const ClosureMap> map)
            :map_(std::move(map)),
             original_lock_(map_->original()->generation_publication_mutex_,std::defer_lock),
             candidate_lock_(map_->candidate()->generation_publication_mutex_,std::defer_lock) {}
    public:
        PlanPublicationLease(PlanPublicationLease&&) noexcept = default;
        PlanPublicationLease(const PlanPublicationLease&)=delete;
        PlanPublicationLease& operator=(const PlanPublicationLease&)=delete;
        ~PlanPublicationLease(){
            // std::mutex ownership cannot be transferred between threads.
            if(thread_!=std::this_thread::get_id())std::terminate();
        }
    };
    [[nodiscard]] static std::optional<PlanPublicationLease> acquire_plan_publication_lease(
        std::shared_ptr<const ClosureMap> map,std::string& error,bool admission=false) {
        error.clear();
        if(!map || !map->original_ || !map->candidate_ || map->original_==map->candidate_) {
            error="publication lease requires distinct checked owners";return {};
        }
        auto lease=std::optional<PlanPublicationLease>{PlanPublicationLease(std::move(map))};
        std::lock(lease->original_lock_,lease->candidate_lock_);
        if(!(admission ? lease->map_->unchanged() : lease->map_->current())) {
            error="publication lease requires current plans";return {};
        }
        return lease;
    }
    // Build away from the runtime thread. This validates creation-site
    // correspondence only; it is not a generation publication certificate.
    [[nodiscard]] static std::shared_ptr<const ClosureMap> prepare_closure_map(
        std::shared_ptr<const CheckedComponentProgram> original,
        std::shared_ptr<const CheckedComponentProgram> candidate,std::string& error,
        ComponentCandidateCancellation cancellation={},
        std::shared_ptr<ComponentCandidateMemory> memory={},ClosureMapPhases* phases=nullptr) {
        error.clear();
        if(!original || !candidate || original->shapes().get()!=candidate->shapes().get()) {
            error="candidate closure map requires the original value authority";return {};
        }
        if(original->functions().size()>maximum_functions || candidate->functions().size()>maximum_functions){
            error="candidate closure map exceeds function budget";return {};
        }
        if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
        const auto cancelled=[&]{return cancellation.stop_requested();};
        {
            DerivationTimer timer(phases?&phases->plan_validation_ms:nullptr);
            {
                DerivationTimer binding_timer(phases?&phases->binding_validation_ms:nullptr);
                if(!identical_function_bindings(*original,*candidate,error))return {};
            }
        }
        const auto materialize_closures=[&](const CheckedComponentProgram& program,
            std::span<const std::uint32_t> callers,
            const std::shared_ptr<ComponentCandidateMemory>& allocation_memory) {
            for(const auto caller:callers){
                if(cancelled()){error="candidate closure map cancelled";return false;}
                if(caller>=program.functions_.size()){
                    error="candidate closure caller is outside its function bindings";return false;
                }
                const auto certificate=program.body_certificate(caller);
                auto body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
                if(!body && !program.materialize_deferred_body(caller,error))return false;
                if(!body)body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
                if(!body){error="candidate closure map has no admitted closure body";return false;}
                for(std::uint32_t instruction=0;instruction<body->instructions.size();++instruction){
                    if(body->instructions[instruction].opcode!=VJ_CPP_OPCODE_MAKE_CLOSURE)continue;
                    const auto& function=program.functions_[caller];
                    if(!function.site_indices || instruction>=function.site_indices->by_instruction.size() ||
                       function.site_indices->by_instruction[instruction]==UINT32_MAX){
                        error="candidate closure opcode has no admitted site index";return false;
                    }
                    if(cancelled()){error="candidate closure map cancelled";return false;}
                    if(!program.ensure_call_site(caller,instruction,error,allocation_memory))return false;
                }
            }
            return true;
        };
        auto* resource=memory ? static_cast<std::pmr::memory_resource*>(memory.get()) : std::pmr::new_delete_resource();
        std::pmr::vector<std::uint32_t> candidate_callers{resource};
        {
            DerivationTimer timer(phases?&phases->candidate_caller_index_ms:nullptr);
            for(std::uint32_t caller=0;caller<candidate->functions_.size();++caller){
                if(cancelled()){error="candidate closure map cancelled";return {};}
                const auto certificate=candidate->body_certificate(caller);
                const auto body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
                // A deferred caller has no site slots until its component
                // body is published. Include it from the checked source owner.
                if(body ? std::ranges::any_of(body->instructions,[](const auto& instruction){
                        return instruction.opcode==VJ_CPP_OPCODE_MAKE_CLOSURE;
                    }) : candidate->source()->deferred_body_may_create_closure(caller))
                    candidate_callers.push_back(caller);
            }
        }
        {
            DerivationTimer timer(phases?&phases->candidate_closure_plans_ms:nullptr);
            for(const auto caller:candidate_callers){
                if(cancelled()){error="candidate closure map cancelled";return {};}
                const auto certificate=candidate->body_certificate(caller);
                auto body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
                if(!body && !candidate->materialize_deferred_body(caller,error))return {};
                if(!body)body=std::atomic_load_explicit(&certificate->body,std::memory_order_acquire);
                if(!body){error="candidate closure map has no admitted closure body";return {};}
                for(std::uint32_t instruction=0;instruction<body->instructions.size();++instruction){
                    if(body->instructions[instruction].opcode!=VJ_CPP_OPCODE_MAKE_CLOSURE)continue;
                    const auto& function=candidate->functions_[caller];
                    if(!function.site_indices || instruction>=function.site_indices->by_instruction.size() ||
                       function.site_indices->by_instruction[instruction]==UINT32_MAX){
                        error="candidate closure opcode has no admitted site index";return {};
                    }
                    const auto index=function.site_indices->by_instruction[instruction];
                    if(index>=candidate->closure_sites().size()){
                        error="candidate closure site index is outside its catalogue";return {};
                    }
                    {
                        DerivationTimer site_timer(phases?&phases->candidate_site_admission_ms:nullptr);
                        if(!candidate->ensure_call_site(caller,instruction,error,
                                candidate->candidate_memory_owner()))return {};
                    }
                    const auto& site=candidate->closure_sites()[index];
                    if(site.caller!=caller || site.instruction!=instruction || !site.published ||
                       !site.target_identity){
                        error="candidate closure site was not admitted by its checked body";return {};
                    }
                }
            }
        }
        candidate_callers.clear();
        for(std::size_t index=0;index<candidate->closure_sites().size();++index){
            if(cancelled()){error="candidate closure map cancelled";return {};}
            const auto& site=candidate->closure_sites()[index];
            if(site.caller>=candidate->functions_.size())continue;
            const auto body=candidate->executable_body(site.caller);
            if(!closure_site_instruction_is_active(*candidate,index,body))continue;
            if(!closure_site_matches_body(*candidate,index,body)){
                error="candidate closure site differs from its admitted body";return {};
            }
            if(!site.published || !site.target_identity){
                error="candidate closure site was not admitted by its checked body";return {};
            }
            candidate_callers.push_back(site.caller);
        }
        std::ranges::sort(candidate_callers);
        candidate_callers.erase(std::unique(candidate_callers.begin(),candidate_callers.end()),candidate_callers.end());
        // Original call-site metadata survives this map and later promotion
        // attempts. Charge it to the generation's persistent owner, not the
        // caller's scratch owner for this map.
        const auto original_cache_memory=original->promotion_memory_owner();
        {
            DerivationTimer timer(phases?&phases->original_site_materialization_ms:nullptr);
            if(!materialize_closures(*original,candidate_callers,original_cache_memory))return {};
        }
        constexpr std::size_t maximum_sites=65536;
        const auto& source_sites=original->closure_sites();const auto& target_sites=candidate->closure_sites();
        if(source_sites.size()>maximum_sites || target_sites.size()>maximum_sites){error="candidate closure map exceeds site budget";return {};}
        std::pmr::unordered_multimap<CheckedFunctionId,std::size_t,CheckedFunctionIdHash> by_target{resource};
        {
            DerivationTimer timer(phases?&phases->source_target_index_ms:nullptr);
            by_target.reserve(source_sites.size());
            for(std::size_t i=0;i<source_sites.size();++i){
                if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
                const auto& site=source_sites[i];
                if(!std::binary_search(candidate_callers.begin(),candidate_callers.end(),site.caller))continue;
                if(!site.published || !site.target_identity){error="original closure site lacks checked identity";return {};}
                by_target.emplace(*site.target_identity,i);
            }
        }
        // Keep the local resource owner alive until the temporary index is
        // destroyed, including if construction or a later reserve throws.
        auto result=ClosureMap::create(memory);
        {
            DerivationTimer timer(phases?&phases->owner_pinning_ms:nullptr);
            result->original_=std::move(original);result->candidate_=std::move(candidate);
            result->original_site_count_=result->original_->closure_sites().size();
            result->candidate_site_count_=result->candidate_->closure_sites().size();
        }
        result->original_sites_.assign(target_sites.size(),ClosureMap::no_original_site);
        result->candidate_bodies_.resize(target_sites.size());
        result->original_bodies_.resize(target_sites.size());
        std::size_t comparisons=0;
        constexpr std::size_t maximum_comparisons=1048576;
        {
        DerivationTimer timer(phases?&phases->site_matching_ms:nullptr);
        for(std::size_t i=0;i<target_sites.size();++i){
            if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
            const auto& target=target_sites[i];
            if(target.caller>=result->candidate_->functions_.size()){
                error="candidate closure caller is outside its function bindings";return {};
            }
            const auto candidate_body=result->candidate_->executable_body(target.caller);
            result->candidate_bodies_[i]=candidate_body;
            if(!closure_site_instruction_is_active(*result->candidate_,i,candidate_body))continue;
            if(!closure_site_matches_body(*result->candidate_,i,candidate_body)){
                error="candidate closure site differs from its admitted body";return {};
            }
            if(!target.published || !target.target_identity){
                error="candidate closure site lacks checked identity (index="+std::to_string(i)+
                    ", caller="+std::to_string(target.caller)+", instruction="+
                    std::to_string(target.instruction)+")";return {};
            }
            std::optional<std::size_t> match;
            const auto range=by_target.equal_range(*target.target_identity);
            for(auto it=range.first;it!=range.second;++it){
                if(++comparisons>maximum_comparisons){error="candidate closure map exceeds comparison budget";return {};}
                if((comparisons&1023U)==0 && cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
                const auto& source=source_sites[it->second];
                if(source.caller!=target.caller || source.target!=target.target || source.signature!=target.signature ||
                    source.payload_words!=target.payload_words || source.captures.size()!=target.captures.size())continue;
                bool equal=true;
                for(std::size_t c=0;c<source.captures.size();++c){
                    if(++comparisons>maximum_comparisons){error="candidate closure map exceeds comparison budget";return {};}
                    if((comparisons&1023U)==0 && cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
                    const auto& a=source.captures[c];const auto& b=target.captures[c];
                    if(a.target_local!=b.target_local || a.type_word!=b.type_word || a.shared!=b.shared ||
                       a.offset!=b.offset || a.words!=b.words){equal=false;break;}
                }
                if(equal){match=it->second;break;}
            }
            if(!match){error="candidate closure site has no compatible original storage site";return {};}
            const auto& matched=source_sites[*match];
            if(matched.caller>=result->original_->functions_.size()){
                error="original closure caller is outside its function bindings";return {};
            }
            const auto original_body=result->original_->executable_body(matched.caller);
            if(!closure_site_matches_body(*result->original_,*match,original_body)){
                error="original closure site differs from its admitted body";return {};
            }
            result->original_sites_[i]=*match;
            result->original_bodies_[i]=original_body;
        }
        }
        if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
        {
            std::scoped_lock lock(result->original_->generation_publication_mutex_,
                                  result->candidate_->generation_publication_mutex_);
            if(!result->current_exact()){error="candidate closure map has a stale caller plan";return {};}
            result->original_plan_epoch_=result->original_->candidate_plan_invalidation_epoch();
            result->candidate_plan_epoch_=result->candidate_->candidate_plan_invalidation_epoch();
            if(!result->unchanged()){error="candidate closure map generation exhausted";return {};}
        }
        return result;
    }
    // The proof retains exact program and module owners for fixed routing
    // and initialization metadata. Deferred closure roles are checked at use.
    [[nodiscard]] static std::shared_ptr<const ModuleProof> prepare_module_proof(
        std::shared_ptr<const CheckedComponentProgram> original,
        std::shared_ptr<const CheckedComponentProgram> candidate,std::weak_ptr<const void> module,
        std::string& error,std::shared_ptr<ComponentCandidateMemory> memory={}) {
        error.clear();
        if(!original || !candidate || module.expired() || original->shapes().get()!=candidate->shapes().get()) {
            error="candidate module requires the original value authority";return {};
        }
        if(!identical_function_bindings(*original,*candidate,error) ||
           !identical_global_bindings(*original,*candidate,error))return {};
        return ModuleProof::create(std::move(original),std::move(candidate),std::move(module),std::move(memory));
    }
private:
    friend class ComponentModuleState;
    [[nodiscard]] static bool verify_module_proof(const ModuleProof& proof,
        const CheckedComponentProgram& original,const CheckedComponentProgram& candidate,
        const std::weak_ptr<const void>& module,const void* address,std::string& error) {
        error.clear();
        if(proof.original_.get()!=&original || proof.candidate_.get()!=&candidate ||
           proof.module_.owner_before(module) || module.owner_before(proof.module_) ||
           original.shapes().get()!=candidate.shapes().get()) {
            error="candidate module proof has foreign checked owners";return false;
        }
        const auto retained_module=proof.module_.lock();
        if(retained_module.get()!=address) { error="candidate module proof has expired or foreign storage";return false; }
        if (&original==&candidate) return true;
        const auto original_epoch=original.candidate_source_body_epoch();
        const auto candidate_epoch=candidate.candidate_source_body_epoch();
        if (original_epoch!=UINT64_MAX && candidate_epoch!=UINT64_MAX &&
            original_epoch==proof.verified_original_body_epoch_ &&
            candidate_epoch==proof.verified_candidate_body_epoch_) return true;
        // Both programs publish deferred closure roles and their body epoch
        // under these locks. Record only an exact, mutually consistent match.
        std::scoped_lock publication(original.generation_publication_mutex_,
                                     candidate.generation_publication_mutex_);
        const auto left = original.functions();
        const auto right = candidate.functions();
        for (std::size_t index = 0; index < left.size(); ++index) {
            if (static_cast<bool>(left[index].closure_code) != static_cast<bool>(right[index].closure_code)) {
                error = "optimized generation has different or unauthenticated function bindings";
                return false;
            }
        }
        proof.verified_original_body_epoch_=original.candidate_source_body_epoch();
        proof.verified_candidate_body_epoch_=candidate.candidate_source_body_epoch();
        return true;
    }

    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> derive_impl(
        const std::shared_ptr<const CheckedComponentProgram>& original,
        std::uint32_t max_words, std::string& error, bool share_values,
        ComponentCandidateCancellation cancellation = {},
        std::size_t capture_wire_limit = std::numeric_limits<std::size_t>::max(),
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> retained_memory = {},
        DerivationPhases* phases=nullptr) {
        error.clear();
        if (!original || !original->source() || !max_words) {
            error = "optimized generation requires an admitted component and a positive frame limit";
            return {};
        }
        const auto& source = original->source();
        const auto capture_and_link = [&]() -> std::shared_ptr<const CheckedSourceProgram> {
            auto units = [&] {
                DerivationTimer timer(phases?&phases->capture_ms:nullptr);
                return CheckedStorageUnitCapture::capture(*original, {}, error, share_values,cancellation,
                    capture_wire_limit,scratch,retained_memory,true,phases ? &phases->capture : nullptr);
            }();
            if (!units) return {};
            if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
            DerivationTimer timer(phases?&phases->canonical_link_ms:nullptr);
            const auto primary = original->primary_package_unit()
                ? std::optional{original->primary_package_unit()->identity()} : std::nullopt;
            std::optional<CheckedSourceProgram::ExecutionOrder> order;
            if (const auto& closure = original->linked_program()) {
                const auto entry = closure->function_identity(source->entry_function());
                if (!entry) {
                    error = "optimized generation entry has no logical owner";
                    return {};
                }
                order = CheckedSourceProgram::ExecutionOrder{*entry, {}, retained_memory};
                for (const auto row : source->initializers_view()) {
                    const auto identity = closure->function_identity(row);
                    if (!identity) {
                        error = "optimized generation initializer has no logical owner";
                        return {};
                    }
                    order->initializers.push_back(*identity);
                }
            }
            const auto& initialization = source->module_initialization();
            return CheckedStorageUnit::link(*units, error, primary, order ? &*order : nullptr,
                initialization ? &initialization->graph() : nullptr,
                initialization ? &initialization->root() : nullptr,
                phases ? &DerivationPhases::record_canonical_link_phase : nullptr,phases,retained_memory,
                source->storage_type_path_relocations().get());
        };
        std::shared_ptr<const CheckedSourceProgram> canonical;
        const auto& source_metadata = source->linked_metadata();
        const bool reuse_source = source->execution_admitted() && source_metadata &&
            source_metadata->body_order().size() == source->functions().size();
        if (reuse_source) {
            // Promotion starts from this exact immutable, admitted source.
            // Capturing a source without a retained unit catalog as raw units
            // discards its admission certificates, then linking those same
            // tables repeats full-closure admission. Optimized publication
            // re-admits rewritten tables and rebuilds metadata from this owner.
            canonical = source;
            if (phases) phases->canonical_link_ms = 0;
        } else {
            canonical = capture_and_link();
        }
        if (!canonical) return {};
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        // Either the retained source or the captured/link-published source is
        // already admitted. Republish still admits optimized tables; final
        // freeze validates frame limits and runtime plans.
        if (!canonical->execution_admitted()) {
            error = "optimized generation canonical source is not admitted";
            return {};
        }
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        const auto publish_candidate = [&]() -> std::shared_ptr<const CheckedComponentProgram> {
        auto optimized = [&] {
            DerivationTimer timer(phases?&phases->optimized_republish_ms:nullptr);
            struct ProfileContext final {
                DerivationPhases* phases;
                bool optimized_publish_complete = false;
            } context{phases};
            CheckedSourceProgram::LoweringProfile profile;
            if (phases) {
                profile.context = &context;
                profile.event = [](void* context, const char* phase, double duration_ms) noexcept {
                    auto* state = static_cast<ProfileContext*>(context);
                    auto* output = state->phases;
                    if (!phase || !output) return;
                    const std::string_view name{phase};
                    if (name == "artifact.optimized.publish-pass") {
                        output->optimized_publish_pass_ms = duration_ms;
                        state->optimized_publish_complete = true;
                    } else if (name == "artifact.optimized.initial-admission")
                        output->optimized_initial_admission_ms = duration_ms;
                    else if (name == "artifact.optimized.rewrite-pass")
                        output->optimized_rewrite_pass_ms = duration_ms;
                    else if (name == "cpp.admission.optimized-recheck")
                        output->optimized_recheck_ms = duration_ms;
                    else if (name == "artifact.optimized.metadata-rebuild")
                        output->optimized_metadata_rebuild_ms = duration_ms;
                    else if (name == "artifact.optimized.baseline-republish")
                        output->optimized_baseline_republish_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.metadata-host")
                        output->optimized_recheck_metadata_host_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.functions")
                        output->optimized_recheck_functions_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.function-row-clone")
                        output->optimized_recheck_cloned_rows_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.function-row-rebuild")
                        output->optimized_recheck_rebuilt_rows_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.capture-layout")
                        output->optimized_recheck_capture_layout_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.bodies")
                        output->optimized_recheck_bodies_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.anchors")
                        output->optimized_recheck_anchors_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.aggregate-host")
                        output->optimized_recheck_aggregate_host_ms = duration_ms;
                    else if (!state->optimized_publish_complete && name == "cpp.admission.type-transfer")
                        output->optimized_recheck_type_transfer_ms = duration_ms;
                };
            }
            return canonical->republish_optimized(error, phases ? &profile : nullptr,
                [&] { return cancellation.stop_requested(); }, scratch, retained_memory);
        }();
        if (!optimized) return {};
        // Optimized publication retains its own tables and shared authorities.
        // Do not overlap the temporary canonical tables with component freeze.
        canonical.reset();
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        auto result = [&] {
            DerivationTimer timer(phases?&phases->freeze_ms:nullptr);
            return share_values
                ? CheckedComponentProgram::freeze_shared_values(
                    std::move(optimized), max_words, *original->source(),
                    original->shapes(), error, retained_memory)
                : CheckedComponentProgram::freeze(std::move(optimized), max_words, error);
        }();
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        // Reject physically incompatible routes before a shared-runtime
        // candidate escapes. These checks are necessary, not a publication
        // certificate: mutable closure authority and all runtime owners must
        // be revalidated at the eventual admission boundary.
        if (share_values && result) {
            DerivationTimer timer(phases?&phases->binding_validation_ms:nullptr);
            if(!identical_function_bindings(*original, *result, error) ||
               !identical_global_bindings(*original, *result, error) ||
               !identical_host_catalogs(*original, *result, error))return {};
        }
        return result;
        };
        return publish_candidate();
    }
public:
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> derive(
        const std::shared_ptr<const CheckedComponentProgram>& original,
        std::uint32_t max_words, std::string& error) {
        return derive_impl(original, max_words, error, false);
    }

    // The resulting component shares only immutable value authority. Runtime
    // admission, frame ownership and publication still require separate proof.
    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> derive_for_shared_runtime(
        const std::shared_ptr<const CheckedComponentProgram>& original,
        std::uint32_t max_words, std::string& error, ComponentCandidateCancellation cancellation = {}) {
        return derive_impl(original, max_words, error, true, cancellation);
    }

    // A publisher must not accept an arbitrary compatible component as proof
    // that optimization preserved the original bodies. This opaque result
    // binds a real derivation to the original immutable bodies observed before
    // capture; materializing execution plans is not part of that proof.
    class DerivedCandidate final {
        friend class CheckedOptimizedGeneration;
        std::shared_ptr<ComponentCandidateMemory> memory_;
        std::shared_ptr<const CheckedComponentProgram> original_,candidate_;
        std::pmr::vector<std::shared_ptr<const CheckedFunctionTables>> original_source_bodies_;
        std::uint64_t original_plan_epoch_=UINT64_MAX;
        explicit DerivedCandidate(std::shared_ptr<ComponentCandidateMemory> memory)
            :memory_(std::move(memory)),
             original_source_bodies_(memory_ ? memory_.get() : std::pmr::new_delete_resource()) {}
        [[nodiscard]] static std::shared_ptr<DerivedCandidate> create(
            std::shared_ptr<ComponentCandidateMemory> memory) {
            void* storage = memory
                ? memory->allocate(sizeof(DerivedCandidate), alignof(DerivedCandidate))
                : ::operator new(sizeof(DerivedCandidate), std::align_val_t{alignof(DerivedCandidate)});
            auto* value = ::new (storage) DerivedCandidate(memory);
            const auto destroy = [memory](DerivedCandidate* object) noexcept {
                std::destroy_at(object);
                if (memory) memory->deallocate(object, sizeof(DerivedCandidate), alignof(DerivedCandidate));
                else ::operator delete(object, std::align_val_t{alignof(DerivedCandidate)});
            };
            return std::shared_ptr<DerivedCandidate>(
                value, destroy, ComponentCandidateAllocator<std::byte>(std::move(memory)));
        }
    public:
        [[nodiscard]] const std::shared_ptr<const CheckedComponentProgram>& program() const noexcept {return candidate_;}
        [[nodiscard]] bool matches(const ClosureMap& map) const noexcept {
            if(!original_ || !candidate_ || map.original()!=original_.get() || map.candidate()!=candidate_.get() ||
               original_source_bodies_.size()!=original_->functions().size() ||
               original_plan_epoch_==UINT64_MAX ||
               original_->candidate_plan_invalidation_epoch()!=original_plan_epoch_ ||
               map.original_plan_invalidation_epoch()!=original_plan_epoch_ || !map.current())return false;
            for(std::size_t i=0;i<original_source_bodies_.size();++i){
                const auto& certificate=original_->functions_[i].certificate;
                if(!certificate)return false;
                const auto current=std::atomic_load_explicit(&certificate->source_body,std::memory_order_acquire);
                if(current.get()==original_source_bodies_[i].get())continue;
                if(original_source_bodies_[i] || !current ||
                   !source_materialization_matches_private_job(*original_,static_cast<std::uint32_t>(i),current.get()))return false;
            }
            return true;
        }
    };
    [[nodiscard]] static std::shared_ptr<const DerivedCandidate> prepare_derived_candidate(
        std::shared_ptr<const CheckedComponentProgram> original,std::uint32_t max_words,
        std::string& error,ComponentCandidateCancellation cancellation={},
        std::shared_ptr<ComponentCandidateMemory> memory={},DerivationPhases* phases=nullptr) {
        error.clear();
        if(!original || cancellation.stop_requested()){error="optimized candidate cancelled or missing original";return {};}
        if(original->functions().size()>maximum_functions){error="optimized candidate exceeds function budget";return {};}
        auto proof=DerivedCandidate::create(std::move(memory));
        proof->original_=std::move(original);
        const auto original_plan_epoch=proof->original_->candidate_plan_invalidation_epoch();
        if(original_plan_epoch==UINT64_MAX){
            error="optimized candidate original plan generation is exhausted";return {};
        }
        {
            DerivationTimer timer(phases?&phases->source_validation_ms:nullptr);
            proof->original_source_bodies_.reserve(proof->original_->functions().size());
            for(std::uint32_t i=0;i<proof->original_->functions().size();++i){
                if(cancellation.stop_requested()){error="optimized candidate cancelled";return {};}
                const auto& certificate=proof->original_->functions_[i].certificate;
                auto source=proof->original_->source()->published_materialization(i);
                auto source_body=certificate
                    ? std::atomic_load_explicit(&certificate->source_body,std::memory_order_acquire)
                    : std::shared_ptr<const CheckedFunctionTables>{};
                if(!certificate || (source.body && source.body.get()!=source_body.get())){
                    error="optimized candidate source body differs from its admitted component";return {};
                }
                // Deferred capture must consume the same immutable private job
                // that produced the component's source publication. Linked rows
                // resolve through their retained leaf owner and local identity.
                const CheckedSourceProgram* leaf=proof->original_->source().get();
                auto local=i;
                if(!leaf->lowering_context()){
                    if(const auto location=leaf->locate_storage_function(i)){
                        leaf=location->source->program.get();local=location->local;
                    }
                }
                const auto& base=leaf->source_unit_base();
                if(base && local>=base->deferred.size()){
                    error="optimized candidate source function is outside its body owner";return {};
                }
                if(base && local<base->deferred.size() && base->deferred[local] && source.body){
                    const auto job=leaf->published_private_body_result(local);
                    if(!source.origin || !job || !source.origin->matches(*job)){
                        error="optimized candidate deferred body lacks matching compiler origin";return {};
                    }
                }
                proof->original_source_bodies_.push_back(std::move(source_body));
            }
        }
        // This separately bounds aggregate checked-unit transport. Automatic
        // promotion routes retained and scratch allocations through the owner
        // supplied below; its counters exclude allocator overhead and
        // unregistered platform allocations.
        constexpr std::size_t maximum_capture_wire_bytes=64U*1024U*1024U;
        proof->candidate_=derive_impl(proof->original_,max_words,error,true,cancellation,maximum_capture_wire_bytes,
            proof->memory_ ? proof->memory_.get() : std::pmr::new_delete_resource(), proof->memory_,phases);
        if(!proof->candidate_)return {};
        {
            DerivationTimer timer(phases?&phases->final_source_validation_ms:nullptr);
            for(std::uint32_t i=0;i<proof->original_source_bodies_.size();++i){
                const auto current=std::atomic_load_explicit(&proof->original_->functions_[i].certificate->source_body,
                    std::memory_order_acquire);
                if(current.get()!=proof->original_source_bodies_[i].get() &&
                   (proof->original_source_bodies_[i] || !current ||
                    !source_materialization_matches_private_job(*proof->original_,i,current.get()))){
                    error="optimized candidate original source bodies changed during derivation";return {};
                }
            }
        }
        if(proof->original_->candidate_plan_invalidation_epoch()!=original_plan_epoch){
            error="optimized candidate original plans changed during derivation";return {};
        }
        proof->original_plan_epoch_=original_plan_epoch;
        return proof;
    }
};

} // namespace vj::engine::cpp
