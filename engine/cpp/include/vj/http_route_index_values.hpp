#pragma once
#include "vj/checked_host_record.hpp"
#include "vj/http_route_index.hpp"
#include <bit>
#include <limits>

namespace vj::engine::cpp {
class HttpRouteIndexResource final : public NativeResource {
public:
    explicit HttpRouteIndexResource(std::span<const HttpRoutePattern> routes)
        : index_(routes), count_(routes.size()) {}
    std::uint32_t kind() const noexcept override {
        return static_cast<std::uint32_t>(VJCompilerHostType::HttpRouteIndex);
    }
    std::size_t count() const noexcept { return count_; }
    const HttpRouteIndex& index() const noexcept { return index_; }
private:
    HttpRouteIndex index_;
    std::size_t count_;
};

// The execution owner supplies one scratch buffer. Matching cannot invoke
// callbacks or suspend; all path borrows end before returning to VJ code.
class HttpRouteIndexValues final {
public:
    std::uint32_t result_layout() const noexcept { return binding_.layout; }
    static std::optional<HttpRouteIndexValues> bind_prepared(std::uint32_t node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        auto binding = CheckedHostRecordBinding<1>::bind_prepared_node(node, graph, owner,
            layouts, {"routeCount"}, {IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return HttpRouteIndexValues(owner.values().arena_id(), *binding);
    }
    static std::optional<HttpRouteIndexValues> bind_checked(std::uint32_t node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        auto binding = CheckedHostRecordBinding<1>::bind_node(node, graph, layouts,
            values, {"routeCount"}, {IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return HttpRouteIndexValues(values.arena_id(), *binding);
    }
    std::optional<VjValue> compile(ValueStore& values,
        std::span<const VjValue> arguments, std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_ || arguments.size() != 2) {
            error = "Route compilation owner or arity mismatch"; return std::nullopt;
        }
        for (auto argument : arguments) {
            const auto layout = values.array_layout(argument, error);
            if (!layout) return std::nullopt;
            if (!values.array_layout_matches(*layout, {ValueKind::String})) {
                error = "Route compilation requires checked string arrays"; return std::nullopt;
            }
        }
        const auto count = values.array_length(arguments[0], error);
        if (!count) return std::nullopt;
        const auto patterns = values.array_length(arguments[1], error);
        if (!patterns) return std::nullopt;
        if (*count != *patterns || *count > static_cast<std::size_t>(INT64_MAX)) {
            error = "Route method/pattern counts mismatch or overflow"; return std::nullopt;
        }
        std::vector<HttpRoutePattern> routes;
        routes.reserve(*count);
        for (std::size_t i = 0; i < *count; ++i) {
            auto method = values.inspect_array_element(arguments[0], i, error);
            if (!method) return std::nullopt;
            auto pattern = values.inspect_array_element(arguments[1], i, error);
            if (!pattern) return std::nullopt;
            auto method_text = values.string_view(*method, error);
            if (!method_text) return std::nullopt;
            auto pattern_text = values.string_view(*pattern, error);
            if (!pattern_text) return std::nullopt;
            routes.push_back({std::string(*method_text), std::string(*pattern_text)});
        }
        auto resource = std::make_shared<HttpRouteIndexResource>(routes);
        std::array<VjValue, 1> fields{};
        fields[binding_.fields[0]] = {VJ_VALUE_INT, 0, *count};
        return values.make_native_record(binding_.layout, fields, std::move(resource), error);
    }
    std::optional<VjValue> match(ValueStore& values, HttpRouteIndex::Scratch& scratch,
        std::span<const VjValue> arguments, std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_ || arguments.size() != 3) {
            error = "Route matching owner or arity mismatch"; return std::nullopt;
        }
        auto field = values.inspect_record_field(arguments[0], binding_.layout,
            binding_.fields[0], error);
        if (!field) return std::nullopt;
        auto native = values.native_resource(arguments[0],
            static_cast<std::uint32_t>(VJCompilerHostType::HttpRouteIndex), error);
        if (!native) return std::nullopt;
        auto resource = std::dynamic_pointer_cast<HttpRouteIndexResource>(native);
        if (!resource || field->tag != VJ_VALUE_INT || field->auxiliary != 0 ||
            field->payload != resource->count()) {
            error = "Route native resource or immutable count mismatch"; return std::nullopt;
        }
        auto method = values.string_view(arguments[1], error);
        if (!method) return std::nullopt;
        auto path = values.string_view(arguments[2], error);
        if (!path) return std::nullopt;
        const auto selected = resource->index().match(*method, *path, scratch);
        return VjValue{VJ_VALUE_INT, 0, selected ? static_cast<std::uint64_t>(*selected)
            : std::bit_cast<std::uint64_t>(std::int64_t{-1})};
    }
private:
    HttpRouteIndexValues(std::uint32_t owner, CheckedHostRecordBinding<1> binding)
        : owner_(owner), binding_(binding) {}
    std::uint32_t owner_;
    CheckedHostRecordBinding<1> binding_;
};
} // namespace vj::engine::cpp
