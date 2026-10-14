#ifndef VJ_SESSION_AGGREGATE_LAYOUTS_HPP
#define VJ_SESSION_AGGREGATE_LAYOUTS_HPP

#include "vj/checked_aggregate_layouts.hpp"
#include "vj/session_type_catalogue.hpp"

namespace vj::engine::cpp {

// Serialized session owner. Types, values and candidate graphs outlive their
// leases. Layout preparation consumes the type lease only after success; its
// commit publishes both catalogues, so abandoned type IDs cannot become layouts.
class SessionAggregateLayouts final {
    SessionTypeCatalogue& types_;
    ValueStore& values_;
    std::map<std::uint32_t, std::uint32_t> accepted_;
    bool preparing_ = false;
public:
    SessionAggregateLayouts(SessionTypeCatalogue& types, ValueStore& values)
        : types_(types), values_(values) {}
    SessionAggregateLayouts(const SessionAggregateLayouts&) = delete;
    SessionAggregateLayouts& operator=(const SessionAggregateLayouts&) = delete;
    [[nodiscard]] SessionTypeCatalogue& type_catalogue() const noexcept { return types_; }
    [[nodiscard]] ValueStore& values() const noexcept { return values_; }
    class Prepared final {
        friend class SessionAggregateLayouts;
        SessionAggregateLayouts& owner_;
        std::unique_ptr<SessionTypeCatalogue::Prepared> types_;
        std::map<std::uint32_t, std::uint32_t> additions_;
        std::vector<std::uint32_t> bindings_;
        std::unique_ptr<ValueStore::PreparedAggregateLayouts> registration_;
        bool committed_ = false;
        explicit Prepared(SessionAggregateLayouts& owner) : owner_(owner) {
            owner_.preparing_ = true;
        }
    public:
        Prepared(const Prepared&) = delete;
        Prepared& operator=(const Prepared&) = delete;
        ~Prepared() { if (!committed_) owner_.preparing_ = false; }
        [[nodiscard]] std::span<const std::uint32_t> type_identities() const noexcept {
            return types_->identities();
        }
        [[nodiscard]] bool belongs_to(const CheckedTypeGraph& graph,
                                      const SessionAggregateLayouts& owner) const noexcept {
            return &owner_ == &owner && types_->identities_for(graph, owner_.types_).has_value();
        }
        [[nodiscard]] std::optional<std::uint32_t> layout(std::uint32_t node) const noexcept {
            if (node >= bindings_.size() || !bindings_[node]) return std::nullopt;
            return bindings_[node];
        }
        void commit() noexcept {
            if (committed_) return;
            types_->commit();
            registration_->commit();
            owner_.accepted_.merge(additions_);
            owner_.preparing_ = false;
            committed_ = true;
        }
    };
    // Failure preserves the caller's type lease; success transfers it to the
    // layout lease. Numeric bindings remain provisional until joint commit.
    [[nodiscard]] std::unique_ptr<Prepared> prepare(
        const CheckedTypeGraph& graph, std::unique_ptr<SessionTypeCatalogue::Prepared>& types,
        std::string& error) {
        error.clear();
        const auto identities = types ? types->identities_for(graph, types_) : std::nullopt;
        if (preparing_ || !identities || !values_.arena_id()) {
            error = "session layouts require an idle owner and its exact type admission";
            return nullptr;
        }
        try {
            const auto plan = CheckedAggregateLayoutPlan::capture(graph, error);
            if (!plan) return nullptr;
            auto result = std::unique_ptr<Prepared>(new Prepared(*this));
            result->bindings_.resize(graph.nodes().size());
            std::vector<std::uint32_t> remap(plan->descriptors().size() + 1);
            std::vector<std::uint32_t> sources;
            const auto base = values_.aggregate_layout_count();
            if (base > UINT32_MAX) {
                error = "session aggregate layout catalogue exceeds the identity limit";
                return nullptr;
            }
            // Allocate all recursive identities before translating any edges.
            for (std::size_t node = 0; node < graph.nodes().size(); ++node) {
                const auto local = plan->layout(static_cast<std::uint32_t>(node));
                if (!local) continue;
                const auto type = (*identities)[node];
                auto found = accepted_.find(type);
                std::uint32_t bound = 0;
                if (found != accepted_.end()) bound = found->second;
                else if (const auto staged = result->additions_.find(type);
                         staged != result->additions_.end()) bound = staged->second;
                else {
                    if (sources.size() >= UINT32_MAX - base) {
                        error = "session aggregate layout catalogue exceeds the identity limit";
                        return nullptr;
                    }
                    bound = static_cast<std::uint32_t>(base + sources.size() + 1);
                    sources.push_back(*local);
                    result->additions_.emplace(type, bound);
                }
                if (remap[*local] && remap[*local] != bound) {
                    error = "captured aggregate equivalence disagrees with session type identity";
                    return nullptr;
                }
                remap[*local] = bound;
                result->bindings_[node] = bound;
            }
            std::vector<AggregateLayout> descriptors;
            descriptors.reserve(sources.size());
            const auto translate = [&](ValueType& field) {
                if (field.layout) field.layout = remap[field.layout];
                if (field.signature) field.signature = (*identities)[field.signature - 1];
            };
            for (const auto local : sources) {
                auto descriptor = plan->descriptors()[local - 1];
                for (auto& field : descriptor.members) translate(field);
                for (auto& alternative : descriptor.alternatives)
                    if (alternative.payload) translate(*alternative.payload);
                descriptors.push_back(std::move(descriptor));
            }
            result->registration_ = values_.prepare_aggregate_layouts(descriptors, error);
            if (!result->registration_) return nullptr;
            result->types_ = std::move(types);
            return result;
        } catch (const std::bad_alloc&) {
            error = "out of memory while preparing session aggregate layouts";
            return nullptr;
        }
    }
};

} // namespace vj::engine::cpp
#endif
