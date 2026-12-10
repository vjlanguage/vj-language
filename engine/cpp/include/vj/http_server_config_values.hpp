#ifndef VJ_CPP_HTTP_SERVER_CONFIG_VALUES_HPP
#define VJ_CPP_HTTP_SERVER_CONFIG_VALUES_HPP
#include "vj/checked_host_record.hpp"
#include "vj/http_keep_alive_timeout.hpp"
#include "vj/http_listen_host.hpp"
#include <bit>
#include <limits>
namespace vj::engine::cpp {
struct HttpListenConfig {
    std::string host;
    unsigned port;
    std::size_t body_limit;
    HttpKeepAliveTimeouts keep_alive;
};
class HttpServerConfigValues final {
public:
    // node is selected by the compiler-owned HttpServerConfig contract.
    static std::optional<HttpServerConfigValues> bind_checked(std::uint32_t node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        auto binding = CheckedHostRecordBinding<5>::bind_node(node, graph, layouts, values,
            {"host", "port", "maxRequestBodyBytes", "keepAliveTimeout", "keepAliveTimeoutBuffer"},
            {IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return from_binding(values, *binding);
    }
    static std::optional<HttpServerConfigValues> bind_prepared(std::uint32_t node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        auto binding = CheckedHostRecordBinding<5>::bind_prepared_node(node, graph, owner, layouts,
            {"host", "port", "maxRequestBodyBytes", "keepAliveTimeout", "keepAliveTimeoutBuffer"},
            {IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return from_binding(owner.values(), *binding);
    }
    static std::optional<HttpServerConfigValues> bind(const IRModule& module,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        error.clear();
        const auto* anchor = checked_host_nominal_anchor(module, VJCompilerHostType::HttpServerConfig, error);
        if (!anchor) return std::nullopt;
        auto binding = CheckedHostRecordBinding<5>::bind(*anchor, graph, layouts, values,
            {"host", "port", "maxRequestBodyBytes", "keepAliveTimeout", "keepAliveTimeoutBuffer"},
            {IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!binding) return std::nullopt;
        return from_binding(values, *binding);
    }
    std::optional<HttpListenConfig> read(const ValueStore& values, VjValue config, std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_) { error = "HTTP listener configuration belongs to another program"; return std::nullopt; }
        const auto host = values.inspect_record_field(config, layout_, fields_[0], error);
        const auto port = values.inspect_record_field(config, layout_, fields_[1], error);
        const auto limit = values.inspect_record_field(config, layout_, fields_[2], error);
        const auto keep_alive_timeout = values.inspect_record_field(config, layout_, fields_[3], error);
        const auto keep_alive_buffer = values.inspect_record_field(config, layout_, fields_[4], error);
        if (!host || !port || !limit || !keep_alive_timeout || !keep_alive_buffer) return std::nullopt;
        const auto text = values.string_view(*host, error);
        if (!text) return std::nullopt;
        const auto number = std::bit_cast<std::int64_t>(port->payload);
        const auto bytes = std::bit_cast<std::int64_t>(limit->payload);
        const auto timeout_ms = std::bit_cast<std::int64_t>(keep_alive_timeout->payload);
        const auto buffer_ms = std::bit_cast<std::int64_t>(keep_alive_buffer->payload);
        if (port->tag != VJ_VALUE_INT || limit->tag != VJ_VALUE_INT ||
            keep_alive_timeout->tag != VJ_VALUE_INT || keep_alive_buffer->tag != VJ_VALUE_INT ||
            number < 0 || number > 65535 || bytes < 0 ||
            static_cast<std::uint64_t>(bytes) > std::numeric_limits<std::size_t>::max()) {
            error = "HTTP listener address, port, or request limit is invalid";
            return std::nullopt;
        }
        if (!valid_http_keep_alive_timeouts(timeout_ms, buffer_ms)) {
            error = "HTTP keepAliveTimeout and keepAliveTimeoutBuffer must not be negative";
            return std::nullopt;
        }
        if (!is_valid_http_listen_host(*text)) {
            error = "HTTP host must be non-empty and contain no NUL bytes";
            return std::nullopt;
        }
        try { return HttpListenConfig{std::string(*text), static_cast<unsigned>(number),
            static_cast<std::size_t>(bytes), {static_cast<std::uint64_t>(timeout_ms),
                static_cast<std::uint64_t>(buffer_ms)}}; }
        catch (const std::bad_alloc&) { error = "HTTP listener configuration copy allocation failed"; return std::nullopt; }
    }
private:
    static HttpServerConfigValues from_binding(const ValueStore& values, const CheckedHostRecordBinding<5>& binding) {
        HttpServerConfigValues result;
        result.owner_ = values.arena_id(); result.layout_ = binding.layout; result.fields_ = binding.fields;
        return result;
    }
    std::uint32_t owner_ = 0, layout_ = 0;
    std::array<std::size_t, 5> fields_{};
};
}
#endif
