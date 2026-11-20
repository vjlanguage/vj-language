#ifndef VJ_CPP_CANONICAL_ARRAY_NODES_HPP
#define VJ_CPP_CANONICAL_ARRAY_NODES_HPP

#include "vj/checked_type_graph.hpp"

#include <algorithm>
#include <deque>
#include <map>
#include <memory_resource>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace vj::engine::cpp {

// Partition refinement on a deterministic element graph. Records are nominal
// terminals; array extents and nullable edges are observable labels. Reverse
// edges and the smaller-splitter rule avoid repeated whole-graph rescanning.
inline std::pmr::vector<std::uint32_t> canonical_array_nodes(const CheckedTypeGraph& graph,
    std::pmr::memory_resource* scratch = std::pmr::get_default_resource()) {
    const auto nodes = graph.nodes();
    using Label = std::tuple<IRTypeKind, std::size_t, bool, bool>;
    std::pmr::map<Label, std::uint32_t> initial{scratch};
    std::pmr::vector<std::pmr::vector<std::uint32_t>> groups{scratch};
    std::pmr::vector<std::pmr::vector<std::uint32_t>> predecessors(nodes.size(), scratch);
    std::pmr::vector<std::uint32_t> group_of(nodes.size(), scratch), position(nodes.size(), scratch);
    for (std::size_t offset = 0; offset < nodes.size(); ++offset) {
        const auto index = static_cast<std::uint32_t>(offset);
        const auto& node = nodes[index];
        bool nullable = false;
        if (node.kind == IR_TYPE_ARRAY) {
            auto child = node.children[0];
            if (nodes[child].kind == IR_TYPE_NULLABLE) {
                nullable = true;
                child = nodes[child].children[0];
            } else if (nodes[child].kind == IR_TYPE_UNION && nodes[child].children.size() == 2) {
                const auto first = nodes[child].children[0], second = nodes[child].children[1];
                if (nodes[first].kind == IR_TYPE_NULL || nodes[second].kind == IR_TYPE_NULL) {
                    nullable = true;
                    child = nodes[first].kind == IR_TYPE_NULL ? second : first;
                }
            }
            predecessors[child].push_back(index);
        }
        const bool scalar = node.kind == IR_TYPE_VOID || node.kind == IR_TYPE_NULL ||
            node.kind == IR_TYPE_STRING || (node.kind >= IR_TYPE_I1 && node.kind <= IR_TYPE_F64 && node.kind != IR_TYPE_ANY);
        const Label label{node.kind, node.kind == IR_TYPE_ARRAY
            ? (node.array_fixed_length ? node.array_length : 0)
            : (scalar ? 0 : (node.kind == IR_TYPE_STRUCT ? *graph.identity(index) : static_cast<std::size_t>(index) + 1)),
            node.kind == IR_TYPE_ARRAY && node.array_fixed_length, nullable};
        const auto [entry, inserted] = initial.emplace(label, static_cast<std::uint32_t>(groups.size()));
        if (inserted) groups.emplace_back();
        const auto group = entry->second;
        group_of[index] = group;
        position[index] = static_cast<std::uint32_t>(groups[group].size());
        groups[group].push_back(index);
    }
    std::pmr::deque<std::uint32_t> work{scratch};
    std::pmr::vector<bool> queued(groups.size(), true, scratch);
    for (std::size_t group = 0; group < groups.size(); ++group)
        work.push_back(static_cast<std::uint32_t>(group));
    const auto enqueue = [&](std::uint32_t group) {
        if (!queued[group]) { queued[group] = true; work.push_back(group); }
    };
    while (!work.empty()) {
        const auto splitter = work.front();
        work.pop_front();
        queued[splitter] = false;
        std::pmr::unordered_map<std::uint32_t, std::pmr::vector<std::uint32_t>> affected{scratch};
        for (const auto state : groups[splitter])
            for (const auto source : predecessors[state]) affected[group_of[source]].push_back(source);
        for (auto& [old, members] : affected) {
            if (members.size() == groups[old].size()) continue;
            const auto fresh = static_cast<std::uint32_t>(groups.size());
            groups.emplace_back();
            queued.push_back(false);
            groups[fresh].reserve(members.size());
            for (const auto state : members) {
                const auto last = groups[old].back();
                groups[old][position[state]] = last;
                position[last] = position[state];
                groups[old].pop_back();
                group_of[state] = fresh;
                position[state] = static_cast<std::uint32_t>(groups[fresh].size());
                groups[fresh].push_back(state);
            }
            if (queued[old]) enqueue(fresh);
            else enqueue(groups[fresh].size() <= groups[old].size() ? fresh : old);
        }
    }
    std::pmr::vector<std::uint32_t> representatives(nodes.size(), scratch);
    for (const auto& group : groups) {
        const auto first = *std::min_element(group.begin(), group.end());
        for (const auto node : group)
            representatives[node] = nodes[node].kind == IR_TYPE_ARRAY ? first :
                (nodes[node].kind == IR_TYPE_STRUCT ? *graph.identity(node) - 1 : node);
    }
    return representatives;
}

} // namespace vj::engine::cpp
#endif
