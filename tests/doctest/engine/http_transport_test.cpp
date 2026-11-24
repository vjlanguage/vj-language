#include "vj/http_transport.hpp"
#include "vj/process_shutdown.hpp"
#include "doctest/doctest.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>
using namespace vj::engine::cpp;
int connect_to(unsigned port) {
    int socket = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE_UNARY(socket >= 0);
    timeval timeout{3, 0};
    REQUIRE_UNARY(setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    REQUIRE_UNARY(inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) == 1);
    REQUIRE_UNARY(connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    return socket;
}
void send_all(int socket, const std::string& bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        auto sent = send(socket, bytes.data() + offset, bytes.size() - offset, 0);
        REQUIRE_UNARY(sent > 0);
        offset += static_cast<std::size_t>(sent);
    }
}
std::string receive(int socket) {
    std::string result;
    char buffer[8192];
    while (auto size = recv(socket, buffer, sizeof(buffer), 0)) {
        REQUIRE_UNARY(size > 0);
        result.append(buffer, static_cast<std::size_t>(size));
    }
    return result;
}
void test_binary_and_chunked() {
    HttpTransport* owner = nullptr;
    std::uint64_t completed = 0;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, HttpTransportRequest request) {
        REQUIRE_UNARY(request.method == "POST" && request.path == "/echo" && request.query == "x=1");
        REQUIRE_UNARY(request.body == std::string("a\0b", 3));
        REQUIRE_UNARY(!request.remote_address.empty());
        unsigned duplicates = 0;
        for (const auto& [name, value] : request.headers)
            if (name == "x-duplicate") { REQUIRE_UNARY(value == "one" || value == "two"); ++duplicates; }
        REQUIRE_UNARY(duplicates == 2);
        REQUIRE_UNARY(!owner->respond(id, {200, {{"Bad\r\nName", "value"}}, "bad"}, error));
        REQUIRE_UNARY(owner->respond(id, {200, {{"Content-Type", "application/octet-stream"}}, request.body}, error));
        completed = id;
        REQUIRE_UNARY(!owner->respond(id, {200, {}, "again"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    REQUIRE_UNARY(port != 0);
    std::string response;
    std::thread client([&] {
        const auto socket = connect_to(port);
        send_all(socket, "POST /echo?x=1 HTTP/1.1\r\nHost: localhost\r\nX-Duplicate: one\r\nX-Duplicate: two\r\nTransfer-Encoding: chunked\r\nConnection: close\r\n\r\n3\r\n");
        send_all(socket, std::string("a\0b", 3) + "\r\n0\r\n\r\n");
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(completed);
    REQUIRE_UNARY(response.find("200") != std::string::npos);
    REQUIRE_UNARY(response.ends_with(std::string("a\0b", 3)));
}
void test_bodyless(const std::string& method, unsigned status) {
    HttpTransport* owner = nullptr;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto) {
        REQUIRE_UNARY(owner->respond(id, {status, {}, "content"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    std::string response;
    const auto port = transport.port();
    std::thread client([&] {
        const auto socket = connect_to(port);
        send_all(socket, method + " / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    const auto end = response.find("\r\n\r\n");
    REQUIRE_UNARY(end != std::string::npos && end + 4 == response.size());
    if (status == 204) REQUIRE_UNARY(response.find("Content-Length") == std::string::npos);
}
void test_bind_failure_and_body_limit() {
    int occupied = ::socket(AF_INET, SOCK_STREAM, 0);
    REQUIRE_UNARY(occupied >= 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    REQUIRE_UNARY(bind(occupied, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    REQUIRE_UNARY(::listen(occupied, 1) == 0);
    socklen_t size = sizeof(address);
    REQUIRE_UNARY(getsockname(occupied, reinterpret_cast<sockaddr*>(&address), &size) == 0);
    HttpTransport* owner = nullptr;
    unsigned dispatched = 0;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto request) {
        REQUIRE_UNARY(request.path == "/stop");
        ++dispatched;
        REQUIRE_UNARY(owner->respond(id, {200, {}, "done"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    REQUIRE_UNARY(!transport.listen("127.0.0.1", ntohs(address.sin_port), 2, error));
    REQUIRE_UNARY(!error.empty());
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 2, error));
    ::close(occupied);
    const auto port = transport.port();
    std::string rejected;
    std::thread client([&] {
        int socket = connect_to(port);
        send_all(socket, "POST /too-large HTTP/1.1\r\nHost: localhost\r\nContent-Length: 3\r\nConnection: close\r\n\r\nabc");
        rejected = receive(socket);
        ::close(socket);
        socket = connect_to(port);
        send_all(socket, "GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
        REQUIRE_UNARY(receive(socket).ends_with("done"));
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(dispatched == 1 && rejected.find("413") != std::string::npos);
}
void test_client_abort_invalidates_response() {
    HttpTransport* owner = nullptr;
    std::uint64_t dispatched = 0, aborted = 0;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto) { dispatched = id; }, [&](auto id) {
        aborted = id;
        REQUIRE_UNARY(!owner->respond(id, {200, {}, "late"}, error));
        owner->close();
    });
    owner = &transport;
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::thread client([&] {
        const auto socket = connect_to(port);
        send_all(socket, "GET /pending HTTP/1.1\r\nHost: localhost\r\n\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        ::shutdown(socket, SHUT_RDWR);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(dispatched && aborted == dispatched);
}
void test_slow_reader_receives_complete_owned_response() {
    constexpr std::size_t body_size = 8 * 1024 * 1024;
    HttpTransport* owner = nullptr;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto request) {
        if (request.path == "/large") {
            REQUIRE_UNARY(owner->respond(id, {200, {}, std::string(body_size, 'x')}, error));
        } else {
            REQUIRE_UNARY(request.path == "/stop");
            REQUIRE_UNARY(owner->respond(id, {200, {}, "done"}, error));
            owner->close();
        }
    }, [](auto) {});
    owner = &transport;
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::thread client([&] {
        const auto socket = connect_to(port);
        send_all(socket, "GET /large HTTP/1.1\r\nHost: localhost\r\n\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        std::string response;
        char buffer[8192];
        std::size_t start = std::string::npos;
        while (start == std::string::npos || response.size() - start < body_size) {
            const auto count = recv(socket, buffer, sizeof(buffer), 0);
            REQUIRE_UNARY(count > 0);
            response.append(buffer, static_cast<std::size_t>(count));
            if (start == std::string::npos) {
                const auto delimiter = response.find("\r\n\r\n");
                if (delimiter != std::string::npos) start = delimiter + 4;
            }
        }
        REQUIRE_UNARY(response.size() - start == body_size);
        REQUIRE_UNARY(response.substr(start) == std::string(body_size, 'x'));
        send_all(socket, "GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
        REQUIRE_UNARY(receive(socket).ends_with("done"));
        ::close(socket);
    });
    transport.run();
    client.join();
}
void test_drain_preserves_admitted_response(bool through_signal = false) {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool drained = false;
    bool drain_requested = false;
    unsigned dispatched = 0;
    constexpr std::size_t size = 8 * 1024 * 1024;
    HttpTransport transport(loop, [&](auto id, auto) {
        ++dispatched;
        if (through_signal) {
            REQUIRE_UNARY(raise(SIGTERM) == 0);
            REQUIRE_UNARY(raise(SIGTERM) == 0);
        } else {
            owner->drain([&] { drained = true; });
            owner->drain([] { REQUIRE_UNARY(false); });
        }
        REQUIRE_UNARY(!owner->listen("127.0.0.1", 0, 1024, error));
        REQUIRE_UNARY(!drained);
        REQUIRE_UNARY(owner->respond(id, {200, {}, std::string(size, 'd')}, error));
        REQUIRE_UNARY(!drained);
    }, [](auto) { REQUIRE_UNARY(false); });
    owner = &transport;
    std::unique_ptr<ProcessShutdown> signals;
    if (through_signal) signals = std::make_unique<ProcessShutdown>(loop, [&] {
        if (drain_requested) return;
        drain_requested = true;
        transport.drain([&] { drained = true; });
        transport.drain([] { REQUIRE_UNARY(false); });
    });
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::string response;
    std::thread client([&] {
        const int socket = connect_to(port);
        send_all(socket, "GET / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(drained && dispatched == 1);
    if (through_signal) REQUIRE_UNARY(drain_requested && signals->requested() && !signals->failed());
    const auto delimiter = response.find("\r\n\r\n");
    REQUIRE_UNARY(delimiter != std::string::npos);
    REQUIRE_UNARY(response.substr(delimiter + 4) == std::string(size, 'd'));
}
void test_drain_preserves_bodyless_headers(unsigned status) {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool drained = false;
    const std::string header(8 * 1024 * 1024, 'h');
    HttpTransport transport(loop, [&](auto id, auto) {
        owner->drain([&] { drained = true; });
        REQUIRE_UNARY(owner->respond(id, {status, {{"X-Large", header}}, "unused"}, error));
        REQUIRE_UNARY(!drained);
    }, [](auto) { REQUIRE_UNARY(false); });
    owner = &transport;
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::string response;
    std::thread client([&] {
        const int socket = connect_to(port);
        send_all(socket, "HEAD / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(drained);
    REQUIRE_UNARY(response.find("X-Large: " + header + "\r\n") != std::string::npos);
    REQUIRE_UNARY(response.ends_with("\r\n\r\n"));
}
void test_idle_drain() {
    HostLoop loop;
    std::string error;
    bool completed = false;
    HttpTransport transport(loop, [](auto, auto) { REQUIRE_UNARY(false); }, [](auto) {});
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    transport.drain([&] { completed = true; });
    REQUIRE_UNARY(!completed);
    transport.run();
    REQUIRE_UNARY(completed);
}
void test_head_representation_length() {
    HostLoop loop;
    std::string error;
    HttpTransport transport(loop, [&](auto id, auto) {
        REQUIRE_UNARY(!transport.respond(id, {200, {{"Content-Length", " -1"}}, ""}, error));
        REQUIRE_UNARY(!transport.respond(id, {200, {{"Content-Length", "42"}, {"content-length", "43"}}, ""}, error));
        REQUIRE_UNARY(transport.respond(id, {200, {{"content-length", "42"}}, ""}, error));
        transport.close();
    }, [](auto) {});
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::string response;
    std::thread client([&] {
        const int socket = connect_to(port);
        send_all(socket, "HEAD / HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(response.find("Content-Length: 42\r\n") != std::string::npos);
    REQUIRE_UNARY(response.find("content-length: 42") == std::string::npos);
    REQUIRE_UNARY(response.ends_with("\r\n\r\n"));
}
void test_file_response(const std::string& method) {
    auto path = (std::filesystem::temp_directory_path() / "vj-http-response.XXXXXX").string();
    const int fd = mkstemp(path.data());
    REQUIRE_UNARY(fd >= 0);
    ::close(fd);
    std::string binary(8 * 1024 * 1024 + 17, '\0');
    for (std::size_t i = 0; i < binary.size(); ++i) binary[i] = static_cast<char>(i % 253);
    {
        std::ofstream file(path, std::ios::binary);
        file.write(binary.data(), static_cast<std::streamsize>(binary.size()));
        REQUIRE_UNARY(file);
    }
    HostLoop loop;
    std::string error;
    bool drained = false;
    HttpTransport transport(loop, [&](auto id, auto) {
        transport.drain([&] { drained = true; });
        REQUIRE_UNARY(transport.respond(id, {200, {{"Content-Type", "application/octet-stream"}}, "", path, true}, error));
        REQUIRE_UNARY(!std::filesystem::exists(path));
    }, [](auto) { REQUIRE_UNARY(false); });
    REQUIRE_UNARY(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::string response;
    std::thread client([&] {
        const int socket = connect_to(port);
        send_all(socket, method + " / HTTP/1.1\r\nHost: localhost\r\nConnection: keep-alive\r\n\r\n");
        std::this_thread::sleep_for(std::chrono::milliseconds(30));
        response = receive(socket);
        ::close(socket);
    });
    transport.run();
    client.join();
    REQUIRE_UNARY(drained);
    const auto delimiter = response.find("\r\n\r\n");
    REQUIRE_UNARY(delimiter != std::string::npos);
    REQUIRE_UNARY(response.find("Content-Length: " + std::to_string(binary.size())) < delimiter);
    REQUIRE_UNARY(response.substr(delimiter + 4) == (method == "HEAD" ? std::string{} : binary));
}

TEST_CASE("HEAD reports representation length") {
    test_head_representation_length();
}

TEST_CASE("GET returns a file response") {
    test_file_response("GET");
}

TEST_CASE("HEAD reports file size without sending its body") {
    test_file_response("HEAD");
}

TEST_CASE("Idle HTTP transport completes drain") {
    test_idle_drain();
}

TEST_CASE("Drain preserves HEAD headers for status 200") {
    test_drain_preserves_bodyless_headers(200);
}

TEST_CASE("Drain preserves bodyless headers for status 204") {
    test_drain_preserves_bodyless_headers(204);
}

TEST_CASE("Drain preserves bodyless headers for status 304") {
    test_drain_preserves_bodyless_headers(304);
}

TEST_CASE("Drain preserves an admitted response") {
    test_drain_preserves_admitted_response();
}

TEST_CASE("Signal-triggered drain preserves an admitted response") {
    test_drain_preserves_admitted_response(true);
}

TEST_CASE("Transport handles binary and chunked bodies") {
    test_binary_and_chunked();
}

TEST_CASE("HEAD responses carry no body") {
    test_bodyless("HEAD", 200);
}

TEST_CASE("GET status 204 carries no body") {
    test_bodyless("GET", 204);
}

TEST_CASE("GET status 304 carries no body") {
    test_bodyless("GET", 304);
}

TEST_CASE("Bind errors and body limits are handled") {
    test_bind_failure_and_body_limit();
}

TEST_CASE("Client abort invalidates its response") {
    test_client_abort_invalidates_response();
}

TEST_CASE("Slow readers receive the complete owned response") {
    test_slow_reader_receives_complete_owned_response();
}
