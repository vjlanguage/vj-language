#pragma once
#include "vj/checked_host_record.hpp"
#include "vj/http_rate_limit.hpp"
#include <bit>

namespace vj::engine::cpp {
class HttpRateLimitValues final {
public:
    std::uint32_t result_layout() const noexcept { return binding_.layout; }
    static std::optional<HttpRateLimitValues> bind_prepared(std::uint32_t node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        auto binding = CheckedHostRecordBinding<3>::bind_prepared_node(node, graph, owner, layouts,
            {"allowed", "remaining", "retryAfterMilliseconds"},
            {IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return HttpRateLimitValues(owner.values().arena_id(), *binding);
    }
    // node must come from the compiler-owned HttpRateLimitDecision contract.
    static std::optional<HttpRateLimitValues> bind_checked(std::uint32_t node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        auto binding = CheckedHostRecordBinding<3>::bind_node(node, graph, layouts, values,
            {"allowed", "remaining", "retryAfterMilliseconds"},
            {IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return HttpRateLimitValues(values.arena_id(), *binding);
    }
    static std::optional<HttpRateLimitValues> bind(const IRModule& module,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        error.clear();
        const auto* anchor = checked_host_nominal_anchor(module, VJCompilerHostType::HttpRateLimitDecision, error);
        if (!anchor) return std::nullopt;
        auto binding = CheckedHostRecordBinding<3>::bind(*anchor, graph, layouts, values,
            {"allowed", "remaining", "retryAfterMilliseconds"},
            {IR_TYPE_I1, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return HttpRateLimitValues(values.arena_id(), *binding);
    }
    std::optional<VjValue> consume(ValueStore& values, HttpRateLimitStore& store,
        std::span<const VjValue> arguments, std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_ || arguments.size() != 4 ||
            arguments[2].tag != VJ_VALUE_INT || arguments[3].tag != VJ_VALUE_INT ||
            arguments[2].auxiliary != 0 || arguments[3].auxiliary != 0) {
            error = "Rate limit host owner or argument contract mismatch"; return std::nullopt;
        }
        const auto scope = values.string_view(arguments[0], error);
        if (!scope) return std::nullopt;
        const auto remote = values.string_view(arguments[1], error);
        if (!remote) return std::nullopt;
        auto prepared = store.prepare_consume(*scope, *remote,
            std::bit_cast<std::int64_t>(arguments[2].payload),
            std::bit_cast<std::int64_t>(arguments[3].payload), error);
        if (!prepared) return std::nullopt;
        const auto& decision = prepared->decision();
        std::array<VjValue,3> fields{};
        fields[binding_.fields[0]] = {VJ_VALUE_BOOL, 0, decision.allowed ? 1u : 0u};
        fields[binding_.fields[1]] = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(decision.remaining)};
        fields[binding_.fields[2]] = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(decision.retry_after_milliseconds)};
        auto result = values.make_record(binding_.layout, fields, error);
        if (!result) return std::nullopt;
        prepared->commit();
        return result;
    }
private:
    HttpRateLimitValues(std::uint32_t owner, CheckedHostRecordBinding<3> binding)
        : owner_(owner), binding_(binding) {}
    std::uint32_t owner_;
    CheckedHostRecordBinding<3> binding_;
};
} // namespace vj::engine::cpp
