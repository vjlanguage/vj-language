#pragma once

#include "vj/checked_linked_program.hpp"
#include "vj/component_candidate_allocator.hpp"
#include <memory_resource>
#include <span>

namespace vj::engine::cpp {

// Owned compiler/artifact records. Even modules without executable bodies have
// a row: their ordered imports determine which effects an entry can observe.
struct CheckedModuleInitialization final {
    CheckedModuleOwner owner;
    std::vector<CheckedModuleOwner, ComponentCandidateAllocator<CheckedModuleOwner>> dependencies;
    std::vector<CheckedFunctionId, ComponentCandidateAllocator<CheckedFunctionId>> initializers;
    friend bool operator==(const CheckedModuleInitialization&, const CheckedModuleInitialization&) = default;
};

// Supplied by admitted storage owners, independently of the graph being checked.
// A matching package alone cannot authenticate a function's defining module.
struct CheckedInitializerOwner final {
    CheckedFunctionId function;
    CheckedModuleOwner module;
};

// An immutable, source-independent graph. Admission validates the complete
// retained catalog, while schedule selection visits only a launch root's closure.
class CheckedModuleInitializationGraph final {
    using Identity = std::array<std::uint8_t,32>;
    using EdgeList = std::vector<std::size_t, ComponentCandidateAllocator<std::size_t>>;
    std::shared_ptr<ComponentCandidateMemory> memory_;
    std::vector<CheckedModuleInitialization, ComponentCandidateAllocator<CheckedModuleInitialization>> modules_;
    std::map<Identity,std::size_t,std::less<Identity>,
        ComponentCandidateAllocator<std::pair<const Identity,std::size_t>>> indices_;
    std::vector<EdgeList, ComponentCandidateAllocator<EdgeList>> edges_;

    explicit CheckedModuleInitializationGraph(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_(std::move(memory)), modules_(ComponentCandidateAllocator<CheckedModuleInitialization>{memory_}),
          indices_(std::less<Identity>{}, ComponentCandidateAllocator<std::pair<const Identity,std::size_t>>{memory_}),
          edges_(ComponentCandidateAllocator<EdgeList>{memory_}) {}

    template<class Allocator>
    bool visit(std::size_t root, std::span<std::uint8_t> state,
        std::vector<CheckedFunctionId, Allocator>* output, std::string& error,
        std::pmr::memory_resource* scratch) const {
        if (state[root]==2) return true;
        struct Frame { std::size_t module; std::size_t next; };
        std::pmr::vector<Frame> stack{scratch};stack.reserve(modules_.size());
        state[root]=1;stack.push_back({root,0});
        while (!stack.empty()) {
            auto& frame=stack.back();
            if (frame.next<edges_[frame.module].size()) {
                const auto target=edges_[frame.module][frame.next++];
                if (state[target]==1) {
                    error="module initialization graph contains a cycle";return false;
                }
                if (state[target]==0) {state[target]=1;stack.push_back({target,0});}
            } else {
                if (output) {
                    const auto& own=modules_[frame.module].initializers;
                    output->insert(output->end(),own.begin(),own.end());
                }
                state[frame.module]=2;stack.pop_back();
            }
        }
        return true;
    }

public:
    static constexpr std::size_t maximum_modules=1024;
    static constexpr std::size_t maximum_edges=1048576;
    static constexpr std::size_t maximum_initializers=65536;
    static constexpr std::size_t maximum_observations=1048576;

    static std::optional<CheckedModuleInitializationGraph> admit(
        std::span<const CheckedModuleInitialization> rows,
        std::span<const CheckedInitializerOwner> initializer_owners,
        const CheckedLinkedProgramMetadata& metadata, std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource(),
        std::shared_ptr<ComponentCandidateMemory> retained_memory = {}) {
        error.clear();
        if (retained_memory && retained_memory.get()!=scratch) {
            error="module initialization resource does not match retained owner";return {};
        }
        if (rows.empty() || rows.size()>maximum_observations ||
            initializer_owners.size()>maximum_initializers) {
            error="module initialization catalog exceeds limits or is empty";return {};
        }
        CheckedModuleInitializationGraph graph{retained_memory};
        std::size_t edge_count=0,initializer_count=0;
        for (const auto& row:rows) {
            if (!row.owner.valid() || !metadata.contains_package(row.owner.package)) {
                error="module initialization row has no admitted package owner";return {};
            }
            const auto* witness=metadata.module_owner(row.owner.identity);
            if (!witness || *witness!=row.owner) {
                error="module initialization row differs from admitted module generation";return {};
            }
            if (row.dependencies.size()>maximum_edges-edge_count ||
                row.initializers.size()>maximum_observations-initializer_count) {
                error="module initialization observations exceed limits";return {};
            }
            edge_count+=row.dependencies.size();initializer_count+=row.initializers.size();
            const auto found=graph.indices_.find(row.owner.identity);
            if (found!=graph.indices_.end()) {
                if (graph.modules_[found->second]!=row) {
                    error="module initialization rows conflict";return {};
                }
                continue;
            }
            if (graph.modules_.size()>=maximum_modules) {
                error="module initialization catalog exceeds module limit";return {};
            }
            graph.indices_.emplace(row.owner.identity,graph.modules_.size());
            graph.modules_.push_back({row.owner,
                {row.dependencies.begin(),row.dependencies.end(),ComponentCandidateAllocator<CheckedModuleOwner>{retained_memory}},
                {row.initializers.begin(),row.initializers.end(),ComponentCandidateAllocator<CheckedFunctionId>{retained_memory}}});
        }
        if (graph.modules_.size()!=metadata.module_owners().size()) {
            error="module initialization graph does not cover admitted modules";return {};
        }
        // Physical record order never determines evaluation order. Canonicalize
        // it for transport, then resolve ordered edges into private dense slots.
        std::sort(graph.modules_.begin(),graph.modules_.end(),[](const auto& a,const auto& b) {
            return a.owner.identity<b.owner.identity;
        });
        for (std::size_t i=0;i<graph.modules_.size();++i) graph.indices_.at(graph.modules_[i].owner.identity)=i;
        std::pmr::unordered_map<CheckedFunctionId,CheckedModuleOwner,CheckedFunctionIdHash> authority{scratch};
        for (const auto& item:initializer_owners) {
            const auto owner=graph.indices_.find(item.module.identity);
            if (owner==graph.indices_.end() || graph.modules_[owner->second].owner!=item.module ||
                item.function.package!=item.module.package || !metadata.contains_body(item.function) ||
                !authority.emplace(item.function,item.module).second) {
                error="initializer has no unique admitted storage/module owner";return {};
            }
        }
        std::pmr::unordered_set<CheckedFunctionId,CheckedFunctionIdHash> observed{scratch};
        graph.edges_.reserve(graph.modules_.size());
        for (std::size_t i=0;i<graph.modules_.size();++i)
            graph.edges_.emplace_back(ComponentCandidateAllocator<std::size_t>{retained_memory});
        for (std::size_t i=0;i<graph.modules_.size();++i) {
            const auto& row=graph.modules_[i];
            for (const auto& dependency:row.dependencies) {
                const auto found=graph.indices_.find(dependency.identity);
                if (found==graph.indices_.end() || graph.modules_[found->second].owner!=dependency) {
                    error="module initialization dependency is absent or has conflicting ownership";return {};
                }
                graph.edges_[i].push_back(found->second);
            }
            for (const auto& function:row.initializers) {
                const auto found=authority.find(function);
                if (found==authority.end() || found->second!=row.owner || !observed.insert(function).second) {
                    error="initializer graph has a foreign, duplicated or unowned initializer";return {};
                }
            }
        }
        if (observed.size()!=authority.size()) {
            error="initializer graph omits admitted initializers";return {};
        }
        std::pmr::vector<std::uint8_t> state(graph.modules_.size(),0,scratch);
        for (std::size_t i=0;i<graph.modules_.size();++i)
            if (!graph.visit(i,state,static_cast<std::vector<CheckedFunctionId>*>(nullptr),error,scratch)) return {};
        return graph;
    }

    const auto& modules() const noexcept { return modules_; }

    bool reaches(const CheckedModuleOwner& root,const CheckedModuleOwner& module,std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) const {
        error.clear();
        const auto from=indices_.find(root.identity),to=indices_.find(module.identity);
        if (from==indices_.end() || to==indices_.end() ||
            modules_[from->second].owner!=root || modules_[to->second].owner!=module) {
            error="initialization reachability requires exact admitted module witnesses";return false;
        }
        std::pmr::vector<std::uint8_t> state(modules_.size(),0,scratch);
        if (!visit(from->second,state,static_cast<std::vector<CheckedFunctionId>*>(nullptr),error,scratch)) return false;
        return state[to->second]==2;
    }

    template<class Allocator>
    std::optional<std::vector<CheckedFunctionId, Allocator>> schedule_with_allocator(
        const CheckedModuleOwner& root, std::string& error,
        std::pmr::memory_resource* scratch, Allocator allocator) const {
        error.clear();
        const auto found=indices_.find(root.identity);
        if (found==indices_.end() || modules_[found->second].owner!=root) {
            error="initialization launch root is absent or has conflicting ownership";return {};
        }
        std::pmr::vector<std::uint8_t> state(modules_.size(),0,scratch);
        std::vector<CheckedFunctionId, Allocator> order{allocator};
        if (!visit(found->second,state,&order,error,scratch)) return {};
        return order;
    }

    std::optional<std::pmr::vector<CheckedFunctionId>> schedule_candidate(
        const CheckedModuleOwner& root, std::string& error, std::pmr::memory_resource* scratch) const {
        return schedule_with_allocator(root,error,scratch,std::pmr::polymorphic_allocator<CheckedFunctionId>{scratch});
    }

    std::optional<std::vector<CheckedFunctionId>> schedule(
        const CheckedModuleOwner& root, std::string& error,
        std::pmr::memory_resource* scratch = std::pmr::new_delete_resource()) const {
        return schedule_with_allocator(root,error,scratch,std::allocator<CheckedFunctionId>{});
    }

};

} // namespace vj::engine::cpp
