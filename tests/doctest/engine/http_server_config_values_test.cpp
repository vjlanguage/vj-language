#include "doctest/doctest.h"
#include "vj/http_decoded_request.hpp"
#include "vj/http_keep_alive_timeout.hpp"
#include "vj/http_server_config_values.hpp"
#include "vj/http_transport.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <thread>
#include <vector>
using namespace vj::engine::cpp;
TEST_CASE("HTTP keep-alive deadline matches Node's signed timer limit") {
    const auto timer_limit = static_cast<std::uint64_t>(std::numeric_limits<int>::max());
    REQUIRE((HttpKeepAliveTimeouts{2300, 700}.deadline_ms() == 3000));
    REQUIRE((HttpKeepAliveTimeouts{timer_limit - 500, 700}.deadline_ms() == timer_limit));
    REQUIRE((HttpKeepAliveTimeouts{timer_limit + 1, 0}.deadline_ms() == timer_limit));
    REQUIRE((HttpKeepAliveTimeouts{timer_limit, 1000}.deadline_ms() == timer_limit));
    REQUIRE((HttpKeepAliveTimeouts{0, 0}.deadline_ms() == 0));
}

TEST_CASE("HTTP server configuration validates nominal fields and listener binding") {
    IRType text{}, integer{}, config{};
    text.kind = IR_TYPE_STRING; integer.kind = IR_TYPE_I64; config.kind = IR_TYPE_STRUCT;
    config.name = const_cast<char*>("ServerConfig"); config.name_length = 12;
    config.defining_module_path = const_cast<char*>("/checked/std/httpTypes.vj");
    config.has_declaration_offset = true; config.declaration_offset = 10;
    char* names[] = {const_cast<char*>("port"), const_cast<char*>("maxRequestBodyBytes"), const_cast<char*>("host"),
        const_cast<char*>("keepAliveTimeout"), const_cast<char*>("keepAliveTimeoutBuffer")};
    IRType* types[] = {&integer, &integer, &text, &integer, &integer};
    config.struct_type.field_names = names; config.struct_type.field_types = types; config.struct_type.field_count = 5;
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
    const VjValue fields[] = {{VJ_VALUE_INT, 0, 0}, {VJ_VALUE_INT, 0, 1024}, host,
        {VJ_VALUE_INT, 0, 2300}, {VJ_VALUE_INT, 0, 700}};
    const auto optional_source = values.make_record(layout, fields, error); REQUIRE((optional_source));
    auto source = *optional_source;
    const auto count = values.allocation_count();
    auto result = contract->read(values, source, error);
    REQUIRE((result && result->host == "127.0.0.1" && result->port == 0 && result->body_limit == 1024 &&
        result->keep_alive.timeout_ms == 2300 && result->keep_alive.buffer_ms == 700));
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
    REQUIRE((values.record_set(source, layout, 3, {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::int64_t{-1})}, error)));
    REQUIRE((!contract->read(values, source, error)));
    REQUIRE((values.record_set(source, layout, 3, {VJ_VALUE_INT, 0, 0}, error)));
    REQUIRE((values.record_set(source, layout, 4, {VJ_VALUE_INT, 0, std::bit_cast<std::uint64_t>(std::int64_t{-1})}, error)));
    REQUIRE((!contract->read(values, source, error)));
    REQUIRE((values.record_set(source, layout, 4, {VJ_VALUE_INT, 0, 0}, error)));
    const auto invalid_host = *values.make_string(std::string("host\0suffix", 11), error);
    REQUIRE((values.record_set(source, layout, 2, invalid_host, error)));
    REQUIRE((!contract->read(values, source, error)));
    const auto empty_host = values.make_string("", error);
    REQUIRE((empty_host));
    REQUIRE((values.record_set(source, layout, 2, *empty_host, error)));
    REQUIRE((!contract->read(values, source, error)));
    REQUIRE((error == "HTTP host must be non-empty and contain no NUL bytes"));
    const auto hostname = values.make_string("localhost", error);
    REQUIRE((hostname));
    REQUIRE((values.record_set(source, layout, 2, *hostname, error)));
    result = contract->read(values, source, error);
    REQUIRE((result && result->host == "localhost"));
#if defined(__unix__) || defined(__APPLE__)
    HttpTransport hostname_transport(loop, [](auto, auto) {}, [](auto) {});
    REQUIRE_MESSAGE(hostname_transport.listen(result->host, 0, 1024, error), error);
    REQUIRE((hostname_transport.port() != 0));
    hostname_transport.close();
    hostname_transport.run();
#endif
    const auto ipv6_host = values.make_string("::1", error);
    REQUIRE((ipv6_host));
    REQUIRE((values.record_set(source, layout, 2, *ipv6_host, error)));
    REQUIRE((contract->read(values, source, error)));
    ValueStore foreign;
    REQUIRE((!contract->read(foreign, source, error)));
    IRModule missing{};
    REQUIRE((!HttpServerConfigValues::bind(missing, *graph, *layouts, values, error)));
    IRCompilerHostNominal duplicates[] = {anchor, anchor};
    module.compiler_host_nominals = duplicates; module.compiler_host_nominal_count = 2;
    REQUIRE((!HttpServerConfigValues::bind(module, *graph, *layouts, values, error)));
    module.compiler_host_nominals = &anchor; module.compiler_host_nominal_count = 1;
    const ValueType same_shape[] = {{ValueKind::Int}, {ValueKind::Int}, {ValueKind::String},
        {ValueKind::Int}, {ValueKind::Int}};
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

TEST_CASE("HTTP socket request decodes text and preserves raw bytes") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool callback_called = false;
    bool decoded_matches = false;
    std::string response;
    std::string client_error;
    const std::string expected_wire_body("\xef\xbb\xbf\xff", 4);
    const std::vector<std::uint8_t> expected_body_bytes{0xef, 0xbb, 0xbf, 0xff};
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest request) {
        const auto decoded = http_decode_request(request);
        callback_called = true;
        decoded_matches = request.method == "POST" && request.path == "/decode" &&
            decoded.body_text == "\xef\xbf\xbd" && decoded.body_bytes == expected_body_bytes;
        if (!owner->respond(id, {200, {}, "ok", {}, false}, error) && error.empty())
            error = "response was rejected";
        owner->close();
    }, [](auto) {});
    owner = &transport;
    REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(socket >= 0);
    timeval timeout{3, 0};
    REQUIRE(setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    REQUIRE(inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) == 1);
    REQUIRE(::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    std::string request = "POST /decode HTTP/1.1\r\nHost: localhost\r\nContent-Length: 4\r\nConnection: close\r\n\r\n";
    request += expected_wire_body;
    std::size_t sent = 0;
    while (sent < request.size()) {
        const auto count = ::send(socket, request.data() + sent, request.size() - sent, 0);
        if (count <= 0) {
            client_error = "loopback request write failed";
            break;
        }
        sent += static_cast<std::size_t>(count);
    }
    REQUIRE(client_error.empty());
    std::thread client([&] {
        char buffer[1024];
        for (;;) {
            const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
            if (count == 0) break;
            if (count < 0) {
                client_error = "loopback response read failed";
                try { loop.post([&transport] { transport.close(); }); }
                catch (...) { client_error = "loopback response read and event-loop shutdown failed"; }
                break;
            }
            response.append(buffer, static_cast<std::size_t>(count));
        }
        ::close(socket);
    });
    transport.run();
    client.join();
    CHECK(client_error.empty());
    CHECK(callback_called);
    CHECK(decoded_matches);
    CHECK(error.empty());
    // The transport uses Node's standard status reason phrase.
    CHECK(response.starts_with("HTTP/1.1 200 OK\r\n"));
    CHECK(response.ends_with("\r\n\r\nok"));
}
