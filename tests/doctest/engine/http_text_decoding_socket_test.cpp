#include "doctest/doctest.h"

#include "vj/http_decoded_request.hpp"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <cstdint>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("HTTP listener decodes UTF-8 text and preserves request bytes") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    bool callback_matches = false;
    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest request) {
            const auto decoded = http_decode_request(request);
            const std::string expected_text = "\xef\xbf\xbd";
            const std::vector<std::uint8_t> expected_bytes{0xef, 0xbb, 0xbf, 0xff};
            callback_matches =
                decoded.body_text == expected_text && decoded.body_bytes == expected_bytes;
            owner->respond(id, {200, {}, decoded.body_text, {}, false}, transport_error);
        },
        [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::thread client([&] {
        const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
        if (socket < 0) {
            client_error = "could not create loopback socket";
            loop.post([&transport] { transport.close(); });
            return;
        }
        timeval timeout{3, 0};
        ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
            ::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            client_error = "could not connect to the loopback HTTP listener";
        } else {
            std::string request =
                "POST /decode HTTP/1.1\r\n"
                "Host: example.test\r\n"
                "Content-Length: 4\r\n"
                "Connection: close\r\n\r\n";
            request.append("\xef\xbb\xbf\xff", 4);
            std::size_t sent = 0;
            while (sent < request.size()) {
                const auto count = ::send(socket, request.data() + sent, request.size() - sent, 0);
                if (count <= 0) {
                    client_error = "could not send the loopback HTTP request";
                    break;
                }
                sent += static_cast<std::size_t>(count);
            }
            if (client_error.empty()) {
                char buffer[1024];
                for (;;) {
                    const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
                    if (count == 0)
                        break;
                    if (count < 0) {
                        client_error = "could not read the loopback HTTP response";
                        break;
                    }
                    response.append(buffer, static_cast<std::size_t>(count));
                }
            }
        }
        ::close(socket);
        try {
            loop.post([&transport] { transport.close(); });
        } catch (...) {
            client_error += "; could not stop the HTTP event loop";
        }
    });

    transport.run();
    client.join();

    CHECK(client_error.empty());
    CHECK(transport_error.empty());
    CHECK(callback_matches);
    CHECK(response.starts_with("HTTP/1.1 200 OK\r\n"));
    CHECK(response.ends_with("\r\n\r\n\xef\xbf\xbd"));
}
