#include "doctest/doctest.h"
#include "vj/http_decoded_request.hpp"
#include "vj/http_transport.hpp"
#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
#include <thread>

using namespace vj::engine::cpp;

TEST_CASE("HTTP multipart socket request preserves decoded text and part bytes") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool callback_called = false;
    std::optional<HttpRequestValueInput> decoded_request;
    std::string response;
    std::string client_error;

    std::string body =
        "--VjBoundary\r\n"
        "Content-Disposition: form-data; name=caption\r\n"
        "Content-Type: text/plain; charset=utf-8\r\n\r\n";
    body.append("\xef\xbb\xbf\xff", 4);
    body +=
        "\r\n--VjBoundary\r\n"
        "Content-Disposition: form-data; name=upload; filename=\"dir/file.bin\"\r\n"
        "Content-Type: application/octet-stream\r\n\r\n";
    body.append("\0\xff", 2);
    body += "\r\n--VjBoundary--\r\n";
    const std::vector<std::uint8_t> expected_text_bytes{0xef, 0xbb, 0xbf, 0xff};
    const std::vector<std::uint8_t> expected_file_bytes{0, 0xff};

    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest request) {
            decoded_request = http_decode_request(request);
            callback_called = true;
            if (!owner->respond(id, {200, {}, "ok", {}, false}, error) && error.empty())
                error = "response was rejected";
            owner->close();
        },
        [](auto) {});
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

    std::string request =
        "POST /upload HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Type: multipart/form-data; boundary=VjBoundary\r\n"
        "Content-Length: " +
        std::to_string(body.size()) +
        "\r\n"
        "Connection: close\r\n\r\n" +
        body;
    std::size_t sent = 0;
    while (sent < request.size()) {
        const auto count = ::send(socket, request.data() + sent, request.size() - sent, 0);
        if (count <= 0) {
            client_error = "loopback multipart request write failed";
            break;
        }
        sent += static_cast<std::size_t>(count);
    }
    REQUIRE(client_error.empty());

    std::thread client([&] {
        char buffer[1024];
        for (;;) {
            const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
            if (count == 0)
                break;
            if (count < 0) {
                client_error = "loopback multipart response read failed";
                try {
                    loop.post([&transport] { transport.close(); });
                } catch (...) {
                    client_error = "multipart response read and event-loop shutdown failed";
                }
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
    REQUIRE(decoded_request.has_value());
    const auto& decoded = *decoded_request;
    CHECK(decoded.method == "POST");
    CHECK(decoded.path == "/upload");
    CHECK(decoded.body_text.empty());
    CHECK(decoded.body_bytes == std::vector<std::uint8_t>(body.begin(), body.end()));
    CHECK_FALSE(decoded.multipart_error.has_value());
    REQUIRE(decoded.multipart_parts.size() == 2);
    CHECK(decoded.multipart_parts[0].field_name == "caption");
    CHECK(decoded.multipart_parts[0].content_type ==
          std::optional<std::string>("text/plain; charset=utf-8"));
    CHECK(decoded.multipart_parts[0].text == std::optional<std::string>("\xef\xbf\xbd"));
    CHECK(decoded.multipart_parts[0].bytes == expected_text_bytes);
    CHECK(decoded.multipart_parts[1].field_name == "upload");
    CHECK(decoded.multipart_parts[1].file_name == std::optional<std::string>("file.bin"));
    CHECK(decoded.multipart_parts[1].content_type ==
          std::optional<std::string>("application/octet-stream"));
    CHECK_FALSE(decoded.multipart_parts[1].text.has_value());
    CHECK(decoded.multipart_parts[1].bytes == expected_file_bytes);
    CHECK(error.empty());
    CHECK(response.starts_with("HTTP/1.1 200 OK\r\n"));
    CHECK(response.ends_with("\r\n\r\nok"));
}

TEST_CASE("HTTP multipart duplicate semantic headers are rejected after a preamble") {
    HttpTransportRequest request;
    request.headers.emplace_back("Content-Type", "multipart/form-data; boundary=VjBoundary");
    request.body =
        "preamble\r\n--VjBoundary\r\n"
        "Content-Disposition: form-data; name=first\r\n"
        "Content-Disposition: form-data; name=second\r\n\r\n"
        "data\r\n--VjBoundary--\r\nepilogue";

    const auto decoded = http_decode_request(request);
    REQUIRE(decoded.multipart_error.has_value());
    CHECK(*decoded.multipart_error == "Duplicate Content-Disposition");
    CHECK(decoded.multipart_parts.empty());
}
