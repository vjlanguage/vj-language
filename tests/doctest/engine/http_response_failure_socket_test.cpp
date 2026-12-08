#include "doctest/doctest.h"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <string>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

namespace {
int connect_to(unsigned port, std::string& error) {
    const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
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
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<unsigned short>(port));
    if (inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
        connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
        error = "could not connect to loopback HTTP listener";
        ::close(socket);
        return -1;
    }
    return socket;
}

void send_request(int socket, const char* path, std::string& error) {
    const std::string request =
        std::string("GET ") + path + " HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
    std::size_t offset = 0;
    while (offset < request.size()) {
        const auto sent = send(socket, request.data() + offset, request.size() - offset, 0);
        if (sent <= 0) {
            error = "could not send loopback HTTP request";
            return;
        }
        offset += static_cast<std::size_t>(sent);
    }
}

std::string receive_response(int socket, std::string& error) {
    std::string response;
    char buffer[1024];
    for (;;) {
        const auto count = recv(socket, buffer, sizeof(buffer), 0);
        if (count == 0)
            return response;
        if (count < 0) {
            error = "could not read loopback HTTP response";
            return response;
        }
        response.append(buffer, static_cast<std::size_t>(count));
    }
}
}  // namespace

TEST_CASE("Invalid application response returns request-local 500 and keeps listener alive") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    unsigned dispatched = 0;
    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest request) {
            ++dispatched;
            if (request.path == "/invalid") {
                REQUIRE(owner->respond(
                    id,
                    {200,
                     {{"content-type", "text/plain"}, {"Content-Type", "application/json"}},
                     "bad",
                     "",
                     false},
                    error));
                REQUIRE(error.empty());
                return;
            }
            REQUIRE(request.path == "/valid");
            REQUIRE(owner->respond(id, {200, {}, "ok", "", false}, error));
            owner->close();
        },
        [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    const auto port = transport.port();
    std::string invalid_response;
    std::string valid_response;
    std::string client_error;
    const auto stop_transport = [&] { loop.post([&transport] { transport.close(); }); };
    std::thread client([&] {
        const int invalid_socket = connect_to(port, client_error);
        if (invalid_socket < 0) {
            stop_transport();
            return;
        }
        send_request(invalid_socket, "/invalid", client_error);
        if (!client_error.empty()) {
            ::close(invalid_socket);
            stop_transport();
            return;
        }
        invalid_response = receive_response(invalid_socket, client_error);
        ::close(invalid_socket);
        if (!client_error.empty()) {
            stop_transport();
            return;
        }

        const int valid_socket = connect_to(port, client_error);
        if (valid_socket < 0) {
            stop_transport();
            return;
        }
        send_request(valid_socket, "/valid", client_error);
        if (client_error.empty())
            valid_response = receive_response(valid_socket, client_error);
        ::close(valid_socket);
        if (!client_error.empty())
            stop_transport();
    });

    transport.run();
    client.join();

    REQUIRE(client_error.empty());
    REQUIRE(dispatched == 2);
    REQUIRE(invalid_response.starts_with("HTTP/1.1 500 "));
    const auto header_end = invalid_response.find("\r\n\r\n");
    REQUIRE(header_end != std::string::npos);
    const auto response_headers = invalid_response.substr(0, header_end);
    CHECK(response_headers.find("content-type: application/json") != std::string::npos);
    CHECK(response_headers.find("text/plain") == std::string::npos);
    CHECK(response_headers.find("content-type:", response_headers.find("content-type:") + 1) ==
          std::string::npos);
    REQUIRE(invalid_response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"));
    REQUIRE(valid_response.starts_with("HTTP/1.1 200 "));
    REQUIRE(valid_response.ends_with("\r\n\r\nok"));
}

TEST_CASE("Unexpected response-file inspection failure returns 500") {
    const auto loop_path = std::filesystem::temp_directory_path() /
                           ("vj-http-response-loop-" + std::to_string(::getpid()));
    REQUIRE(::symlink(loop_path.c_str(), loop_path.c_str()) == 0);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::filesystem::remove(path); }
    } cleanup{loop_path};

    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest) {
            REQUIRE(owner->respond(
                id,
                {200, {}, {}, loop_path.string(), false},
                error));
            owner->close();
        },
        [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    std::string response;
    std::string client_error;
    const auto stop_transport = [&] { loop.post([&transport] { transport.close(); }); };
    std::thread client([&] {
        const int socket = connect_to(transport.port(), client_error);
        if (socket < 0) {
            stop_transport();
            return;
        }
        send_request(socket, "/loop", client_error);
        if (client_error.empty()) response = receive_response(socket, client_error);
        ::close(socket);
        if (!client_error.empty()) stop_transport();
    });

    transport.run();
    client.join();

    REQUIRE(client_error.empty());
    CHECK(response.starts_with("HTTP/1.1 500 "));
    CHECK(response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"));
}

TEST_CASE("Unexpected response-file open failure returns 500") {
    const auto file_path = std::filesystem::temp_directory_path() /
                           ("vj-http-response-open-" + std::to_string(::getpid()));
    {
        std::ofstream file(file_path, std::ios::binary | std::ios::trunc);
        REQUIRE(file.is_open());
        file << "file body";
        REQUIRE(file.good());
    }
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() { std::filesystem::remove(path); }
    } cleanup{file_path};

    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string error;
    bool descriptor_limit_reached = false;
    HttpTransport transport(
        loop,
        [&](auto id, HttpTransportRequest) {
            std::vector<int> descriptors;
            for (;;) {
                const int descriptor = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
                if (descriptor < 0) {
                    descriptor_limit_reached = errno == EMFILE;
                    break;
                }
                descriptors.push_back(descriptor);
            }
            REQUIRE(descriptor_limit_reached);
            REQUIRE(owner->respond(
                id,
                {200, {}, {}, file_path.string(), false},
                error));
            REQUIRE(error.empty());
            owner->close();
        },
        [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, error));
    std::string response;
    std::string client_error;
    const auto stop_transport = [&] { loop.post([&transport] { transport.close(); }); };
    std::thread client([&] {
        const int socket = connect_to(transport.port(), client_error);
        if (socket < 0) {
            stop_transport();
            return;
        }
        send_request(socket, "/open", client_error);
        if (client_error.empty()) response = receive_response(socket, client_error);
        ::close(socket);
        if (!client_error.empty()) stop_transport();
    });

    transport.run();
    client.join();

    REQUIRE(client_error.empty());
    REQUIRE(descriptor_limit_reached);
    CHECK(response.starts_with("HTTP/1.1 500 "));
    CHECK(response.ends_with("\r\n\r\n{\"error\":\"internal_error\"}"));
}
