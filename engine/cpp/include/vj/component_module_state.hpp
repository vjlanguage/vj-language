#pragma once
#include "vj/checked_component_program.hpp"
#include "vj/checked_optimized_generation.hpp"
#include "vj/component_value_access.hpp"
#include "vj/root_source.hpp"
#include <algorithm>
#include <thread>
namespace vj::engine::cpp {
// Persistent typed module storage; no activation or registered frame wrapper.
class ComponentModuleState final : public std::enable_shared_from_this<ComponentModuleState> {
    friend class ComponentJobFrames;
    struct Domain final {
        std::shared_ptr<const ComponentFrameLayout> layout;
        std::vector<std::uint64_t> words, staging, traversal;
        std::vector<std::uint8_t> initialized, destinations;
    };
    std::shared_ptr<const CheckedComponentProgram> program_;
    std::shared_ptr<const ComponentReferenceOwner> references_;
    std::shared_ptr<const ComponentFrameLayout> layout_;
    std::vector<std::uint64_t> words_,staging_,traversal_;
    std::vector<std::uint8_t> initialized_,destinations_;
    std::vector<std::uint8_t> global_owner_seen_;
    std::vector<Domain> domains_;
    std::vector<std::pair<std::uint32_t,std::uint32_t>> global_routes_;
    const std::thread::id thread_=std::this_thread::get_id();
    bool busy_=false,collecting_=false;
    struct Busy {bool& flag;explicit Busy(bool& f):flag(f){flag=true;}~Busy(){flag=false;}};
    bool idle(std::string& error)const {
        if(thread_!=std::this_thread::get_id() || busy_ || collecting_){error="module state requires its idle owner thread";return false;}return true;
    }
    bool matches(const CheckedComponentProgram& program,const ComponentReferenceOwner& references)const noexcept {
        return thread_==std::this_thread::get_id() && !busy_ && !collecting_ && program_.get()==&program && references_.get()==&references;
    }
    ComponentModuleState(std::shared_ptr<const CheckedComponentProgram> program,std::shared_ptr<const ComponentReferenceOwner> references,std::shared_ptr<const ComponentFrameLayout> layout, std::vector<std::uint8_t> global_owner_seen, std::vector<Domain> domains, std::vector<std::pair<std::uint32_t,std::uint32_t>> global_routes)
        :program_(std::move(program)),references_(std::move(references)),layout_(std::move(layout)),
         words_(layout_->storage().component_words),staging_(words_.size()),traversal_(layout_->storage().traversal_words),
         initialized_(layout_->storage().values),destinations_(initialized_.size()),
         global_owner_seen_(std::move(global_owner_seen)),domains_(std::move(domains)),
         global_routes_(std::move(global_routes)){}
    bool execute(const VjCppScalarCfgInstruction& op,ComponentValueAccess& frame,std::string& error){
        error.clear();if(!idle(error))return false;Busy guard(busy_);
        if(frame.layout()->owner().get()!=program_->shapes().get() || frame.references().get()!=references_.get() ||
            op.local_slot>=layout_->ranges().values.size() || (op.opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL && op.opcode!=VJ_CPP_OPCODE_STORE_GLOBAL)){
            error="module transfer differs from its admitted storage owner";return false;
        }
        if (!global_owner_seen_.empty() &&
            (op.local_slot >= global_owner_seen_.size() || !global_owner_seen_[op.local_slot])) {
            error = "module transfer has no published package global owner";
            return false;
        }
        const auto value=op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL?op.left:op.result;
        const auto& ranges=frame.layout()->ranges().values;
        if(value>=ranges.size() || ranges[value].shape==UINT32_MAX){
            error="module transfer canonical shape differs";return false;
        }
        if (!domains_.empty()) {
            if (op.local_slot >= global_routes_.size() || global_routes_[op.local_slot].first >= domains_.size()) {
                error = "module transfer has no package global route"; return false;
            }
            auto& domain = domains_[global_routes_[op.local_slot].first];
            const auto local = global_routes_[op.local_slot].second;
            if (local >= domain.layout->ranges().values.size() ||
                !program_->shapes()->graph().structurally_equivalent(
                    ranges[value].shape, domain.layout->ranges().values[local].shape)) {
                error="module transfer canonical shape differs";return false;
            }
            ComponentValueAccess globals(domain.layout,references_,domain.words,domain.staging,
                domain.initialized,domain.destinations,domain.traversal);
            if(op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){const auto input=frame.read(value,error);return error.empty() && globals.publish(local,input,error);}
            const auto input=globals.read(local,error);return error.empty() && frame.publish(value,input,error);
        }
        if (!program_->shapes()->graph().structurally_equivalent(ranges[value].shape,layout_->ranges().values[op.local_slot].shape)) {
            error="module transfer canonical shape differs";return false;
        }
        ComponentValueAccess globals(layout_,references_,words_,staging_,initialized_,destinations_,traversal_);
        if(op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){const auto input=frame.read(value,error);return error.empty() && globals.publish(op.local_slot,input,error);}
        const auto input=globals.read(op.local_slot,error);return error.empty() && frame.publish(value,input,error);
    }
    // Native execution reaches this owner only after the checked program has
    // authenticated the exact module operation, frame layout, global owner,
    // and package route. Keep the thread/busy/root mutation guard, but avoid
    // repeating immutable shape and owner graph walks on every native global
    // load/store. Any dynamic storage or publication failure still returns a
    // normal native rejection and preserves the checked fallback boundary.
    bool execute_native_admitted(const VjCppScalarCfgInstruction& op,
        ComponentValueAccess& frame,std::string& error){
        error.clear();if(!idle(error))return false;Busy guard(busy_);
        if(op.local_slot>=layout_->ranges().values.size() ||
            (op.opcode!=VJ_CPP_OPCODE_LOAD_GLOBAL && op.opcode!=VJ_CPP_OPCODE_STORE_GLOBAL)){
            error="admitted module transfer is outside its immutable global contract";return false;
        }
        if(!global_owner_seen_.empty() &&
            (op.local_slot>=global_owner_seen_.size() || !global_owner_seen_[op.local_slot])){
            error="admitted module transfer has no published package global owner";return false;
        }
        const auto value=op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL?op.left:op.result;
        if(value>=frame.layout()->ranges().values.size()){
            error="admitted module transfer value is outside its frame";return false;
        }
        if(!domains_.empty()){
            if(op.local_slot>=global_routes_.size() || global_routes_[op.local_slot].first>=domains_.size()){
                error="admitted module transfer has no package global route";return false;
            }
            auto& domain=domains_[global_routes_[op.local_slot].first];
            const auto local=global_routes_[op.local_slot].second;
            if(local>=domain.layout->ranges().values.size()){
                error="admitted module transfer route is outside its domain";return false;
            }
            ComponentValueAccess globals(domain.layout,references_,domain.words,domain.staging,
                domain.initialized,domain.destinations,domain.traversal);
            if(op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){
                const auto input=frame.read(value,error);return error.empty() && globals.publish(local,input,error);
            }
            const auto input=globals.read(local,error);return error.empty() && frame.publish(value,input,error);
        }
        ComponentValueAccess globals(layout_,references_,words_,staging_,initialized_,destinations_,traversal_);
        if(op.opcode==VJ_CPP_OPCODE_STORE_GLOBAL){
            const auto input=frame.read(value,error);return error.empty() && globals.publish(op.local_slot,input,error);
        }
        const auto input=globals.read(op.local_slot,error);return error.empty() && frame.publish(value,input,error);
    }
    static bool enumerate(const void* context,RootSink sink,void* sink_context,std::string& error){
        if(!context || !sink){error="module roots require an owner and sink";return false;}
        auto& state=*static_cast<ComponentModuleState*>(const_cast<void*>(context));
        if(state.thread_!=std::this_thread::get_id() || state.busy_ || !state.collecting_){error="module roots require their frozen owner";return false;}
        Busy guard(state.busy_);const auto& shapes=*state.program_->shapes();
        if (!state.domains_.empty()) {
            for (auto& domain : state.domains_) {
                for(std::size_t i=0;i<domain.initialized.size();++i){if(!domain.initialized[i])continue;const auto at=domain.layout->ranges().values[i];
                    if(!walk_component_value(shapes,at.shape,std::span<const std::uint64_t>(domain.words).subspan(at.offset,shapes.layouts()[at.shape].words),{},true,domain.traversal,
                        [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){const VjValue value{kind==IR_TYPE_TASK?VJ_VALUE_TASK_HANDLE:kind==IR_TYPE_FUNCTION?VJ_VALUE_FUNCTION_ID:VJ_VALUE_HEAP_HANDLE,kind==IR_TYPE_TASK?state.references_->task_arena:state.references_->value_arena,payload};return sink(sink_context,std::span(&value,1),error);},error))return false;
                }
            }
            return true;
        }
        for(std::size_t i=0;i<state.initialized_.size();++i){if(!state.initialized_[i])continue;const auto at=state.layout_->ranges().values[i];
            if(!walk_component_value(shapes,at.shape,std::span<const std::uint64_t>(state.words_).subspan(at.offset,shapes.layouts()[at.shape].words),{},true,state.traversal_,
                [&](std::uint32_t,IRTypeKind kind,std::uint64_t payload){const VjValue value{kind==IR_TYPE_TASK?VJ_VALUE_TASK_HANDLE:kind==IR_TYPE_FUNCTION?VJ_VALUE_FUNCTION_ID:VJ_VALUE_HEAP_HANDLE,kind==IR_TYPE_TASK?state.references_->task_arena:state.references_->value_arena,payload};return sink(sink_context,std::span(&value,1),error);},error))return false;
        }return true;
    }
public:
    [[nodiscard]] std::size_t global_domain_count() const noexcept { return domains_.size(); }
    static std::shared_ptr<ComponentModuleState> create(std::shared_ptr<const CheckedComponentProgram> program,
        std::shared_ptr<const ComponentReferenceOwner> references,std::uint32_t max_words,std::string& error){
        error.clear();if(!program || !references || !references->value_arena || !references->task_arena || !references->context || !references->validate){error="module state requires its admitted program and references";return {};}
        const auto& globals=program->source()->owned_tables().globals_;
        if(std::any_of(globals.begin(),globals.end(),[](const auto& global){return global.initialized || global.initial_value.tag || global.initial_value.auxiliary || global.initial_value.payload;})){
            error="module state requires typed initializer publication";return {};
        }
        const auto global_types = program->source()->global_types_snapshot();
        auto layout=ComponentFrameLayout::freeze(program->shapes(),global_types,max_words,error);if(!layout)return {};
        std::vector<std::uint8_t> owner_seen;
        const auto& rows = program->source()->owned_tables().global_bindings_;
        const auto& storage_catalog = program->source()->storage_unit_catalog();
        const bool explicit_global_authority = storage_catalog && !storage_catalog->empty() &&
            std::any_of(storage_catalog->begin(), storage_catalog->end(), [](const auto& unit) { return unit->has_explicit_global_authority(); });
        const bool direct_source_without_bindings = rows.empty() && !program->source()->module_owner();
        if (!program->package_catalog().empty()) {
            owner_seen.assign(globals.size(), 0);
            std::unordered_set<CheckedGlobalId, CheckedGlobalIdHash> canonical_global_ids;
            if (explicit_global_authority) {
                std::unordered_set<CheckedPackageId, CheckedPackageIdHash> explicit_packages;
                for (const auto& storage : *storage_catalog) if (storage->has_explicit_global_authority()) {
                    for (const auto& id : storage->canonical_global_owners()) canonical_global_ids.insert(id);
                    if (storage->module_owner()) explicit_packages.insert(storage->module_owner()->package);
                    else if (!storage->identities().empty()) explicit_packages.insert(storage->identities().front().package);
                }
                for (const auto& row : rows)
                    if (row.role == CheckedGlobalRole::Definition && !explicit_packages.count(row.id.package)) canonical_global_ids.insert(row.id);
            } else {
                for (const auto& row : rows)
                    if (row.role == CheckedGlobalRole::Definition) canonical_global_ids.insert(row.id);
            }
            if (direct_source_without_bindings) std::fill(owner_seen.begin(), owner_seen.end(), 1);
            for (const auto& unit : program->package_catalog()) {
                for (const auto& owned : unit->global_definitions()) {
                    if (owned.slot >= rows.size() || rows[owned.slot] != owned.binding || owner_seen[owned.slot]) {
                        error = "module state has a duplicated or invalid package global owner";
                        return {};
                    }
                    owner_seen[owned.slot] = 1;
                }
            }
            for (std::size_t slot = 0; slot < rows.size(); ++slot) {
                if (rows[slot].role == CheckedGlobalRole::Definition && canonical_global_ids.count(rows[slot].id) && !owner_seen[slot]) {
                    error = "module state has an omitted package global owner";
                    return {};
                }
            }
        }
        std::vector<Domain> domains;
        std::vector<std::pair<std::uint32_t,std::uint32_t>> routes;
        if (!program->package_catalog().empty() && !globals.empty() &&
            !(program->source()->owned_tables().global_bindings_.empty() && !program->source()->module_owner())) {
            routes.assign(globals.size(), {UINT32_MAX, UINT32_MAX});
            const auto type_words = program->source()->global_types_snapshot();
            for (const auto& unit : program->package_catalog()) {
                std::vector<std::uint32_t> domain_types;
                for (const auto& owned : unit->global_definitions()) {
                    if (owned.slot >= type_words.size()) { error="module state package global type is out of range"; return {}; }
                    domain_types.push_back(type_words[owned.slot]);
                }
                if (domain_types.empty()) continue;
                auto domain_layout = ComponentFrameLayout::freeze(program->shapes(), domain_types, max_words, error);
                if (!domain_layout) return {};
                Domain domain;
                domain.layout = std::move(domain_layout);
                domain.words.resize(domain.layout->storage().component_words);
                domain.staging.resize(domain.words.size());
                domain.traversal.resize(domain.layout->storage().traversal_words);
                domain.initialized.resize(domain.layout->storage().values);
                domain.destinations.resize(domain.initialized.size());
                const auto domain_index = static_cast<std::uint32_t>(domains.size());
                for (std::uint32_t local = 0; local < unit->global_definitions().size(); ++local) {
                    const auto physical = unit->global_definitions()[local].slot;
                    if (physical >= routes.size() || routes[physical].first != UINT32_MAX) {
                        error="module state package global route is duplicated"; return {};
                    }
                    routes[physical] = {domain_index, local};
                }
                domains.push_back(std::move(domain));
            }
            for (std::size_t physical = 0; physical < routes.size(); ++physical) {
                if (owner_seen[physical] && routes[physical].first == UINT32_MAX) {
                    error="module state package global route is incomplete"; return {};
                }
            }
        }
        return std::shared_ptr<ComponentModuleState>(new ComponentModuleState(std::move(program),std::move(references),std::move(layout),std::move(owner_seen),std::move(domains),std::move(routes)));
    }
    ComponentModuleState(const ComponentModuleState&)=delete;
    ComponentModuleState& operator=(const ComponentModuleState&)=delete;
    bool belongs_to(const CheckedComponentProgram& program,const ComponentReferenceOwner& references) const noexcept {
        return matches(program,references);
    }
    bool accepts_candidate(const CheckedComponentProgram& candidate,
        const ComponentReferenceOwner& references,const CheckedOptimizedGeneration::ModuleProof& proof,
        std::string& error) const {
        error.clear();
        if(!idle(error) || references_.get()!=&references) {
            if(error.empty())error="candidate module requires its original reference owner";
            return false;
        }
        const std::weak_ptr<const void> self=weak_from_this();
        return CheckedOptimizedGeneration::verify_module_proof(proof,*program_,candidate,self,this,error);
    }
    ~ComponentModuleState(){if(thread_!=std::this_thread::get_id() || busy_ || collecting_)std::terminate();}
    class CollectionLease final {
        ComponentModuleState& owner_;
    public:
        explicit CollectionLease(ComponentModuleState& owner):owner_(owner){std::string error;if(!owner.idle(error))throw std::logic_error(error);owner.collecting_=true;}
        CollectionLease(const CollectionLease&)=delete;
        ~CollectionLease(){if(owner_.thread_!=std::this_thread::get_id() || owner_.busy_ || !owner_.collecting_)std::terminate();owner_.collecting_=false;}
    };
    RootSource root_source(const RootSource* parent=nullptr)const noexcept{return {parent,this,enumerate};}
};
} // namespace vj::engine::cpp
