#include "vj/http_request_values.hpp"
#include "vj/http_response_values.hpp"
#include "vj/http_server_config_values.hpp"
#include <cassert>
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
int main() {
    IRType text{}, integer{}, boolean{}, bytes{}, optional{}, headers{}, parts{};
    text.kind = IR_TYPE_STRING; integer.kind = IR_TYPE_I64; boolean.kind = IR_TYPE_I1; bytes.kind = IR_TYPE_BYTES;
    optional.kind = IR_TYPE_NULLABLE; optional.nullable_inner = &text;
    Record header("Header", 1, {{"name", &text}, {"value", &text}});
    Record part("MultipartPart", 2, {{"fieldName", &text}, {"fileName", &optional},
        {"contentType", &optional}, {"text", &optional}, {"bytes", &bytes}});
    headers.kind = parts.kind = IR_TYPE_ARRAY; headers.array.element_type = &header.type; parts.array.element_type = &part.type;
    Record request("Request", 3, {{"method", &text}, {"path", &text}, {"query", &text},
        {"headers", &headers}, {"body", &text}, {"bodyBytes", &bytes}, {"multipartParts", &parts},
        {"multipartError", &optional}, {"remoteAddress", &text}, {"isSecure", &boolean}});
    Record response("Response", 4, {{"status", &integer}, {"headers", &headers}, {"body", &text},
        {"filePath", &text}, {"removeFileAfterOpen", &boolean}});
    Record config("ServerConfig", 5, {{"host", &text}, {"port", &integer}, {"maxRequestBodyBytes", &integer}});
    const IRType* roots[]{&request.type, &response.type, &config.type};
    std::string error; std::unordered_map<const IRType*, std::uint32_t> ids;
    auto graph = CheckedTypeGraph::capture(roots, error, &ids); assert(graph);
    std::vector<std::uint64_t> tokens(graph->nodes().size());
    for (std::size_t i = 0; i < tokens.size(); ++i)
        if (graph->nodes()[i].kind == IR_TYPE_STRUCT) tokens[i] = 100 + i;
    SessionTypeCatalogue types; ValueStore values; SessionAggregateLayouts layouts(types, values);
    auto types_lease = types.prepare(*graph, tokens, error); assert(types_lease);
    auto lease = layouts.prepare(*graph, types_lease, error); assert(lease);
    const auto rq = ids.at(&request.type), rp = ids.at(&response.type), hd = ids.at(&header.type), pt = ids.at(&part.type), cf = ids.at(&config.type);
    auto requests = HttpRequestValues::bind_prepared(rq, hd, pt, *graph, layouts, *lease, error); assert(requests);
    auto responses = HttpResponseValues::bind_prepared(rp, hd, *graph, layouts, *lease, error); assert(responses);
    auto configs = HttpServerConfigValues::bind_prepared(cf, *graph, layouts, *lease, error); assert(configs);
    assert(types.size() == 0 && values.aggregate_layout_count() == 0);
    SessionTypeCatalogue foreign_types; SessionAggregateLayouts foreign(foreign_types, values);
    assert(!HttpRequestValues::bind_prepared(rq, hd, pt, *graph, foreign, *lease, error));
    assert(!HttpResponseValues::bind_prepared(rp, hd, *graph, foreign, *lease, error));
    assert(!HttpServerConfigValues::bind_prepared(cf, *graph, foreign, *lease, error));
    auto foreign_graph = CheckedTypeGraph::capture(roots, error); assert(foreign_graph);
    assert(!HttpRequestValues::bind_prepared(rq, hd, pt, *foreign_graph, layouts, *lease, error));
    assert(!HttpResponseValues::bind_prepared(rp, hd, *foreign_graph, layouts, *lease, error));
    assert(!HttpServerConfigValues::bind_prepared(cf, *foreign_graph, layouts, *lease, error));
    assert(!HttpRequestValues::bind_prepared(rq, rq, pt, *graph, layouts, *lease, error));
    assert(!HttpResponseValues::bind_prepared(rp, rq, *graph, layouts, *lease, error));
    assert(!HttpServerConfigValues::bind_prepared(UINT32_MAX, *graph, layouts, *lease, error));
    HttpRequestValueInput input; input.method = "POST"; input.path = "/prepared"; input.remote_address = "127.0.0.1";
    input.body_text = std::string("a\0b", 3); input.body_bytes = {'a', 0, 'b'}; input.headers = {{"x-fixture", "value"}};
    assert(!requests->make(values, input, error));
    lease.reset(); assert(types.size() == 0 && values.aggregate_layout_count() == 0);
    types_lease = types.prepare(*graph, tokens, error); assert(types_lease);
    lease = layouts.prepare(*graph, types_lease, error); assert(lease);
    requests = HttpRequestValues::bind_prepared(rq, hd, pt, *graph, layouts, *lease, error); assert(requests);
    responses = HttpResponseValues::bind_prepared(rp, hd, *graph, layouts, *lease, error); assert(responses);
    configs = HttpServerConfigValues::bind_prepared(cf, *graph, layouts, *lease, error); assert(configs);
    const auto request_layout = *lease->layout(rq), response_layout = *lease->layout(rp), config_layout = *lease->layout(cf);
    lease->commit(); lease.reset();
    auto native_request = requests->make(values, input, error); assert(native_request);
    auto body = values.inspect_record_field(*native_request, request_layout, 4, error); assert(body);
    assert(values.string_view(*body, error) == std::string_view(input.body_text));
    auto binary = values.inspect_record_field(*native_request, request_layout, 5, error); assert(binary);
    assert(values.bytes_view(*binary, error)->size() == 3 && (*values.bytes_view(*binary, error))[1] == 0);
    auto header_values = values.inspect_record_field(*native_request, request_layout, 3, error); assert(header_values);
    const VjValue reply_fields[]{VjValue{VJ_VALUE_INT,0,201}, *header_values, *body,
        *values.make_string("", error), {VJ_VALUE_BOOL, 0, 0}};
    auto reply = values.make_record(response_layout, reply_fields, error); assert(reply);
    auto output = responses->read(values, *reply, error); assert(output);
    assert(output->status == 201 && output->body == input.body_text && output->headers == input.headers);
    auto host = values.make_string("127.0.0.1", error); assert(host);
    const VjValue config_fields[]{*host, {VJ_VALUE_INT,0,0}, {VJ_VALUE_INT,0,1024}};
    auto setting = values.make_record(config_layout, config_fields, error); assert(setting);
    auto listen = configs->read(values, *setting, error); assert(listen && listen->port == 0 && listen->body_limit == 1024);
    ValueStore unrelated;
    assert(!requests->make(unrelated, input, error)); assert(!responses->read(unrelated, *reply, error));
    assert(!configs->read(unrelated, *setting, error));
}
