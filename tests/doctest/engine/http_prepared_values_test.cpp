#include "doctest/doctest.h"
#include "vj/http_request_values.hpp"
#include "vj/http_response_values.hpp"
#include "vj/http_server_config_values.hpp"
#include <cstring>
using namespace vj::engine::cpp;

// Synthetic canonical declarations isolate metadata ownership. Source compiler
// authentication remains a separate caller gate; these tokens are fixture IDs.
struct Record {
    IRType type{};
    std::vector<char*> names;
    std::vector<IRType*> fields;
    Record(const char* name, unsigned offset,
           std::initializer_list<std::pair<const char*, IRType*>> members) {
        for (auto [label, field] : members) { names.push_back(const_cast<char*>(label)); fields.push_back(field); }
        type.kind = IR_TYPE_STRUCT; type.name = const_cast<char*>(name); type.name_length = std::strlen(name);
        type.defining_module_path = const_cast<char*>("/checked/std/httpTypes.vj");
        type.has_declaration_offset = true; type.declaration_offset = offset;
        type.struct_type = IRTypeStructData{fields.data(), fields.size(), names.data()};
    }
};
TEST_CASE("HTTP prepared values enforce session owner schemas") {
    IRType text{}, integer{}, boolean{}, bytes{}, optional{}, optional_bytes{}, headers{}, parts{}, raw_headers{};
    text.kind = IR_TYPE_STRING; integer.kind = IR_TYPE_I64; boolean.kind = IR_TYPE_I1; bytes.kind = IR_TYPE_BYTES;
    optional.kind = IR_TYPE_NULLABLE; optional.nullable_inner = &text;
    optional_bytes.kind = IR_TYPE_NULLABLE; optional_bytes.nullable_inner = &bytes;
    Record header("Header", 1, {{"name", &text}, {"value", &text}});
    Record part("MultipartPart", 2, {{"fieldName", &text}, {"fileName", &optional},
        {"contentType", &optional}, {"text", &optional}, {"bytes", &bytes}});
    headers.kind = parts.kind = IR_TYPE_ARRAY; headers.array.element_type = &header.type; parts.array.element_type = &part.type;
    raw_headers.kind = IR_TYPE_ARRAY; raw_headers.array.element_type = &text;
    Record request("Request", 3, {{"method", &text}, {"path", &text}, {"query", &text},
        {"headers", &headers}, {"body", &text}, {"bodyBytes", &bytes}, {"multipartParts", &parts},
        {"multipartError", &optional}, {"remoteAddress", &text}, {"isSecure", &boolean},
        {"url", &text}, {"rawHeaders", &raw_headers}, {"rawTrailers", &raw_headers},
        {"httpVersion", &text}, {"httpVersionMajor", &integer}, {"httpVersionMinor", &integer}});
    Record response("Response", 4, {{"status", &integer}, {"headers", &headers}, {"body", &text},
        {"filePath", &text}, {"removeFileAfterOpen", &boolean}, {"bodyBytes", &optional_bytes}});
    Record config("ServerConfig", 5, {{"host", &text}, {"port", &integer}, {"maxRequestBodyBytes", &integer},
        {"keepAliveTimeout", &integer}, {"keepAliveTimeoutBuffer", &integer}});
    const IRType* roots[]{&request.type, &response.type, &config.type};
    std::string error; std::unordered_map<const IRType*, std::uint32_t> ids;
    auto graph = CheckedTypeGraph::capture(roots, error, &ids); REQUIRE((graph));
    std::vector<std::uint64_t> tokens(graph->nodes().size());
    for (std::size_t i = 0; i < tokens.size(); ++i)
        if (graph->nodes()[i].kind == IR_TYPE_STRUCT) tokens[i] = 100 + i;
    SessionTypeCatalogue types; ValueStore values; SessionAggregateLayouts layouts(types, values);
    auto types_lease = types.prepare(*graph, tokens, error); REQUIRE((types_lease));
    auto lease = layouts.prepare(*graph, types_lease, error); REQUIRE((lease));
    const auto rq = ids.at(&request.type), rp = ids.at(&response.type), hd = ids.at(&header.type), pt = ids.at(&part.type), cf = ids.at(&config.type);
    auto requests = HttpRequestValues::bind_prepared(rq, hd, pt, *graph, layouts, *lease, error); REQUIRE((requests));
    auto responses = HttpResponseValues::bind_prepared(rp, hd, *graph, layouts, *lease, error); REQUIRE((responses));
    auto configs = HttpServerConfigValues::bind_prepared(cf, *graph, layouts, *lease, error); REQUIRE((configs));
    REQUIRE((types.size() == 0 && values.aggregate_layout_count() == 0));
    SessionTypeCatalogue foreign_types; SessionAggregateLayouts foreign(foreign_types, values);
    REQUIRE((!HttpRequestValues::bind_prepared(rq, hd, pt, *graph, foreign, *lease, error)));
    REQUIRE((!HttpResponseValues::bind_prepared(rp, hd, *graph, foreign, *lease, error)));
    REQUIRE((!HttpServerConfigValues::bind_prepared(cf, *graph, foreign, *lease, error)));
    auto foreign_graph = CheckedTypeGraph::capture(roots, error); REQUIRE((foreign_graph));
    REQUIRE((!HttpRequestValues::bind_prepared(rq, hd, pt, *foreign_graph, layouts, *lease, error)));
    REQUIRE((!HttpResponseValues::bind_prepared(rp, hd, *foreign_graph, layouts, *lease, error)));
    REQUIRE((!HttpServerConfigValues::bind_prepared(cf, *foreign_graph, layouts, *lease, error)));
    REQUIRE((!HttpRequestValues::bind_prepared(rq, rq, pt, *graph, layouts, *lease, error)));
    REQUIRE((!HttpResponseValues::bind_prepared(rp, rq, *graph, layouts, *lease, error)));
    REQUIRE((!HttpServerConfigValues::bind_prepared(UINT32_MAX, *graph, layouts, *lease, error)));
    HttpRequestValueInput input; input.method = "POST"; input.path = "/prepared"; input.url = "/prepared"; input.remote_address = "127.0.0.1";
    input.raw_headers = {{"X-Probe", "value"}};
    input.body_text = std::string("a\0b", 3); input.body_bytes = {'a', 0, 'b'}; input.headers = {{"x-fixture", "value"}};
    REQUIRE((!requests->make(values, input, error)));
    lease.reset(); REQUIRE((types.size() == 0 && values.aggregate_layout_count() == 0));
    types_lease = types.prepare(*graph, tokens, error); REQUIRE((types_lease));
    lease = layouts.prepare(*graph, types_lease, error); REQUIRE((lease));
    requests = HttpRequestValues::bind_prepared(rq, hd, pt, *graph, layouts, *lease, error); REQUIRE((requests));
    responses = HttpResponseValues::bind_prepared(rp, hd, *graph, layouts, *lease, error); REQUIRE((responses));
    configs = HttpServerConfigValues::bind_prepared(cf, *graph, layouts, *lease, error); REQUIRE((configs));
    const auto request_layout = *lease->layout(rq), response_layout = *lease->layout(rp), config_layout = *lease->layout(cf);
    lease->commit(); lease.reset();
    auto native_request = requests->make(values, input, error); REQUIRE((native_request));
    auto body = values.inspect_record_field(*native_request, request_layout, 4, error); REQUIRE((body));
    REQUIRE((values.string_view(*body, error) == std::string_view(input.body_text)));
    auto binary = values.inspect_record_field(*native_request, request_layout, 5, error); REQUIRE((binary));
    REQUIRE((values.bytes_view(*binary, error)->size() == 3 && (*values.bytes_view(*binary, error))[1] == 0));
    auto header_values = values.inspect_record_field(*native_request, request_layout, 3, error); REQUIRE((header_values));
    const VjValue reply_fields[]{VjValue{VJ_VALUE_INT,0,201}, *header_values, *body,
        *values.make_string("", error), {VJ_VALUE_BOOL, 0, 0}, {VJ_VALUE_NULL, 0, 0}};
    auto reply = values.make_record(response_layout, reply_fields, error); REQUIRE((reply));
    auto output = responses->read(values, *reply, error); REQUIRE((output));
    bool headers_match = output->headers.size() == input.headers.size();
    for (std::size_t index = 0; headers_match && index < output->headers.size(); ++index) {
        headers_match = output->headers[index].first.view() == input.headers[index].first &&
            output->headers[index].second.view() == input.headers[index].second;
    }
    REQUIRE((output->status == 201 && output->body.view() == input.body_text && headers_match));
    auto host = values.make_string("127.0.0.1", error); REQUIRE((host));
    const VjValue config_fields[]{*host, {VJ_VALUE_INT,0,0}, {VJ_VALUE_INT,0,1024},
        {VJ_VALUE_INT,0,2300}, {VJ_VALUE_INT,0,700}};
    auto setting = values.make_record(config_layout, config_fields, error); REQUIRE((setting));
    auto listen = configs->read(values, *setting, error); REQUIRE((listen && listen->port == 0 && listen->body_limit == 1024 &&
        listen->keep_alive.timeout_ms == 2300 && listen->keep_alive.buffer_ms == 700));
    ValueStore unrelated;
    REQUIRE((!requests->make(unrelated, input, error))); REQUIRE((!responses->read(unrelated, *reply, error)));
    REQUIRE((!configs->read(unrelated, *setting, error)));
}
