#pragma once

#include "vj/checked_type_graph.hpp"
#include <map>
#include <span>
#include <tuple>

namespace vj::engine::cpp {

using CheckedTypeGraphRemapRow = std::vector<std::uint32_t,
    ComponentCandidateAllocator<std::uint32_t>>;
using CheckedTypeGraphRemaps = std::vector<CheckedTypeGraphRemapRow,
    ComponentCandidateAllocator<CheckedTypeGraphRemapRow>>;
using CheckedTypePathRelocations = std::map<std::string, std::string>;

struct CheckedTypeGraphLinkResult final {
    CheckedTypeGraph graph;
    CheckedTypeGraphRemaps remaps;
};

// Rebase package-local type words into one owned graph. The operation keeps
// package-local nominal identities distinct; a later nominal linker may unify
// only identities explicitly proven equal by package/interface rules.
class CheckedTypeGraphLinker final {
public:
    static std::optional<CheckedTypeGraphLinkResult> link(
        std::span<const CheckedTypeGraph* const> inputs, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> candidate_memory = {},
        std::span<const CheckedTypePathRelocations* const> path_relocations = {}) {
        error.clear();
        if (inputs.empty()) { error = "type graph link requires at least one package"; return std::nullopt; }
        if (!path_relocations.empty() && path_relocations.size() != inputs.size()) {
            error = "type graph relocation table does not match its package inputs"; return std::nullopt;
        }
        CheckedTypeGraph::OwnedNodeVector nodes{
            ComponentCandidateAllocator<CheckedTypeNode>{candidate_memory}};
        CheckedTypeGraph::OwnedRootVector roots{
            ComponentCandidateAllocator<std::uint32_t>{candidate_memory}};
        CheckedTypeGraphRemaps remaps{
            ComponentCandidateAllocator<CheckedTypeGraphRemapRow>{candidate_memory}};
        using StableNominalKey = std::tuple<std::pmr::string, std::pmr::string, std::size_t>;
        auto* resource = candidate_memory
            ? static_cast<std::pmr::memory_resource*>(candidate_memory.get())
            : std::pmr::get_default_resource();
        std::pmr::map<StableNominalKey, std::uint32_t> stable_nominals{resource};
        const auto relocated_path = [&](std::size_t input_index,
                                        std::string_view path) -> std::pmr::string {
            const auto* mapping = path_relocations.empty() ? nullptr : path_relocations[input_index];
            if (mapping) {
                const auto found = mapping->find(std::string(path));
                if (found != mapping->end()) return std::pmr::string(found->second, resource);
            }
            return std::pmr::string(path, resource);
        };
        for (std::size_t input_index = 0; input_index < inputs.size(); ++input_index) {
            const auto* input = inputs[input_index];
            if (!input) { error = "type graph link contains an invalid package graph"; return std::nullopt; }
            for (const auto& node : input->nodes())
                if (node.nominal_declaration_id && node.nominal_alternative == UINT32_MAX &&
                    node.has_declaration_offset &&
                    !node.defining_module.empty() && !node.name.empty())
                    stable_nominals.emplace(StableNominalKey{
                        relocated_path(input_index, node.defining_module),
                        std::pmr::string{node.name, resource}, node.declaration_offset}, 0);
        }
        std::uint32_t stable_id = 0;
        for (auto& [key, id] : stable_nominals) id = ++stable_id;
        std::uint32_t nominal_base = stable_id;
        for (std::size_t input_index = 0; input_index < inputs.size(); ++input_index) {
            const auto* input = inputs[input_index];
            if (!input || input->nodes().size() > UINT32_MAX - nodes.size()) {
                error = "type graph link contains an invalid package graph"; return std::nullopt;
            }
            const auto base = static_cast<std::uint32_t>(nodes.size());
            std::pmr::map<std::uint32_t, std::uint32_t> nominal_ids{resource};
            for (const auto& node : input->nodes()) {
                if (!node.nominal_declaration_id || node.nominal_alternative != UINT32_MAX ||
                    !node.has_declaration_offset || node.defining_module.empty() || node.name.empty()) continue;
                const StableNominalKey key{relocated_path(input_index, node.defining_module),
                    std::pmr::string{node.name, resource}, node.declaration_offset};
                const auto found = stable_nominals.find(key);
                if (found == stable_nominals.end()) {
                    error = "type graph link lost a stable nominal declaration"; return std::nullopt;
                }
                nominal_ids.emplace(node.nominal_declaration_id, found->second);
            }
            CheckedTypeGraphRemapRow remap(input->nodes().size(),
                ComponentCandidateAllocator<std::uint32_t>{candidate_memory});
            for (std::size_t index = 0; index < input->nodes().size(); ++index)
                remap[index] = base + static_cast<std::uint32_t>(index);
            for (const auto& source : input->nodes()) {
                CheckedTypeNode node{resource};
                node = source;
                if (!node.defining_module.empty())
                    node.defining_module = relocated_path(input_index, node.defining_module);
                // Authenticated source declarations use a stable identity
                // across packages. Package-local IDs are only a fallback for
                // records without declaration provenance; rebasing those IDs
                // keeps unrelated internal records isolated.
                if (node.nominal_declaration_id) {
                    if (const auto found = nominal_ids.find(node.nominal_declaration_id);
                        found != nominal_ids.end()) {
                        node.nominal_declaration_id = found->second;
                    } else {
                        if (node.nominal_declaration_id > UINT32_MAX - nominal_base) {
                            error = "type graph link nominal declaration identity overflow"; return std::nullopt;
                        }
                        node.nominal_declaration_id += nominal_base;
                    }
                }
                const auto rebase = [&](auto& edges) {
                    for (auto& edge : edges) {
                        if (edge >= remap.size()) return false;
                        edge = remap[edge];
                    }
                    return true;
                };
                if (!rebase(node.children) || !rebase(node.nominal_arguments)) {
                    error = "type graph link found an out-of-range child edge"; return std::nullopt;
                }
                nodes.push_back(std::move(node));
            }
            for (const auto root : input->roots()) {
                if (root >= remap.size()) { error = "type graph link found an invalid root"; return std::nullopt; }
                roots.push_back(remap[root]);
            }
            remaps.push_back(std::move(remap));
            std::uint32_t package_nominal_max = 0;
            for (const auto& node : input->nodes())
                if (!nominal_ids.contains(node.nominal_declaration_id))
                    package_nominal_max = std::max(package_nominal_max, node.nominal_declaration_id);
            if (package_nominal_max > UINT32_MAX - nominal_base) {
                error = "type graph link nominal declaration space overflow"; return std::nullopt;
            }
            nominal_base += package_nominal_max;
        }
        std::optional<CheckedTypeGraph> graph;
        if (candidate_memory) {
            graph = CheckedTypeGraph::admit_owned(std::move(nodes), std::move(roots), candidate_memory, error);
        } else {
            std::vector<CheckedTypeNode> ordinary_nodes;
            ordinary_nodes.reserve(nodes.size());
            for (auto& node : nodes) ordinary_nodes.push_back(std::move(node));
            graph = CheckedTypeGraph::admit_owned(std::move(ordinary_nodes),
                std::vector<std::uint32_t>{roots.begin(), roots.end()}, error);
        }
        if (!graph) return std::nullopt;

        return CheckedTypeGraphLinkResult{std::move(*graph), std::move(remaps)};
    }
};

} // namespace vj::engine::cpp
