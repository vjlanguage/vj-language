#include "doctest/doctest.h"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

using namespace vj::engine::cpp;

namespace {
int connect_to(unsigned port) {
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE(socket >= 0);
    timeval timeout{3, 0};
    REQUIRE(setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE(connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    return socket;
}

std::string exchange(unsigned port, const std::string& request) {
    const int socket = connect_to(port);
    std::size_t offset = 0;
    while (offset < request.size()) {
        const auto sent = ::send(socket, request.data() + offset, request.size() - offset, 0);
        REQUIRE(sent > 0);
        offset += static_cast<std::size_t>(sent);
    }
    std::string response;
    char buffer[1024];
    for (;;) {
        const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
        if (count == 0) break;
        REQUIRE(count > 0);
        response.append(buffer, static_cast<std::size_t>(count));
    }
    ::close(socket);
    return response;
}
}  // namespace

TEST_CASE("HTTP body limit returns a bodyless 413 for HEAD") {
    HttpTransport* owner = nullptr;
    std::string transport_error;
    unsigned dispatched = 0;
    HostLoop loop;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest request) {
        REQUIRE(request.path == "/stop");
        ++dispatched;
        REQUIRE(owner->respond(id, {200, {}, "done", {}, false}, transport_error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    REQUIRE(transport.listen("127.0.0.1", 0, 2, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);

    std::string oversized_head;
    std::string stop_response;
    std::thread client([&] {
        oversized_head = exchange(
            port,
            "HEAD /oversized HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\n"
            "Connection: close\r\n\r\nabc");
        stop_response = exchange(
            port, "GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
    });
    transport.run();
    client.join();

    REQUIRE(transport_error.empty());
    CHECK(dispatched == 1);
    CHECK(oversized_head.starts_with("HTTP/1.1 413 Payload Too Large\r\n"));
    CHECK(oversized_head.find("\r\nContent-Length: 27\r\n") != std::string::npos);
    CHECK(oversized_head.ends_with("\r\n\r\n"));
    CHECK(stop_response.ends_with("done"));
}
