#ifndef VJ_CPP_HTTP_REQUEST_VALUES_HPP
#define VJ_CPP_HTTP_REQUEST_VALUES_HPP
#include "vj/checked_host_record.hpp"
#include "vj/utf8_scalars.hpp"
#include "vj/http_decoded_request.hpp"
#include <optional>
namespace vj::engine::cpp {
class HttpRequestValues final {
public:
    // Nodes are selected by compiler-owned Request/Header/MultipartPart contracts.
    static std::optional<HttpRequestValues> bind_checked(std::uint32_t request_node,
        std::uint32_t header_node, std::uint32_t part_node,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        auto request = CheckedHostRecordBinding<16>::bind_node(request_node, graph, layouts, values,
            {"method", "path", "query", "headers", "body", "bodyBytes", "multipartParts", "multipartError", "remoteAddress", "isSecure", "url", "rawHeaders", "rawTrailers", "httpVersion", "httpVersionMajor", "httpVersionMinor"},
            {IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_ARRAY, IR_TYPE_STRING, IR_TYPE_BYTES,
             IR_TYPE_ARRAY, IR_TYPE_NULLABLE, IR_TYPE_STRING, IR_TYPE_I1, IR_TYPE_STRING, IR_TYPE_ARRAY, IR_TYPE_ARRAY,
             IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!request) return std::nullopt;
        auto headers = CheckedHostRecordBinding<2>::bind_node(header_node, graph, layouts, values,
            {"name", "value"}, {IR_TYPE_STRING, IR_TYPE_STRING}, error);
        if (!headers) return std::nullopt;
        auto parts = CheckedHostRecordBinding<5>::bind_node(part_node, graph, layouts, values,
            {"fieldName", "fileName", "contentType", "text", "bytes"},
            {IR_TYPE_STRING, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE, IR_TYPE_BYTES}, error);
        if (!parts) return std::nullopt;
        return bind_metadata(header_node, part_node, graph, *request, *headers, *parts,
            values.arena_id(), [&](std::uint32_t node) { return layouts.layout(node, values); }, error);
    }
    static std::optional<HttpRequestValues> bind_prepared(std::uint32_t request_node,
        std::uint32_t header_node, std::uint32_t part_node,
        const CheckedTypeGraph& graph, const SessionAggregateLayouts& owner,
        const SessionAggregateLayouts::Prepared& layouts, std::string& error) {
        auto request = CheckedHostRecordBinding<16>::bind_prepared_node(request_node, graph, owner, layouts,
            {"method", "path", "query", "headers", "body", "bodyBytes", "multipartParts", "multipartError", "remoteAddress", "isSecure", "url", "rawHeaders", "rawTrailers", "httpVersion", "httpVersionMajor", "httpVersionMinor"},
            {IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_STRING, IR_TYPE_ARRAY, IR_TYPE_STRING, IR_TYPE_BYTES,
             IR_TYPE_ARRAY, IR_TYPE_NULLABLE, IR_TYPE_STRING, IR_TYPE_I1, IR_TYPE_STRING, IR_TYPE_ARRAY, IR_TYPE_ARRAY,
             IR_TYPE_STRING, IR_TYPE_I64, IR_TYPE_I64}, error);
        if (!request) return std::nullopt;
        auto headers = CheckedHostRecordBinding<2>::bind_prepared_node(header_node, graph, owner, layouts,
            {"name", "value"}, {IR_TYPE_STRING, IR_TYPE_STRING}, error);
        if (!headers) return std::nullopt;
        auto parts = CheckedHostRecordBinding<5>::bind_prepared_node(part_node, graph, owner, layouts,
            {"fieldName", "fileName", "contentType", "text", "bytes"},
            {IR_TYPE_STRING, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE, IR_TYPE_NULLABLE, IR_TYPE_BYTES}, error);
        if (!parts) return std::nullopt;
        return bind_metadata(header_node, part_node, graph, *request, *headers, *parts,
            owner.values().arena_id(), [&](std::uint32_t node) { return layouts.layout(node); }, error);
    }
    static std::optional<HttpRequestValues> bind(const IRModule& module,
        const CheckedTypeGraph& graph, const CheckedAggregateLayouts& layouts,
        const ValueStore& values, std::string& error) {
        error.clear();
        const auto* anchor = checked_host_nominal_anchor(module, VJCompilerHostType::HttpRequest, error);
        if (!anchor) return std::nullopt;
        const auto nested = [&](const char* name) -> const IRType* {
            if (!anchor->struct_type.field_names || !anchor->struct_type.field_types) return nullptr;
            for (std::size_t i = 0; i < anchor->struct_type.field_count; ++i) {
                const auto* type = anchor->struct_type.field_types[i];
                if (anchor->struct_type.field_names[i] && std::strcmp(anchor->struct_type.field_names[i], name) == 0 &&
                    type && type->kind == IR_TYPE_ARRAY) return type->array.element_type;
            }
            return nullptr;
        };
        const auto* header = nested("headers");
        const auto* part = nested("multipartParts");
        if (!header || !part || !header->name || !part->name ||
            std::string_view(header->name, header->name_length) != "Header" ||
            std::string_view(part->name, part->name_length) != "MultipartPart") {
            error = "HTTP request nested declarations are missing";
            return std::nullopt;
        }
        const auto select = [&](const IRType& type) -> std::optional<std::uint32_t> {
            std::optional<std::uint32_t> result;
            const auto nodes = graph.nodes();
            for (std::uint32_t i = 0; i < nodes.size(); ++i) {
                if (!checked_host_record_provenance(nodes[i], type)) continue;
                if (result && !graph.equivalent(*result, i)) {
                    error = "HTTP request nominal has conflicting checked definitions"; return std::nullopt;
                }
                result = i;
            }
            if (!result) error = "HTTP request nominal has no checked graph node";
            return result;
        };
        const auto request_node = select(*anchor); if (!request_node) return std::nullopt;
        const auto header_node = select(*header); if (!header_node) return std::nullopt;
        const auto part_node = select(*part); if (!part_node) return std::nullopt;
        return bind_checked(*request_node, *header_node, *part_node, graph, layouts, values, error);
    }
    std::optional<VjValue> make(ValueStore& values, const HttpRequestValueInput& input, std::string& error) const {
        error.clear();
        if (values.arena_id() != owner_) { error = "HTTP request construction has a foreign value owner"; return std::nullopt; }
        // Validate every text field before allocating any request value.
        const auto text_valid = [](const std::optional<std::string>& text) { return !text || valid_utf8(*text); };
        if (!valid_utf8(input.method) || !valid_utf8(input.path) || !valid_utf8(input.query) || !valid_utf8(input.url) ||
            !valid_utf8(input.http_version) ||
            !valid_utf8(input.body_text) || !valid_utf8(input.remote_address) || !text_valid(input.multipart_error) ||
            (input.multipart_error && !input.multipart_parts.empty())) {
            error = "HTTP decoded text or multipart result is invalid"; return std::nullopt;
        }
        for (const auto& [name, value] : input.headers)
            if (!valid_utf8(name) || !valid_utf8(value)) { error = "HTTP decoded header text is invalid"; return std::nullopt; }
        for (const auto& [name, value] : input.raw_headers)
            if (!valid_utf8(name) || !valid_utf8(value)) { error = "HTTP decoded raw header text is invalid"; return std::nullopt; }
        for (const auto& [name, value] : input.raw_trailers)
            if (!valid_utf8(name) || !valid_utf8(value)) { error = "HTTP decoded raw trailer text is invalid"; return std::nullopt; }
        for (const auto& part : input.multipart_parts)
            if (!valid_utf8(part.field_name) || !text_valid(part.file_name) || !text_valid(part.content_type) || !text_valid(part.text)) {
                error = "HTTP decoded multipart text is invalid"; return std::nullopt;
            }
        try {
            bool valid = true;
            const auto string = [&](std::string_view text) {
                if (!valid) return VjValue{};
                auto value = values.make_string(text, error); valid = valid && value.has_value();
                return value.value_or(VjValue{});
            };
            const auto optional = [&](const std::optional<std::string>& text) {
                return text ? string(*text) : VjValue{VJ_VALUE_NULL, 0, 0};
            };
            const auto bytes = [&](const std::vector<std::uint8_t>& data) {
                if (!valid) return VjValue{};
                auto value = values.make_bytes(data, error); valid = valid && value.has_value();
                return value.value_or(VjValue{});
            };
            std::vector<VjValue> headers, parts;
            for (const auto& [name, value] : input.headers) {
                std::array<VjValue, 2> fields{};
                fields[header_.fields[0]] = string(name); fields[header_.fields[1]] = string(value);
                if (!valid) return std::nullopt;
                const auto record = values.make_record(header_.layout, fields, error);
                if (!record) return std::nullopt;
                headers.push_back(*record);
            }
            for (const auto& part : input.multipart_parts) {
                std::array<VjValue, 5> fields{};
                fields[part_.fields[0]] = string(part.field_name);
                fields[part_.fields[1]] = optional(part.file_name);
                fields[part_.fields[2]] = optional(part.content_type);
                fields[part_.fields[3]] = optional(part.text);
                fields[part_.fields[4]] = bytes(part.bytes);
                if (!valid) return std::nullopt;
                const auto record = values.make_record(part_.layout, fields, error);
                if (!record) return std::nullopt;
                parts.push_back(*record);
            }
            const auto header_array = values.make_typed_array(headers_layout_, headers, error);
            if (!header_array) return std::nullopt;
            const auto part_array = values.make_typed_array(parts_layout_, parts, error);
            if (!part_array) return std::nullopt;
            std::vector<VjValue> raw_headers;
            raw_headers.reserve(input.raw_headers.size() * 2);
            for (const auto& [name, value] : input.raw_headers) {
                raw_headers.push_back(string(name));
                raw_headers.push_back(string(value));
                if (!valid) return std::nullopt;
            }
            const auto raw_headers_array = values.make_typed_array(raw_headers_layout_, raw_headers, error);
            if (!raw_headers_array) return std::nullopt;
            std::vector<VjValue> raw_trailers;
            raw_trailers.reserve(input.raw_trailers.size() * 2);
            for (const auto& [name, value] : input.raw_trailers) {
                raw_trailers.push_back(string(name));
                raw_trailers.push_back(string(value));
                if (!valid) return std::nullopt;
            }
            const auto raw_trailers_array = values.make_typed_array(raw_trailers_layout_, raw_trailers, error);
            if (!raw_trailers_array) return std::nullopt;
            std::array<VjValue, 16> fields{};
            fields[request_.fields[0]] = string(input.method); fields[request_.fields[1]] = string(input.path);
            fields[request_.fields[2]] = string(input.query); fields[request_.fields[3]] = *header_array;
            fields[request_.fields[4]] = string(input.body_text); fields[request_.fields[5]] = bytes(input.body_bytes);
            fields[request_.fields[6]] = *part_array; fields[request_.fields[7]] = optional(input.multipart_error);
            fields[request_.fields[8]] = string(input.remote_address);
            fields[request_.fields[9]] = {VJ_VALUE_BOOL, 0, input.secure ? 1u : 0u};
            fields[request_.fields[10]] = string(input.url);
            fields[request_.fields[11]] = *raw_headers_array;
            fields[request_.fields[12]] = *raw_trailers_array;
            fields[request_.fields[13]] = string(input.http_version);
            fields[request_.fields[14]] = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(input.http_version_major)};
            fields[request_.fields[15]] = {VJ_VALUE_INT, 0, static_cast<std::uint64_t>(input.http_version_minor)};
            if (!valid) return std::nullopt;
            return values.make_record(request_.layout, fields, error);
        } catch (const std::bad_alloc&) { error = "HTTP request construction allocation failed"; return std::nullopt; }
    }
private:
    template<class Lookup>
    static std::optional<HttpRequestValues> bind_metadata(std::uint32_t header_node, std::uint32_t part_node,
        const CheckedTypeGraph& graph, const CheckedHostRecordBinding<16>& request,
        const CheckedHostRecordBinding<2>& headers, const CheckedHostRecordBinding<5>& parts,
        std::uint32_t owner, Lookup lookup, std::string& error) {
        if (graph.nodes()[header_node].name != "Header" || graph.nodes()[part_node].name != "MultipartPart") {
            error = "HTTP request nested declarations are missing"; return std::nullopt;
        }
        const auto nodes = graph.nodes();
        const auto optional_string = [&](std::uint32_t node) {
            return node < nodes.size() && nodes[node].children.size() == 1 &&
                nodes[node].children[0] < nodes.size() && nodes[nodes[node].children[0]].kind == IR_TYPE_STRING;
        };
        if (!optional_string(nodes[request.node].children[request.fields[7]])) {
            error = "HTTP multipart error must be nullable String"; return std::nullopt;
        }
        for (std::size_t i = 1; i <= 3; ++i)
            if (!optional_string(nodes[parts.node].children[parts.fields[i]])) {
                error = "HTTP multipart text fields must be nullable String"; return std::nullopt;
            }
        const auto headers_node = nodes[request.node].children[request.fields[3]];
        const auto parts_node = nodes[request.node].children[request.fields[6]];
        const auto raw_headers_node = nodes[request.node].children[request.fields[11]];
        const auto raw_trailers_node = nodes[request.node].children[request.fields[12]];
        if (nodes[headers_node].array_fixed_length || nodes[parts_node].array_fixed_length ||
            nodes[headers_node].children.size() != 1 || nodes[parts_node].children.size() != 1 ||
            nodes[headers_node].children[0] >= nodes.size() || nodes[parts_node].children[0] >= nodes.size() ||
            nodes[raw_headers_node].array_fixed_length || nodes[raw_headers_node].children.size() != 1 ||
            nodes[raw_headers_node].children[0] >= nodes.size() ||
            nodes[nodes[raw_headers_node].children[0]].kind != IR_TYPE_STRING ||
            nodes[raw_trailers_node].array_fixed_length || nodes[raw_trailers_node].children.size() != 1 ||
            nodes[raw_trailers_node].children[0] >= nodes.size() ||
            nodes[nodes[raw_trailers_node].children[0]].kind != IR_TYPE_STRING ||
            !graph.equivalent(nodes[headers_node].children[0], headers.node) ||
            !graph.equivalent(nodes[parts_node].children[0], parts.node)) {
            error = "HTTP request arrays have the wrong checked element declarations"; return std::nullopt;
        }
        const auto headers_layout = lookup(headers_node);
        const auto parts_layout = lookup(parts_node);
        const auto raw_headers_layout = lookup(raw_headers_node);
        const auto raw_trailers_layout = lookup(raw_trailers_node);
        if (!headers_layout || !parts_layout || !raw_headers_layout || !raw_trailers_layout) { error = "HTTP request arrays lack checked layouts"; return std::nullopt; }
        return HttpRequestValues{owner, request, headers, parts, *headers_layout, *parts_layout, *raw_headers_layout, *raw_trailers_layout};
    }
    HttpRequestValues(std::uint32_t owner, CheckedHostRecordBinding<16> request,
        CheckedHostRecordBinding<2> header, CheckedHostRecordBinding<5> part,
        std::uint32_t headers, std::uint32_t parts, std::uint32_t raw_headers, std::uint32_t raw_trailers)
        : owner_(owner), request_(request), header_(header), part_(part), headers_layout_(headers), parts_layout_(parts), raw_headers_layout_(raw_headers), raw_trailers_layout_(raw_trailers) {}
    std::uint32_t owner_;
    CheckedHostRecordBinding<16> request_;
    CheckedHostRecordBinding<2> header_;
    CheckedHostRecordBinding<5> part_;
    std::uint32_t headers_layout_, parts_layout_, raw_headers_layout_, raw_trailers_layout_;
};
}
#endif
