#include "doctest/doctest.h"
#include "vj/http_server_config_values.hpp"
#include "vj/http_transport.hpp"
using namespace vj::engine::cpp;
TEST_CASE("HTTP server configuration validates nominal fields and listener binding") {
    IRType text{}, integer{}, config{};
    text.kind = IR_TYPE_STRING; integer.kind = IR_TYPE_I64; config.kind = IR_TYPE_STRUCT;
    config.name = const_cast<char*>("ServerConfig"); config.name_length = 12;
    config.defining_module_path = const_cast<char*>("/checked/std/httpTypes.vj");
    config.has_declaration_offset = true; config.declaration_offset = 10;
    char* names[] = {const_cast<char*>("port"), const_cast<char*>("maxRequestBodyBytes"), const_cast<char*>("host")};
    IRType* types[] = {&integer, &integer, &text};
    config.struct_type.field_names = names; config.struct_type.field_types = types; config.struct_type.field_count = 3;
    IRCompilerHostNominal anchor{static_cast<std::uint32_t>(VJCompilerHostType::HttpServerConfig), &config};
    IRModule module{}; module.compiler_host_nominals = &anchor; module.compiler_host_nominal_count = 1;
    const IRType* roots[] = {&config};
    std::unordered_map<const IRType*, std::uint32_t> ids;
    std::string error;
    auto graph = CheckedTypeGraph::capture(roots, error, &ids); REQUIRE((graph));
    ValueStore values;
    auto layouts = CheckedAggregateLayouts::bind(*graph, values, error); REQUIRE((layouts));
    auto contract = HttpServerConfigValues::bind(module, *graph, *layouts, values, error); REQUIRE((contract));
    const auto optional_layout = layouts->layout(ids.at(&config), values); REQUIRE((optional_layout));
    const auto layout = *optional_layout;
    const auto optional_host = values.make_string("127.0.0.1", error); REQUIRE((optional_host));
    const auto host = *optional_host;
    const VjValue fields[] = {{VJ_VALUE_INT, 0, 0}, {VJ_VALUE_INT, 0, 1024}, host};
    const auto optional_source = values.make_record(layout, fields, error); REQUIRE((optional_source));
    auto source = *optional_source;
    const auto count = values.allocation_count();
    auto result = contract->read(values, source, error);
    REQUIRE((result && result->host == "127.0.0.1" && result->port == 0 && result->body_limit == 1024));
    REQUIRE((values.allocation_count() == count));
#if defined(__unix__) || defined(__APPLE__)
    HostLoop loop;
    HttpTransport transport(loop,[](auto, auto) {}, [](auto) {});
    REQUIRE((transport.listen(result->host, result->port, result->body_limit, error)));
    REQUIRE((transport.port() != 0));
    transport.close();
    transport.run();
#endif
    for (auto invalid : {std::int64_t{-1}, std::int64_t{65536}}) {
        REQUIRE((values.record_set(source, layout, 0, {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(invalid)}, error)));
        REQUIRE((!contract->read(values, source, error)));
    }
    REQUIRE((values.record_set(source, layout, 0, {VJ_VALUE_INT, 0, 65535}, error)));
    REQUIRE((contract->read(values, source, error)));
    REQUIRE((values.record_set(source, layout, 1, {VJ_VALUE_INT, 0, UINT64_MAX}, error)));
    REQUIRE((!contract->read(values, source, error)));
    REQUIRE((values.record_set(source, layout, 1, {VJ_VALUE_INT, 0, 0}, error)));
    REQUIRE((contract->read(values, source, error)));
    const auto invalid_host = *values.make_string(std::string("host\0suffix", 11), error);
    REQUIRE((values.record_set(source, layout, 2, invalid_host, error)));
    REQUIRE((!contract->read(values, source, error)));
    ValueStore foreign;
    REQUIRE((!contract->read(foreign, source, error)));
    IRModule missing{};
    REQUIRE((!HttpServerConfigValues::bind(missing, *graph, *layouts, values, error)));
    IRCompilerHostNominal duplicates[] = {anchor, anchor};
    module.compiler_host_nominals = duplicates; module.compiler_host_nominal_count = 2;
    REQUIRE((!HttpServerConfigValues::bind(module, *graph, *layouts, values, error)));
    module.compiler_host_nominals = &anchor; module.compiler_host_nominal_count = 1;
    const ValueType same_shape[] = {{ValueKind::Int}, {ValueKind::Int}, {ValueKind::String}};
    const auto optional_other_layout = values.register_record_layout(same_shape, error); REQUIRE((optional_other_layout));
    const auto other_layout = *optional_other_layout;
    const auto optional_lookalike = values.make_record(other_layout, fields, error); REQUIRE((optional_lookalike));
    const auto lookalike = *optional_lookalike;
    REQUIRE((!contract->read(values, lookalike, error)));
    types[2] = &integer;
    auto wrong_graph = CheckedTypeGraph::capture(roots, error);
    REQUIRE((wrong_graph));
    auto wrong_layouts = CheckedAggregateLayouts::bind(*wrong_graph, values, error);
    REQUIRE((wrong_layouts));
    REQUIRE((!HttpServerConfigValues::bind(module, *wrong_graph, *wrong_layouts, values, error)));
    types[2] = &text;
    ++config.declaration_offset;
    REQUIRE((!HttpServerConfigValues::bind(module, *graph, *layouts, values, error)));
    --config.declaration_offset;
    REQUIRE((values.collect({}, error)));
    REQUIRE((!contract->read(values, source, error)));
}
