#ifndef VJ_CPP_HTTP_RESPONSE_VALUES_HPP
#define VJ_CPP_HTTP_RESPONSE_VALUES_HPP
#include "vj/http_response_body.hpp"
#include "vj/checked_aggregate_layouts.hpp"
#include "vj/http_transport.hpp"
#include "vj/checked_host_record.hpp"
#include <array>
#include <bit>
#include <new>
namespace vj::engine::cpp {
// Bind once from a compiler-published canonical Response declaration and the
// program's owned graph/layouts. Never discover a host record by its basename.
class HttpResponseValues final {
public:
    // Both nodes are selected by compiler-owned Response and Header contracts.
    static std::optional<HttpResponseValues> bind_checked(std::uint32_t response_node, std::uint32_t header_node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        auto response = CheckedHostRecordBinding<6>::bind_node(response_node, graph, layouts, values,
            {"status", "headers", "body", "filePath", "removeFileAfterOpen", "bodyBytes"},
            {IR_TYPE_I64, IR_TYPE_ARRAY, IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_I1, IR_TYPE_NULLABLE}, error);
        if (!response) return std::nullopt;
        auto header = CheckedHostRecordBinding<2>::bind_node(header_node, graph, layouts, values,
            {"name", "value"}, {IR_TYPE_STRING, IR_TYPE_STRING}, error);
        if (!header) return std::nullopt;
        return bind_metadata(response_node, header_node, graph, *response, *header,
            values.arena_id(), [&](std::uint32_t node) { return layouts.layout(node, values); }, error);
    }
    static std::optional<HttpResponseValues> bind_prepared(std::uint32_t response_node, std::uint32_t header_node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        auto response = CheckedHostRecordBinding<6>::bind_prepared_node(response_node, graph, owner, layouts,
            {"status", "headers", "body", "filePath", "removeFileAfterOpen", "bodyBytes"},
            {IR_TYPE_I64, IR_TYPE_ARRAY, IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_I1, IR_TYPE_NULLABLE}, error);
        if (!response) return std::nullopt;
        auto header = CheckedHostRecordBinding<2>::bind_prepared_node(header_node, graph, owner, layouts,
            {"name", "value"}, {IR_TYPE_STRING, IR_TYPE_STRING}, error);
        if (!header) return std::nullopt;
        return bind_metadata(response_node, header_node, graph, *response, *header,
            owner.values().arena_id(), [&](std::uint32_t node) { return layouts.layout(node); }, error);
    }
    static std::optional<HttpResponseValues> bind(const IRModule& module,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        error.clear();
        const auto* anchor = checked_host_nominal_anchor(module, VJCompilerHostType::HttpResponse, error);
        if (!anchor) return std::nullopt;
        const IRType* canonical_header = nullptr;
        if (anchor->struct_type.field_names && anchor->struct_type.field_types)
            for (std::size_t i = 0; i < anchor->struct_type.field_count; ++i) {
                const auto* name = anchor->struct_type.field_names[i];
                const auto* type = anchor->struct_type.field_types[i];
                if (name && std::strcmp(name, "headers") == 0 && type && type->kind == IR_TYPE_ARRAY)
                    canonical_header = type->array.element_type;
            }
        if (!canonical_header || canonical_header->kind != IR_TYPE_STRUCT ||
            !canonical_header->has_declaration_offset || !canonical_header->defining_module_path) {
            error = "HTTP header declaration provenance is missing"; return std::nullopt;
        }
        const auto nodes = graph.nodes();
        std::optional<HttpResponseValues> result;
        for (std::uint32_t i = 0; i < nodes.size(); ++i) {
            if (!checked_host_record_provenance(nodes[i], *anchor)) continue;
            for (std::uint32_t j = 0; j < nodes.size(); ++j) {
                if (!checked_host_record_provenance(nodes[j], *canonical_header)) continue;
                auto candidate = bind_checked(i, j, graph, layouts, values, error);
                if (!candidate) return std::nullopt;
                if (result && (result->response_layout_ != candidate->response_layout_ ||
                        result->header_layout_ != candidate->header_layout_ || result->headers_layout_ != candidate->headers_layout_)) {
                    error = "HTTP response declaration has conflicting runtime layouts"; return std::nullopt;
                }
                result = std::move(candidate);
            }
        }
        if (!result) error = "HTTP response fields do not satisfy the checked host schema";
        return result;
    }

    std::optional<HttpTransportResponse> read(const ValueStore& values, VjValue response,
        std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_) {
            error = "HTTP response values belong to another program";
            return std::nullopt;
        }
        try {
            const auto status = values.inspect_record_field(response, response_layout_, response_fields_[0], error);
            const auto headers = values.inspect_record_field(response, response_layout_, response_fields_[1], error);
            const auto body = values.inspect_record_field(response, response_layout_, response_fields_[2], error);
            const auto file = values.inspect_record_field(response, response_layout_, response_fields_[3], error);
            const auto remove = values.inspect_record_field(response, response_layout_, response_fields_[4], error);
            const auto body_bytes = values.inspect_record_field(response, response_layout_, response_fields_[5], error);
            if (!status || !headers || !body || !file || !remove || !body_bytes) return std::nullopt;
            const auto number = std::bit_cast<std::int64_t>(status->payload);
            if (status->tag != VJ_VALUE_INT || !validHttpFinalStatus(number)) {
                error = "HTTP response final status is outside 200..999";
                return std::nullopt;
            }
            if (values.array_layout(*headers, error) != headers_layout_) {
                error = "HTTP response headers have the wrong checked layout";
                return std::nullopt;
            }
            const auto text = values.string_view(*body, error);
            const auto count = values.array_length(*headers, error);
            const auto path = values.string_view(*file, error);
            if (!text || !path || !count) return std::nullopt;
            HttpTransportText response_body(*text);
            if (body_bytes->tag != VJ_VALUE_NULL) {
                if (!text->empty() || !path->empty()) {
                    error = "HTTP response cannot combine byte body with text or file body";
                    return std::nullopt;
                }
                const auto bytes = values.bytes_view(*body_bytes, error);
                if (!bytes) return std::nullopt;
                std::string data;
                if (!bytes->empty()) data.assign(reinterpret_cast<const char*>(bytes->data()), bytes->size());
                response_body = HttpTransportText(std::move(data));
            } else if (body_bytes->auxiliary != 0 || body_bytes->payload != 0) {
                error = "HTTP response byte-body null value is malformed";
                return std::nullopt;
            }
            HttpTransportResponse output;
            output.status = static_cast<unsigned>(number);
            output.body = std::move(response_body);
            output.file_path.assign(*path);
            output.remove_file_after_open = remove->payload != 0;
            output.headers.reserve(*count);
            for (std::size_t i = 0; i < *count; ++i) {
                const auto header = values.inspect_array_element(*headers, i, error);
                if (!header) return std::nullopt;
                const auto name = values.inspect_record_field(*header, header_layout_, header_fields_[0], error);
                const auto value = values.inspect_record_field(*header, header_layout_, header_fields_[1], error);
                if (!name || !value) return std::nullopt;
                const auto name_text = values.string_view(*name, error);
                const auto value_text = values.string_view(*value, error);
                if (!name_text || !value_text) return std::nullopt;
                output.headers.emplace_back(*name_text, *value_text);
            }
            return output;
        } catch (const std::bad_alloc&) {
            error = "HTTP response copy allocation failed";
            return std::nullopt;
        }
    }
private:
    template<class Lookup>
    static std::optional<HttpResponseValues> bind_metadata(std::uint32_t response_node, std::uint32_t header_node,
        const CheckedTypeGraph& graph, const CheckedHostRecordBinding<6>& response,
        const CheckedHostRecordBinding<2>& header, std::uint32_t owner, Lookup lookup, std::string& error) {
        const auto nodes = graph.nodes();
        const auto body_bytes = nodes[response_node].children[response.fields[5]];
        if (nodes[body_bytes].kind != IR_TYPE_NULLABLE || nodes[body_bytes].children.size() != 1 ||
            nodes[nodes[body_bytes].children[0]].kind != IR_TYPE_BYTES) {
            error = "HTTP response byte-body field must be Bytes?"; return std::nullopt;
        }
        const auto headers = nodes[response_node].children[response.fields[1]];
        const auto& array = nodes[headers];
        if (array.array_fixed_length || array.children.size() != 1 ||
            array.children[0] >= nodes.size() || !graph.equivalent(array.children[0], header_node) ||
            nodes[header_node].name != "Header" ||
            nodes[header_node].defining_module != nodes[response_node].defining_module) {
            error = "HTTP response headers disagree with the checked Header contract"; return std::nullopt;
        }
        const auto array_layout = lookup(headers);
        if (!array_layout) { error = "HTTP response headers have no checked layout"; return std::nullopt; }
        HttpResponseValues result;
        result.owner_ = owner; result.response_layout_ = response.layout;
        result.response_fields_ = response.fields; result.header_layout_ = header.layout;
        result.header_fields_ = header.fields; result.headers_layout_ = *array_layout;
        return result;
    }
    std::uint32_t owner_ = 0, response_layout_ = 0, header_layout_ = 0, headers_layout_ = 0;
    std::array<std::size_t, 6> response_fields_{};
    std::array<std::size_t, 2> header_fields_{};
};
}
#endif
