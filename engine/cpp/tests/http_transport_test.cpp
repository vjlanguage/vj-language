#include "vj/http_transport.hpp"
#include "vj/process_shutdown.hpp"
#include <cassert>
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
    assert(socket >= 0);
    timeval timeout{3, 0};
    assert(setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    assert(inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) == 1);
    assert(connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    return socket;
}
void send_all(int socket, const std::string& bytes) {
    std::size_t offset = 0;
    while (offset < bytes.size()) {
        auto sent = send(socket, bytes.data() + offset, bytes.size() - offset, 0);
        assert(sent > 0);
        offset += static_cast<std::size_t>(sent);
    }
}
std::string receive(int socket) {
    std::string result;
    char buffer[8192];
    while (auto size = recv(socket, buffer, sizeof(buffer), 0)) {
        assert(size > 0);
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
        assert(request.method == "POST" && request.path == "/echo" && request.query == "x=1");
        assert(request.body == std::string("a\0b", 3));
        assert(!request.remote_address.empty());
        unsigned duplicates = 0;
        for (const auto& [name, value] : request.headers)
            if (name == "x-duplicate") { assert(value == "one" || value == "two"); ++duplicates; }
        assert(duplicates == 2);
        assert(!owner->respond(id, {200, {{"Bad\r\nName", "value"}}, "bad"}, error));
        assert(owner->respond(id, {200, {{"Content-Type", "application/octet-stream"}}, request.body}, error));
        completed = id;
        assert(!owner->respond(id, {200, {}, "again"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    assert(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    assert(port != 0);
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
    assert(completed);
    assert(response.find("200") != std::string::npos);
    assert(response.ends_with(std::string("a\0b", 3)));
}
void test_bodyless(const std::string& method, unsigned status) {
    HttpTransport* owner = nullptr;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto) {
        assert(owner->respond(id, {status, {}, "content"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(end != std::string::npos && end + 4 == response.size());
    if (status == 204) assert(response.find("Content-Length") == std::string::npos);
}
void test_bind_failure_and_body_limit() {
    int occupied = ::socket(AF_INET, SOCK_STREAM, 0);
    assert(occupied >= 0);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    assert(bind(occupied, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0);
    assert(::listen(occupied, 1) == 0);
    socklen_t size = sizeof(address);
    assert(getsockname(occupied, reinterpret_cast<sockaddr*>(&address), &size) == 0);
    HttpTransport* owner = nullptr;
    unsigned dispatched = 0;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto request) {
        assert(request.path == "/stop");
        ++dispatched;
        assert(owner->respond(id, {200, {}, "done"}, error));
        owner->close();
    }, [](auto) {});
    owner = &transport;
    assert(!transport.listen("127.0.0.1", ntohs(address.sin_port), 2, error));
    assert(!error.empty());
    assert(transport.listen("127.0.0.1", 0, 2, error));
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
        assert(receive(socket).ends_with("done"));
        ::close(socket);
    });
    transport.run();
    client.join();
    assert(dispatched == 1 && rejected.find("413") != std::string::npos);
}
void test_client_abort_invalidates_response() {
    HttpTransport* owner = nullptr;
    std::uint64_t dispatched = 0, aborted = 0;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto) { dispatched = id; }, [&](auto id) {
        aborted = id;
        assert(!owner->respond(id, {200, {}, "late"}, error));
        owner->close();
    });
    owner = &transport;
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(dispatched && aborted == dispatched);
}
void test_slow_reader_receives_complete_owned_response() {
    constexpr std::size_t body_size = 8 * 1024 * 1024;
    HttpTransport* owner = nullptr;
    std::string error;
    HostLoop loop;
    HttpTransport transport(loop,[&](auto id, auto request) {
        if (request.path == "/large") {
            assert(owner->respond(id, {200, {}, std::string(body_size, 'x')}, error));
        } else {
            assert(request.path == "/stop");
            assert(owner->respond(id, {200, {}, "done"}, error));
            owner->close();
        }
    }, [](auto) {});
    owner = &transport;
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
            assert(count > 0);
            response.append(buffer, static_cast<std::size_t>(count));
            if (start == std::string::npos) {
                const auto delimiter = response.find("\r\n\r\n");
                if (delimiter != std::string::npos) start = delimiter + 4;
            }
        }
        assert(response.size() - start == body_size);
        assert(response.substr(start) == std::string(body_size, 'x'));
        send_all(socket, "GET /stop HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n");
        assert(receive(socket).ends_with("done"));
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
            assert(raise(SIGTERM) == 0);
            assert(raise(SIGTERM) == 0);
        } else {
            owner->drain([&] { drained = true; });
            owner->drain([] { assert(false); });
        }
        assert(!owner->listen("127.0.0.1", 0, 1024, error));
        assert(!drained);
        assert(owner->respond(id, {200, {}, std::string(size, 'd')}, error));
        assert(!drained);
    }, [](auto) { assert(false); });
    owner = &transport;
    std::unique_ptr<ProcessShutdown> signals;
    if (through_signal) signals = std::make_unique<ProcessShutdown>(loop, [&] {
        if (drain_requested) return;
        drain_requested = true;
        transport.drain([&] { drained = true; });
        transport.drain([] { assert(false); });
    });
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(drained && dispatched == 1);
    if (through_signal) assert(drain_requested && signals->requested() && !signals->failed());
    const auto delimiter = response.find("\r\n\r\n");
    assert(delimiter != std::string::npos);
    assert(response.substr(delimiter + 4) == std::string(size, 'd'));
}
void test_drain_preserves_bodyless_headers(unsigned status) {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool drained = false;
    const std::string header(8 * 1024 * 1024, 'h');
    HttpTransport transport(loop, [&](auto id, auto) {
        owner->drain([&] { drained = true; });
        assert(owner->respond(id, {status, {{"X-Large", header}}, "unused"}, error));
        assert(!drained);
    }, [](auto) { assert(false); });
    owner = &transport;
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(drained);
    assert(response.find("X-Large: " + header + "\r\n") != std::string::npos);
    assert(response.ends_with("\r\n\r\n"));
}
void test_idle_drain() {
    HostLoop loop;
    std::string error;
    bool completed = false;
    HttpTransport transport(loop, [](auto, auto) { assert(false); }, [](auto) {});
    assert(transport.listen("127.0.0.1", 0, 1024, error));
    transport.drain([&] { completed = true; });
    assert(!completed);
    transport.run();
    assert(completed);
}
void test_head_representation_length() {
    HostLoop loop;
    std::string error;
    HttpTransport transport(loop, [&](auto id, auto) {
        assert(!transport.respond(id, {200, {{"Content-Length", " -1"}}, ""}, error));
        assert(!transport.respond(id, {200, {{"Content-Length", "42"}, {"content-length", "43"}}, ""}, error));
        assert(transport.respond(id, {200, {{"content-length", "42"}}, ""}, error));
        transport.close();
    }, [](auto) {});
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(response.find("Content-Length: 42\r\n") != std::string::npos);
    assert(response.find("content-length: 42") == std::string::npos);
    assert(response.ends_with("\r\n\r\n"));
}
void test_file_response(const std::string& method) {
    auto path = (std::filesystem::temp_directory_path() / "vj-http-response.XXXXXX").string();
    const int fd = mkstemp(path.data());
    assert(fd >= 0);
    ::close(fd);
    std::string binary(8 * 1024 * 1024 + 17, '\0');
    for (std::size_t i = 0; i < binary.size(); ++i) binary[i] = static_cast<char>(i % 253);
    {
        std::ofstream file(path, std::ios::binary);
        file.write(binary.data(), static_cast<std::streamsize>(binary.size()));
        assert(file);
    }
    HostLoop loop;
    std::string error;
    bool drained = false;
    HttpTransport transport(loop, [&](auto id, auto) {
        transport.drain([&] { drained = true; });
        assert(transport.respond(id, {200, {{"Content-Type", "application/octet-stream"}}, "", path, true}, error));
        assert(!std::filesystem::exists(path));
    }, [](auto) { assert(false); });
    assert(transport.listen("127.0.0.1", 0, 1024, error));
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
    assert(drained);
    const auto delimiter = response.find("\r\n\r\n");
    assert(delimiter != std::string::npos);
    assert(response.find("Content-Length: " + std::to_string(binary.size())) < delimiter);
    assert(response.substr(delimiter + 4) == (method == "HEAD" ? std::string{} : binary));
}
int main() {
    test_head_representation_length();
    test_file_response("GET");
    test_file_response("HEAD");
    test_idle_drain();
    test_drain_preserves_bodyless_headers(200);
    test_drain_preserves_bodyless_headers(204);
    test_drain_preserves_bodyless_headers(304);
    test_drain_preserves_admitted_response();
    test_drain_preserves_admitted_response(true);
    test_binary_and_chunked();
    test_bodyless("HEAD", 200);
    test_bodyless("GET", 204);
    test_bodyless("GET", 304);
    test_bind_failure_and_body_limit();
    test_client_abort_invalidates_response();
    test_slow_reader_receives_complete_owned_response();
}
