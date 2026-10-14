#ifndef VJ_SESSION_TYPE_CATALOGUE_HPP
#define VJ_SESSION_TYPE_CATALOGUE_HPP

#include "vj/checked_type_graph.hpp"
#include <memory>
#include <set>

namespace vj::engine::cpp {

// One session owns this catalogue and outlives every pending admission. Nominal
// tokens identify checked declarations, not names or local nodes. Generic
// arguments and synthetic enum alternatives distinguish their instantiations.
// The frontend must authenticate those tokens within the same session.
class SessionTypeCatalogue final {
    using Key = std::tuple<IRTypeKind, std::size_t, bool, bool, std::size_t,
                           std::size_t, std::uint64_t, std::uint32_t>;
    struct Less {
        bool operator()(const Key& a, const Key& b) const noexcept { return a < b; }
    };
    struct Record {
        CheckedTypeNode node;
        std::uint64_t nominal = 0;
    };
    using Index = std::map<Key, std::vector<std::uint32_t>, Less>;
    std::vector<std::unique_ptr<Record>> records_;
    Index index_;
    using ExactKey = std::pair<Key, std::vector<std::uint32_t>>;
    struct ExactLess {
        bool operator()(const ExactKey& a, const ExactKey& b) const noexcept {
            if (a.first != b.first) return a.first < b.first;
            return std::lexicographical_compare(a.second.begin(), a.second.end(),
                                                b.second.begin(), b.second.end());
        }
    };
    using ExactIndex = std::map<ExactKey, std::uint32_t, ExactLess>;
    ExactIndex exact_;
    using NominalKey = std::pair<std::uint64_t, std::uint32_t>;
    using Nominals = std::map<NominalKey, std::vector<std::uint32_t>>;
    Nominals nominals_;
    bool preparing_ = false;

    static Key key(const CheckedTypeNode& node, std::uint64_t nominal) noexcept {
        return {node.kind, node.array_fixed_length ? node.array_length : 0,
                node.array_fixed_length, node.variadic, node.children.size(),
                node.nominal_arguments.size(), nominal, nominal ? node.nominal_alternative : UINT32_MAX};
    }
    static bool label_equal(const CheckedTypeNode& a, std::uint64_t an,
                            const CheckedTypeNode& b, std::uint64_t bn) noexcept {
        if (key(a, an) != key(b, bn)) return false;
        // Structural equivalence follows the checked graph's ordered edges.
        // Nominal definitions additionally freeze their executable schema.
        return !an || (a.field_names == b.field_names && a.is_variant == b.is_variant &&
                       a.variant_tags == b.variant_tags);
    }
    bool equivalent(std::span<const CheckedTypeNode> nodes,
                    std::span<const std::uint64_t> nominal,
                    std::uint32_t left, std::uint32_t right, bool accepted, bool schema = true) const {
        std::vector<std::pair<std::uint32_t, std::uint32_t>> work{{left, right}};
        std::set<std::pair<std::uint32_t, std::uint32_t>> visited;
        while (!work.empty()) {
            const auto pair = work.back(); work.pop_back();
            if (!visited.insert(pair).second) continue;
            const auto& a = nodes[pair.first];
            const auto& b = accepted ? records_[pair.second - 1]->node : nodes[pair.second];
            const auto bn = accepted ? records_[pair.second - 1]->nominal : nominal[pair.second];
            const auto an = nominal[pair.first];
            if (!schema && (an || bn)) {
                // Nominal identity depends on its declaration and arguments;
                // field schemas are validated separately after ID assignment.
                if (a.kind != b.kind || an != bn ||
                    a.nominal_alternative != b.nominal_alternative ||
                    a.nominal_arguments.size() != b.nominal_arguments.size()) return false;
            } else {
                if (!label_equal(a, an, b, bn)) return false;
                for (std::size_t i = 0; i < a.children.size(); ++i)
                    work.emplace_back(a.children[i], b.children[i]);
            }
            for (std::size_t i = 0; i < a.nominal_arguments.size(); ++i)
                work.emplace_back(a.nominal_arguments[i], b.nominal_arguments[i]);
        }
        return true;
    }
public:
    SessionTypeCatalogue() = default;
    SessionTypeCatalogue(const SessionTypeCatalogue&) = delete;
    SessionTypeCatalogue& operator=(const SessionTypeCatalogue&) = delete;
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    // Returned records remain pinned until catalogue destruction.
    [[nodiscard]] const CheckedTypeNode* node(std::uint32_t id) const noexcept {
        return id && id <= records_.size() ? &records_[id - 1]->node : nullptr;
    }
    class Prepared final {
        friend class SessionTypeCatalogue;
        SessionTypeCatalogue& owner_;
        const CheckedTypeGraph* graph_;
        std::vector<std::unique_ptr<Record>> tail_;
        Index additions_;
        ExactIndex exact_;
        Nominals nominals_;
        std::vector<std::uint32_t> ids_;
        bool committed_ = false;
        explicit Prepared(SessionTypeCatalogue& owner, const CheckedTypeGraph& graph)
            : owner_(owner), graph_(&graph) { owner_.preparing_ = true; }
    public:
        Prepared(const Prepared&) = delete;
        Prepared& operator=(const Prepared&) = delete;
        ~Prepared() { if (!committed_) owner_.preparing_ = false; }
        [[nodiscard]] std::span<const std::uint32_t> identities() const noexcept { return ids_; }
        // Consumers must use the same live graph and session that issued this lease.
        [[nodiscard]] std::optional<std::span<const std::uint32_t>> identities_for(
            const CheckedTypeGraph& graph, const SessionTypeCatalogue& owner) const noexcept {
            if (&owner != &owner_ || &graph != graph_) return std::nullopt;
            return ids_;
        }
        // All storage is reserved during prepare. No code or callbacks run here.
        void commit() noexcept {
            if (committed_) return;
            for (auto& record : tail_) owner_.records_.push_back(std::move(record));
            for (auto it = additions_.begin(); it != additions_.end();) {
                const auto found = owner_.index_.find(it->first);
                if (found != owner_.index_.end()) {
                    found->second.insert(found->second.end(), it->second.begin(), it->second.end());
                    it = additions_.erase(it);
                } else ++it;
            }
            owner_.index_.merge(additions_);
            owner_.exact_.merge(exact_);
            for (auto it = nominals_.begin(); it != nominals_.end();) {
                const auto found = owner_.nominals_.find(it->first);
                if (found != owner_.nominals_.end()) {
                    found->second.insert(found->second.end(), it->second.begin(), it->second.end());
                    it = nominals_.erase(it);
                } else ++it;
            }
            owner_.nominals_.merge(nominals_);
            owner_.preparing_ = false;
            committed_ = true;
        }
    };
    [[nodiscard]] std::unique_ptr<Prepared> prepare(const CheckedTypeGraph& graph,
        std::span<const std::uint64_t> nominal, std::string& error) {
        error.clear();
        const auto nodes = graph.nodes();
        if (preparing_ || nominal.size() != nodes.size()) {
            error = "type admission requires an idle owner and complete nominal tokens"; return nullptr;
        }
        try {
            auto candidate = std::unique_ptr<Prepared>(new Prepared(*this, graph));
            candidate->ids_.resize(nodes.size());
            Index local;
            Nominals local_nominals;
            std::vector<std::uint32_t> representatives;
            for (std::size_t i = 0; i < nodes.size(); ++i) {
                if ((nodes[i].kind == IR_TYPE_STRUCT) != (nominal[i] != 0)) {
                    error = "nominal tokens must identify exactly the checked record nodes"; return nullptr;
                }
                for (auto child : nodes[i].children) if (child >= nodes.size()) {
                    error = "type admission has an invalid child edge"; return nullptr;
                }
                for (auto child : nodes[i].nominal_arguments) if (child >= nodes.size()) {
                    error = "type admission has an invalid nominal argument"; return nullptr;
                }
            }
            const auto allocate_id = [&](std::uint32_t i) {
                if (records_.size() + representatives.size() >= UINT32_MAX) return false;
                candidate->ids_[i] = static_cast<std::uint32_t>(records_.size() + representatives.size() + 1);
                representatives.push_back(i);
                return true;
            };
            // A declaration can have several generic instantiations. Compare
            // argument graphs without expanding nominal field schemas, then
            // freeze each instantiation's schema after all edges have IDs.
            for (std::uint32_t i = 0; i < nodes.size(); ++i) if (nominal[i]) {
                const NominalKey anchor{nominal[i], nodes[i].nominal_alternative};
                if (const auto found = nominals_.find(anchor); found != nominals_.end())
                    for (const auto id : found->second)
                        if (equivalent(nodes, nominal, i, id, true, false)) {
                            candidate->ids_[i] = id; break;
                        }
                if (!candidate->ids_[i])
                    if (const auto found = local_nominals.find(anchor); found != local_nominals.end())
                        for (const auto other : found->second)
                            if (equivalent(nodes, nominal, i, other, false, false)) {
                                candidate->ids_[i] = candidate->ids_[other]; break;
                            }
                if (!candidate->ids_[i]) {
                    if (!allocate_id(i)) { error = "session type catalogue exceeds the identity limit"; return nullptr; }
                    local_nominals[anchor].push_back(i);
                    candidate->nominals_[anchor].push_back(candidate->ids_[i]);
                }
            }
            std::vector<std::uint32_t> canonical(nodes.size());
            for (std::uint32_t i = 0; i < nodes.size(); ++i) {
                const auto captured = graph.identity(i);
                if (!captured) { error = "type admission lacks a checked equivalence identity"; return nullptr; }
                canonical[i] = *captured - 1;
            }
            // Iterative Kosaraju decomposition of the structural quotient.
            // Edges point to dependencies; process components in reverse order.
            std::vector<std::vector<std::uint32_t>> edges(nodes.size()), reverse(nodes.size());
            for (std::uint32_t i = 0; i < nodes.size(); ++i) if (!nominal[i] && canonical[i] == i) {
                const auto add_edge = [&](std::uint32_t child) {
                    child = canonical[child];
                    if (!nominal[child]) { edges[i].push_back(child); reverse[child].push_back(i); }
                };
                for (auto child : nodes[i].children) add_edge(child);
                for (auto child : nodes[i].nominal_arguments) add_edge(child);
            }
            std::vector<std::uint8_t> visited(nodes.size());
            std::vector<std::uint32_t> finished;
            std::vector<std::pair<std::uint32_t, std::size_t>> stack;
            for (std::uint32_t i = 0; i < nodes.size(); ++i) if (!nominal[i] && canonical[i] == i && !visited[i]) {
                visited[i] = 1; stack.emplace_back(i, 0);
                while (!stack.empty()) {
                    auto& frame = stack.back();
                    if (frame.second == edges[frame.first].size()) {
                        finished.push_back(frame.first); stack.pop_back(); continue;
                    }
                    const auto child = edges[frame.first][frame.second++];
                    if (!visited[child]) { visited[child] = 1; stack.emplace_back(child, 0); }
                }
            }
            std::fill(visited.begin(), visited.end(), 0);
            std::vector<std::vector<std::uint32_t>> components;
            std::vector<std::uint32_t> work;
            for (auto it = finished.rbegin(); it != finished.rend(); ++it) if (!visited[*it]) {
                components.emplace_back(); visited[*it] = 1; work.push_back(*it);
                while (!work.empty()) {
                    const auto node = work.back(); work.pop_back(); components.back().push_back(node);
                    for (auto parent : reverse[node]) if (!visited[parent]) { visited[parent] = 1; work.push_back(parent); }
                }
            }
            const auto exact_key = [&](std::uint32_t i) {
                ExactKey result{key(nodes[i], 0), {}};
                result.second.reserve(nodes[i].children.size() + nodes[i].nominal_arguments.size());
                for (auto child : nodes[i].children) result.second.push_back(candidate->ids_[canonical[child]]);
                for (auto child : nodes[i].nominal_arguments) result.second.push_back(candidate->ids_[canonical[child]]);
                return result;
            };
            for (auto component = components.rbegin(); component != components.rend(); ++component) {
                const bool recursive = component->size() > 1 ||
                    std::find(edges[component->front()].begin(), edges[component->front()].end(),
                              component->front()) != edges[component->front()].end();
                for (auto i : *component) {
                    const auto shape = key(nodes[i], 0);
                    if (!recursive) {
                        auto signature = exact_key(i);
                        if (const auto found = exact_.find(signature); found != exact_.end())
                            candidate->ids_[i] = found->second;
                        else if (const auto found = candidate->exact_.find(signature); found != candidate->exact_.end())
                            candidate->ids_[i] = found->second;
                        else {
                            if (!allocate_id(i)) { error = "session type catalogue exceeds the identity limit"; return nullptr; }
                            candidate->exact_.emplace(std::move(signature), candidate->ids_[i]);
                            // Do not put DAG types in recursive search buckets.
                            // Finite unrollings that denote an accepted recursive
                            // type already reuse its exact child-ID key here.
                        }
                    } else {
                        // Only genuinely recursive components require coinductive
                        // pair comparison. Acyclic types use complete child IDs.
                        if (const auto found = index_.find(shape); found != index_.end())
                            for (auto id : found->second) if (equivalent(nodes, nominal, i, id, true)) {
                                candidate->ids_[i] = id; break;
                            }
                        if (!candidate->ids_[i]) if (const auto found = local.find(shape); found != local.end())
                            for (auto other : found->second) if (equivalent(nodes, nominal, i, other, false)) {
                                candidate->ids_[i] = candidate->ids_[other]; break;
                            }
                        if (!candidate->ids_[i]) {
                            if (!allocate_id(i)) { error = "session type catalogue exceeds the identity limit"; return nullptr; }
                            candidate->additions_[shape].push_back(candidate->ids_[i]); local[shape].push_back(i);
                        }
                    }
                }
                if (recursive) for (auto i : *component)
                    candidate->exact_.emplace(exact_key(i), candidate->ids_[i]);
            }
            for (std::uint32_t i = 0; i < nodes.size(); ++i) if (!nominal[i])
                candidate->ids_[i] = candidate->ids_[canonical[i]];
            // A declaration/alternative/argument identity fixes one executable
            // schema. Local discovery order never determines that identity.
            for (std::uint32_t i = 0; i < nodes.size(); ++i) if (nominal[i]) {
                const auto id = candidate->ids_[i];
                const bool old = id <= records_.size();
                const auto source = old ? 0 : representatives[id - records_.size() - 1];
                const auto& frozen = old ? records_[id - 1]->node : nodes[source];
                bool same = label_equal(nodes[i], nominal[i], frozen, nominal[i]);
                const auto compare_edges = [&](const auto& current, const auto& previous) {
                    if (current.size() != previous.size()) return false;
                    for (std::size_t edge = 0; edge < current.size(); ++edge)
                        if (candidate->ids_[current[edge]] != (old ? previous[edge] : candidate->ids_[previous[edge]])) return false;
                    return true;
                };
                same = same && compare_edges(nodes[i].children, frozen.children) &&
                    compare_edges(nodes[i].nominal_arguments, frozen.nominal_arguments);
                if (!same) {
                    error = old ? "accepted nominal type schema changed" : "candidate nominal definitions disagree";
                    return nullptr;
                }
            }
            for (auto source : representatives) {
                auto record = std::make_unique<Record>(Record{nodes[source], nominal[source]});
                for (auto& edge : record->node.children) edge = candidate->ids_[edge];
                for (auto& edge : record->node.nominal_arguments) edge = candidate->ids_[edge];
                candidate->tail_.push_back(std::move(record));
            }
            const auto total = records_.size() + candidate->tail_.size();
            if (total > records_.capacity()) records_.reserve(std::max(total, records_.capacity() <=
                records_.max_size() / 2 ? records_.capacity() * 2 : records_.max_size()));
            for (const auto& [shape, ids] : candidate->additions_)
                if (const auto found = index_.find(shape); found != index_.end()) {
                    const auto size = found->second.size() + ids.size();
                    if (size > found->second.capacity()) found->second.reserve(std::max(size,
                        found->second.capacity() <= found->second.max_size() / 2 ?
                        found->second.capacity() * 2 : found->second.max_size()));
                }
            for (const auto& [anchor, ids] : candidate->nominals_)
                if (const auto found = nominals_.find(anchor); found != nominals_.end()) {
                    const auto size = found->second.size() + ids.size();
                    if (size > found->second.capacity()) found->second.reserve(std::max(size,
                        found->second.capacity() <= found->second.max_size() / 2 ?
                        found->second.capacity() * 2 : found->second.max_size()));
                }
            return candidate;
        } catch (const std::bad_alloc&) {
            error = "out of memory while preparing session type admission"; return nullptr;
        }
    }
};
} // namespace vj::engine::cpp
#endif
