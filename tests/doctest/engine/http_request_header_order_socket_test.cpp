#include "doctest/doctest.h"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <utility>
#include <vector>
#include <string_view>

using namespace vj::engine::cpp;

TEST_CASE("HTTP request headers have stable name order and preserve duplicate value order") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    std::string client_error;
    std::string response;
    std::vector<std::pair<std::string, std::string>> custom_headers;
    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest request) {
            for (const auto& header : request.headers) {
                if (header.first.starts_with("x-"))
                    custom_headers.push_back(header);
            }
            REQUIRE(owner->respond(id, {200, {}, "ok", {}, false}, error));
            owner->close();
        },
        [](auto) {});
    owner = &transport;
    REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    REQUIRE(transport.port() != 0);

    std::thread client([&] {
        const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
        if (socket < 0) {
            client_error = "could not create loopback socket";
            return;
        }
        timeval timeout{3, 0};
        if (::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0) {
            client_error = "could not set loopback socket timeout";
            ::close(socket);
            return;
        }
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(transport.port()));
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            client_error = "could not connect to HTTP listener";
            ::close(socket);
            return;
        }

        constexpr std::string_view request =
            "GET /headers HTTP/1.1\r\nHost: example.test\r\nX-Zeta: first\r\n"
            "X-Alpha: middle\r\nX-Zeta: second\r\nConnection: close\r\n\r\n";
        std::size_t offset = 0;
        while (offset < request.size()) {
            const auto sent = ::send(socket, request.data() + offset, request.size() - offset, 0);
            if (sent <= 0) {
                client_error = "could not send loopback HTTP request";
                ::close(socket);
                return;
            }
            offset += static_cast<std::size_t>(sent);
        }
        char buffer[1024];
        for (;;) {
            const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
            if (count == 0)
                break;
            if (count < 0) {
                client_error = "could not read HTTP response";
                break;
            }
            response.append(buffer, static_cast<std::size_t>(count));
        }
        ::close(socket);
    });
    transport.run();
    client.join();

    REQUIRE(error.empty());
    REQUIRE(client_error.empty());
    CHECK(custom_headers == std::vector<std::pair<std::string, std::string>>{
                                {"x-alpha", "middle"}, {"x-zeta", "first"}, {"x-zeta", "second"}});
    CHECK(response.starts_with("HTTP/1.1 200 "));
    CHECK(response.ends_with("\r\n\r\nok"));
}
