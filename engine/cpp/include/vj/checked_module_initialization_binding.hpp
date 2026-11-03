#pragma once

#include "vj/checked_module_initialization.hpp"
#include "vj/component_candidate_memory.hpp"
#include <memory>
#include <memory_resource>
#include <span>
#include <vector>

namespace vj::engine::cpp {

class CheckedStorageUnit;
class CheckedSourceProgram;

// Created only after complete storage units or a sealed source construction
// authenticate every initializer's defining module, never from a caller's order.
class CheckedModuleInitializationBinding final {
    friend class CheckedStorageUnit;
    friend class CheckedSourceProgram;
    std::shared_ptr<ComponentCandidateMemory> memory_owner_;
    CheckedModuleInitializationGraph graph_;
    CheckedModuleOwner root_;
    CheckedFunctionId entry_;
    std::pmr::vector<CheckedFunctionId> bodies_;
    CheckedModuleInitializationBinding(CheckedModuleInitializationGraph graph,CheckedModuleOwner root,
        CheckedFunctionId entry,std::vector<CheckedFunctionId> bodies)
        : graph_(std::move(graph)),root_(root),entry_(entry),bodies_(bodies.begin(),bodies.end()) {}
    CheckedModuleInitializationBinding(CheckedModuleInitializationGraph graph,CheckedModuleOwner root,
        CheckedFunctionId entry,std::span<const CheckedFunctionId> bodies,
        std::shared_ptr<ComponentCandidateMemory> memory = {})
        : memory_owner_(std::move(memory)), graph_(std::move(graph)),root_(root),entry_(entry),
          bodies_(memory_owner_ ? static_cast<std::pmr::memory_resource*>(memory_owner_.get())
                                : std::pmr::get_default_resource()) {
        bodies_.assign(bodies.begin(), bodies.end());
    }
public:
    const CheckedModuleInitializationGraph& graph() const noexcept { return graph_; }
    const CheckedModuleOwner& root() const noexcept { return root_; }
    const CheckedFunctionId& entry() const noexcept { return entry_; }
    bool includes(const CheckedModuleInitializationBinding& retained, std::string& error) const {
        const auto& rows=graph_.modules();
        for (const auto& row:retained.graph_.modules()) {
            const auto found=std::lower_bound(rows.begin(),rows.end(),row.owner.identity,
                [](const auto& candidate,const auto& identity) {return candidate.owner.identity<identity;});
            if (found==rows.end() || *found!=row) {
                error="module graph composition changes retained initialization authority";return false;
            }
        }
        return true;
    }
    bool matches_metadata(const CheckedLinkedProgramMetadata& metadata,std::string& error) const {
        if (graph_.modules().size()!=metadata.module_owners().size() || bodies_.size()!=metadata.bodies().size()) {
            error="storage-bound module graph changes its complete module/body catalog";return false;
        }
        std::unordered_set<CheckedPackageId,CheckedPackageIdHash> packages;
        for (const auto& row:graph_.modules()) {
            const auto* owner=metadata.module_owner(row.owner.identity);
            if (!owner || *owner!=row.owner) {
                error="storage-bound module graph changes its admitted module generation";return false;
            }
            packages.insert(row.owner.package);
        }
        if (packages.size()!=metadata.packages().size()) {
            error="storage-bound module graph changes its package catalog";return false;
        }
        for (const auto& body:bodies_) if (!metadata.contains_body(body)) {
            error="storage-bound module graph changes its complete body identities";return false;
        }
        return true;
    }
};

} // namespace vj::engine::cpp
