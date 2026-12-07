#include "doctest/doctest.h"
#include "HttpParser.h"
#include "vj/http_request_framing.hpp"
#include "vj/http_request_target.hpp"
#include "vj/http_transport.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <array>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <sys/time.h>
#include <thread>
#include <unistd.h>

using namespace vj::engine::cpp;

TEST_CASE("HTTP parser rejects a non-token method before route dispatch or body delivery") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::array<std::string, 2> responses;
    bool callback_called = false;
    HttpTransport transport(loop, [&](auto id, auto) {
        callback_called = true;
        owner->respond(id, {200, {}, "unexpected dispatch", {}, false}, transport_error);
    }, [](auto) {});
    owner = &transport;

    REQUIRE(transport.listen("127.0.0.1", 0, 1024, transport_error));
    const auto port = transport.port();
    REQUIRE(port != 0);
    std::thread client([&] {
        constexpr std::array<std::string_view, 2> requests = {
            "GE[T /should-not-dispatch HTTP/1.1\r\n"
            "Host: example.test\r\n"
            "Content-Length: 4\r\n"
            "Connection: close\r\n\r\nBODY",
            "GE\tT /should-not-dispatch HTTP/1.1\r\n"
            "Host: example.test\r\n"
            "Connection: close\r\n\r\n",
        };
        for (std::size_t index = 0; index < requests.size(); ++index) {
            const int socket = ::socket(AF_INET, SOCK_STREAM, 0);
            if (socket < 0) {
                client_error = "could not create loopback socket";
                break;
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
                std::size_t sent = 0;
                while (sent < requests[index].size()) {
                    const auto count = ::send(socket, requests[index].data() + sent,
                        requests[index].size() - sent, 0);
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
                        if (count == 0) break;
                        if (count < 0) {
                            client_error = "could not read the loopback HTTP response";
                            break;
                        }
                        responses[index].append(buffer, static_cast<std::size_t>(count));
                    }
                }
            }
            ::close(socket);
            if (!client_error.empty()) break;
        }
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
    CHECK_FALSE(callback_called);
    CHECK(responses[0].starts_with("HTTP/1.1 400 Bad Request\r\n"));
    CHECK(responses[1].starts_with("HTTP/1.1 400 Bad Request\r\n"));
}

TEST_CASE("HTTP listener rejects a fragment-bearing request target before route dispatch") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    bool callback_called = false;
    HttpTransport transport(
        loop,
        [&](auto id, auto) {
            callback_called = true;
            owner->respond(id, {200, {}, "unexpected dispatch", {}, false}, transport_error);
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
            constexpr std::string_view request =
                "GET /should-not-dispatch#fragment HTTP/1.1\r\n"
                "Host: example.test\r\n"
                "Connection: close\r\n\r\n";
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
    CHECK_FALSE(callback_called);
    CHECK(response.starts_with("HTTP/1.1 400 Bad Request\r\n"));
}

TEST_CASE("HTTP parser accepts an extension method token through dispatch") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    HttpTransport transport(loop, [&](auto id, auto) {
        owner->respond(id, {200, {}, "custom method accepted", {}, false}, transport_error);
    }, [](auto) {});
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
            constexpr std::string_view request =
                "VJ-Run /custom HTTP/1.1\r\n"
                "Host: example.test\r\n"
                "Connection: close\r\n\r\n";
            std::size_t sent = 0;
            while (sent < request.size()) {
                const auto count = ::send(socket, request.data() + sent,
                    request.size() - sent, 0);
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
                    if (count == 0) break;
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
    CHECK(response.starts_with("HTTP/1.1 200"));
    CHECK(response.ends_with("\r\n\r\ncustom method accepted"));
}

TEST_CASE("HTTP listener normalizes absolute-form path query and authority") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest request) {
        const auto host = std::find_if(request.headers.begin(), request.headers.end(),
            [](const auto& header) { return header.first == "host"; });
        const auto body = request.path + "?" + request.query + "|" +
            (host == request.headers.end() ? "missing-host" : host->second);
        owner->respond(id, {200, {}, body, {}, false}, transport_error);
    }, [](auto) {});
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
            constexpr std::string_view request =
                "GET http://origin.example.test/absolute?q=1 HTTP/1.1\r\n"
                "Host: other.example.test\r\n"
                "Connection: close\r\n\r\n";
            std::size_t sent = 0;
            while (sent < request.size()) {
                const auto count = ::send(socket, request.data() + sent,
                    request.size() - sent, 0);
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
                    if (count == 0) break;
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
    CHECK(response.starts_with("HTTP/1.1 200"));
    CHECK(response.ends_with("\r\n\r\n/absolute?q=1|origin.example.test"));
}

TEST_CASE("HTTP request-target owner rejects malformed absolute URI syntax") {
    CHECK_FALSE(parse_http_request_target("ftp://origin.example.test/path"));
    CHECK_FALSE(parse_http_request_target("http://user@origin.example.test/path"));
    CHECK_FALSE(parse_http_request_target("http://origin.example.test/path%q1"));
    CHECK_FALSE(parse_http_request_target("http://origin.example.test/path#fragment"));
}

TEST_CASE("Node origin-form admission preserves brackets and incomplete percent escapes") {
    constexpr auto mode = HttpRequestTargetMode::nodeOriginForm;
    constexpr std::string_view raw = "/escaped/(x)[y]+!/%ZZ?q[]=A%";
    CHECK_FALSE(parse_http_request_target(raw));
    const auto target = parse_http_request_target(raw, mode);
    REQUIRE(target);
    CHECK(target->path == "/escaped/(x)[y]+!/%ZZ");
    CHECK(target->query == "q[]=A%");

    const auto fragment = parse_http_request_target("/escaped?q=raw#fragment", mode);
    REQUIRE(fragment);
    CHECK(fragment->path == "/escaped");
    CHECK(fragment->query == "q=raw");
    CHECK_FALSE(parse_http_request_target("/escaped?q=raw#fragment"));

    for (const auto rejected : {"/x y", "/x\ty", "/x\x01y", "/x\x7fy", "/x\x80y",
                                "http://origin.example.test/path%q1"}) {
        CHECK_FALSE(parse_http_request_target(rejected, mode));
    }
}

TEST_CASE("Node origin-form admission accepts the OPTIONS asterisk request-target") {
    constexpr auto mode = HttpRequestTargetMode::nodeOriginForm;
    CHECK_FALSE(parse_http_request_target("*"));
    CHECK_FALSE(parse_http_request_target("*", mode));
    CHECK_FALSE(parse_http_request_target("*", mode, "GET"));
    CHECK_FALSE(parse_http_request_target("*?query=1", mode, "OPTIONS"));

    const auto target = parse_http_request_target("*", mode, "OPTIONS");
    REQUIRE(target);
    CHECK(target->path == "*");
    CHECK(target->query.empty());
    CHECK(target->authority.empty());
    CHECK_FALSE(target->absolute_form);
}

TEST_CASE("Node-target HTTP listener dispatches OPTIONS asterisk requests") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    bool callback_called = false;
    HttpTransport transport(loop, [&](auto id, HttpTransportRequest request) {
        callback_called = true;
        owner->respond(id, {200, {}, request.method + "|" + request.path + "|" + request.url, {}, false},
                       transport_error);
    }, [](auto) {}, HttpRequestTargetMode::nodeOriginForm);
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
            constexpr std::string_view request =
                "OPTIONS * HTTP/1.1\r\nHost: example.test\r\nConnection: close\r\n\r\n";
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
                    if (count == 0) break;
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

    CAPTURE(client_error);
    CAPTURE(transport_error);
    CAPTURE(response);
    CHECK(callback_called);
    CHECK(client_error.empty());
    CHECK(transport_error.empty());
    CHECK(response.starts_with("HTTP/1.1 200"));
    CHECK(response.ends_with("\r\n\r\nOPTIONS|*|*"));
}

TEST_CASE("HTTP request-target owner maps an empty absolute path to root") {
    const auto target = parse_http_request_target("http://origin.example.test?q=1");
    REQUIRE(target);
    CHECK(target->path == "/");
    CHECK(target->query == "q=1");
    CHECK(target->authority == "origin.example.test");
    CHECK(target->absolute_form);
}

TEST_CASE("HTTP parser buffers an incomplete request line until its delimiter arrives") {
    uWS::HttpParser parser;
    int request_count = 0;
    int body_callback_count = 0;
    void* const user = &request_count;
    auto request_handler = [&](void* context, uWS::HttpRequest* request) -> void* {
        ++request_count;
        CHECK(request->getCaseSensitiveMethod() == "GET");
        CHECK(request->getUrl() == "/fragmented");
        return context;
    };
    auto data_handler = [&](void* context, std::string_view body, bool last) -> void* {
        ++body_callback_count;
        CHECK(body.empty());
        CHECK(last);
        return context;
    };

    constexpr std::string_view first_chunk = "GET /frag";
    std::array<char, 256> first_buffer{};
    std::copy(first_chunk.begin(), first_chunk.end(), first_buffer.begin());
    const auto [first_error, first_user] = parser.consumePostPadded(
        first_buffer.data(), static_cast<unsigned int>(first_chunk.size()), user, nullptr,
        request_handler, data_handler, {});
    CHECK(first_error == 0);
    CHECK(first_user == user);
    CHECK(request_count == 0);

    constexpr std::string_view second_chunk =
        "mented HTTP/1.1\r\n"
        "Host: example.test\r\n"
        "Connection: close\r\n\r\n";
    std::array<char, 256> second_buffer{};
    std::copy(second_chunk.begin(), second_chunk.end(), second_buffer.begin());
    const auto [second_error, second_user] = parser.consumePostPadded(
        second_buffer.data(), static_cast<unsigned int>(second_chunk.size()), user, nullptr,
        request_handler, data_handler, {});
    CHECK(second_error == 0);
    CHECK(second_user == user);
    CHECK(request_count == 1);
    CHECK(body_callback_count == 1);
}

TEST_CASE("HTTP listener rejects invalid Host authority before request dispatch") {
    HostLoop loop;
    HttpTransport* owner = nullptr;
    std::string transport_error;
    std::string client_error;
    std::string response;
    bool callback_called = false;
    HttpTransport transport(loop, [&](auto id, auto) {
        callback_called = true;
        owner->respond(id, {200, {}, "unexpected dispatch", {}, false}, transport_error);
    }, [](auto) {});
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
            constexpr std::string_view request =
                "GET /should-not-dispatch HTTP/1.1\r\n"
                "Host: example.test:bad\r\n"
                "Connection: close\r\n\r\n";
            std::size_t sent = 0;
            while (sent < request.size()) {
                const auto count = ::send(socket, request.data() + sent,
                    request.size() - sent, 0);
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
                    if (count == 0) break;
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
    CHECK_FALSE(callback_called);
    CHECK(response.starts_with("HTTP/1.1 400 Bad Request\r\n"));
    CHECK(response.ends_with("\r\n\r\ninvalid request framing"));
}

TEST_CASE("HTTP parser exposes only the current pipelined request headers") {
    uWS::HttpParser parser;
    unsigned requests = 0;
    unsigned bodies = 0;
    constexpr std::string_view wire =
        "GET /first HTTP/1.1\r\n"
        "Host: first.example\r\n"
        "X-Marker: \t first  \r\n"
        "X-Other: extra\r\n\r\n"
        "GET /second HTTP/1.1\r\n"
        "Host: second.example\r\n\r\n";
    std::array<char, 512> buffer{};
    std::copy(wire.begin(), wire.end(), buffer.begin());
    const auto [error, owner] = parser.consumePostPadded(
        buffer.data(), static_cast<unsigned>(wire.size()), &requests, nullptr,
        [&](void* context, uWS::HttpRequest* request) -> void* {
            const bool first = requests++ == 0;
            CHECK(request->getUrl() == (first ? "/first" : "/second"));
            CHECK(request->getHeader("host") == (first ? "first.example" : "second.example"));
            CHECK(request->getHeader("x-marker") == (first ? "first" : ""));
            unsigned headers = 0;
            for (auto [key, value] : *request) {
                CHECK_FALSE(key.empty());
                CHECK_FALSE(value.empty());
                ++headers;
            }
            CHECK(headers == (first ? 3 : 1));
            return context;
        },
        [&](void* context, std::string_view body, bool last) -> void* {
            CHECK(body.empty());
            CHECK(last);
            ++bodies;
            return context;
        },
        [](void*, const std::vector<std::pair<std::string, std::string>>&) {});
    CHECK(error == 0);
    CHECK(owner == &requests);
    CHECK(requests == 2);
    CHECK(bodies == 2);
}
