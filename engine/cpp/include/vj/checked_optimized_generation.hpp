#pragma once

#include "vj/checked_storage_unit_capture.hpp"
#include "vj/checked_type_graph_codec.hpp"
#include "vj/component_candidate_allocator.hpp"
#include "vj/component_candidate_memory.hpp"
#include <exception>
#include <memory_resource>
#include <thread>
#include <unordered_map>

namespace vj::engine::cpp {

// Derive a complete checked generation without changing the original owner.
// Publication and lifetime of the result belong to the caller. In particular,
// a runtime must not install this component in an existing frame or scheduler
// until its other program-bound owners have admitted the exact generation.
class CheckedOptimizedGeneration final {
    // The publication lease permits only atomic reads. A plan identity is
    // insufficient if a deferred body has committed without retiring that
    // plan yet; require the exact certificate body as well.
    [[nodiscard]] static bool current_plan_and_body(const CheckedComponentProgram& owner,
        std::uint32_t function,const CheckedComponentProgram::FunctionPlan* plan) noexcept {
        if(!plan || function>=owner.functions_.size() || !owner.functions_[function].certificate ||
           !owner.is_current_function_plan(function,plan))return false;
        const auto body=std::atomic_load_explicit(&owner.functions_[function].certificate->body,std::memory_order_acquire);
        return body && plan->body_owner.get()==body.get();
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
            original.source()->global_types_snapshot() != candidate.source()->global_types_snapshot()) {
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
            original.source()->initializers_snapshot() != candidate.source()->initializers_snapshot()) {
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
        // Declared first so the resource survives all retained owners and
        // vectors, including while old frames pin this proof.
        std::shared_ptr<ComponentCandidateMemory> memory_;
        std::shared_ptr<const CheckedComponentProgram> original_,candidate_;
        std::pmr::vector<std::size_t> original_sites_;
        std::pmr::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> candidate_plans_;
        std::pmr::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> original_plans_;
        std::pmr::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> function_plans_;
        std::pmr::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> original_function_plans_;
        explicit ClosureMap(std::shared_ptr<ComponentCandidateMemory> memory)
            :memory_(std::move(memory)),original_sites_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             candidate_plans_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             original_plans_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             function_plans_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
             original_function_plans_(memory_ ? memory_.get() : std::pmr::new_delete_resource()) {}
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
        // A live frame must use the exact plan pinned by this map. Site
        // numbers are meaningful only in their own checked program.
        [[nodiscard]] std::optional<std::size_t> original_site(
            const CheckedComponentProgram& candidate,std::size_t site,
            const CheckedComponentProgram::FunctionPlan& plan) const noexcept {
            if(candidate_.get()!=&candidate || site>=original_sites_.size() ||
                site>=candidate_plans_.size() || candidate_plans_[site].get()!=&plan) return {};
            return original_sites_[site];
        }
        [[nodiscard]] const CheckedComponentProgram* original() const noexcept {return original_.get();}
        [[nodiscard]] const CheckedComponentProgram* candidate() const noexcept {return candidate_.get();}
        [[nodiscard]] std::shared_ptr<const CheckedComponentProgram::FunctionPlan> function_plan(
            const CheckedComponentProgram& candidate,std::uint32_t function) const noexcept {
            if(candidate_.get()!=&candidate || function>=function_plans_.size())return {};
            return function_plans_[function];
        }
        [[nodiscard]] bool authorizes_function_plan(const CheckedComponentProgram& candidate,
            std::uint32_t function,const CheckedComponentProgram::FunctionPlan* plan) const noexcept {
            return plan && function_plan(candidate,function).get()==plan;
        }
        [[nodiscard]] std::shared_ptr<const CheckedComponentProgram::FunctionPlan> original_function_plan(
            const CheckedComponentProgram& original,std::uint32_t function) const noexcept {
            if(original_.get()!=&original || function>=original_function_plans_.size())return {};
            return original_function_plans_[function];
        }
        // This is only a snapshot check. Publication must synchronize it
        // with invalidation; existing frames may still use their pinned plan.
        [[nodiscard]] bool current() const noexcept {
            if(original_sites_.size()!=candidate_plans_.size() || original_sites_.size()!=original_plans_.size())return false;
            if(original_function_plans_.size()!=original_->functions().size())return false;
            for(std::size_t i=0;i<original_function_plans_.size();++i)
                if(!current_plan_and_body(*original_,static_cast<std::uint32_t>(i),original_function_plans_[i].get()))return false;
            for(std::size_t i=0;i<function_plans_.size();++i)
                if(!current_plan_and_body(*candidate_,static_cast<std::uint32_t>(i),function_plans_[i].get()))return false;
            for(std::size_t i=0;i<original_sites_.size();++i){
                if(i>=candidate_->closure_sites().size() || original_sites_[i]>=original_->closure_sites().size())return false;
                const auto& target=candidate_->closure_sites()[i];const auto& source=original_->closure_sites()[original_sites_[i]];
                if(!candidate_->is_current_function_plan(target.caller,candidate_plans_[i].get()) ||
                   !original_->is_current_function_plan(source.caller,original_plans_[i].get()))return false;
            }
            return true;
        }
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
        PlanPublicationLease(const PlanPublicationLease&)=delete;
        PlanPublicationLease& operator=(const PlanPublicationLease&)=delete;
        ~PlanPublicationLease(){
            // std::mutex ownership cannot be transferred between threads.
            if(thread_!=std::this_thread::get_id())std::terminate();
        }
    };
    [[nodiscard]] static std::unique_ptr<PlanPublicationLease> acquire_plan_publication_lease(
        std::shared_ptr<const ClosureMap> map,std::string& error) {
        error.clear();
        if(!map || !map->original_ || !map->candidate_ || map->original_==map->candidate_) {
            error="publication lease requires distinct checked owners";return {};
        }
        auto lease=std::unique_ptr<PlanPublicationLease>(new PlanPublicationLease(std::move(map)));
        std::lock(lease->original_lock_,lease->candidate_lock_);
        if(!lease->map_->current()) {error="publication lease requires current plans";return {};}
        return lease;
    }
    // Build away from the runtime thread. This validates creation-site
    // correspondence only; it is not a generation publication certificate.
    [[nodiscard]] static std::shared_ptr<const ClosureMap> prepare_closure_map(
        std::shared_ptr<const CheckedComponentProgram> original,
        std::shared_ptr<const CheckedComponentProgram> candidate,std::string& error,
        std::stop_token cancellation={},
        std::shared_ptr<ComponentCandidateMemory> memory={}) {
        error.clear();
        if(!original || !candidate || original->shapes().get()!=candidate->shapes().get()) {
            error="candidate closure map requires the original value authority";return {};
        }
        constexpr std::size_t maximum_functions=65536;
        if(original->functions().size()>maximum_functions || candidate->functions().size()>maximum_functions){
            error="candidate closure map exceeds function budget";return {};
        }
        if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
        const auto cancelled=[&]{return cancellation.stop_requested();};
        if(!identical_function_bindings(*original,*candidate,error) ||
           !original->ensure_all_function_plans(error,cancelled) || !candidate->ensure_all_function_plans(error,cancelled) ||
           !original->ensure_all_call_sites(error,cancelled) || !candidate->ensure_all_call_sites(error,cancelled))return {};
        constexpr std::size_t maximum_sites=65536;
        const auto& source_sites=original->closure_sites();const auto& target_sites=candidate->closure_sites();
        if(source_sites.size()>maximum_sites || target_sites.size()>maximum_sites){error="candidate closure map exceeds site budget";return {};}
        auto* resource=memory ? static_cast<std::pmr::memory_resource*>(memory.get()) : std::pmr::new_delete_resource();
        std::pmr::unordered_multimap<CheckedFunctionId,std::size_t,CheckedFunctionIdHash> by_target{resource};
        by_target.reserve(source_sites.size());
        for(std::size_t i=0;i<source_sites.size();++i){
            if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
            const auto& site=source_sites[i];
            if(!site.published || !site.target_identity){error="original closure site lacks checked identity";return {};}
            by_target.emplace(*site.target_identity,i);
        }
        // Keep the local resource owner alive until the temporary index is
        // destroyed, including if construction or a later reserve throws.
        auto result=ClosureMap::create(memory);
        result->original_=std::move(original);result->candidate_=std::move(candidate);
        result->original_function_plans_.reserve(result->original_->functions().size());
        for(std::uint32_t function=0;function<result->original_->functions().size();++function){
            if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
            auto plan=result->original_->function_plan(function,error);if(!plan)return {};
            result->original_function_plans_.push_back(std::move(plan));
        }
        result->function_plans_.reserve(result->candidate_->functions().size());
        for(std::uint32_t function=0;function<result->candidate_->functions().size();++function){
            if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
            auto plan=result->candidate_->function_plan(function,error);if(!plan)return {};
            result->function_plans_.push_back(std::move(plan));
        }
        result->original_sites_.reserve(target_sites.size());result->candidate_plans_.reserve(target_sites.size());
        result->original_plans_.reserve(target_sites.size());
        std::size_t comparisons=0;
        constexpr std::size_t maximum_comparisons=1048576;
        for(std::size_t i=0;i<target_sites.size();++i){
            if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
            const auto& target=target_sites[i];
            if(!target.published || !target.target_identity){error="candidate closure site lacks checked identity";return {};}
            auto plan=result->function_plan(*result->candidate_,target.caller);
            if(!plan || target.instruction>=plan->closure_indices.size() || plan->closure_indices[target.instruction]!=i){
                if(error.empty())error="candidate closure site differs from its pinned plan";return {};
            }
            std::optional<std::size_t> match;
            const auto range=by_target.equal_range(*target.target_identity);
            for(auto it=range.first;it!=range.second;++it){
                if(++comparisons>maximum_comparisons){error="candidate closure map exceeds comparison budget";return {};}
                if((comparisons&1023U)==0 && cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
                const auto& source=source_sites[it->second];
                if(source.target!=target.target || source.signature!=target.signature ||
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
            auto original_plan=result->original_->function_plan(matched.caller,error);
            if(!original_plan || matched.instruction>=original_plan->closure_indices.size() ||
                original_plan->closure_indices[matched.instruction]!=*match){
                if(error.empty())error="original closure site differs from its pinned plan";return {};
            }
            result->original_sites_.push_back(*match);result->candidate_plans_.push_back(std::move(plan));
            result->original_plans_.push_back(std::move(original_plan));
        }
        if(cancellation.stop_requested()){error="candidate closure map cancelled";return {};}
        if(!result->current()){error="candidate closure map has a stale caller plan";return {};}
        return result;
    }
    // This proof is a point-in-time compatibility result, not a publication
    // lease. The module owner must revalidate it before binding a frame.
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
        return identical_function_bindings(original,candidate,error) &&
               identical_global_bindings(original,candidate,error);
    }

    [[nodiscard]] static std::shared_ptr<const CheckedComponentProgram> derive_impl(
        const std::shared_ptr<const CheckedComponentProgram>& original,
        std::uint32_t max_words, std::string& error, bool share_values,
        std::stop_token cancellation = {},
        std::size_t capture_wire_limit = std::numeric_limits<std::size_t>::max(),
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> retained_memory = {}) {
        error.clear();
        if (!original || !original->source() || !max_words) {
            error = "optimized generation requires an admitted component and a positive frame limit";
            return {};
        }
        const auto& source = original->source();
        auto units = CheckedStorageUnitCapture::capture(*original, {}, error, share_values, cancellation,capture_wire_limit,scratch,retained_memory);
        if (!units) return {};
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        const auto primary = original->primary_package_unit()
            ? std::optional{original->primary_package_unit()->identity()} : std::nullopt;
        std::optional<CheckedSourceProgram::ExecutionOrder> order;
        if (const auto& closure = original->linked_program()) {
            const auto entry = closure->function_identity(source->entry_function());
            if (!entry) {
                error = "optimized generation entry has no logical owner";
                return {};
            }
            order = CheckedSourceProgram::ExecutionOrder{*entry, {}};
            for (const auto row : source->initializers_snapshot()) {
                const auto identity = closure->function_identity(row);
                if (!identity) {
                    error = "optimized generation initializer has no logical owner";
                    return {};
                }
                order->initializers.push_back(*identity);
            }
        }
        const auto& initialization = source->module_initialization();
        auto canonical = CheckedStorageUnit::link(*units, error, primary, order ? &*order : nullptr,
            initialization ? &initialization->graph() : nullptr,
            initialization ? &initialization->root() : nullptr, nullptr, nullptr, retained_memory);
        if (!canonical) return {};
        // The linked source retains its authenticated, deduplicated catalog.
        // The capture vector no longer needs to pin duplicate unit owners.
        units.reset();
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        auto canonical_component = CheckedComponentProgram::freeze(canonical, max_words, error);
        if (!canonical_component || !canonical_component->materialize_all_bodies_for_artifact(error))
            return {};
        // Materialization is synchronous and its authenticated source owners
        // remain retained by canonical. Do not overlap the temporary
        // component and its compiler workers with optimized republishing.
        canonical_component.reset();
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        auto optimized = canonical->republish_optimized(error, nullptr,
            [&] { return cancellation.stop_requested(); }, scratch);
        if (!optimized) return {};
        // Optimized publication retains its own tables and shared authorities.
        // Do not overlap the temporary canonical tables with component freeze.
        canonical.reset();
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        auto result = share_values
            ? CheckedComponentProgram::freeze_shared_values(
                std::move(optimized), max_words, original->shapes(), error, retained_memory)
            : CheckedComponentProgram::freeze(std::move(optimized), max_words, error);
        if (cancellation.stop_requested()) { error = "optimized generation cancelled"; return {}; }
        // Reject physically incompatible routes before a shared-runtime
        // candidate escapes. These checks are necessary, not a publication
        // certificate: mutable closure authority and all runtime owners must
        // be revalidated at the eventual admission boundary.
        if (share_values && result &&
            (!identical_function_bindings(*original, *result, error) ||
             !identical_global_bindings(*original, *result, error) ||
             !identical_host_catalogs(*original, *result, error))) return {};
        return result;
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
        std::uint32_t max_words, std::string& error, std::stop_token cancellation = {}) {
        return derive_impl(original, max_words, error, true, cancellation);
    }

    // A publisher must not accept an arbitrary compatible component as proof
    // that optimization preserved the original bodies. This opaque result
    // binds a real derivation to the original plans observed before capture.
    class DerivedCandidate final {
        friend class CheckedOptimizedGeneration;
        std::shared_ptr<ComponentCandidateMemory> memory_;
        std::shared_ptr<const CheckedComponentProgram> original_,candidate_;
        std::pmr::vector<std::shared_ptr<const CheckedComponentProgram::FunctionPlan>> original_plans_;
        std::pmr::vector<std::shared_ptr<const CheckedFunctionTables>> original_source_bodies_;
        explicit DerivedCandidate(std::shared_ptr<ComponentCandidateMemory> memory)
            :memory_(std::move(memory)),
             original_plans_(memory_ ? memory_.get() : std::pmr::new_delete_resource()),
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
               original_plans_.size()!=original_->functions().size() ||
               original_source_bodies_.size()!=original_plans_.size())return false;
            for(std::size_t i=0;i<original_plans_.size();++i){
                const auto& certificate=original_->functions_[i].certificate;
                if(!certificate || map.original_function_plan(*original_,static_cast<std::uint32_t>(i)).get()!=original_plans_[i].get() ||
                   std::atomic_load_explicit(&certificate->source_body,std::memory_order_acquire).get()!=original_source_bodies_[i].get())return false;
            }
            return true;
        }
    };
    [[nodiscard]] static std::shared_ptr<const DerivedCandidate> prepare_derived_candidate(
        std::shared_ptr<const CheckedComponentProgram> original,std::uint32_t max_words,
        std::string& error,std::stop_token cancellation={},
        std::shared_ptr<ComponentCandidateMemory> memory={}) {
        error.clear();
        if(!original || cancellation.stop_requested()){error="optimized candidate cancelled or missing original";return {};}
        if(original->functions().size()>65536){error="optimized candidate exceeds function budget";return {};}
        if(!original->ensure_all_function_plans(error,[&]{return cancellation.stop_requested();}))return {};
        auto proof=DerivedCandidate::create(std::move(memory));
        proof->original_=std::move(original);
        proof->original_plans_.reserve(proof->original_->functions().size());
        proof->original_source_bodies_.reserve(proof->original_->functions().size());
        for(std::uint32_t i=0;i<proof->original_->functions().size();++i){
            if(cancellation.stop_requested()){error="optimized candidate cancelled";return {};}
            auto plan=proof->original_->function_plan(i,error);if(!plan)return {};
            const auto& certificate=proof->original_->functions_[i].certificate;
            const auto source=proof->original_->source()->published_materialization(i);
            if(!certificate || !source.body ||
               std::atomic_load_explicit(&certificate->source_body,std::memory_order_acquire).get()!=source.body.get()){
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
            if(base && local<base->deferred.size() && base->deferred[local]){
                const auto job=leaf->published_private_body_result(local);
                if(!source.origin || !job || !source.origin->matches(*job)){
                    error="optimized candidate deferred body lacks matching compiler origin";return {};
                }
            }
            proof->original_plans_.push_back(std::move(plan));
            proof->original_source_bodies_.push_back(source.body);
        }
        // This bounds aggregate checked-unit transport, not all temporary or
        // retained allocations. Automatic promotion still needs a separate
        // allocation-accounted memory budget before it can be enabled.
        constexpr std::size_t maximum_capture_wire_bytes=64U*1024U*1024U;
        proof->candidate_=derive_impl(proof->original_,max_words,error,true,cancellation,maximum_capture_wire_bytes,
            proof->memory_ ? proof->memory_.get() : std::pmr::new_delete_resource(), proof->memory_);
        if(!proof->candidate_)return {};
        for(std::uint32_t i=0;i<proof->original_plans_.size();++i)
            if(!current_plan_and_body(*proof->original_,i,proof->original_plans_[i].get()) ||
               std::atomic_load_explicit(&proof->original_->functions_[i].certificate->source_body,std::memory_order_acquire).get()!=proof->original_source_bodies_[i].get()){
                error="optimized candidate original plans changed during derivation";return {};
            }
        return proof;
    }
};

} // namespace vj::engine::cpp
