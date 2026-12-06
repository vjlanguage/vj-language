#include "doctest/doctest.h"
#include "vj/http_transport.hpp"

#include <arpa/inet.h>
#include <algorithm>
#include <cctype>
#include <condition_variable>
#include <filesystem>
#include <fcntl.h>
#include <mutex>
#include <string>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>
#include <vector>

using namespace vj::engine::cpp;

namespace {

struct MutatedFileResponse {
    std::string response;
    std::string transport_error;
    std::string client_error;
    std::size_t representation_length = 0;
};

MutatedFileResponse serve_file_after_mutation(bool truncate_after_open) {
    constexpr std::size_t representation_length = 32 * 1024 * 1024;
    std::string path_template =
        (std::filesystem::temp_directory_path() / "vj-http-file-mutation-XXXXXX").string();
    std::vector<char> writable_path(path_template.begin(), path_template.end());
    writable_path.push_back('\0');
    const int file = ::mkstemp(writable_path.data());
    REQUIRE(file >= 0);
    const std::string file_path(writable_path.data());
    struct TemporaryFile {
        std::string path;
        int descriptor;
        ~TemporaryFile() {
            if (descriptor >= 0) ::close(descriptor);
            ::unlink(path.c_str());
        }
    } cleanup{file_path, file};
    REQUIRE(::ftruncate(file, static_cast<off_t>(representation_length)) == 0);

    HostLoop loop;
    HttpTransport* owner = nullptr;
    MutatedFileResponse result;
    result.representation_length = representation_length;
    std::mutex mutation_mutex;
    std::condition_variable mutation_ready;
    bool mutated = false;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest) {
        const bool accepted = owner->respond(
            id, {200, {}, {}, file_path, false}, result.transport_error);
        if (accepted) {
            if (truncate_after_open) {
                if (::ftruncate(file, 0) != 0)
                    result.transport_error = "could not truncate the opened response file";
            } else {
                constexpr char appended[] = "outside representation snapshot";
                const auto written = ::pwrite(file, appended, sizeof(appended) - 1,
                                              static_cast<off_t>(representation_length));
                if (written != static_cast<ssize_t>(sizeof(appended) - 1))
                    result.transport_error = "could not grow the opened response file";
            }
        }
        {
            std::lock_guard lock(mutation_mutex);
            mutated = true;
        }
        mutation_ready.notify_one();
        owner->drain([owner] { owner->close(); });
    }, [](auto) {});
    owner = &transport;
    std::string listen_error;
    REQUIRE(transport.listen("127.0.0.1", 0, 1024, listen_error));
    const auto port = transport.port();
    REQUIRE(port != 0);

    std::thread client([&] {
        const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
        if (socket < 0) {
            result.client_error = "could not create loopback socket";
            loop.post([&transport] { transport.close(); });
            return;
        }
        timeval timeout{15, 0};
        ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
            ::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            result.client_error = "could not connect to the loopback HTTP listener";
            ::close(socket);
            loop.post([&transport] { transport.close(); });
            return;
        }
        constexpr std::string_view request =
            "GET /download HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
        const auto sent = ::send(socket, request.data(), request.size(), 0);
        if (sent != static_cast<ssize_t>(request.size())) {
            result.client_error = "could not send the loopback HTTP request";
            ::close(socket);
            loop.post([&transport] { transport.close(); });
            return;
        }
        {
            std::unique_lock lock(mutation_mutex);
            if (!mutation_ready.wait_for(lock, std::chrono::seconds(10), [&] { return mutated; })) {
                result.client_error = "response file was not mutated after transport open";
                ::close(socket);
                loop.post([&transport] { transport.close(); });
                return;
            }
        }
        char buffer[64 * 1024];
        for (;;) {
            const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
            if (count == 0) break;
            if (count < 0) {
                result.client_error = "could not read the loopback HTTP response";
                break;
            }
            result.response.append(buffer, static_cast<std::size_t>(count));
        }
        ::close(socket);
    });

    transport.run();
    client.join();
    return result;
}

std::pair<std::string_view, std::string_view> split_http_response(std::string_view response) {
    const auto end = response.find("\r\n\r\n");
    if (end == std::string_view::npos) return {};
    return {response.substr(0, end), response.substr(end + 4)};
}

std::string lowercase_ascii(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
}

}  // namespace

TEST_CASE("bodyless responses keep a one-shot file available for a later GET") {
    bool ranged = false;
    SUBCASE("full file") {}
    SUBCASE("file slice") { ranged = true; }
    std::string path_template =
        (std::filesystem::temp_directory_path() / "vj-http-head-file-XXXXXX").string();
    std::vector<char> writable_path(path_template.begin(), path_template.end());
    writable_path.push_back('\0');
    const int file = ::mkstemp(writable_path.data());
    REQUIRE(file >= 0);
    const std::string file_path(writable_path.data());
    struct TemporaryFile {
        std::string path;
        int descriptor;
        ~TemporaryFile() {
            if (descriptor >= 0) ::close(descriptor);
            ::unlink(path.c_str());
        }
    } cleanup{file_path, file};
    std::string payload = "file-response-payload";
    const std::size_t rangeStart = 19;
    const std::size_t rangeLength = 256 * 1024 + 13;
    if (ranged) {
        while (payload.size() < rangeStart + rangeLength + 20)
            payload += "0123456789abcdefghijklmnopqrstuvwxyz";
    }
    const auto representation = ranged
        ? std::string_view(payload).substr(rangeStart, rangeLength) : std::string_view(payload);
    const auto contentRange = "bytes " + std::to_string(rangeStart) + "-" +
        std::to_string(rangeStart + rangeLength - 1) + "/" + std::to_string(payload.size());
    const std::vector<HttpTransportResponse> invalidRanges = {
        {206, {}, {}, file_path, true},
        {206, {{"content-range", contentRange}, {"Content-Range", contentRange}}, {}, file_path, true},
        {206, {{"content-range", "bytes */5"}}, {}, file_path, true},
        {206, {{"content-range", "bytes 0-1/5"}}, {}, file_path, true},
        {206, {{"content-range", "bytes 9-8/" + std::to_string(payload.size())}}, {}, file_path, true},
        {206, {{"content-range", "bytes 0-" + std::to_string(payload.size()) + "/" +
            std::to_string(payload.size())}}, {}, file_path, true},
        {206, {{"content-range", "bytes 0-9999999999999999999999999999/" +
            std::to_string(payload.size())}}, {}, file_path, true},
    };
    const auto invalidCount = ranged ? invalidRanges.size() : 0;
    std::size_t written = 0;
    while (written < payload.size()) {
        const auto count = ::write(file, payload.data() + written, payload.size() - written);
        REQUIRE(count > 0);
        written += static_cast<std::size_t>(count);
    }
    REQUIRE(::close(file) == 0);
    cleanup.descriptor = -1;

    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::size_t request_count = 0;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest) {
        const auto index = request_count++;
        const auto status = index == invalidCount + 1 ? 204u : ranged ? 206u : 200u;
        HttpTransportResponse response{
            status, {{"content-type", "application/octet-stream"}}, {}, file_path, true};
        if (status == 206)
            response.headers.emplace_back("Content-Range", contentRange);
        const bool accepted = owner->respond(
            id, index < invalidCount ? invalidRanges[index] : std::move(response), transport_error);
        if (!accepted || request_count == invalidCount + 3) {
            owner->drain([owner] { owner->close(); });
        }
    }, [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::string head_response;
    std::string no_content_response;
    std::string get_response;
    std::vector<std::string> invalidResponses(invalidCount);
    std::string client_error;
    bool file_exists_after_head = false;
    bool file_exists_after_no_content = false;
    std::thread client([&] {
        auto fail = [&](std::string message) {
            client_error = std::move(message);
            try {
                loop.post([&transport] { transport.close(); });
            } catch (...) {
                client_error += "; could not stop the HTTP event loop";
            }
        };
        auto request = [&](const char* method, std::string& response) {
            const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
            if (socket < 0) {
                fail("could not create loopback socket");
                return false;
            }
            timeval timeout{3, 0};
            ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
            sockaddr_in address{};
            address.sin_family = AF_INET;
            address.sin_port = htons(static_cast<unsigned short>(port));
            if (::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
                ::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
                fail("could not connect to the loopback HTTP listener");
                ::close(socket);
                return false;
            }
            const std::string wire_request = std::string(method) +
                " /download HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
            std::size_t sent = 0;
            while (sent < wire_request.size()) {
                const auto count = ::send(
                    socket, wire_request.data() + sent, wire_request.size() - sent, 0);
                if (count <= 0) {
                    fail("could not send the loopback HTTP request");
                    ::close(socket);
                    return false;
                }
                sent += static_cast<std::size_t>(count);
            }
            char buffer[1024];
            for (;;) {
                const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
                if (count == 0) break;
                if (count < 0) {
                    fail("could not read the loopback HTTP response");
                    break;
                }
                response.append(buffer, static_cast<std::size_t>(count));
            }
            ::close(socket);
            return client_error.empty();
        };
        for (auto& response : invalidResponses) {
            if (!request("GET", response)) return;
        }
        if (!request("HEAD", head_response)) return;
        file_exists_after_head = std::filesystem::exists(file_path);
        if (!request("GET", no_content_response)) return;
        file_exists_after_no_content = std::filesystem::exists(file_path);
        request("GET", get_response);
    });

    transport.run();
    client.join();

    auto lower = [](std::string value) {
        std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        return value;
    };
    const auto head = lower(head_response);
    const auto no_content = lower(no_content_response);
    const auto get = get_response;
    const auto get_headers = lower(get);
    const auto head_body = head.find("\r\n\r\n");
    const auto no_content_body = no_content.find("\r\n\r\n");
    const auto get_body = get.find("\r\n\r\n");
    CHECK(client_error.empty());
    CHECK(transport_error.empty());
    for (const auto& response : invalidResponses) {
        const auto [headers, body] = split_http_response(response);
        CHECK(headers.starts_with("HTTP/1.1 500 Internal Server Error\r\n"));
        CHECK(body == "{\"error\":\"internal_error\"}");
    }
    CHECK(head.starts_with(ranged ? "http/1.1 206 partial content\r\n" : "http/1.1 200 ok\r\n"));
    CHECK(head.find("\r\ndate: ") != std::string::npos);
    CHECK(head.find("\r\nuwebsockets:") == std::string::npos);
    CHECK(head.find("\r\ncontent-length: " + std::to_string(representation.size()) + "\r\n") !=
        std::string::npos);
    REQUIRE(head_body != std::string::npos);
    CHECK(head.substr(head_body + 4).empty());
    CHECK(file_exists_after_head);
    CHECK(no_content.starts_with("http/1.1 204 no content\r\n"));
    CHECK(no_content.find("\r\ndate: ") != std::string::npos);
    CHECK(no_content.find("\r\nuwebsockets:") == std::string::npos);
    REQUIRE(no_content_body != std::string::npos);
    CHECK(no_content.substr(no_content_body + 4).empty());
    CHECK(file_exists_after_no_content);
    CHECK(get.starts_with(ranged ? "HTTP/1.1 206 Partial Content\r\n" : "HTTP/1.1 200 OK\r\n"));
    CHECK(get_headers.find("\r\ncontent-length: " + std::to_string(representation.size()) + "\r\n") !=
          std::string::npos);
    if (ranged) {
        CHECK(head.find("\r\ncontent-range: " + contentRange + "\r\n") != std::string::npos);
        CHECK(get_headers.find("\r\ncontent-range: " + contentRange + "\r\n") != std::string::npos);
    }
    CHECK(get_headers.find("\r\ndate: ") != std::string::npos);
    CHECK(get_headers.find("\r\nuwebsockets:") == std::string::npos);
    REQUIRE(get_body != std::string::npos);
    CHECK(std::string_view(get).substr(get_body + 4) == representation);
    CHECK_FALSE(std::filesystem::exists(file_path));
}

TEST_CASE("file response excludes growth after opening its representation") {
    const auto result = serve_file_after_mutation(false);
    const auto [headers, body] = split_http_response(result.response);
    const auto normalized_headers = lowercase_ascii(headers);
    CHECK(result.transport_error.empty());
    CHECK(result.client_error.empty());
    REQUIRE(headers.starts_with("HTTP/1.1 200 OK\r\n"));
    CHECK(normalized_headers.find("\r\ncontent-length: " +
                                  std::to_string(result.representation_length)) !=
          std::string_view::npos);
    CHECK(body.size() == result.representation_length);
    CHECK(body.find("outside representation snapshot") == std::string_view::npos);
}

TEST_CASE("file response closes instead of completing after truncation") {
    const auto result = serve_file_after_mutation(true);
    const auto [headers, body] = split_http_response(result.response);
    const auto normalized_headers = lowercase_ascii(headers);
    CHECK(result.transport_error.empty());
    CHECK(result.client_error.empty());
    REQUIRE(headers.starts_with("HTTP/1.1 200 OK\r\n"));
    CHECK(normalized_headers.find("\r\ncontent-length: " +
                                  std::to_string(result.representation_length)) !=
          std::string_view::npos);
    CHECK(body.size() < result.representation_length);
}

TEST_CASE("file-open resource exhaustion produces an internal error") {
    std::string path_template =
        (std::filesystem::temp_directory_path() / "vj-http-file-open-error-XXXXXX").string();
    std::vector<char> writable_path(path_template.begin(), path_template.end());
    writable_path.push_back('\0');
    const int file = ::mkstemp(writable_path.data());
    REQUIRE(file >= 0);
    const std::string file_path(writable_path.data());
    struct TemporaryFile {
        std::string path;
        int descriptor;
        ~TemporaryFile() {
            if (descriptor >= 0) ::close(descriptor);
            ::unlink(path.c_str());
        }
    } cleanup{file_path, file};
    constexpr std::string_view payload = "resource-exhaustion-body";
    REQUIRE(::write(file, payload.data(), payload.size()) ==
            static_cast<ssize_t>(payload.size()));
    REQUIRE(::close(file) == 0);
    cleanup.descriptor = -1;

    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    bool exhausted_descriptors = false;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest) {
        rlimit original_limit{};
        if (::getrlimit(RLIMIT_NOFILE, &original_limit) != 0) {
            transport_error = "could not read the descriptor limit";
        } else {
            rlimit restricted_limit = original_limit;
            restricted_limit.rlim_cur = std::min<rlim_t>(original_limit.rlim_cur, 64);
            if (::setrlimit(RLIMIT_NOFILE, &restricted_limit) != 0) {
                transport_error = "could not restrict the descriptor limit";
            } else {
                std::vector<int> held_descriptors;
                for (;;) {
                    const int descriptor = ::open("/dev/null", O_RDONLY);
                    if (descriptor < 0) break;
                    held_descriptors.push_back(descriptor);
                }
                exhausted_descriptors = errno == EMFILE;
                const bool accepted = owner->respond(
                    id, {200, {}, {}, file_path, false}, transport_error);
                for (const int descriptor : held_descriptors) ::close(descriptor);
                if (::setrlimit(RLIMIT_NOFILE, &original_limit) != 0)
                    transport_error = "could not restore the descriptor limit";
                if (!accepted && transport_error.empty())
                    transport_error = "transport rejected the fallback response";
                if (!exhausted_descriptors && transport_error.empty())
                    transport_error = "could not exhaust descriptors for the regression";
            }
        }
        owner->drain([owner] { owner->close(); });
    }, [](auto) {});
    owner = &transport;
    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);

    std::string response;
    std::string client_error;
    std::thread client([&] {
        const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
        if (socket < 0) {
            client_error = "could not create loopback socket";
            loop.post([&transport] { transport.close(); });
            return;
        }
        timeval timeout{5, 0};
        ::setsockopt(socket, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(static_cast<unsigned short>(port));
        if (::inet_pton(AF_INET, "127.0.0.1", &address.sin_addr) != 1 ||
            ::connect(socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) != 0) {
            client_error = "could not connect to the loopback HTTP listener";
            ::close(socket);
            loop.post([&transport] { transport.close(); });
            return;
        }
        constexpr std::string_view request =
            "GET /download HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n";
        std::size_t sent = 0;
        while (sent < request.size()) {
            const auto count = ::send(socket, request.data() + sent, request.size() - sent, 0);
            if (count <= 0) {
                client_error = "could not send the loopback HTTP request";
                ::close(socket);
                loop.post([&transport] { transport.close(); });
                return;
            }
            sent += static_cast<std::size_t>(count);
        }
        char buffer[1024];
        for (;;) {
            const auto count = ::recv(socket, buffer, sizeof(buffer), 0);
            if (count == 0) break;
            if (count < 0) {
                client_error = "could not read the loopback HTTP response";
                break;
            }
            response.append(buffer, static_cast<std::size_t>(count));
        }
        ::close(socket);
    });

    transport.run();
    client.join();

    const auto [headers, body] = split_http_response(response);
    const auto normalized_headers = lowercase_ascii(headers);
    CHECK(transport_error.empty());
    CHECK(client_error.empty());
    CHECK(exhausted_descriptors);
    CHECK(headers.starts_with("HTTP/1.1 500 Internal Server Error\r\n"));
    CHECK(normalized_headers.find("\r\ncontent-type: application/json") !=
          std::string::npos);
    CHECK(body == "{\"error\":\"internal_error\"}");
}
