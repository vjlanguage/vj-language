#pragma once

#include "vj/checked_type_graph.hpp"
#include <map>
#include <span>
#include <tuple>

namespace vj::engine::cpp {

struct CheckedTypeGraphLinkResult final {
    CheckedTypeGraph graph;
    std::vector<std::vector<std::uint32_t>> remaps;
};

// Rebase package-local type words into one owned graph. The operation keeps
// package-local nominal identities distinct; a later nominal linker may unify
// only identities explicitly proven equal by package/interface rules.
class CheckedTypeGraphLinker final {
public:
    static std::optional<CheckedTypeGraphLinkResult> link(
        std::span<const CheckedTypeGraph* const> inputs, std::string& error) {
        error.clear();
        if (inputs.empty()) { error = "type graph link requires at least one package"; return std::nullopt; }
        std::vector<CheckedTypeNode> nodes;
        std::vector<std::uint32_t> roots;
        std::vector<std::vector<std::uint32_t>> remaps;
        using StableNominalKey = std::tuple<std::string, std::string, std::size_t>;
        std::map<StableNominalKey, std::uint32_t> stable_nominals;
        for (const auto* input : inputs) {
            if (!input) { error = "type graph link contains an invalid package graph"; return std::nullopt; }
            for (const auto& node : input->nodes())
                if (node.nominal_declaration_id && node.has_declaration_offset &&
                    !node.defining_module.empty() && !node.name.empty())
                    stable_nominals.emplace(
                        StableNominalKey{node.defining_module, node.name, node.declaration_offset}, 0);
        }
        std::uint32_t stable_id = 0;
        for (auto& [key, id] : stable_nominals) id = ++stable_id;
        std::uint32_t nominal_base = stable_id;
        for (const auto* input : inputs) {
            if (!input || input->nodes().size() > UINT32_MAX - nodes.size()) {
                error = "type graph link contains an invalid package graph"; return std::nullopt;
            }
            const auto base = static_cast<std::uint32_t>(nodes.size());
            std::vector<std::uint32_t> remap(input->nodes().size());
            for (std::size_t index = 0; index < input->nodes().size(); ++index)
                remap[index] = base + static_cast<std::uint32_t>(index);
            for (const auto& source : input->nodes()) {
                auto node = source;
                // Authenticated source declarations use a stable identity
                // across packages. Package-local IDs are only a fallback for
                // records without declaration provenance; rebasing those IDs
                // keeps unrelated internal records isolated.
                if (node.nominal_declaration_id) {
                    if (node.has_declaration_offset && !node.defining_module.empty() && !node.name.empty()) {
                        const StableNominalKey key{node.defining_module, node.name, node.declaration_offset};
                        const auto found = stable_nominals.find(key);
                        if (found == stable_nominals.end()) {
                            error = "type graph link lost a stable nominal declaration"; return std::nullopt;
                        }
                        node.nominal_declaration_id = found->second;
                    } else {
                        if (node.nominal_declaration_id > UINT32_MAX - nominal_base) {
                            error = "type graph link nominal declaration identity overflow"; return std::nullopt;
                        }
                        node.nominal_declaration_id += nominal_base;
                    }
                }
                const auto rebase = [&](std::vector<std::uint32_t>& edges) {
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
                if (!(node.has_declaration_offset && !node.defining_module.empty() && !node.name.empty()))
                    package_nominal_max = std::max(package_nominal_max, node.nominal_declaration_id);
            if (package_nominal_max > UINT32_MAX - nominal_base) {
                error = "type graph link nominal declaration space overflow"; return std::nullopt;
            }
            nominal_base += package_nominal_max;
        }
        auto graph = CheckedTypeGraph::admit_owned(std::move(nodes), std::move(roots), error);
        if (!graph) return std::nullopt;

        return CheckedTypeGraphLinkResult{std::move(*graph), std::move(remaps)};
    }
};

} // namespace vj::engine::cpp
