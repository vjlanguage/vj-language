#include "doctest/doctest.h"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

TEST_CASE("HTTP listener applies content-encoding policy before request admission") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    unsigned admitted = 0;
    unsigned aborted = 0;
    std::vector<std::string> responses;
    HttpTransport transport(loop, [&](auto id, auto request) {
        REQUIRE_UNARY(request.path == "/identity" || request.path == "/stop");
        REQUIRE(id == ++admitted);
        REQUIRE(owner->respond(id, {200, {}, "accepted", {}, false}, transport_error));
        if (request.path == "/stop") owner->close();
    }, [&](auto) { ++aborted; });
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::thread client([&] {
        const auto request = [&](const std::string& method, const std::string& path,
                                 const std::string& headers, const std::string& body,
                                 bool framed = true, bool persistent = false) {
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
                (persistent ? "Connection: keep-alive\r\n\r\n" : "Connection: close\r\n\r\n") + body;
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
        for (const auto* coding : {"gzip", "br", "", "identity, identity"})
            responses.push_back(request("POST", "/rejected", "Content-Encoding: " + std::string(coding) + "\r\n", "{}"));
        responses.push_back(request("POST", "/rejected",
            "Content-Encoding: identity\r\nContent-Encoding: identity\r\n", "{}"));
        responses.push_back(request("HEAD", "/rejected", "Content-Encoding: gzip\r\n", ""));
        responses.push_back(request("GET", "/rejected", "Content-Encoding: gzip\r\n", ""));
        responses.push_back(request("GET", "/rejected", "Content-Encoding: gzip\r\n", "", false, true));
        responses.push_back(request("POST", "/rejected", "cOnTeNt-EnCoDiNg: gzip\r\n", "{}"));
        for (const auto* headers : {"", "Content-Encoding: identity\r\n", "Content-Encoding: \tIdEnTiTy \t\r\n",
                                    "cOnTeNt-EnCoDiNg: \tIdEnTiTy \t\r\n"})
            responses.push_back(request("POST", "/identity", headers, "{}"));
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
    CHECK(admitted == 5);
    CHECK(aborted == 0);
    REQUIRE(responses.size() == 14);
    for (std::size_t index = 0; index < 9; ++index) {
        const auto& response = responses[index];
        CHECK(response.starts_with("HTTP/1.1 415 "));
        const auto header_end = response.find("\r\n\r\n");
        REQUIRE(header_end != std::string::npos);
        std::string lowered = response.substr(0, header_end + 4);
        for (char& ch : lowered) if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        CHECK(lowered.find("\r\ncontent-type: text/plain; charset=utf-8\r\n") != std::string::npos);
        CHECK(lowered.find("\r\ncontent-length: 28\r\n") != std::string::npos);
        CHECK(lowered.find("\r\naccept-encoding: identity\r\n") != std::string::npos);
        CHECK(lowered.find("\r\nconnection: close\r\n") != std::string::npos);
        CHECK(response.ends_with(index == 5 ? "\r\n\r\n" : "\r\n\r\nunsupported content encoding"));
    }
    for (std::size_t index = 9; index < responses.size(); ++index)
        CHECK(responses[index].ends_with("\r\n\r\naccepted"));
}
