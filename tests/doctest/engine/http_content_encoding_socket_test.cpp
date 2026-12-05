#include "doctest/doctest.h"
#include "vj/http_transport.hpp"
#include "vj/entity_decoding.hpp"
#include "vj/entity_sha1.hpp"
#include "vj/text_decoding.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <filesystem>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("HTTP listener preserves encoded request bytes and honors response connection closure") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    unsigned admitted = 0;
    unsigned aborted = 0;
    std::vector<std::string> responses;
    std::string fileTemplate = (std::filesystem::temp_directory_path() / "vj-http-close-XXXXXX").string();
    const int file = ::mkstemp(fileTemplate.data());
    REQUIRE(file >= 0);
    struct Cleanup {
        std::string path;
        ~Cleanup() { ::unlink(path.c_str()); }
    } cleanup{fileTemplate};
    const std::string fileBody(128 * 1024 + 1, 'f');
    const auto fileSize = ::write(file, fileBody.data(), fileBody.size());
    ::close(file);
    REQUIRE(fileSize == static_cast<ssize_t>(fileBody.size()));

    const std::string binaryBody("\x1f\x8b\0\xff", 4);
    unsigned encoded = 0;
    HttpTransport transport(loop, [&](auto id, auto request) {
        if (request.path == "/encoded") {
            ++encoded;
            CHECK(request.body == binaryBody);
            CHECK(request.headers.end() != std::find(request.headers.begin(), request.headers.end(),
                std::pair<std::string, std::string>{"content-encoding", "gzip"}));
        }
        REQUIRE(id == ++admitted);
        const auto status = request.path == "/status600" ? 600u :
            request.path == "/status799" ? 799u : request.path == "/status999" ? 999u : 200u;
        const bool fileResponse = request.path == "/file";
        REQUIRE(owner->respond(id, {status, {{"Connection", "keep-alive, CLOSE"}},
            fileResponse ? "" : "accepted", fileResponse ? fileTemplate : "", false}, transport_error));
        if (request.path == "/stop") owner->close();
    }, [&](auto) { ++aborted; });
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::thread client([&] {
        const auto request = [&](const std::string& method, const std::string& path,
                                 const std::string& headers, const std::string& body,
                                 bool framed = true) {
            const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
            if (socket < 0) {
                client_error = "could not create loopback socket";
                return std::string{};
            }
            timeval timeout{5, 0};
            if (::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0) {
                client_error = "could not set loopback socket timeout";
                ::close(socket);
                return std::string{};
            }
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(static_cast<unsigned short>(port));
            address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
                client_error = "could not connect to loopback HTTP listener";
                ::close(socket);
                return std::string{};
            }
            const auto bytes = method + " " + path + " HTTP/1.1\r\nHost: localhost\r\n" + headers +
                (framed ? "Content-Length: " + std::to_string(body.size()) + "\r\n" : "") +
                "Connection: keep-alive\r\n\r\n" + body;
            std::size_t offset = 0;
            while (offset < bytes.size()) {
                const auto sent = ::send(socket, bytes.data() + offset, bytes.size() - offset, 0);
                if (sent <= 0) {
                    client_error = "could not send loopback HTTP request";
                    ::close(socket);
                    return std::string{};
                }
                offset += static_cast<std::size_t>(sent);
            }
            std::string response;
            char buffer[1024];
            for (;;) {
                const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
                if (count == 0) break;
                if (count < 0) {
                    client_error = "could not read loopback HTTP response";
                    break;
                }
                response.append(buffer, static_cast<std::size_t>(count));
            }
            ::close(socket);
            return response;
        };
        responses.push_back(request("POST", "/encoded", "Content-Encoding: gzip\r\n", binaryBody));
        responses.push_back(request("POST", "/encoded", "cOnTeNt-EnCoDiNg: gzip\r\n", binaryBody));
        responses.push_back(request("POST", "/identity", "Content-Encoding: Identity\r\n", "{}"));
        responses.push_back(request("GET", "/empty", "Content-Encoding: br\r\n", "", false));
        responses.push_back(request("HEAD", "/empty", "Content-Encoding: br\r\n", "", false));
        responses.push_back(request("GET", "/file", "", "", false));
        responses.push_back(request("GET", "/status600", "", "", false));
        responses.push_back(request("GET", "/status799", "", "", false));
        responses.push_back(request("GET", "/status999", "", "", false));
        responses.push_back(request("GET", "/stop", "", "", false));
        if (!client_error.empty()) {
            try { loop.post([&transport] { transport.close(); }); }
            catch (...) { client_error += "; could not stop the HTTP event loop"; }
        }
    });

    transport.run();
    client.join();

    CHECK(client_error.empty());
    CHECK(transport_error.empty());
    CHECK(admitted == 10);
    CHECK(encoded == 2);
    CHECK(aborted == 0);
    constexpr std::array statuses{200, 200, 200, 200, 200, 200, 600, 799, 999, 200};
    REQUIRE(responses.size() == statuses.size());
    for (std::size_t index = 0; index < responses.size(); ++index) {
        const auto& response = responses[index];
        CHECK(response.starts_with("HTTP/1.1 " + std::to_string(statuses[index]) + " "));
        const auto headerEnd = response.find("\r\n\r\n");
        REQUIRE(headerEnd != std::string::npos);
        const std::string_view headers(response.data(), headerEnd + 2);
        const auto closeHeader = headers.find("\r\nConnection: close\r\n");
        REQUIRE(closeHeader != std::string::npos);
        CHECK(headers.find("\r\nConnection: ", closeHeader + 2) == std::string::npos);
        const auto payload = std::string_view(response).substr(headerEnd + 4);
        if (index == 4) CHECK(payload.empty());
        else if (index == 5) CHECK(payload == fileBody);
        else CHECK(payload == "accepted");
    }
}

TEST_CASE("HTTP entity primitives decode known representations within the output limit") {
    constexpr std::uint8_t gzip[] = {0x1f, 0x8b, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x13, 0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x07, 0x00, 0x86, 0xa6, 0x10,
        0x36, 0x05, 0x00, 0x00, 0x00};
    constexpr std::uint8_t deflate[] = {0x78, 0x9c, 0xcb, 0x48, 0xcd, 0xc9, 0xc9,
        0x07, 0x00, 0x06, 0x2c, 0x02, 0x15};
    constexpr std::uint8_t brotli[] = {0x0b, 0x02, 0x80, 0x68, 0x65, 0x6c, 0x6c, 0x6f, 0x03};
    for (const auto& [name, input] : std::array<std::pair<std::string_view, std::span<const std::uint8_t>>, 3>{
             {{"gzip", gzip}, {"deflate", deflate}, {"br", brotli}}}) {
        CAPTURE(name);
        const auto inflated = inflateEntity(input, name, 5);
        CHECK(inflated.status == 0);
        CHECK(std::string(inflated.bytes.begin(), inflated.bytes.end()) == "hello");
        const auto oversized = inflateEntity(input, name, 4);
        CHECK(oversized.status == 413);
        CHECK(oversized.bytes.empty());
        const auto truncated = inflateEntity(input.first(input.size() - 1), name, 5);
        CHECK(truncated.status == 400);
        CHECK(truncated.bytes.empty());
        std::vector<std::uint8_t> trailing(input.begin(), input.end());
        trailing.push_back(0);
        CHECK(inflateEntity(trailing, name, 5).bytes == inflated.bytes);
        trailing.back() = 1;
        if (name == "gzip") CHECK(inflateEntity(trailing, name, 5).status == 400);
        else CHECK(inflateEntity(trailing, name, 5).bytes == inflated.bytes);
    }
    CHECK(inflateEntity(gzip, "unknown", 5).status == 415);
    std::vector<std::uint8_t> concatenated(std::begin(gzip), std::end(gzip));
    concatenated.insert(concatenated.end(), std::begin(gzip), std::end(gzip));
    CHECK(inflateEntity(concatenated, "gzip", 10).bytes.size() == 10);
    CHECK(inflateEntity(concatenated, "gzip", 9).status == 413);

    CHECK(decodeEntityText("\xef\xbb\xbf" "x\xe2\x82", "UTF-8") == "x\xef\xbf\xbd");
    CHECK(decodeEntityText(std::string_view("\xfe\xff\0" "A\xd8\x3d\xde\x00", 8),
                           "utf-16") == "A😀");
    CHECK(decodeEntityText(std::string_view("\xff\xfe\x3d\xd8\x00\xde", 6),
                           "utf-16le") == "😀");
    CHECK(decodeEntityText("\xe9", "iso-8859-1") == "é");
    CHECK(decodeEntityText("\x80", "windows-1252") == "€");
    CHECK(!decodeEntityText("x", "unknown"));

    std::string error;
    CHECK(sha1Base64("", error) == "2jmj7l5rSw0yVb/vlWAYkK/YBwk");
    CHECK(sha1Base64("hello", error) == "qvTGHdzF6KLavt4PO0gs2a6pQ00");
}
