#include "doctest/doctest.h"
#include "vj/http_remote_address.hpp"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

using namespace vj::engine::cpp;

namespace {
int connect_to(unsigned port, int family, std::string& error) {
    const int socket = ::socket(family, SOCK_STREAM, 0);
    if (socket < 0) {
        error = "could not create loopback socket";
        return -1;
    }
    timeval timeout{3, 0};
    if (setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0) {
        error = "could not set socket receive timeout";
        ::close(socket);
        return -1;
    }
    if (family == AF_INET6) {
        sockaddr_in6 address{};
        address.sin6_family = AF_INET6;
        address.sin6_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET6, "::1", &address.sin6_addr) != 1 ||
            connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            error = "could not connect to IPv6 loopback HTTP listener";
            ::close(socket);
            return -1;
        }
    } else {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
            connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            error = "could not connect to IPv4 loopback HTTP listener";
            ::close(socket);
            return -1;
        }
    }
    return socket;
}

std::string exchange(unsigned port, int family, std::string& error) {
    const int socket = connect_to(port, family, error);
    if (socket < 0)
        return {};
    constexpr std::string_view request =
        "GET /remote-address HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
    std::size_t offset = 0;
    while (offset < request.size()) {
        const auto sent = send(socket, request.data() + offset, request.size() - offset, 0);
        if (sent <= 0) {
            error = "could not send IPv6 loopback HTTP request";
            ::close(socket);
            return {};
        }
        offset += static_cast<std::size_t>(sent);
    }
    std::string response;
    char buffer[1024];
    for (;;) {
        const auto count = recv(socket, buffer, sizeof(buffer), 0);
        if (count == 0)
            break;
        if (count < 0) {
            error = "could not read IPv6 loopback HTTP response";
            break;
        }
        response.append(buffer, static_cast<std::size_t>(count));
    }
    ::close(socket);
    return response;
}

template <std::size_t N>
std::string_view bytes(const std::array<std::uint8_t, N>& address) {
    return {reinterpret_cast<const char*>(address.data()), address.size()};
}
}  // namespace

TEST_CASE("HTTP remote address is canonical for IPv4 and IPv6 peers") {
    const std::array<std::uint8_t, 4> ipv4_loopback{127, 0, 0, 1};
    const std::array<std::uint8_t, 16> ipv6_loopback{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    };
    const std::array<std::uint8_t, 16> ipv6_rfc5952{
        0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    };
    const std::array<std::uint8_t, 16> ipv4_mapped{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xff, 0xff, 192, 0, 2, 1,
    };
    CHECK(http_remote_address_text(bytes(ipv4_loopback)) == "127.0.0.1");
    CHECK(http_remote_address_text(bytes(ipv6_loopback)) == "::1");
    CHECK(http_remote_address_text(bytes(ipv6_rfc5952)) == "2001:db8::1");
    CHECK(http_remote_address_text(bytes(ipv4_mapped)) == "::ffff:192.0.2.1");

    const auto exercise_socket_boundary = [](const std::string& bind_address, int family,
                                             std::string_view expected_address) {
        HostLoop loop;
        HttpTransport* owner = nullptr;
        std::string error;
        std::string client_error;
        std::string response;
        HttpTransport transport(
            loop,
            [&](auto id, HttpTransportRequest request) {
                CHECK(request.remote_address == expected_address);
                REQUIRE(owner->respond(id, {200, {}, "ok", {}, false}, error));
                owner->close();
            },
            [](auto) {});
        owner = &transport;
        REQUIRE(transport.listen(bind_address, 0, 1024, error));
        REQUIRE(transport.port() != 0);

        std::thread client([&] { response = exchange(transport.port(), family, client_error); });
        transport.run();
        client.join();

        REQUIRE(error.empty());
        REQUIRE(client_error.empty());
        CHECK(response.starts_with("HTTP/1.1 200 "));
        CHECK(response.ends_with("\r\n\r\nok"));
    };
    exercise_socket_boundary("127.0.0.1", AF_INET, "127.0.0.1");
    exercise_socket_boundary("::1", AF_INET6, "::1");
}
