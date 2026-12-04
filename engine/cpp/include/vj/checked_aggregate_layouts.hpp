#ifndef VJ_CPP_CHECKED_AGGREGATE_LAYOUTS_HPP
#define VJ_CPP_CHECKED_AGGREGATE_LAYOUTS_HPP

#include "vj/checked_type_graph.hpp"
#include "vj/canonical_array_nodes.hpp"
#include "vj/value_store.hpp"
#include "vj/component_candidate_allocator.hpp"

#include <algorithm>
#include <limits>
#include <new>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace vj::engine::cpp {

// Compilation-owned layout identities and descriptors, independent of a value arena.
// Recursive identities are assigned before their fields and elements.
class CheckedAggregateLayoutPlan final {
public:
    [[nodiscard]] static std::optional<CheckedAggregateLayoutPlan> capture(
        const CheckedTypeGraph& graph, std::string& error,
        std::shared_ptr<ComponentCandidateMemory> memory = {}) {
        error.clear();
        try {
            CheckedAggregateLayoutPlan result{std::move(memory)};
            const auto nodes = graph.nodes();
            if (std::none_of(nodes.begin(), nodes.end(), [](const auto& node) {
                    return node.kind == IR_TYPE_STRUCT || node.kind == IR_TYPE_ARRAY;
                })) return result;
            const auto representatives = canonical_array_nodes(graph,
                result.memory_owner_ ? result.memory_owner_.get() : std::pmr::get_default_resource());
            result.layouts_.resize(nodes.size());
            std::size_t next = 0;
            for (std::size_t index = 0; index < nodes.size(); ++index) {
                if (nodes[index].kind != IR_TYPE_STRUCT && nodes[index].kind != IR_TYPE_ARRAY) continue;
                if (representatives[index] != index) continue;
                if (next == std::numeric_limits<std::uint32_t>::max()) {
                    error = "checked aggregate layouts exceed the identity limit";
                    return std::nullopt;
                }
                result.layouts_[index] = static_cast<std::uint32_t>(++next);
                result.layout_nodes_.push_back(static_cast<std::uint32_t>(index));
            }
            for (std::size_t index = 0; index < nodes.size(); ++index)
                if (nodes[index].kind == IR_TYPE_ARRAY || nodes[index].kind == IR_TYPE_STRUCT)
                    result.layouts_[index] = result.layouts_[representatives[index]];
            std::vector<AggregateLayout, ComponentCandidateAllocator<AggregateLayout>> descriptors{
                ComponentCandidateAllocator<AggregateLayout>{result.memory_owner_}};
            descriptors.reserve(next);
            for (std::size_t index = 0; index < nodes.size(); ++index) {
                const auto& node = nodes[index];
                if (node.kind != IR_TYPE_STRUCT && node.kind != IR_TYPE_ARRAY) continue;
                if (representatives[index] != index) continue;
                std::vector<ValueType, ComponentCandidateAllocator<ValueType>> fields{
                    ComponentCandidateAllocator<ValueType>{result.memory_owner_}};
                fields.reserve(node.children.size());
                std::vector<VariantAlternative, ComponentCandidateAllocator<VariantAlternative>> alternatives{
                    ComponentCandidateAllocator<VariantAlternative>{result.memory_owner_}};
                for (std::size_t edge_index=0; edge_index<node.children.size(); ++edge_index) {
                    auto child = node.children[edge_index];
                    if (node.is_variant && nodes[child].kind == IR_TYPE_VOID) {
                        alternatives.push_back({node.variant_tags[edge_index],std::nullopt}); continue;
                    }
                    bool nullable = false;
                    if (nodes[child].kind == IR_TYPE_NULLABLE) {
                        nullable = true;
                        child = nodes[child].children[0];
                    } else if (nodes[child].kind == IR_TYPE_UNION &&
                               nodes[child].children.size() == 2) {
                        const auto first = nodes[child].children[0];
                        const auto second = nodes[child].children[1];
                        if (nodes[first].kind == IR_TYPE_NULL || nodes[second].kind == IR_TYPE_NULL) {
                            nullable = true;
                            child = nodes[first].kind == IR_TYPE_NULL ? second : first;
                        }
                    }
                    ValueType field{ValueKind::Int};
                    switch (nodes[child].kind) {
                    case IR_TYPE_I1: field.kind = nullable ? ValueKind::NullableBool : ValueKind::Bool; break;
                    case IR_TYPE_I8: case IR_TYPE_I16: case IR_TYPE_I32: case IR_TYPE_I64:
                        field.kind = nullable ? ValueKind::NullableInt : ValueKind::Int; break;
                    case IR_TYPE_F32: case IR_TYPE_F64:
                        field.kind = nullable ? ValueKind::NullableFloat : ValueKind::Float; break;
                    case IR_TYPE_STRING:
                        field.kind = nullable ? ValueKind::NullableString : ValueKind::String;
                        break;
                    case IR_TYPE_BYTES:
                        field.kind = nullable ? ValueKind::NullableBytes : ValueKind::Bytes;
                        break;
                    case IR_TYPE_ANY:
                        field.kind = ValueKind::Any;
                        break;
                    case IR_TYPE_FUNCTION: {
                        if (nullable) {
                            error = "checked nullable callable fields require an explicit optional contract";
                            return std::nullopt;
                        }
                        const auto signature = graph.identity(child);
                        if (!signature) return std::nullopt;
                        field.kind = ValueKind::Function;
                        field.signature = *signature;
                        break;
                    }
                    case IR_TYPE_STRUCT:
                        field.kind = nodes[child].is_variant
                            ? (nullable ? ValueKind::NullableVariant : ValueKind::Variant)
                            : (nullable ? ValueKind::NullableRecord : ValueKind::Record);
                        field.layout = result.layouts_[child];
                        break;
                    case IR_TYPE_ARRAY:
                        field.kind = nullable ? ValueKind::NullableArray : ValueKind::Array;
                        field.layout = result.layouts_[child];
                        break;
                    default:
                        error = "checked aggregate field has an unsupported runtime representation";
                        return std::nullopt;
                    }
                    if (nullable && field.kind != ValueKind::NullableBool && field.kind != ValueKind::NullableInt &&
                                    field.kind != ValueKind::NullableFloat &&
                                    field.kind != ValueKind::NullableString && field.kind != ValueKind::NullableBytes &&
                                    field.kind != ValueKind::NullableRecord && field.kind != ValueKind::NullableArray &&
                                    field.kind != ValueKind::NullableVariant) {
                        error = "checked nullable record field requires a reference representation";
                        return std::nullopt;
                    }
                    if (node.is_variant) alternatives.push_back({node.variant_tags[edge_index],field});
                    else fields.push_back(field);
                }
                descriptors.push_back({node.is_variant ? AggregateKind::Variant :
                    node.kind == IR_TYPE_STRUCT ? AggregateKind::Record : AggregateKind::Array,
                    std::move(fields), node.kind == IR_TYPE_ARRAY && node.array_fixed_length
                        ? std::optional<std::size_t>(node.array_length) : std::nullopt, std::move(alternatives)});
            }
            result.descriptors_ = std::move(descriptors);
            return result;
        } catch (const std::bad_alloc&) {
            error = "out of memory while capturing checked aggregate layouts";
            return std::nullopt;
        }
    }

    [[nodiscard]] std::optional<std::uint32_t> layout(
        std::uint32_t node) const noexcept {
        if (node >= layouts_.size() || layouts_[node] == 0)
            return std::nullopt;
        return layouts_[node];
    }

    [[nodiscard]] std::optional<std::uint32_t> canonical_node(std::uint32_t identity) const noexcept {
        if (!identity || identity>layout_nodes_.size()) return std::nullopt;
        return layout_nodes_[identity-1];
    }

    [[nodiscard]] std::span<const AggregateLayout> descriptors() const noexcept { return descriptors_; }
    [[nodiscard]] std::span<const std::uint32_t> identities() const noexcept { return layouts_; }
    CheckedAggregateLayoutPlan() = default;
    explicit CheckedAggregateLayoutPlan(std::shared_ptr<ComponentCandidateMemory> memory)
        : memory_owner_(std::move(memory)),
          layouts_(ComponentCandidateAllocator<std::uint32_t>{memory_owner_}),
          layout_nodes_(ComponentCandidateAllocator<std::uint32_t>{memory_owner_}),
          descriptors_(ComponentCandidateAllocator<AggregateLayout>{memory_owner_}) {}
private:
    std::shared_ptr<ComponentCandidateMemory> memory_owner_;
    std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>> layouts_;
    std::vector<std::uint32_t, ComponentCandidateAllocator<std::uint32_t>> layout_nodes_;
    std::vector<AggregateLayout, ComponentCandidateAllocator<AggregateLayout>> descriptors_;
};

// Runtime-owned registration of a compilation layout plan. Existing store layouts
// are accounted for once; the plan remains unchanged and can serve other instances.
class CheckedAggregateLayouts final {
public:
    [[nodiscard]] static std::optional<CheckedAggregateLayouts> bind(
        const CheckedTypeGraph& graph, ValueStore& values, std::string& error) {
        auto plan = CheckedAggregateLayoutPlan::capture(graph, error);
        return plan ? bind(*plan, values, error) : std::nullopt;
    }
    class Prepared;
    // Candidate maps are private lowering inputs until the enclosing product
    // publication commits. The value store outlives this preparation.
    [[nodiscard]] static std::unique_ptr<Prepared> prepare(
        const CheckedAggregateLayoutPlan& plan, ValueStore& values, std::string& error);
    [[nodiscard]] static std::optional<CheckedAggregateLayouts> bind(
        const CheckedAggregateLayoutPlan& plan, ValueStore& values, std::string& error);
    [[nodiscard]] std::optional<std::uint32_t> layout(
        std::uint32_t node, const ValueStore& owner) const noexcept {
        if (owner.arena_id() != owner_ || node >= layouts_.size() || layouts_[node] == 0)
            return std::nullopt;
        return layouts_[node];
    }
private:
    std::uint32_t owner_ = 0;
    std::vector<std::uint32_t> layouts_;
};

class CheckedAggregateLayouts::Prepared final {
    friend class CheckedAggregateLayouts;
    CheckedAggregateLayouts bindings_;
    std::unique_ptr<ValueStore::PreparedAggregateLayouts> registration_;
    Prepared() = default;
public:
    ~Prepared() = default;
    [[nodiscard]] const CheckedAggregateLayouts& bindings() const noexcept { return bindings_; }
    void commit() noexcept { registration_->commit(); }
};

inline std::unique_ptr<CheckedAggregateLayouts::Prepared> CheckedAggregateLayouts::prepare(
    const CheckedAggregateLayoutPlan& plan, ValueStore& values, std::string& error) {
    error.clear();
    try {
        const auto base = values.aggregate_layout_count();
        if (!values.arena_id() || base > UINT32_MAX || plan.descriptors().size() > UINT32_MAX - base) {
            error = "checked aggregate layout binding requires a live bounded value owner";
            return nullptr;
        }
        auto result = std::unique_ptr<Prepared>(new Prepared());
        result->bindings_.owner_ = values.arena_id();
        result->bindings_.layouts_.assign(plan.identities().begin(), plan.identities().end());
        for (auto& identity : result->bindings_.layouts_)
            if (identity) identity += static_cast<std::uint32_t>(base);
        std::vector<AggregateLayout> descriptors(plan.descriptors().begin(), plan.descriptors().end());
        for (auto& descriptor : descriptors) {
            for (auto& field : descriptor.members)
                if (field.layout) field.layout += static_cast<std::uint32_t>(base);
            for (auto& alternative : descriptor.alternatives)
                if (alternative.payload && alternative.payload->layout)
                    alternative.payload->layout += static_cast<std::uint32_t>(base);
        }
        result->registration_ = values.prepare_aggregate_layouts(descriptors, error);
        if (!result->registration_) return nullptr;
        return result;
    } catch (const std::bad_alloc&) {
        error = "out of memory while preparing checked aggregate layouts";
        return nullptr;
    }
}

inline std::optional<CheckedAggregateLayouts> CheckedAggregateLayouts::bind(
    const CheckedAggregateLayoutPlan& plan, ValueStore& values, std::string& error) {
    auto prepared = prepare(plan, values, error);
    if (!prepared) return std::nullopt;
    auto bindings = std::move(prepared->bindings_);
    prepared->commit();
    return bindings;
}

} // namespace vj::engine::cpp
#endif
